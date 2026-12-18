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
#define SIGNAL_KILL 9



int do_signal_handle(struct task_struct *ts, uint64_t *func_addr, signal_t *signo);

#endif

