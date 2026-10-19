#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

// libc only: no SDL, C++ runtime, metadata, artwork, polling or worker threads.
static volatile sig_atomic_t child_pid;
static volatile sig_atomic_t stopping;

static void stop_session(int signal_number)
{
    stopping = signal_number;
    if (child_pid > 0) kill((pid_t)child_pid, signal_number);
}

int main(int argc, char** argv)
{
    const char* program=argv[0];
    char* section="systems";
    if (argc>1 && strcmp(argv[1],"--resume-section")==0) {
        if (argc<3 || (strcmp(argv[2],"systems")!=0 && strcmp(argv[2],"favorites")!=0)) {
            fprintf(stderr,"Invalid launcher resume section\n"); return 2;
        }
        section=argv[2]; argc-=2; argv+=2;
    }
    if (argc < 8) {
        fprintf(stderr, "Usage: %s [--resume-section systems|favorites] launcher config system rom state cwd executable [args...]\n", program);
        return 2;
    }
    struct sigaction action = {0};
    action.sa_handler = stop_session;
    sigemptyset(&action.sa_mask);
    sigaction(SIGTERM, &action, NULL);
    sigaction(SIGINT, &action, NULL);
    sigaction(SIGHUP, &action, NULL);

    // Block termination across fork so it cannot miss the new child.
    sigset_t blocked, previous;
    sigemptyset(&blocked);
    sigaddset(&blocked, SIGTERM);
    sigaddset(&blocked, SIGINT);
    sigaddset(&blocked, SIGHUP);
    sigprocmask(SIG_BLOCK, &blocked, &previous);
    pid_t child = fork();
    if (child == 0) {
        signal(SIGTERM, SIG_DFL);
        signal(SIGINT, SIG_DFL);
        signal(SIGHUP, SIG_DFL);
        sigprocmask(SIG_SETMASK, &previous, NULL);
        if (argv[6][0] && chdir(argv[6]) != 0) {
            perror("Game working directory");
            _exit(126);
        }
        execv(argv[7], argv + 7);
        perror("Game exec");
        _exit(127);
    }
    child_pid = child > 0 ? child : 0;
    sigprocmask(SIG_SETMASK, &previous, NULL);
    if (child < 0) perror("Game fork");
    else {
        int status = 0;
        pid_t result;
        do { result = waitpid(child, &status, 0); }
        while (result < 0 && errno == EINTR);
        child_pid = 0;
        if (result < 0) perror("Game wait");
        else if (WIFSIGNALED(status))
            fprintf(stderr, "Game terminated by signal %d\n", WTERMSIG(status));
        else fprintf(stdout, "Game exited with status %d\n", WEXITSTATUS(status));
    }
    // A service stop must not resurrect the GUI.
    if (stopping) return 0;
    fflush(NULL);
    char* resume[10];
    int count=0;
    resume[count++]=argv[1]; resume[count++]=argv[2];
    resume[count++]="--resume"; resume[count++]=argv[3]; resume[count++]=argv[4];
    if (strcmp(section,"favorites")==0) {
        resume[count++]="--resume-section"; resume[count++]=section;
    }
    if (argv[5][0]) { resume[count++]="--state"; resume[count++]=argv[5]; }
    resume[count]=NULL;
    execv(resume[0], resume);
    perror("Launcher resume exec");
    return 127;
}
