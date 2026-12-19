#include <proc.h>
#include <spinlock.h>
#include <stdint.h>
#include <type.h>
#include <include/ipc/signal.h>
static signal_t pick_next_signal(struct task_struct *ts);

/// return: 0 没有处理信号 1: 处理完成 -1: 出现错误
int do_signal_handle(struct task_struct *ts, uint64_t *func_addr, signal_t *signo)
{

        acquire(&ts->signal_lk);
        // 1. 检查是否有信号需要处理(recheck.)
        if (!SIGNAL_READY(ts))
        {
                release(&ts->signal_lk);
                return DO_SIGNAL_ERROR;
        }

        // 2. 拿一个signal
        signal_t next_signal = pick_next_signal(ts)+1;
        signal_handler_t handler = ts->signal_handlers[next_signal-1];

        ts->signal_pending_mask &= ~(1u << (next_signal-1));
        if (handler == SIGIGN && next_signal == 9)
        {
                release(&ts->signal_lk);
                to_kill(ts);
                return DO_SIGNAL_ERROR;
        }

        if (handler == SIGIGN)
        {
                release(&ts->signal_lk);
                return DO_SIGNAL_ERROR;
        }

        // 3. 当前正在处理
        ts->signal_doing = next_signal;

        *func_addr = (uint64_t)handler;
        *signo = next_signal;
        release(&ts->signal_lk);

        return DO_SIGNAL_DONE;
}

static signal_t pick_next_signal(struct task_struct *ts)
{
        return __builtin_ctz(ts->signal_pending_mask & ~ts->signal_blocked);
}
