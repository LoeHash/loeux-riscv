#ifndef _INC_TYPE
#define _INC_TYPE

#include <include/stdbool.h>
#include <include/stdint.h>


#ifndef NULL
#define NULL ((void *)0)
#endif

#define NOFILE 64
#define NGROUPS_MAX 32

/*
 最大信号处理函数数量
        每个进程最多可以注册64个信号处理函数
        此外，内核会直接根据索引号调用对应的信号处理函数
 */
#define NSIGNAL_HANDLERS_MAX 64
typedef int signal_t;
typedef int64_t signal_pending_mask_t;
typedef void (*signal_handler_t)(int); // 信号处理函数指针类型


typedef char padding_t;

struct spinlock
{
        uint64_t val;
        struct cpu *holder;
};

typedef unsigned long phys_addr_t;
typedef unsigned long vir_addr_t;
typedef struct spinlock spinlock_t;


/// @brief 表示一页的管理信息
struct page
{
        phys_addr_t paddr;
        int32_t refcount;
        uint64_t flags;

        struct slab *slab; // 所属的slab, 可能为NULL
        struct spinlock page_lock;
        struct page *prev;
        struct page *next;
};

struct gloal_memory_descriptor
{
        struct page *pg;
        struct page *kernel_head;  // 保留节点的头
        struct page *kernel_tail;  // 保留节点的尾
        struct page *fdt_head;     // fdt设备树保留节点的头
        struct page *fdt_tail;     // fdt设备树保留节点的尾
        struct page *dma_head;     // dma区域 头部
        struct page *dma_tail;     // dma区域 尾部
        phys_addr_t dma_start_at;  // 绝对，dma起始
        phys_addr_t dma_end_at;    // 绝对，dma结束
        struct page *free_head;    // 空闲节点的头
        struct page *free_tail;    // 空闲节点的尾
        phys_addr_t free_start_at; // 绝对，空闲起始
        phys_addr_t free_end_at;   // 绝对，空闲结束
        uint64_t page_length;      // 页表长度
};

struct bank
{
        phys_addr_t base;
        phys_addr_t size;
};

// 内核现场
// 不管是什么原因
// 进程切换时必然发生在内核态中
// switch函数将实现：保存当前的context要求的寄存器到对应的位置
//                 同时加载新的寄存器到当前寄存器，同时保存到cpu结构体的context
struct context
{
        /*  0 */ uint64_t ra;
        /*  8 */ uint64_t sp;
        // callee-saved
        /* 16 */ uint64_t s0;
        /* 24 */ uint64_t s1;
        /* 32 */ uint64_t s2;
        /* 40 */ uint64_t s3;
        /* 48 */ uint64_t s4;
        /* 56 */ uint64_t s5;
        /* 64 */ uint64_t s6;
        /* 72 */ uint64_t s7;
        /* 80 */ uint64_t s8;
        /* 88 */ uint64_t s9;
        /* 96 */ uint64_t s10;
        /* 104 */ uint64_t s11;
};

// 用户进程现场
// 不同于kenerl!
struct trapframe
{
        /*   0 */ uint64_t kernel_satp;   // kernel page table
        /*   8 */ uint64_t kernel_sp;     // 每一个进程对应的唯一的内核栈
        /*  16 */ uint64_t kernel_trap;   // usertrap()
        /*  24 */ uint64_t kernel_hartid; // saved kernel tp
        /*  32 */ uint64_t sepc;          
        /*  40 */ uint64_t ra;
        /*  48 */ uint64_t sp;
        /*  56 */ uint64_t gp;
        /*  64 */ uint64_t tp;
        /*  72 */ uint64_t t0;
        /*  80 */ uint64_t t1;
        /*  88 */ uint64_t t2;
        /*  96 */ uint64_t s0;
        /* 104 */ uint64_t s1;
        /* 112 */ uint64_t a0;
        /* 120 */ uint64_t a1;
        /* 128 */ uint64_t a2;
        /* 136 */ uint64_t a3;
        /* 144 */ uint64_t a4;
        /* 152 */ uint64_t a5;
        /* 160 */ uint64_t a6;
        /* 168 */ uint64_t a7;
        /* 176 */ uint64_t s2;
        /* 184 */ uint64_t s3;
        /* 192 */ uint64_t s4;
        /* 200 */ uint64_t s5;
        /* 208 */ uint64_t s6;
        /* 216 */ uint64_t s7;
        /* 224 */ uint64_t s8;
        /* 232 */ uint64_t s9;
        /* 240 */ uint64_t s10;
        /* 248 */ uint64_t s11;
        /* 256 */ uint64_t t3;
        /* 264 */ uint64_t t4;
        /* 272 */ uint64_t t5;
        /* 280 */ uint64_t t6;
};

enum TASK_STATE
{
        INITLIZED,
        USED,
        RUNNABLE,
        RUNNING,
        BLOCKED,
        SLEEP,
        ZOMBIE,
        DEAD
};
typedef uint64_t pte;
typedef uint64_t pte_t;
typedef int pid_t;
typedef uint64_t *page_table;

// sleep_chan 的取值：标记任务睡在 wait() 里等子进程退出。
// kexit 唤醒父进程前必须检查该标志：
// 绝不能把睡在睡眠锁上的任务直接置 RUNNABLE（那类任务由
// 睡眠锁的等待队列管理，提前唤醒会脱离队列、损坏链表）。
#define SLEEP_CHAN_CHILD ((void *)1)

struct wait_node
{
        struct wait_node *prev;
        struct wait_node *next;
        struct task_struct *task;
};

typedef struct wait_node wait_node_t;

struct credentials
{
        uint32_t uid;
        uint32_t gid;

        uint32_t groups[NGROUPS_MAX];
        uint32_t ngroups;
};

/// 现在的 task_struct 十分不安全
/// 尤其是关于 cwd 相关
/// 未来cwd必须改为inode并引入refcnt等多种特性
struct task_struct
{
        struct trapframe *utf; // 用户现场
        enum TASK_STATE state; // 状态
        spinlock_t lk;         // 进程锁

        page_table pg; // 进程页表

        /*
        进程内存大小从 0x1000 开始算的 用户映射长度
        不包含堆内存，只包含代码程序bss read only等区域
        */
        uint64_t size;

        struct context ctx;         // 各个进程的内核态现场
        pid_t pid;                  // 进程id
        struct task_struct *parent; // 父亲进程
        char name[32];              // 进程name
        int return_val;             // 进程运行完毕后的返回值
        bool dead;                  // 是否死亡
        uint64_t kstack;            // 内核栈

        // wait/kexit 同步：置位表示有子进程已退出但尚未被 wait 回收。
        // 由 kexit 在父进程锁保护下设置，wait 消费，
        // 用于关闭"扫描完成到真正睡下"之间的丢失唤醒窗口。
        uint8_t child_exit_pending;
        void *sleep_chan; // 睡眠通道，见 SLEEP_CHAN_CHILD
        bool in_syscall;

        struct inode *cwd; // 更新cwd inode语义
        // cwd 的文本路径（sys_pwd / sys_exec / PATH 搜索用），
        // 与 cwd inode 同步更新；长度对齐 VFS_MAX_PATH_LEN
        char cwd_path[128];

        struct file *ofile[NOFILE]; // Open files
        // struct fd_table ofile;

        uint64_t stvec;         // 当前 task 逻辑上的 stvec
        uint64_t trap_sepc;     // kernel trap 被打断时的 sepc
        uint64_t trap_sstatus;  // kernel trap 被打断时的 sstatus
        uint8_t trap_ctx_valid; // 当前 task 是否存在未完成的 kernel trap

        wait_node_t sleep_node; // 睡眠等待队列

        struct credentials cred; // 权限

        uint64_t heap_start;       // 堆起始
        uint64_t heap_brk;         // 堆当前指针，可以做懒分配
        uint64_t heap_history_max; // 堆历史上到达的最大指针，在kexit中会使用

        // signal 相关
        signal_handler_t signal_handlers[NSIGNAL_HANDLERS_MAX]; // 信号处理函数数组
        signal_pending_mask_t signal_pending_mask;              // 信号待处理掩码
        signal_t signal_doing;                                  // 当前正在处理的信号
        signal_pending_mask_t signal_blocked;                   // 被阻塞的信号
        spinlock_t signal_lk;                                   // 投递信号锁
        uint64_t sf_addr;                                      // 信号帧的地址
};

struct task_entry {
    pid_t pid;
    struct task_struct *task;
};

// 信号帧 在用户栈上
struct sigframe {

    // 保存的被中断用户上下文
    struct trapframe regs;

    // 作为 handler 的 a0
    signal_t signo;        

    // 原阻塞掩码，sigreturn 时恢复
    signal_pending_mask_t old_blocked;

    
    uint64_t signal_trampoline;

    
};

struct cpu
{
        struct task_struct *ts; // 当前cpu运行的任务
        struct context ctx;     // 内核态的现场
        uint64_t hart_id;

        int noff;   // 调用pushoff的深度
        int intena; // 第一次push_off 的中断状态
};

/// @brief slab
struct slab
{
        struct spinlock lock;

        void *freelist;    // 当前 slab 第一个空闲 object
                           // (这个object内存空间上前8个字节是下一个object的地址)
        struct slab *next; // 同一 size class 下的下一个 slab

        uint64_t object_size;   // object 大小
        uint64_t total;         // 当前 slab 总 object 数
        uint64_t free;          // 当前剩余空闲 object 数，free == 0 为FULL, free == total
                                // 为EMPTY， 0 < free < total 为PARTIAL
} __attribute__((aligned(64))); // 对齐cpu缓存行(对齐后一个slab大小为64字节)

typedef struct slab slab_t;

/// 全局slab缓存器
/// 保存最初的10个父亲slab
struct slab_global_cache
{
        struct spinlock lock;
        padding_t __pad0[64 - sizeof(struct spinlock)];
        slab_t *slabs[10];
} __attribute__((aligned(64)));
typedef struct slab_global_cache slab_global_cache_t;

// slab元数据内存池
struct slab_meta_pool
{
        struct spinlock lock;
        padding_t __pad0[64 - sizeof(struct spinlock)];
        void *freelist;
        slab_t *end; // 指向当前最后一个空闲slab
        uint64_t total;
        uint64_t free;
};

typedef struct slab_meta_pool slab_meta_pool_t;

#endif