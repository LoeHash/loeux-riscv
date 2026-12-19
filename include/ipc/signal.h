#ifndef _INC_SIGNAL
#define _INC_SIGNAL
#include <stdint.h>
#include <type.h>



#define SIGNAL_READY(task) \
    ((task)->signal_doing == 0 && \
     (((task)->signal_pending_mask & ~(task)->signal_blocked) != 0))

#define DO_SIGNAL_NOPE 0
#define DO_SIGNAL_DONE 1
#define DO_SIGNAL_ERROR -1


#define SIGIGN ((signal_handler_t) 0)

// signal id 语义
#define SIGHUP   1
#define SIGINT   2
#define SIGQUIT  3
#define SIGILL   4
#define SIGTRAP  5
#define SIGABRT  6
#define SIGBUS   7
#define SIGFPE   8
#define SIGKILL  9
#define SIGUSR1  10
#define SIGSEGV  11
#define SIGUSR2  12
#define SIGPIPE  13
#define SIGALRM  14
#define SIGTERM  15
#define SIGCHLD  17
#define SIGCONT  18
#define SIGSTOP  19


int do_signal_handle(struct task_struct *ts, uint64_t *func_addr, signal_t *signo);

#endif

