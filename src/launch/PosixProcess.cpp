#include "PosixProcess.h"
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>

LaunchResult runProcess(const LaunchRequest& request)
{
    if (request.arguments.empty()) return {-1, 0, "Empty launch request"};
    std::vector<char*> arguments;
    arguments.reserve(request.arguments.size() + 1);
    for (const auto& argument : request.arguments)
        arguments.push_back(const_cast<char*>(argument.c_str()));
    arguments.push_back(nullptr);
    const char* executable = arguments.front();
    const char* directory = request.workingDirectory.c_str();

    // The close-on-exec pipe distinguishes exec/chdir failure from a program
    // that actually ran and returned 127. Only async-signal-safe calls in child.
    int errors[2];
    if (pipe(errors) != 0) return {-1, 0, std::strerror(errno)};
    if (fcntl(errors[1], F_SETFD, FD_CLOEXEC) == -1) {
        const int error = errno;
        close(errors[0]); close(errors[1]);
        return {-1, 0, std::strerror(error)};
    }
    const pid_t child = fork();
    if (child == -1) {
        const int error = errno;
        close(errors[0]); close(errors[1]);
        return {-1, 0, std::strerror(error)};
    }
    if (child == 0) {
        close(errors[0]);
        if (*directory == '\0' || chdir(directory) == 0)
            execv(executable, arguments.data());
        const int error = errno;
        ssize_t written;
        do { written = write(errors[1], &error, sizeof(error)); }
        while (written == -1 && errno == EINTR);
        _exit(127);
    }
    close(errors[1]);
    int childError = 0;
    ssize_t received;
    do { received = read(errors[0], &childError, sizeof(childError)); }
    while (received == -1 && errno == EINTR);
    const int pipeError = received == -1 ? errno : 0;
    close(errors[0]);
    int status = 0;
    pid_t waited;
    do { waited = waitpid(child, &status, 0); }
    while (waited == -1 && errno == EINTR);
    if (waited == -1) return {-1, 0, std::strerror(errno)};
    if (pipeError) return {-1, 0, std::strerror(pipeError)};
    if (received > 0) return {-1, 0, std::strerror(childError)};
    if (WIFSIGNALED(status)) return {-1, WTERMSIG(status), {}};
    return {WIFEXITED(status) ? WEXITSTATUS(status) : -1, 0, {}};
}
