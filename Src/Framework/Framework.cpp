#include "stdafx.h"
#include "Framework.h"
#ifdef _WIN32
#include <Windows.h>
#include "dbghelp.h"
#include "Shlwapi.h"
#else
#include <sys/wait.h>
#include <unistd.h>
#include <fcntl.h>
#endif
#include "../Misc/Misc.h"
#include "../Misc/CallStack.h"

using namespace Framework;

#ifdef _WIN32
struct Framework::ProcessHandle {
	PROCESS_INFORMATION m_information;
	HANDLE m_readPipe, m_writePipe, m_errorPipe;
};

ProcessHandle* Framework::popen(const char* cmd)
{
	ProcessHandle* handle = new ProcessHandle;
	HANDLE hChildStd_IN_Rd = NULL;
	HANDLE hChildStd_IN_Wr = NULL;
	HANDLE hChildStd_OUT_Rd = NULL;
	HANDLE hChildStd_OUT_Wr = NULL;
	HANDLE hChildStd_ERR_Rd = NULL;
	HANDLE hChildStd_ERR_Wr = NULL;

	auto ErrorExit = [&](const char* error) { 
		if(hChildStd_IN_Rd) CloseHandle(hChildStd_IN_Rd);
		if (hChildStd_IN_Wr) CloseHandle(hChildStd_IN_Wr);
		if (hChildStd_OUT_Rd) CloseHandle(hChildStd_OUT_Rd);
		if (hChildStd_OUT_Wr) CloseHandle(hChildStd_OUT_Wr);
		if (hChildStd_ERR_Rd) CloseHandle(hChildStd_ERR_Rd);
		if (hChildStd_ERR_Wr) CloseHandle(hChildStd_ERR_Wr);
		delete handle;
		LOG_F(ERROR, error);
		return nullptr; 
	};

	SECURITY_ATTRIBUTES saAttr;

	// Set the bInheritHandle flag so pipe handles are inherited. 

	saAttr.nLength = sizeof(SECURITY_ATTRIBUTES);
	saAttr.bInheritHandle = TRUE;
	saAttr.lpSecurityDescriptor = NULL;

	// Create a pipe for the child process's STDERR. 

	if (!CreatePipe(&hChildStd_ERR_Rd, &hChildStd_ERR_Wr, &saAttr, 0))
		return ErrorExit("Stderr CreatePipe");

	// Ensure the read handle to the pipe for STDERR is not inherited. 

	if (!SetHandleInformation(hChildStd_ERR_Rd, HANDLE_FLAG_INHERIT, 0))
		return ErrorExit("Stdin SetHandleInformation");

	// Create a pipe for the child process's STDOUT. 

	if (!CreatePipe(&hChildStd_OUT_Rd, &hChildStd_OUT_Wr, &saAttr, 0))
		return ErrorExit("StdoutRd CreatePipe");

	// Ensure the read handle to the pipe for STDOUT is not inherited.

	if (!SetHandleInformation(hChildStd_OUT_Rd, HANDLE_FLAG_INHERIT, 0))
		return ErrorExit("Stdout SetHandleInformation");

	// Create a pipe for the child process's STDIN. 

	if (!CreatePipe(&hChildStd_IN_Rd, &hChildStd_IN_Wr, &saAttr, 0))
		return ErrorExit("Stdin CreatePipe");

	// Ensure the write handle to the pipe for STDIN is not inherited. 

	if (!SetHandleInformation(hChildStd_IN_Wr, HANDLE_FLAG_INHERIT, 0))
		return ErrorExit("Stdin SetHandleInformation");

	// Create the child process. 

	STARTUPINFOA siStartInfo;
	BOOL bSuccess = FALSE;

	// Set up members of the PROCESS_INFORMATION structure. 

	ZeroMemory(&handle->m_information, sizeof(PROCESS_INFORMATION));

	// Set up members of the STARTUPINFO structure. 
	// This structure specifies the STDIN and STDOUT handles for redirection.

	ZeroMemory(&siStartInfo, sizeof(STARTUPINFOA));
	siStartInfo.cb = sizeof(STARTUPINFOA);
	siStartInfo.hStdError = hChildStd_ERR_Wr;
	siStartInfo.hStdOutput = hChildStd_OUT_Wr;
	siStartInfo.hStdInput = hChildStd_IN_Rd;
	siStartInfo.dwFlags |= STARTF_USESTDHANDLES;

	// Create the child process. 

	bSuccess = CreateProcessA(NULL,
		const_cast<char*>(cmd),			// command line 
		NULL,							// process security attributes 
		NULL,						    // primary thread security attributes 
		TRUE,							// handles are inherited 
		CREATE_NO_WINDOW,			    // creation flags 
		NULL,						    // use parent's environment 
		NULL,							// use parent's current directory 
		&siStartInfo,					// STARTUPINFO pointer 
		&handle->m_information);		// receives PROCESS_INFORMATION 

					   // If an error occurs, exit the application. 
	if (!bSuccess)
		ErrorExit("CreateProcess");

	handle->m_readPipe = hChildStd_OUT_Rd;
	handle->m_writePipe = hChildStd_IN_Wr;
	handle->m_errorPipe = hChildStd_ERR_Rd;

	return handle;
}

std::size_t Framework::read(ProcessHandle* process, char* buffer, std::size_t bufferSize)
{
	CHECK_F(process != nullptr && buffer != nullptr && bufferSize > 0);
	DWORD sizeRead = 0;
	LOG_IF_F(ERROR, PeekNamedPipe(process->m_readPipe, NULL, 0, NULL, &sizeRead, NULL) == FALSE, "PeekNamedPipe failed\n");
	if (sizeRead <= 0)
		return 0;

	LOG_IF_F(ERROR, ReadFile(process->m_readPipe, buffer, std::min((DWORD)bufferSize, sizeRead), &sizeRead, NULL) == FALSE, "ReadFile failed\n");
	return sizeRead;
}

std::size_t Framework::write(ProcessHandle* process, const char* buffer, std::size_t bufferSize)
{
	CHECK_F(process != nullptr && buffer != nullptr && bufferSize > 0);
	DWORD sizeWritten = 0;
	LOG_IF_F(ERROR, WriteFile(process->m_writePipe, buffer, (DWORD)bufferSize, &sizeWritten, NULL) == FALSE, "WriteFile failed\n");
	return sizeWritten;
}

std::size_t Framework::readError(ProcessHandle* process, char* buffer, std::size_t bufferSize)
{
	CHECK_F(process != nullptr && buffer != nullptr && bufferSize > 0);
	DWORD sizeRead = 0;
	LOG_IF_F(ERROR, PeekNamedPipe(process->m_errorPipe, NULL, 0, NULL, &sizeRead, NULL) == FALSE, "PeekNamedPipe failed\n");
	if (sizeRead <= 0)
		return 0;

	LOG_IF_F(ERROR, ReadFile(process->m_errorPipe, buffer, std::min((DWORD)bufferSize, sizeRead), &sizeRead, NULL) == FALSE, "ReadFile failed\n");
	return sizeRead;
}

bool Framework::pclose(ProcessHandle* process)
{
	// Close handles to the child process and its primary thread.
	// Some applications might keep these handles to monitor the status
	// of the child process, for example. 
	CloseHandle(process->m_information.hProcess);
	CloseHandle(process->m_information.hThread);
	delete process;
	return true;
}

void Framework::closeWrite(ProcessHandle* process)
{
	CHECK_F(process != nullptr);
	CloseHandle(process->m_writePipe);
}

bool Framework::getExitCode(ProcessHandle* process, int* exitCode)
{
	CHECK_F(process != nullptr);

	DWORD dwordExitCode;
	LOG_IF_F(ERROR, GetExitCodeThread(process->m_information.hThread, &dwordExitCode) == 0, "getExitCodeThread failed: %X\n", GetLastError());
	if(exitCode) *exitCode = (int)dwordExitCode;
	return dwordExitCode != STILL_ACTIVE;
}

Framework::GUID Framework::createGUID()
{
	::GUID guid;
	HRESULT r = CoCreateGuid(&guid);
	CHECK_F(SUCCEEDED(r));
	CHECK_F(sizeof(Framework::GUID) == sizeof(::GUID));

	Framework::GUID result;
	memcpy(&result, &guid, sizeof(result));
	return result;
}

#else
struct Framework::ProcessHandle {
	pid_t m_pid{0};
	int m_readFd{-1};
	int m_writeFd{-1};
	int m_errorFd{-1};
};

ProcessHandle* Framework::popen(const char* cmd)
{
	int inPipe[2];
	int outPipe[2];
	int errPipe[2];

	if (pipe(inPipe) < 0) return nullptr;
	if (pipe(outPipe) < 0) {
		close(inPipe[0]); close(inPipe[1]);
		return nullptr;
	}
	if (pipe(errPipe) < 0) {
		close(inPipe[0]); close(inPipe[1]);
		close(outPipe[0]); close(outPipe[1]);
		return nullptr;
	}

	pid_t pid = fork();
	if (pid < 0) {
		close(inPipe[0]); close(inPipe[1]);
		close(outPipe[0]); close(outPipe[1]);
		close(errPipe[0]); close(errPipe[1]);
		return nullptr;
	}

	if (pid == 0) {
		dup2(inPipe[0], STDIN_FILENO);
		dup2(outPipe[1], STDOUT_FILENO);
		dup2(errPipe[1], STDERR_FILENO);

		close(inPipe[0]); close(inPipe[1]);
		close(outPipe[0]); close(outPipe[1]);
		close(errPipe[0]); close(errPipe[1]);

		execl("/bin/sh", "sh", "-c", cmd, (char*)nullptr);
		_exit(127);
	}

	close(inPipe[0]);
	close(outPipe[1]);
	close(errPipe[1]);

	ProcessHandle* handle = new ProcessHandle;
	handle->m_pid = pid;
	handle->m_writeFd = inPipe[1];
	handle->m_readFd = outPipe[0];
	handle->m_errorFd = errPipe[0];
	return handle;
}

std::size_t Framework::read(ProcessHandle* process, char* buffer, std::size_t bufferSize)
{
	if (!process || process->m_readFd < 0 || !buffer || bufferSize == 0) return 0;
	ssize_t r = ::read(process->m_readFd, buffer, bufferSize);
	return r > 0 ? (size_t)r : 0;
}

std::size_t Framework::write(ProcessHandle* process, const char* buffer, std::size_t bufferSize)
{
	if (!process || process->m_writeFd < 0 || !buffer || bufferSize == 0) return 0;
	ssize_t r = ::write(process->m_writeFd, buffer, bufferSize);
	return r > 0 ? (size_t)r : 0;
}

std::size_t Framework::readError(ProcessHandle* process, char* buffer, std::size_t bufferSize)
{
	if (!process || process->m_errorFd < 0 || !buffer || bufferSize == 0) return 0;
	ssize_t r = ::read(process->m_errorFd, buffer, bufferSize);
	return r > 0 ? (size_t)r : 0;
}

bool Framework::pclose(ProcessHandle* process)
{
	if (!process) return false;
	if (process->m_readFd >= 0) close(process->m_readFd);
	if (process->m_writeFd >= 0) close(process->m_writeFd);
	if (process->m_errorFd >= 0) close(process->m_errorFd);
	int status = 0;
	waitpid(process->m_pid, &status, 0);
	delete process;
	return true;
}

void Framework::closeWrite(ProcessHandle* process)
{
	if (process && process->m_writeFd >= 0) {
		close(process->m_writeFd);
		process->m_writeFd = -1;
	}
}

bool Framework::getExitCode(ProcessHandle* process, int* exitCode)
{
	if (!process) return false;
	int status = 0;
	pid_t r = waitpid(process->m_pid, &status, WNOHANG);
	if (r == process->m_pid) {
		if (exitCode) {
			if (WIFEXITED(status))
				*exitCode = WEXITSTATUS(status);
			else if (WIFSIGNALED(status))
				*exitCode = 128 + WTERMSIG(status);
			else
				*exitCode = -1;
		}
		return true;
	}
	return false;
}

Framework::GUID Framework::createGUID()
{
	Framework::GUID result;
	int fd = open("/dev/urandom", O_RDONLY);
	if (fd >= 0) {
		ssize_t bytesRead = ::read(fd, &result, sizeof(result));
		(void)bytesRead;
		close(fd);
	} else {
		memset(&result, 0, sizeof(result));
	}
	return result;
}
#endif

const char* Framework::getResPath()
{
	static const char* cached = nullptr;
	if (!cached)
	{
		std::error_code ec;
		if (std::filesystem::is_directory("Res", ec))
			cached = "Res/";
		else if (std::filesystem::is_directory("../Res", ec))
			cached = "../Res/";
		else
			cached = "Res/";
	}
	return cached;
}

const char* Framework::getExternalPath()
{
	static const char* cached = nullptr;
	if (!cached)
	{
		std::error_code ec;
		if (std::filesystem::is_directory("External", ec))
			cached = "External/";
		else if (std::filesystem::is_directory("../External", ec))
			cached = "../External/";
		else
			cached = "../External/";
	}
	return cached;
}