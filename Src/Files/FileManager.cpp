#include "stdafx.h"
#ifdef _WIN32
#include <shlwapi.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#endif
#include "FileManager.h"
#include "../Misc/Misc.h"
#include "../Managers/TimeManager.h"
#include "../Threading/ThreadPool.h"

#include "../Framework/Framework.h"

FileManager::FileManager():
m_lastFileChange(0)
{
	addPath("");
	const char* resPath = Framework::getResPath();
	addPath(resPath);

	try
	{
		m_fileWatcher.addWatch(toWideString(resPath), this, true);
	}
	catch (const FW::Exception& e)
	{
		LOG_F(WARNING, "Failed to initialize FileWatcher on %s: %s\n", resPath, e.what());
	}
	catch (const std::exception& e)
	{
		LOG_F(WARNING, "Failed to initialize FileWatcher on %s: %s\n", resPath, e.what());
	}
	catch (...)
	{
		LOG_F(WARNING, "Failed to initialize FileWatcher on %s (unknown exception)\n", resPath);
	}

	ResourcePtr<EventManager> events;
	events->addListener<UpdateEvent>([this](UpdateEvent*) { update(); }, 10);
}

FileManager::~FileManager()
{
	
}

void FileManager::addPath(const char* path)
{
	CHECK_F(std::find(m_paths.begin(), m_paths.end(), path) == m_paths.end());
	m_paths.emplace_back(path);
}

void FileManager::removePath(const char* path)
{
	m_paths.erase(std::remove(m_paths.begin(), m_paths.end(), path), m_paths.end());
}

void FileManager::update()
{
	try
	{
		m_fileWatcher.update();
	}
	catch (...)
	{
	}
	if (!m_bufferedFileChanges.empty())
	{
		ResourcePtr<TimeManager> t;
		if (t->getTime() - m_lastFileChange > 0.5f)
		{
			ResourcePtr<EventManager> events;
			FileChangeEvent* e = events->addOneFrameEvent<FileChangeEvent>();
			for(auto& change : m_bufferedFileChanges)
				e->m_files.push_back(normalizePath(toUtf8(change.m_file)));

			e->m_files.erase(std::unique(e->m_files.begin(), e->m_files.end()), e->m_files.end());

			m_bufferedFileChanges.clear();
		}
	}
}

bool FileManager::exists(const char* path) const
{
	return type(path) != Type::NotFound;
}

#ifdef _WIN32
std::int64_t FileManager::getModificationTime(StringView path) const
{
	HANDLE hFile = CreateFileA(path.c_str(), 0, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (hFile == INVALID_HANDLE_VALUE)
	{
		LOG_F(ERROR, stringf("CreateFile failed \"%s\"\n", path.c_str()).c_str());
		return -1;
	}

	FILETIME fileTime;
	if (!GetFileTime(hFile, nullptr, nullptr, &fileTime))
	{
		LOG_F(ERROR, stringf("GetFileTime failed \"%s\"\n", path.c_str()).c_str());
		CloseHandle(hFile);
		return -1;
	}

	CloseHandle(hFile);
	return ULARGE_INTEGER{ fileTime.dwLowDateTime, fileTime.dwHighDateTime }.QuadPart;
}

FileManager::Type FileManager::type(StringView path) const
{
	return type(GetFileAttributesA(path));
}

FileManager::Type FileManager::type(DWORD attr) const
{
	if (attr == INVALID_FILE_ATTRIBUTES)
		return Type::NotFound;

	if (attr & FILE_ATTRIBUTE_DIRECTORY)
		return Type::Directory;

	if (attr & FILE_ATTRIBUTE_SYSTEM)
		return Type::Other;

	return Type::File;
}

std::vector<FileManager::FileInfo> FileManager::files(const char* dir) const
{
	std::string path = resolvePath(dir);
	if(path[path.size() - 1] != '/')
		path.append(1, '/');

	WIN32_FIND_DATAA data;
	HANDLE hFind = FindFirstFileA((path + "*").c_str(), &data);
	if (hFind == INVALID_HANDLE_VALUE)
	{
		LOG_F(ERROR, "FindFirstFile failed (%d)\n", GetLastError());
		return {};
	}
	else
	{
		std::vector<FileManager::FileInfo> r;
		r.reserve(128); // I wish we could get the file count
		do {
			if (data.cFileName[0] != '.')
			{
				r.emplace_back();
				FileManager::FileInfo& info = r.back();
				info.m_path = path + data.cFileName;
				normalizePath(path);
				info.m_type = type(data.dwFileAttributes);
			}
		}
		while (FindNextFileA(hFind, &data));
		FindClose(hFind);

		return std::move(r);
	}
}

void FileManager::reducePath(std::string& path) const
{
	bool startsWithDoubleDots = false;
	if (path.size() >= 2 && path[0] == '.' && path[1] == '.')
		startsWithDoubleDots = true;

	char canonical[MAX_PATH];
	strcpy_s(canonical, path.c_str());
	std::replace(path.begin(), path.end(), '/', '\\');
	PathCanonicalizeA(canonical, path.c_str());
	std::replace(canonical, canonical + sizeof(canonical), '\\', '/');

	if (startsWithDoubleDots)
	{
		path = "..";
		path += canonical;
	}
	else
	{
		path = canonical;
	}
}
#else
std::int64_t FileManager::getModificationTime(StringView path) const
{
	struct stat st;
	if (stat(path.c_str(), &st) != 0)
		return -1;
	return (std::int64_t)st.st_mtime;
}

FileManager::Type FileManager::type(StringView path) const
{
	struct stat st;
	if (stat(path.c_str(), &st) != 0)
		return Type::NotFound;

	if (S_ISDIR(st.st_mode))
		return Type::Directory;

	if (S_ISREG(st.st_mode))
		return Type::File;

	return Type::Other;
}

FileManager::Type FileManager::type(DWORD attr) const
{
	return Type::Other;
}

std::vector<FileManager::FileInfo> FileManager::files(const char* dir) const
{
	std::string path = resolvePath(dir);
	if (path.empty())
		return {};

	if (path.back() != '/')
		path.append(1, '/');

	DIR* d = opendir(path.c_str());
	if (!d)
		return {};

	std::vector<FileManager::FileInfo> r;
	struct dirent* entry;
	while ((entry = readdir(d)) != nullptr)
	{
		if (entry->d_name[0] != '.')
		{
			r.emplace_back();
			FileManager::FileInfo& info = r.back();
			info.m_path = path + entry->d_name;
			normalizePath(info.m_path);
			info.m_type = type(info.m_path.c_str());
		}
	}
	closedir(d);
	return r;
}

void FileManager::reducePath(std::string& path) const
{
	std::error_code ec;
	std::filesystem::path p = std::filesystem::weakly_canonical(path, ec);
	if (!ec)
		path = p.string();
	normalizePath(path);
}
#endif

/* TODO
std::string FileManager::filename(StringView path)
{
	const char* begin = path.c_str(), * end = begin + path.size();
	while (--end != begin)
		if (*end == '/' || *end == '\\')
			return std::string(end + 1, begin + path.size() - 1);

	return std::string();
}*/

std::string FileManager::extension(StringView path)
{
	const char* begin = path.c_str(), *end = begin + path.size();
	while (--end != begin)
		if (*end == '.')
			return std::string(end + 1, begin + path.size());

	return std::string();
}

void FileManager::save(const char* path, std::vector<char>&& buffer)
{
	std::string p = path;
	std::vector<char>* contents = new std::vector<char>(std::move(buffer));
	auto save = [contents, p](){
		std::fstream f(p, std::fstream::binary | std::fstream::out | std::fstream::trunc);
		f.write(&contents->front(), contents->size());
		LOG_IF_F(WARNING, !f.good(), "Failed to write to \"%s\"\n", p.c_str());
		delete contents;
	};
	m_threadPool->enqueue(save);
	CHECK_F(buffer.empty());
}

void FileManager::handleFileAction(FW::WatchID watchid, const FW::String& dir, const FW::String& filename, FW::Action action)
{
	const char* actionStr;
	switch (action)
	{
	case FW::Action::Add: actionStr = "added"; break;
	case FW::Action::Delete: actionStr = "deleted"; break;
	case FW::Action::Modified:
	default: actionStr = "modified"; break;
	}

	LOG_F(1, "file %s: %S %S\n", actionStr, dir.c_str(), filename.c_str());

	FileChange* fileChange = nullptr;
	auto changeIt = std::find_if(m_bufferedFileChanges.begin(), m_bufferedFileChanges.end(), [&](const FileChange& f) { return f.m_file == filename; });
	if (changeIt != m_bufferedFileChanges.end())
	{
		fileChange = &(*changeIt);
	}
	else
	{
		m_bufferedFileChanges.emplace_back();
		fileChange = &m_bufferedFileChanges.back();
	}

	ResourcePtr<TimeManager> time;
	fileChange->m_file = filename;
	fileChange->m_time = time->getTime();

	m_lastFileChange = fileChange->m_time;
}

std::string FileManager::resolvePath(const char* path) const
{
	char buffer[256];
	std::vector<std::string>::const_reverse_iterator it = m_paths.rbegin();
	while (it != m_paths.rend())
	{
		std::size_t pathSize = strlen(path);

		memcpy(buffer, it->c_str(), it->size());
		memcpy(buffer + it->size(), path, strlen(path) + 1);
		LOG_IF_F(FATAL, (countof(buffer) < it->size() + pathSize + 1), "Increase buffer size\n");
		if (exists(buffer))
			return buffer;

		++it;
	}

	LOG_F(WARNING, "File not found: %s\n", path);
	return std::string();
}