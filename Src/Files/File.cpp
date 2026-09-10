#include "stdafx.h"
#include <time.h>
#include "File.h"
#include "FileManager.h"
#include "../Misc/Misc.h"
constexpr int File::CreateIfDoesNotExist;

#ifdef _WIN32
File::File(StringView path, HANDLE hFile, HANDLE hMapping, void* content):
m_path(path.str())
{
	CHECK_F(path.c_str() != nullptr && hFile != INVALID_HANDLE_VALUE && hMapping != INVALID_HANDLE_VALUE && content);

	LARGE_INTEGER size;
	if (!GetFileSizeEx(hFile, &size))
		LOG_F(ERROR, "GetFileSizeEx failed \"%s\" (%X)\n", path.c_str(), GetLastError());

	static_assert(sizeof(m_size) == sizeof(size), "");
	m_size = size.QuadPart;

	FILETIME fileTime;
	if (!GetFileTime(hFile, nullptr, nullptr, &fileTime))
		LOG_F(ERROR, "GetFileTime failed \"%s\" (%X)\n", path.c_str(), GetLastError());

	static_assert(sizeof(fileTime) == sizeof(m_modificationTime), "");
	memcpy_s(&m_modificationTime, sizeof(m_modificationTime), &fileTime, sizeof(fileTime));

	m_hFile = hFile;
	m_hMapping = hMapping;
	m_content = { static_cast<char*>(content), static_cast<char*>(content) + m_size };
}

File::~File()
{
	if(!UnmapViewOfFile(m_content))
		LOG_F(ERROR, "UnmapViewOfFile failed \"%s\" %X", m_path.c_str(), GetLastError());

	if (!CloseHandle(m_hMapping))
		LOG_F(ERROR, "CloseHandle failed \"%s\" %X", m_path.c_str(), GetLastError());

	if (!CloseHandle(m_hFile))
		LOG_F(ERROR, "CloseHandle failed \"%s\" %X", m_path.c_str(), GetLastError());
}

std::int64_t File::getModificationTime() const
{
	return m_modificationTime;
}

std::size_t File::getSize() const
{
	return m_size;
}

StringView File::getContents() const
{
	return m_content;
}

const std::string& File::getPath() const
{
	return m_path;
}

File::FileLoader::FileLoader(StringView path, int flags) : m_path(path.str()), m_flags(flags) {}
Resource* File::FileLoader::load(std::tuple<int, std::string>* error)
{
	std::string path = m_fileManager->resolvePath(m_path.c_str());
	if (path.empty() && (m_flags & File::CreateIfDoesNotExist) == 0)
	{
		*error = { FileNotFound, stringf("\"%s\" not found", m_path.c_str()) };
		return nullptr;
	}

	DWORD flags = (m_flags & File::CreateIfDoesNotExist) ? CREATE_NEW : OPEN_EXISTING;
	HANDLE hFile = CreateFileA(path.c_str(), GENERIC_READ, 0, nullptr, flags, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (hFile == INVALID_HANDLE_VALUE)
	{
		if (GetLastError() == ERROR_FILE_EXISTS)
			hFile = CreateFileA(path.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);

		if (hFile == INVALID_HANDLE_VALUE)
		{
			auto error2 = GetLastError();

			LOG_F(ERROR, "%s %X\n", m_path.c_str(), error2);
			*error = { SystemError, stringf("CreateFileA failed \"%s\" (%X)", m_path.c_str(), GetLastError()) };
			return nullptr;
		}
	}

	HANDLE hMapping = CreateFileMapping(hFile, NULL, PAGE_READONLY, 0, 0, NULL);
	if (hMapping == INVALID_HANDLE_VALUE)
	{
		CloseHandle(hFile);
		*error = { SystemError, stringf("CreateFileMapping failed \"%s\" (%X)", m_path.c_str(), GetLastError()) };
		return nullptr;
	}

	void* m = MapViewOfFile(hMapping, FILE_MAP_READ, 0, 0, 0);
	if (!m)
	{
		CloseHandle(hMapping);
		CloseHandle(hFile);
		*error = { SystemError, stringf("MapViewOfFile failed \"%s\" (%X)", m_path.c_str(), GetLastError()) };
		return nullptr;
	}
	return new File(m_path.c_str(), hFile, hMapping, m);
}

#else
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

File::File(StringView path, HANDLE hFile, HANDLE hMapping, void* content):
m_path(path.str())
{
	CHECK_F(path.c_str() != nullptr && hFile != INVALID_HANDLE_VALUE && content);

	int fd = (int)(intptr_t)hFile;
	struct stat st;
	if (fstat(fd, &st) != 0)
		LOG_F(ERROR, "fstat failed \"%s\" (%s)\n", path.c_str(), strerror(errno));

	m_size = st.st_size;
	m_modificationTime = (std::int64_t)st.st_mtime;

	m_hFile = hFile;
	m_hMapping = hMapping;
	m_content = { static_cast<char*>(content), static_cast<char*>(content) + m_size };
}

File::~File()
{
	if (m_content.c_str() && m_size > 0)
	{
		if (munmap((void*)m_content.c_str(), m_size) != 0)
			LOG_F(ERROR, "munmap failed \"%s\" %s", m_path.c_str(), strerror(errno));
	}

	int fd = (int)(intptr_t)m_hFile;
	if (fd >= 0)
	{
		if (close(fd) != 0)
			LOG_F(ERROR, "close failed \"%s\" %s", m_path.c_str(), strerror(errno));
	}
}

std::int64_t File::getModificationTime() const
{
	return m_modificationTime;
}

std::size_t File::getSize() const
{
	return m_size;
}

StringView File::getContents() const
{
	return m_content;
}

const std::string& File::getPath() const
{
	return m_path;
}

File::FileLoader::FileLoader(StringView path, int flags) : m_path(path.str()), m_flags(flags) {}

Resource* File::FileLoader::load(std::tuple<int, std::string>* error)
{
	std::string path = m_fileManager->resolvePath(m_path.c_str());
	if (path.empty() && (m_flags & File::CreateIfDoesNotExist) == 0)
	{
		*error = { FileNotFound, stringf("\"%s\" not found", m_path.c_str()) };
		return nullptr;
	}

	int openFlags = O_RDONLY;
	if (m_flags & File::CreateIfDoesNotExist)
		openFlags |= O_CREAT;

	int fd = open(path.c_str(), openFlags, 0644);
	if (fd < 0)
	{
		*error = { SystemError, stringf("open failed \"%s\" (%s)", m_path.c_str(), strerror(errno)) };
		return nullptr;
	}

	struct stat st;
	if (fstat(fd, &st) != 0)
	{
		close(fd);
		*error = { SystemError, stringf("fstat failed \"%s\" (%s)", m_path.c_str(), strerror(errno)) };
		return nullptr;
	}

	void* m = nullptr;
	if (st.st_size == 0)
	{
		static char emptyDummy = 0;
		m = &emptyDummy;
	}
	else
	{
		m = mmap(nullptr, st.st_size, PROT_READ, MAP_SHARED, fd, 0);
		if (m == MAP_FAILED)
		{
			close(fd);
			*error = { SystemError, stringf("mmap failed \"%s\" (%s)", m_path.c_str(), strerror(errno)) };
			return nullptr;
		}
	}

	return new File(m_path.c_str(), (HANDLE)(intptr_t)fd, (HANDLE)0, m);
}
#endif

// Probably don't need this because files are locked
/*File::Reloader* File::FileLoader::createReloader()
{
	std::string& path = m_path;
	int flags = m_flags;
	auto create = [path, flags]() { return new FileLoader(path, flags); };
	return new ReloaderOnFileChange(path, create);
}*/

std::string File::FileLoader::getDebugName() const
{
	return m_path;
}

StringView File::FileLoader::getTypeName() const { return "File"; }
File::FileLoader* File::createLoader(StringView path, int flags) { return new FileLoader(path, flags); }

std::tuple<bool, std::size_t> File::getSharedHash(StringView path, int flags)
{
	return{ true, std::hash<std::string>{}(path) };
}