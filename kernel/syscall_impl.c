#include <hashmap.h>
#include <stdint.h>
#include <include/ipc/signal.h>
#include <syscall.h>
#include <type.h>
#include <vm.h>
#include <spinlock.h>
#include <proc.h>
#include <printk.h>
#include <lib.h>
#include <panic.h>
#include <memory.h>
#include <slab.h>
#include <riscv.h>

extern hash_table_t *global_running_tasks;

uint64_t sys_signal(void)
{
        int64_t signo;
        uint64_t handler_addr;

        get_arg_i64(0, &signo);
        get_arg_u64(1, &handler_addr);

        struct task_struct *ts = get_task();

        if (signo <= 0 || signo >= NSIGNAL_HANDLERS_MAX){
                return (uint64_t)-1;
        }

        if (signo == SIGKILL || signo == SIGSTOP){
                return (uint64_t)-1;
        }
        

        acquire(&ts->signal_lk);
        signal_handler_t old = ts->signal_handlers[signo-1];
        
        ts->signal_handlers[signo-1] = (signal_handler_t)handler_addr;
        
        
        release(&ts->signal_lk);
        
        return (uint64_t)old;
}

uint64_t sys_kill(void)
{
        int pid, signo;
        get_arg_int(0, &pid);
        get_arg_int(1, &signo);
        printk("sent signo: %d\n", signo);
        if (signo <= 0 || signo >= NSIGNAL_HANDLERS_MAX){
                return (uint64_t)-1;
        }

        struct task_entry *te;
        struct task_struct *target;
        te = hash_table_lookup_u64(global_running_tasks, pid);
        if (te == NULL){
                return (uint64_t)-1;
        }
        target = te->task;

        if (target == NULL){
                return (uint64_t)-1;
        }


        acquire(&target->signal_lk);
        target->signal_pending_mask |= (1u << (signo-1));
        release(&target->signal_lk);
    
        return 0;
}

uint64_t sys_raise(void){
        return 0;
}

uint64_t sys_sigprocmask(void){
        return 0;
}

uint64_t sys_sigreturn()
{
        struct task_struct *ts = get_task();
        struct sigframe *sf = slab_alloc(sizeof(struct sigframe));
        if (sf == NULL)
        {
                return (uint64_t)-1;
        }

        int copy_ret = copy_from_user(ts->pg, (char *)sf, ts->sf_addr, sizeof(struct sigframe));
        if (copy_ret != 0)
        {
                slab_free(sf);
                return (uint64_t)-1;
        }

        acquire(&ts->signal_lk);
        ts->signal_blocked = sf->old_blocked;
        ts->signal_doing = 0;
        release(&ts->signal_lk);

        // 恢复进入信号处理函数前的完整用户现场。
        memcpy(ts->utf, &sf->regs, sizeof(*ts->utf));
        ts->sf_addr = 0;
        uint64_t restored_a0 = ts->utf->a0;
        slab_free(sf);

        // syscall 公共出口会把返回值写回 a0，返回原 a0 避免覆盖恢复值。
        return restored_a0;
}

uint64_t sys_debug_get_all_task()
{
        uint64_t user_buf;
        get_arg_addr(0, &user_buf);

        char *buf = alloc_page();
        if (!buf)
                return -1;

        char *src = (char *)tasks;
        size_t total = sizeof(struct task_struct) * NTASKS;
        page_table pg = get_task()->pg;
        uint64_t ret = 0;

        for (size_t off = 0; off < total;)
        {
                size_t chunk = total - off;
                if (chunk > PAGE_SIZE)
                        chunk = PAGE_SIZE;

                memcpy(buf, src + off, chunk);
                if (copy_to_user(pg, user_buf + off, buf, chunk))
                {
                        ret = -1;
                        break;
                }

                off += chunk;
        }

        free_page(buf);
        return ret;
}

uint64_t sys_get_tick()
{
        return rdtime();
}

uint64_t sys_sbrk()
{
        int delta;

        get_arg_int(0, &delta);
        struct task_struct *ts = get_task();

        if (ts->heap_brk + delta < ts->heap_start)
        {
                return -1;
        }
        uint64_t before_brk = ts->heap_brk;
        ts->heap_brk += delta;

        if (ts->heap_brk > ts->heap_history_max)
        {
                ts->heap_history_max = ts->heap_brk;
        }

        return before_brk;
}

uint64_t sys_pwd()
{
        uint64_t buf_addr;
        int max;

        get_arg_addr(0, &buf_addr);
        get_arg_int(1, &max);

        if (max <= 0)
        {
                return -1;
        }

        struct task_struct *ts = get_task();
        acquire(&ts->lk);

        copy_str_to_user(
            buf_addr, ts->cwd_path, max < MAX_PATH_LEN ? max : MAX_PATH_LEN);

        release(&ts->lk);

        return 0;
}

uint64_t sys_chdir()
{
        struct task_struct *ts = get_task();

        uint64_t path_addr;

        get_arg_addr(0, &path_addr);

        char *path = slab_alloc(MAX_PATH_LEN);

        if (path == NULL)
                return -1;

        if (copy_str_from_user(ts->pg, path, path_addr, MAX_PATH_LEN) < 0)
        {
                slab_free(path);
                return -1;
        }

        int ret = set_cwd(ts, path);

        slab_free(path);

        return ret;
}

uint64_t sys_wait()
{
        uint64_t status;
        get_arg_addr(0, &status);
        uint64_t status_u = 0;
        pid_t pid = wait((int *)&status_u);
        copy_data_addr(status, &status_u);
        return pid;
}

uint64_t sys_waitpid()
{
        int pid;
        uint64_t status_addr;
        get_arg_int(0, &pid);
        get_arg_addr(1, &status_addr);

        uint64_t status_u = 0;
        pid_t ret = waitpid(pid, (int *)&status_u);
        if (status_addr != 0)
        {
                copy_data_addr(status_addr, &status_u);
        }
        return ret;
}

uint64_t sys_exit()
{
        int exit_code;
        get_arg_int(0, &exit_code);
        kexit(exit_code);
        return 0; // never reaches maybe.
}

uint64_t sys_getppid()
{
        if (get_task()->parent == NULL && get_task()->pid == 1)
        {
                return 0;
        }
        return get_task()->parent->pid;
}

uint64_t sys_getpid()
{
        return get_task()->pid;
}

uint64_t sys_fork()
{
        return kfork();
}

/// @brief 用户态 exec 系统调用
/// @param a0 path 指针（用户空间字符串）
/// @param a1 argv 指针（用户空间 char*[]，以 NULL 结尾）
/// @return 成功不返回（用户程序被替换），失败返回 -1
/// kexec 是普通 C 函数，在内核空间正常返回。
/// 与 kexit 不同（kexit 调 sched() 切走永不返回），
/// kexec 只替换用户页表和 trapframe，内核调用链继续执行。
/// 因此 kexec 返回后可以安全地 slab_free 所有内核侧分配的字符串副本。
uint64_t sys_exec()
{
        struct task_struct *ts = get_task();
        char u_path[MAX_PATH_LEN];
        char *path;
        char *argv[MAX_ARGS];
        uint64_t path_addr, argv_addr;

        get_arg_addr(0, &path_addr); // a0 = path
        get_arg_addr(1, &argv_addr); // a1 = argv[]

        // 1. 从用户空间拷贝 path 字符串
        //    copyinstr 遍历用户页表翻译地址，遇到 \0 停止
        if (copy_str_from_user(ts->pg, u_path, path_addr, MAX_PATH_LEN) < 0)
        {
                return -1;
        }

        /*
         * do_build_user_path 按 BUFSZ 上限写入结果，
         * 栈缓冲（MAX_PATH_LEN）放不下，用 slab 缓冲。
         */
        path = slab_alloc(BUFSZ);

        if (path == NULL)
                return -1;

        do_build_user_path(path, u_path, ts->cwd_path);

        if (path[0] == '\0')
        {
                // 规范化失败（cwd 未设置或最终路径超长）
                slab_free(path);
                return -1;
        }

        // 2. 逐个读取用户空间 argv 数组，把每个字符串拷到内核
        //    argv_addr 指向用户空间的 char*[]（8 字节指针数组）
        int argc = 0;
        int alloc_count = 0; // 已 slab_alloc 的数量，用于失败回滚

        while (argc < MAX_ARGS - 1)
        {
                // 从用户空间读取一个 char* 指针
                uint64_t str_addr;
                if (copy_from_user(ts->pg,
                                   (char *)&str_addr,
                                   argv_addr + argc * sizeof(uint64_t),
                                   sizeof(uint64_t)) < 0)
                {
                        goto fail;
                }

                if (str_addr == 0)
                        break; // argv 结束

                // slab_alloc 一块内核内存存放这个字符串
                argv[argc] = slab_alloc(MAX_PATH_LEN);
                if (argv[argc] == NULL)
                {
                        goto fail;
                }
                alloc_count++;

                // 从用户空间拷贝字符串到内核
                if (copy_str_from_user(
                        ts->pg, argv[argc], str_addr, MAX_PATH_LEN) < 0)
                {
                        goto fail;
                }

                argc++;
        }
        argv[argc] = NULL;

        // 3. 调用 kexec：替换用户程序
        //    kexec 内部用 copyout 把 argv 拷到新用户栈，
        //    替换页表，修改 trapframe，然后正常返回。
        int ret = kexec(path, argv);

        // 4. kexec 返回后释放所有内核侧字符串副本
        //    kexec 成功时返回 argc，失败时返回 -1。
        //    两种情况下内核副本都已无用：
        //    - 成功：字符串已被 copyout 到新用户栈
        //    - 失败：kexec 自己恢复了旧页表，直接释放
        slab_free(path);

        for (int i = 0; i < alloc_count; i++)
        {
                slab_free(argv[i]);
        }

        return ret;

fail:
        slab_free(path);

        for (int i = 0; i < alloc_count; i++)
        {
                slab_free(argv[i]);
        }
        return -1;
}
