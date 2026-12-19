#ifndef _INC_USER_ULIB
#define _INC_USER_ULIB

#include <stdarg.h>
#include <utype.h>
#include <umath.h>
#include <ufile.h>
#include <ustring.h>

///////////////////////////////SYSCALLS///////////////////////////////
#define SYSCALL_EXIT 1
#define SYSCALL_WRITE 2
#define SYSCALL_FORK 3
#define SYSCALL_EXEC 4
#define SYSCALL_GETPID 5
#define SYSCALL_GETPPID 6
#define SYSCALL_WAIT 7
#define SYSCALL_WAITPID 8
#define SYSCALL_READ 9
#define SYSCALL_CHDIR 10
#define SYSCALL_MKDIR 11
#define SYSCALL_OPEN 12
#define SYSCALL_CLOSE 13
#define SYSCALL_FSTAT 14
#define SYSCALL_GETDENTS 15
#define SYSCALL_PWD 16
#define SYSCALL_SBRK 17
#define SYSCALL_UNLINK 18
#define SYSCALL_RMDIR 19
#define SYSCALL_GETSYSTICK 20
#define SYSCALL_DEBUG_GET_ALL_TASK 21
#define SYSCALL_SIGNAL 23
#define SYSCALL_KILL 24
#define SYSCALL_RAISE 25
#define SYSCALL_SIGPROCMASK 26
#define SYSCALL_SIGRETURN 27

typedef void (*signal_handler_t)(int);
typedef int64_t signal_pending_mask_t;

#define SIG_DFL ((signal_handler_t)0)
#define SIG_IGN ((signal_handler_t)1)
#define SIGHUP 1
#define SIGINT 2
#define SIGQUIT 3
#define SIGILL 4
#define SIGTRAP 5
#define SIGABRT 6
#define SIGBUS 7
#define SIGFPE 8
#define SIGKILL 9
#define SIGUSR1 10
#define SIGSEGV 11
#define SIGUSR2 12
#define SIGPIPE 13
#define SIGALRM 14
#define SIGTERM 15
#define SIGCHLD 17
#define SIGCONT 18
#define SIGSTOP 19
///////////////////////////////SYSCALLS END///////////////////////////////

//////////////////////////////////////////////////////////////////////////
int pwd(char *buf, int max);
int write(int fd, void *buf, uint64_t count);
int fork();
int exec(const char *path, char **argv);
int execvp(const char *file, char **argv); // 在 PATH 中搜索后 exec
const char *get_path(void);                // 读取当前搜索路径
void set_path(const char *path);           // 设置搜索路径 "dir1:dir2:..."
int get_pid();
int get_ppid();
void *sbrk(int64_t delta);
int wait(int *status);
int waitpid(int pid, int *status);
int exit(int exit_code);
int read(int fd, void *buf, uint64_t count);
int chdir(const char *path);
int mkdir(const char *path);
int open(const char *path, int flags);
int close(int fd);
int fstat(int fd, struct stat *buf);
int getdents(int fd, struct dirent *buf, uint32_t count);
int unlink(const char *path);
int rmdir(const char *path);
uint64_t get_tick();
int get_all_task(const void *buf);
signal_handler_t signal(int signo, signal_handler_t handler);
int kill(int pid, int signo);
#endif