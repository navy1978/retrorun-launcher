#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include "RuntimeExitCodes.h"
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include <time.h>
#include <stdlib.h>
#include "EmergencyExitInput.h"

// libc only: no SDL, C++ runtime, artwork or worker threads.
// One bounded library-helper call records session duration after the game exits.
static volatile sig_atomic_t child_pid;
static volatile sig_atomic_t stopping;


static void stop_session(int signal_number)
{
    stopping = signal_number;
    if (child_pid > 0) kill(-(pid_t)child_pid, signal_number);
}

static void exec_failed(int fd,int status)
{
    char failed=1;ssize_t written;
    do{written=write(fd,&failed,1);}while(written<0 && errno==EINTR);
    _exit(status);
}

static pid_t wait_for_session(pid_t child, int *status, int *forced)
{
#ifdef __linux__
    struct emergency_pad pads[16];
    const size_t count = emergency_open_pads(pads, sizeof(pads) / sizeof(pads[0]));
    if (count) {
        pid_t result;
        while ((result = waitpid(child, status, WNOHANG)) == 0 ||
               (result < 0 && errno == EINTR)) {
            if (!stopping && emergency_requested(pads, count)) {
                *forced = 1;
                kill(-child, SIGTERM);
                const struct timespec grace = {0, 400000000};
                nanosleep(&grace, NULL);
                kill(-child, SIGKILL);
                break;
            }
            const struct timespec sample = {0, emergency_sample_ms * 1000000L};
            nanosleep(&sample, NULL);
        }
        for (size_t i = 0; i < count; ++i) close(pads[i].fd);
        if (!*forced) return result;
    }
#else
    (void)forced;
#endif
    pid_t result;
    do { result = waitpid(child, status, 0); } while (result < 0 && errno == EINTR);
    return result;
}

int main(int argc, char** argv)
{
    const char* program=argv[0];
    char* section="systems";
    const char* test_receipt=NULL;int test_launched=0,test_exit=-1,test_signal=0;struct timespec test_start={0},test_end={0};
    const char *activity_pending=NULL,*activity_file=NULL,*activity_helper=NULL,*activity_started=NULL;
    while(argc>1) {
        if(strcmp(argv[1],"--resume-section")==0) {
            if(argc<3 || (strcmp(argv[2],"systems") && strcmp(argv[2],"favorites") && strcmp(argv[2],"activity") && strcmp(argv[2],"continue") && strcmp(argv[2],"tests") && strcmp(argv[2],"demoscene") && strcmp(argv[2],"free-games") && strcmp(argv[2],"ports"))) {
                fprintf(stderr,"Invalid launcher resume section\n");return 2;
            }
            section=argv[2];argc-=2;argv+=2;
        }else if(strcmp(argv[1],"--activity-pending")==0) {
            if(argc<4 || activity_pending || !argv[2][0] || !argv[3][0])return 2;
            activity_pending=argv[2];activity_file=argv[3];argc-=3;argv+=3;
        }else if(strcmp(argv[1],"--activity-duration")==0){
            if(argc<4 || activity_helper || argv[2][0]!='/' || !argv[3][0] || strspn(argv[3],"0123456789")!=strlen(argv[3]))return 2;
            activity_helper=argv[2];activity_started=argv[3];argc-=3;argv+=3;
        }else if(strcmp(argv[1],"--test-result")==0){
            if(argc<3 || test_receipt || argv[2][0]!='/')return 2;
            test_receipt=argv[2];argc-=2;argv+=2;
        }else break;
    }
    if (argc < 8) {
        fprintf(stderr, "Usage: %s [--resume-section systems|favorites|activity] launcher config system rom state cwd executable [args...]\n", program);
        return 2;
    }
    const int native_group=strcmp(section,"ports")==0;
    int forced=0;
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
    int exec_pipe[2]={-1,-1};
    struct timespec session_start={0},session_end={0};
    int duration_started=0,activity_committed=0;
    int pipe_ready=pipe(exec_pipe)==0;
    if(pipe_ready && fcntl(exec_pipe[1],F_SETFD,FD_CLOEXEC)<0){close(exec_pipe[0]);close(exec_pipe[1]);pipe_ready=0;}
    pid_t child = pipe_ready?fork():-1;
    if (child == 0) {
        close(exec_pipe[0]);
        if(setpgid(0,0)!=0)exec_failed(exec_pipe[1],126);
        signal(SIGTERM, SIG_DFL);
        signal(SIGINT, SIG_DFL);
        signal(SIGHUP, SIG_DFL);
        sigprocmask(SIG_SETMASK, &previous, NULL);
        if (argv[6][0] && chdir(argv[6]) != 0) {
            perror("Game working directory");
            exec_failed(exec_pipe[1],126);
        }
        execv(argv[7], argv + 7);
        perror("Game exec");
        exec_failed(exec_pipe[1],127);
    }
    if(child>0)setpgid(child,child);
    child_pid = child > 0 ? child : 0;
    sigprocmask(SIG_SETMASK, &previous, NULL);
    if(pipe_ready) {
        close(exec_pipe[1]);char failed=0;ssize_t received;
        do{received=read(exec_pipe[0],&failed,1);}while(received<0 && errno==EINTR);
        close(exec_pipe[0]);
        if(test_receipt && child>0 && received==0 && !stopping){test_launched=clock_gettime(CLOCK_MONOTONIC,&test_start)==0;}
        if(activity_pending) {
            if(child>0 && received==0 && !stopping) {
                if(rename(activity_pending,activity_file)!=0){perror("Activity commit");unlink(activity_pending);}
                else {activity_committed=1;duration_started=clock_gettime(CLOCK_MONOTONIC,&session_start)==0;}
            }else unlink(activity_pending);
        }
    }else if(activity_pending)unlink(activity_pending);
    if (child < 0) perror("Game fork");
    else {
        int status = 0;
        pid_t result = wait_for_session(child, &status, &forced);
        if(native_group && !forced){
            kill(-child,SIGTERM);
            struct timespec grace={0,100000000};nanosleep(&grace,NULL);
            kill(-child,SIGKILL);
        }
        child_pid = 0;
        if(result>0){test_exit=WIFEXITED(status)?WEXITSTATUS(status):-1;test_signal=WIFSIGNALED(status)?WTERMSIG(status):0;}
        if (result < 0) perror("Game wait");
        else if (forced)
            fprintf(stdout, "App closed by emergency shortcut\n");
        else if (WIFSIGNALED(status))
            fprintf(stderr, "Game terminated by signal %d\n", WTERMSIG(status));
        else fprintf(stdout, "Game exited with status %d\n", WEXITSTATUS(status));
        if(activity_committed && activity_helper && activity_started && result>0 && duration_started &&
           clock_gettime(CLOCK_MONOTONIC,&session_end)==0){
            long long elapsed=(long long)session_end.tv_sec-session_start.tv_sec;
            if(session_end.tv_nsec<session_start.tv_nsec)--elapsed;
            if(elapsed<0)elapsed=0;
            char seconds[32];snprintf(seconds,sizeof(seconds),"%lld",elapsed);
            const char* outcome=(stopping || forced)?"interrupted":WIFSIGNALED(status)?"crash":WEXITSTATUS(status)==0?"clean":"error";
            pid_t recorder=fork();
            if(recorder==0){
                int null=open("/dev/null",O_WRONLY);if(null>=0){dup2(null,STDOUT_FILENO);dup2(null,STDERR_FILENO);if(null>2)close(null);}
                execl(activity_helper,activity_helper,"--operation","finish","--activity",activity_file,
                    "--system",argv[3],"--rom",argv[4],"--launched",activity_started,"--seconds",seconds,"--outcome",outcome,(char*)NULL);_exit(127);
            }
            // Metadata work never holds return-to-launcher indefinitely. There
            // is no extra process or periodic polling during gameplay.
            if(recorder>0){
                int recorded=0;const struct timespec pause={0,10000000};
                for(int attempt=0;attempt<100;++attempt){pid_t done=waitpid(recorder,NULL,WNOHANG);if(done==recorder || (done<0 && errno!=EINTR)){recorded=1;break;}nanosleep(&pause,NULL);}
                if(!recorded){kill(recorder,SIGKILL);while(waitpid(recorder,NULL,0)<0 && errno==EINTR){}}
            }
        }
    }
    if(test_receipt){
        long long ms=0;if(test_launched && clock_gettime(CLOCK_MONOTONIC,&test_end)==0)ms=((long long)test_end.tv_sec-test_start.tv_sec)*1000+(test_end.tv_nsec-test_start.tv_nsec)/1000000;
        char temp[4096];int n=snprintf(temp,sizeof(temp),"%s.part",test_receipt);
        if(n>0 && (size_t)n<sizeof(temp)){
            int fd=open(temp,O_WRONLY|O_CREAT|O_TRUNC|O_NOFOLLOW,0600);
            if(fd>=0){FILE* f=fdopen(fd,"w");if(f){fprintf(f,"<execution launched=\"%d\" exit=\"%d\" signal=\"%d\" milliseconds=\"%lld\" interrupted=\"%d\"/>",test_launched,test_exit,test_signal,ms>0?ms:0,(stopping || forced)?1:0);fflush(f);int ok=!ferror(f) && fsync(fd)==0;fclose(f);if(ok)rename(temp,test_receipt);else unlink(temp);}else close(fd);}
        }
    }
    // A service stop must not resurrect the GUI.
    if (stopping) return 0;
    fflush(NULL);
    const char* executable_name=strrchr(argv[7],'/');executable_name=executable_name?executable_name+1:argv[7];
    const int known_runtime=!strcmp(executable_name,"retrorun") || !strcmp(executable_name,"retrorun-go2") || !strcmp(executable_name,"retrorun-sdl2");
    int game_error=test_signal>0?-test_signal:test_exit<0?1:test_exit;
    if(game_error>0 && !known_runtime && game_error!=126 && game_error!=127)game_error=1;
    char error_code[16];snprintf(error_code,sizeof(error_code),"%d",game_error);
    char* resume[12];
    int count=0;
    resume[count++]=argv[1]; resume[count++]=argv[2];
    resume[count++]="--resume"; resume[count++]=argv[3]; resume[count++]=argv[4];
    if (strcmp(section,"systems")!=0) {
        resume[count++]="--resume-section"; resume[count++]=section;
    }
    if(forced)resume[count++]="--forced-exit";
    else if(game_error && strcmp(section,"tests")){resume[count++]="--game-error";resume[count++]=error_code;}
    if (argv[5][0]) { resume[count++]="--state"; resume[count++]=argv[5]; }
    resume[count]=NULL;
    execv(resume[0], resume);
    perror("Launcher resume exec");
    return 127;
}
