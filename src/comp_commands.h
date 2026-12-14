#ifndef COMP_COMMANDS_H
#define COMP_COMMANDS_H

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
    #include <windows.h>
#else
    #include <unistd.h>
    #include <sys/wait.h>
    #include <errno.h>
#endif

int command_exists(const char* command) {
#ifdef _WIN32
    char path[MAX_PATH];

    return SearchPathA(
        NULL,
        command,
        ".exe",
        MAX_PATH,
        path,
        NULL
    ) != 0;
#else
    const char* env = getenv("PATH");
    if (!env) return 0;

    char* paths = strdup(env);
    if (!paths) return 0;

    char* dir = strtok(paths, ":");

    while (dir) {
        char full_path[4096];

        snprintf(full_path, sizeof(full_path),
                 "%s/%s", dir, command);

        if (access(full_path, X_OK) == 0) {
            free(paths);
            return 1;
        }

        dir = strtok(NULL, ":");
    }

    free(paths);
    return 0;
#endif
}




int run_command(char* const args[]) {
#ifdef _WIN32
    char command[8192] = {0};

    for (int i = 0; args[i]; i++) {
        if (i > 0) strcat(command, " ");
        strcat(command, args[i]);
    }

    STARTUPINFOA si = {0};
    PROCESS_INFORMATION pi = {0};

    si.cb = sizeof(si);

    if (!CreateProcessA(
        NULL, command, NULL, NULL, FALSE,
        0, NULL, NULL, &si, &pi
    )) {
        return -1;
    }

    WaitForSingleObject(pi.hProcess, INFINITE);

    DWORD exit_code;
    GetExitCodeProcess(pi.hProcess, &exit_code);

    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

    return (int)exit_code;
#else
    pid_t pid = fork();

    if (pid < 0) return -1;

    if (pid == 0) {
        execvp(args[0], args);
        _exit(127);
    }

    int status;
    if (waitpid(pid, &status, 0) < 0)
        return -1;

    if (WIFEXITED(status))
        return WEXITSTATUS(status);

    return -1;
#endif
}

#endif
