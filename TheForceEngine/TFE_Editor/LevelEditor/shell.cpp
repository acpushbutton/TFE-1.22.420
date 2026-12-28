#include "shell.h"
#include <TFE_RenderBackend/renderBackend.h>
#ifdef _WIN32
#include <Windows.h>
#include <io.h>
#else
#include <spawn.h>
#include <vector>
#include <sys/wait.h>
#include <cstring>
#endif

extern char** environ; // env vars to pass to posix_spawn()

std::vector<char*> tokeniseArgs(char* args)
{
    std::vector<char*> argv;
    for (char* ptr = std::strtok(args, " "); ptr; ptr = std::strtok(nullptr, " "))
    {
        argv.push_back(ptr);
    }
    argv.push_back(nullptr);
    return argv;
}

void osShellOpenUrl(const char* url)
{
#ifdef _WIN32
	ShellExecute(nullptr, "open", url, nullptr, nullptr, SW_SHOWNORMAL);
#endif
}

bool osShellExecute(const char* pathToExe, const char* exeDir, const char* param, bool waitForCompletion)
{
#ifdef _WIN32
	// Prepare shellExecutInfo
	SHELLEXECUTEINFO ShExecInfo = { 0 };
	ShExecInfo.cbSize = sizeof(SHELLEXECUTEINFO);
	ShExecInfo.fMask = waitForCompletion ? SEE_MASK_NOCLOSEPROCESS : 0;
	ShExecInfo.hwnd = NULL;
	ShExecInfo.lpVerb = NULL;
	ShExecInfo.lpFile = pathToExe;
	ShExecInfo.lpParameters = param;
	ShExecInfo.lpDirectory = exeDir;
	ShExecInfo.nShow = SW_SHOWNORMAL;
	ShExecInfo.hInstApp = NULL;

	// Get window handle for hide/show
	HWND tfeWindow = GetActiveWindow();

	// Execute the file with the parameters
	if (!ShellExecuteEx(&ShExecInfo))
	{
		return false;
	}

	if (waitForCompletion)
	{
		ShowWindow(tfeWindow, SW_MINIMIZE);
		WaitForSingleObject(ShExecInfo.hProcess, INFINITE);
		CloseHandle(ShExecInfo.hProcess);
		ShowWindow(tfeWindow, SW_RESTORE);
	}
	return true;
#else
    // Create the char** argv for posix_spawn()
    pid_t pid;
    std::vector<char*> args = tokeniseArgs(const_cast<char*>(param));
    args.insert(args.begin(), const_cast<char*>(pathToExe));  // argv[0]

    // TFE changes working directory to the documents location during launch.
    // Feed the actual working directory to posix_spawn() so playtest instance
    // finds needed data files correctly (UI_Text/*, etc).
    posix_spawn_file_actions_t actions;
    int posixRC = posix_spawn_file_actions_init(&actions);
    if (posixRC != 0) { return false; }
    posixRC = posix_spawn_file_actions_addchdir_np(&actions, exeDir);
    if (posixRC != 0) { return false; }


    int rc = posix_spawnp(&pid, pathToExe, &actions, NULL, args.data(), environ);
    if (rc == 0)
    {
        if (waitForCompletion)
        {
            TFE_RenderBackend::minimizeWindow();
            int waitStatus;
            wait(&waitStatus);
            TFE_RenderBackend::restoreWindow();
        }
    }
    else
    {
        return false;
    }
    return true;
#endif
	return false;
}
