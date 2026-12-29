#include "memlayout.h"
#include <vm.h>
#include <elf.h>
#include <memory.h>
#include <stdint.h>
#include <stddef.h>
#include <lib.h>
#include <panic.h>
#include <printk.h>
#include <riscv.h>
#include <spinlock.h>

page_table kernel_pt = 0;
uint8_t vm_init_status = 0;
spinlock_t vm_init_lock = {0};
static inline int pte_is_leaf(pte_t pte);
static page_table page_table_dup_level(page_table src, int level);
static void _do_page_fault_lazy_allocation(uint64_t fault_addr,
                                           struct task_struct *ts);
void static _do_page_fault_cow(uint64_t fault_addr);

extern char _trampoline_jump[];

// turn on the paging
void init_kvmhart()
{
        sfence_vma();
        w_satp(MAKE_SATP(kernel_pt));
        sfence_vma();
}

void init_kvmmap()
{

        acquire(&vm_init_lock);
        if (vm_init_status == 1)
        {
                release(&vm_init_lock);
                return;
        }

        kernel_pt = (page_table)alloc_page();
        memset(kernel_pt, 0, 4096);

        printk("before mapping: %0#lx\n", (uint64_t)kernel_pt);
        kvm_do_mapping(kernel_pt);
        printk("after mapping: %0#lx\n", (uint64_t)kernel_pt);
        pte *ptep = pte_walk(kernel_pt, MMIO_VIRTIO_OFFEST, 0);
        if (ptep == NULL)
        {
                printk("PTE WALK FAILED\n");
        }
        else
        {
                printk("PTE = %lx\n", *ptep);
                printk("PA = %lx\n", PTE2PA(*ptep));
        }
        printk("Finished the kernel mapping. \n");
        printk("opening the MMU...\n");
        init_kvmhart();
        release(&vm_init_lock);
        printk("Done the MMU!\n");
        vm_init_status = 1;
        MEMORY_FENCE;
}

// dangerous....
/// @brief 映射内存
/// @param pagetable 页面表
/// @param va 虚拟地址
/// @param size 夠射大小
/// @param pa 物理地址
/// @param perm 权限
/// @return 0 成功 -1 失败
int mappages(
    page_table pagetable, uint64_t va, uint64_t size, uint64_t pa, int perm)
{
        uint64_t a, last;
        pte *pte;

        if ((va % PG_4K_SIZE) != 0)
                panic(PANIC_ERROR, "mappages: va not aligned\n");

        if ((size % PG_4K_SIZE) != 0)
                panic(PANIC_ERROR, "mappages: size not aligned\n");

        if (size == 0)
                panic(PANIC_ERROR, "mappages: size\n");

        a = va;
        // printk("va: %0#lx, pa: %0#lx size: %lu\n", a, pa, size);

        last = va + size - PG_4K_SIZE;
        for (;;)
        {
                
                
                if ((pte = pte_walk(pagetable, a, 1)) == 0){
                        printk("fail!\n");
                        return -1;
                }

                if (*pte & PTE_V)
                {
                        printk("va: %0#lx, pa: %0#lx\n", a, pa);
                        panic(PANIC_ERROR, "mappages: remap\n");
                }
                *pte = PA2PTE(pa) | perm | PTE_V;
                if (a == last)
                        break;
                a += PG_4K_SIZE;
                pa += PG_4K_SIZE;
        }
        return 0;
}

void kvm_do_mapping(page_table pgtable)
{

        kvminit(pgtable,
                KERNEL_START,
                KERNEL_START,
                ((gmd.kernel_tail->paddr - KERNEL_START) / PG_4K_SIZE) + 1,
                PTE_V | PTE_R | PTE_W | PTE_X,
                0);

        // 2. 映射设备树 (FDT)
        kvminit(pgtable,
                gmd.fdt_head->paddr,
                gmd.fdt_head->paddr,
                ((gmd.fdt_tail->paddr - gmd.fdt_head->paddr) / PG_4K_SIZE) + 1,
                PTE_V | PTE_R,
                0);

        // 3. 映射 DMA 区域
        kvminit(pgtable,
                DMA_START_BASE,
                gmd.dma_start_at,
                ((gmd.dma_end_at - gmd.dma_start_at) / PG_4K_SIZE) + 1,
                PTE_V | PTE_R | PTE_W,
                0);

        // 映射空闲内存
        kvminit(pgtable,
                gmd.free_start_at,
                gmd.free_start_at,
                ((gmd.free_end_at - gmd.free_start_at) / PG_4K_SIZE) + 1,
                PTE_V | PTE_R | PTE_W,
                0);

        // // 映射 UART MMIO
        // kvminit(pgtable,
        //         MMIO_UART_OFFEST,
        //         UART_BASE,
        //         UART_PAGE_SIZE,
        //         PTE_V | PTE_R | PTE_W, 1);

        // // 映射 VirtIO MMIO
        // kvminit(pgtable,
        //         MMIO_VIRTIO_OFFEST,
        //         VIRTIO_MMIO_BASE,
        //         VIRTIO_PAGE_SIZE,
        //         PTE_V | PTE_R | PTE_W, 1);

        // // 映射 CLINT MMIO
        // kvminit(pgtable,
        //         MMIO_CLINT_OFFEST,
        //         CLINT_BASE,
        //         CLINT_PAGE_SIZE,
        //         PTE_V | PTE_R | PTE_W, 1);

        // // 映射 PLIC MMIO
        // kvminit(pgtable,
        //         MMIO_PLIC_OFFEST,
        //         PLIC_BASE,
        //         PLIC_PAGE_SIZE,
        //         PTE_V | PTE_R | PTE_W | PTE_X, 1);

        // // 映射 trampline
        // kvminit(pgtable,
        //         TRAMPOLINE,
        //         (uint64_t)_trampoline_jump,
        //         1,
        //         PTE_V | PTE_R | PTE_U | PTE_X, 1);

        // // 映射 UART MMIO
        // kvminit(pgtable,
        //         MMIO_UART_OFFEST,
        //         UART_BASE,
        //         UART_PAGE_SIZE,
        //         PTE_V | PTE_R | PTE_W | PTE_U, 0);

        // // 映射 VirtIO MMIO
        // kvminit(pgtable,
        //         MMIO_VIRTIO_OFFEST,
        //         VIRTIO_MMIO_BASE,
        //         VIRTIO_PAGE_SIZE,
        //         PTE_V | PTE_R | PTE_W, 0);

        // // 映射 CLINT MMIO
        // kvminit(pgtable,
        //         MMIO_CLINT_OFFEST,
        //         CLINT_BASE,
        //         CLINT_PAGE_SIZE,
        //         PTE_V | PTE_R | PTE_W, 0);

        // // 映射 PLIC MMIO
        // kvminit(pgtable,
        //         MMIO_PLIC_OFFEST,
        //         PLIC_BASE,
        //         PLIC_PAGE_SIZE,
        //         PTE_V | PTE_R | PTE_W | PTE_X, 0);

        // // 映射 trampline
        // kvminit(pgtable,
        //         TRAMPOLINE,
        //         (uint64_t)_trampoline_jump,
        //         1,
        //         PTE_V | PTE_R | PTE_U | PTE_X, 1);

        // 映射 UART MMIO
        printk("UART\n");
        mappages(pgtable,
                 MMIO_UART_OFFEST,
                 UART_PAGE_SIZE * 4096,
                 UART_BASE,
                 PTE_V | PTE_R | PTE_W);

        // 映射 VirtIO MMIO
        printk("VirtIO\n");
        mappages(pgtable,
                 MMIO_VIRTIO_OFFEST,
                 VIRTIO_PAGE_SIZE * PG_4K_SIZE,
                 VIRTIO_MMIO_BASE,
                 PTE_V | PTE_R | PTE_W);

        // 映射 CLINT MMIO
        printk("CLINT\n");
        mappages(pgtable,
                 MMIO_CLINT_OFFEST,
                 CLINT_PAGE_SIZE * PG_4K_SIZE,
                 CLINT_BASE,
                 PTE_V | PTE_R | PTE_W);

        // 映射 PLIC MMIO
        printk("PLIC\n");
        mappages(pgtable,
                 MMIO_PLIC_OFFEST,
                 PLIC_PAGE_SIZE * PG_4K_SIZE,
                 PLIC_BASE,
                 PTE_V | PTE_R | PTE_W | PTE_X);

        // 映射 trampline
        printk("trampline\n");
        mappages(pgtable,
                 TRAMPOLINE,
                 PG_4K_SIZE,
                 (uint64_t)_trampoline_jump,
                 PTE_V | PTE_R | PTE_X);
}

/// @brief 将 va起始和pa起始构建对应的页表
/// @param pt           根页表
/// @param va           虚拟地址起始
/// @param pa           物理地址起始
/// @param pages        映射的页数
/// @return count 映射的页数 0 错误
int kvminit(page_table pt,
            vir_addr_t va,
            phys_addr_t pa,
            uint64_t pages,
            uint32_t flags,
            int debug)
{
        // 所有地址，全部向下4kb对其
        vir_addr_t vad = PGROUNDDOWN(va);
        phys_addr_t pad = PGROUNDDOWN(pa);
        pte *p;
        int count = 0;

        while (count < pages)
        {
                if (debug == 1)
                {
                        // // 打印参数
                        printk("[kvminit] va = %0#lx, pa = %#x, pages = %lu, "
                               "flags = %#x\n",
                               vad,
                               pad,
                               pages,
                               flags);
                }
                // pte_walk
                // 如果遇到没有分配的就会创建
                p = pte_walk(pt, vad, 1);
                if (!p)
                {
                        panic(PANIC_ERROR, "kvminit: out of memory!\n");
                }

                // 拿到了这个pte后
                // 我们需要将这个物理地址写入
                // 同时放置flags
                *p = PA2PTE(pad) | flags;

                if (debug == 1)
                {
                        printk("va: %0#lx, pte2pa: %0#lx\n", vad, PTE2PA(*p));
                }

                // 而后，vad和pad全部线性增长4kb
                vad += PG_4K_SIZE;
                pad += PG_4K_SIZE;
                count++;
        }
        return count;
}

/// @brief 根据va，获取对应的l0 pte
/// @param pt
/// @param va
/// @return 返回pte的地址，如果不存在则返回null
/// pte的本质就是
///     如果是l2 l1级别的pte, 那么其实他就是一个地址
///     指向了下一个pte, 否则就是一个普通的pte
///     不管是普通的pte还是其他pte, 他们都是ppn
///     这个ppn是4kb对齐的
pte *pte_walk(page_table pt, vir_addr_t va, int create)
{

        if (va > MAX_VA)
        {
                return NULL;
        }

        pte *p;
        for (int level = 2; level > 0; level--)
        {
                p = &pt[PX(level, va)];

                if (*p & PTE_V)
                {
                        // 已分配的PTE
                        pt = (uint64_t *)PTE2PA(*p);
                }
                else
                {
                        if (!create || (pt = alloc_page()) == NULL)
                        {
                                // printk("really out!\n");
                                return 0;
                        }

                        // 如果分配成功
                        // 将这个pt转为pte
                        *p = PA2PTE(pt) | PTE_V;
                }
        }
        return &(pt[PX(0, va)]);
}

/// @brief 创建一个新的页表
/// @return
page_table pg_create()
{
        page_table pg;

        if ((pg = (page_table)kalloc()) == 0)
        {
                return 0;
        }

        memset(pg, 0, PG_4K_SIZE);

        return pg;
}

void pg_unmap(page_table pagetable, uint64_t va, uint64_t npages, int do_free)
{
        uint64_t a;
        pte *pte;

        if ((va % PG_4K_SIZE) != 0)
                panic(PANIC_ERROR, "pg_unmap: not aligned");

        for (a = va; a < va + npages * PG_4K_SIZE; a += PG_4K_SIZE)
        {
                if ((pte = pte_walk(pagetable, a, 0)) ==
                    0) // leaf page table entry allocated?
                        continue;
                if ((*pte & PTE_V) == 0) // has physical page been allocated?
                        continue;
                if (do_free)
                {
                        uint64_t pa = PTE2PA(*pte);
                        kfree((void *)pa);
                }
                *pte = 0;
        }
}

// 取消所有的映射
// 同时释放页表的所有内存
// 隐性的限制条件是: 用户代码在 0x1000 处加载
void pg_user_vmfree(page_table pagetable, uint64_t sz)
{
        if (sz > 0)
        {
                pg_unmap(pagetable, USER_BASE_PROG_ADDR, PGROUNDUP(sz) / PG_4K_SHIFT, 1);
        }
        // 释放栈
        // 从顶部开始，因此需要减去页
        pg_unmap(pagetable, USER_STACK_BASE, USER_STACK_PAGES, 1);

        freewalk(pagetable);
}

/// @brief 回收pg中所有分配的物理页
/// @param pagetable
void freewalk(page_table pagetable)
{
        // there are 2^9 = 512 PTEs in a page table.
        for (int i = 0; i < 512; i++)
        {
                pte pte = pagetable[i];
                if ((pte & PTE_V) && (pte & (PTE_R | PTE_W | PTE_X)) == 0)
                {
                        // this PTE points to a lower-level page table.
                        uint64_t child = PTE2PA(pte);
                        freewalk((page_table)child);
                        pagetable[i] = 0;
                }
                else if (pte & PTE_V)
                {
                        panic(PANIC_ERROR, "freewalk: leaf\n");
                }
        }
        kfree((void *)pagetable);
}

uint64_t walkaddr(page_table pagetable, uint64_t va)
{
        pte *pte;
        uint64_t pa;

        if (va >= MAX_VA)
                return 0;

        pte = pte_walk(pagetable, va, 0);
        if (pte == 0)
                return 0;
        if ((*pte & PTE_V) == 0)
                return 0;
        if ((*pte & PTE_U) == 0)
                return 0;
        pa = PTE2PA(*pte);
        return pa;
}

// 未来可增加懒分配机制
int copy_to_user(page_table pagetable, uint64_t dstva, char *src, uint64_t len)
{
        uint64_t n, va0, pa0;
        pte *pte;

        // 可能会遇到数据横跨多页
        while (len > 0)
        {
                va0 = PGROUNDDOWN(dstva);
                if (va0 > MAX_VA)
                {
                        return -1;
                }

                // 未来这里做懒分配 完成！
                pa0 = walkaddr(pagetable, va0);
                if (pa0 == 0)
                {
                        if (do_page_fault_with_new_pa(va0, PF_STORE, &pa0) <
                            0)
                        {
                                return EFAULT;
                        }
                }

                // 权限检查
                pte = pte_walk(pagetable, va0, 0);
                if ((*pte & PTE_W) == 0)
                {
                        // COW 页：触发写时复制，使页面可写后再拷贝。
                        // fork 后用户页被设为只读（PTE_W=0, PTE_C=1），
                        // 必须先完成 COW，否则会把共享页写坏。
                        if (*pte & PTE_C)
                        {
                                _do_page_fault_cow(va0);
                                pte = pte_walk(pagetable, va0, 0);
                                if (pte == NULL || !(*pte & PTE_W))
                                        return -1;
                                pa0 = PTE2PA(*pte);
                        }
                        else
                        {
                                return -1;
                        }
                }

                n = PG_4K_SIZE - (dstva - va0);
                if (n > len)
                        n = len;
                memmove((void *)(pa0 + (dstva - va0)), src, n);

                len -= n;
                src += n;
                dstva = va0 + PG_4K_SIZE;
        }
        return 0;
}

int copy_from_user(page_table pagetable,
                   char *dst,
                   uint64_t srcva,
                   uint64_t len)
{
        uint64_t n, va0, pa0;
        while (len > 0)
        {
                va0 = PGROUNDDOWN(srcva);
                if (va0 > MAX_VA)
                {
                        return -1;
                }

                // 未来这里做懒分配
                pa0 = walkaddr(pagetable, va0);
                if (pa0 == 0)
                {
                        if (do_page_fault_with_new_pa(va0, PF_LOAD, &pa0) < 0)
                        {
                                return EFAULT;
                        }
                }

                n = PG_4K_SIZE - (srcva - va0);
                if (n > len)
                        n = len;
                memmove(dst, (void *)(pa0 + (srcva - va0)), n);

                len -= n;
                dst += n;
                srcva = va0 + PG_4K_SIZE;
        }
        return 0;
}

int copy_str_from_user(page_table pagetable,
                       char *dst,
                       uint64_t srcva,
                       uint64_t max)
{
        uint64_t n, va0, pa0;
        int got_null = 0;

        while (got_null == 0 && max > 0)
        {
                va0 = PGROUNDDOWN(srcva);

                va0 = PGROUNDDOWN(srcva);
                if (va0 > MAX_VA)
                {
                        return -1;
                }

                pa0 = walkaddr(pagetable, va0);

                if (pa0 == 0)
                {
                        if (do_page_fault_with_new_pa(va0, PF_LOAD, &pa0) < 0)
                        {
                                return EFAULT;
                        }
                }

                n = PG_4K_SIZE - (srcva - va0);
                if (n > max)
                        n = max;

                char *p = (char *)(pa0 + (srcva - va0));
                while (n > 0)
                {
                        if (*p == '\0')
                        {
                                *dst = '\0';
                                got_null = 1;
                                break;
                        }
                        else
                        {
                                *dst = *p;
                        }
                        --n;
                        --max;
                        p++;
                        dst++;
                }

                srcva = va0 + PG_4K_SIZE;
        }
        if (got_null)
        {
                return 0;
        }
        else
        {
                return -1;
        }
}

/// @brief 复制src_pg中的所有内容到dst_pg
/// @param src_pg 源页表
/// @param dst_pg 目标页表
/// @param sz 复制的字节数
/// TODO_FUTURE: 未来需要考虑COW机制
/// @return 0 成功 -1 失败
int vm_pagetbl_copy(page_table src_pg,
                    page_table dst_pg,
                    uint64_t sz,
                    bool is_user_copy)
{
        pte *p;
        uint64_t va, pa;
        char *chunk;
        int32_t flag;

        if (is_user_copy)
        {
                va = USER_BASE_PROG_ADDR;
        }
        else
        {
                va = 0;
        }

        for (; va <= sz; va += PG_4K_SIZE)
        {
                if ((p = pte_walk(src_pg, va, 0)) == 0)
                {
                        continue;
                }
                if ((*p & PTE_V) == 0)
                {
                        continue;
                }
                pa = PTE2PA(*p);
                if (pa == 0)
                {
                        continue;
                }
                flag = PTE_FLAGS(*p);
                chunk = kalloc();
                if (chunk == 0)
                {
                        pg_unmap(dst_pg, va, 1, 1);
                        return -1;
                }

                memcpy(chunk, (char *)pa, PG_4K_SIZE);

                if (mappages(dst_pg, va, PG_4K_SIZE, (uint64_t)chunk, flag) ==
                    -1)
                {
                        kfree(chunk);
                        pg_unmap(dst_pg, va, 1, 1);
                        return -1;
                }
        }

        return 0;
}

/// @brief 指定从哪里开始设置pg中的页表权限
/// @param target_pg    目标pg
/// @param va_start     开始地址
/// @param sz           大小
/// @param add_perm     添加的perm
/// @param del_perm     删除的perm
/// @return
int vm_pagetbl_set_perm_asign(page_table target_pg,
                              uint64_t va_start,
                              uint64_t sz,
                              int add_perm,
                              int del_perm)
{
        pte *p;
        uint64_t va;
        int32_t flag;

        va = va_start;
        for (; va < va_start + sz;
             va += PG_4K_SIZE) // 解决边界，导致多复制一页的问题
        {
                if ((p = pte_walk(target_pg, va, 0)) == 0)
                {
                        continue;
                }

                if ((*p & PTE_V) == 0)
                {
                        continue;
                }

                // useless bullshit....
                //
                // pa = PTE2PA(*p);
                // if (pa == 0)
                // {
                //         continue;
                // }

                flag = PTE_FLAGS(*p);

                // 添加add_perm标志到flag
                flag |= (add_perm & 0x3FF);
                // 清除del_perm到flag
                flag &= ~(del_perm & 0x3FF);
                // 设置最终的perm
                *p = PTE_SET_FLAGS(*p, flag);
        }

        return 0;
}

/// @brief 指定从哪里开始复制src_pg中的内容到dst_pg
/// @param src_pg
/// @param dst_pg
/// @param va_start
/// @param sz
/// @return
int vm_pagetbl_copy_asign(page_table src_pg,
                          page_table dst_pg,
                          uint64_t va_start,
                          uint64_t sz)
{
        pte *p;
        uint64_t va, pa;
        char *chunk;
        int32_t flag;

        va = va_start;
        for (; va < va_start + sz;
             va += PG_4K_SIZE) // 解决边界，导致多复制一页的问题
        {
                if ((p = pte_walk(src_pg, va, 0)) == 0)
                {
                        continue;
                }
                if ((*p & PTE_V) == 0)
                {
                        continue;
                }
                pa = PTE2PA(*p);
                if (pa == 0)
                {
                        continue;
                }
                flag = PTE_FLAGS(*p);
                chunk = kalloc();
                if (chunk == 0)
                {
                        pg_unmap(dst_pg, va, 1, 1);
                        return -1;
                }

                memcpy(chunk, (char *)pa, PG_4K_SIZE);

                // 必须映射新分配的 chunk，不能映射父进程的 pa。
                // 若映射 pa，父子会共享同一物理页：父进程后续修改栈/数据
                // 会直接破坏子进程的内存，且 chunk 被泄漏。
                if (mappages(dst_pg, va, PG_4K_SIZE, (uint64_t)chunk, flag) ==
                    -1)
                {
                        kfree(chunk);
                        pg_unmap(dst_pg, va, 1, 1);
                        return -1;
                }
        }

        return 0;
}

uint64_t va2pa(page_table pt, uint64_t va)
{
        for (int level = 2; level > 0; level--)
        {
                pte *p = &pt[PX(level, va)];
                if (!(*p & PTE_V))
                        return (uint64_t)-1;
                pt = (page_table)PTE2PA(*p);
        }
        pte *p = &pt[PX(0, va)];
        if (!(*p & PTE_V))
                return (uint64_t)-1;
        return PTE2PA(*p) | (va & 0xFFF);
}

/// @brief 处理缺页异常，分配新的物理页
/// @param fault_addr 缺页地址
/// @param type 缺页类型
/// @param pa_ptr 新分配的物理页地址,会写回
/// @return 0 成功 -1 失败(只要失败当前进程会被kill)
/// @note 此函数不会设置进程dead标志
int do_page_fault_with_new_pa(uint64_t fault_addr,
                              enum page_fault_type type,
                              uint64_t *pa_ptr)
{
        struct task_struct *ts = get_task();

        if (type != PF_LOAD && type != PF_STORE)
        {
                return -1;
        }

        if (fault_addr < ts->heap_start || fault_addr >= ts->heap_brk)
        {
                return -1;
        }

        uint64_t va = PGROUNDDOWN(fault_addr);

        char *pa = kalloc();
        if (pa == NULL)
        {
                return -1;
        }

        memset(pa, 0, PG_4K_SIZE);

        acquire(&ts->lk);

        if (mappages(ts->pg,
                     va,
                     PG_4K_SIZE,
                     (uint64_t)pa,
                     PTE_V | PTE_W | PTE_R | PTE_U) < 0)
        {
                release(&ts->lk);
                free_page(pa);
                printk("[WWWRRROONG!!!!!!] GOING TO KILL THE PID: %d\n",
                       ts->pid);
                return -1;
        }

        release(&ts->lk);

        *pa_ptr = (uint64_t)pa;
        return 0;
}

void do_page_fault(uint64_t fault_addr, enum page_fault_type type)
{
        struct task_struct *ts = get_task();

        if (type != PF_LOAD && type != PF_STORE)
        {
                to_kill(ts);
                return;
        }

        uint64_t va = PGROUNDDOWN(fault_addr);

        // 先判断是不是cow
        pte *p = pte_walk(ts->pg, va, 0);
        if (p == NULL)
        {
                _do_page_fault_lazy_allocation(fault_addr, ts);
                return;
        }
        if (*p & PTE_C)
        {
                // 则处理cow异常
                _do_page_fault_cow(fault_addr);
                return;
        }
        else
        {
                _do_page_fault_lazy_allocation(fault_addr, ts);
                return;
        }
}

static void _do_page_fault_lazy_allocation(uint64_t fault_addr,
                                           struct task_struct *ts)
{

        if (fault_addr < ts->heap_start || fault_addr >= ts->heap_brk)
        {
                to_kill(ts);
                return;
        }

        char *pa = kalloc();
        if (pa == NULL)
        {
                to_kill(ts);
                return;
        }

        memset(pa, 0, PG_4K_SIZE);

        // very big stupid wrong.
        // acquire(&ts->lk);
        uint64_t va = PGROUNDDOWN(fault_addr);

        if (mappages(ts->pg,
                     va,
                     PG_4K_SIZE,
                     (uint64_t)pa,
                     PTE_V | PTE_W | PTE_R | PTE_U) < 0)
        {
                // release(&ts->lk);
                free_page(pa);
                printk("[WWWRRROONG!!!!!!] GOING TO KILL THE PID: %d\n",
                       ts->pid);
                to_kill(ts);
                return;
        }

        // release(&ts->lk);
}

enum page_fault_type get_page_fault_type(uint64_t scause)
{
        if (scause == PAGE_FAULT_LOAD_SCAUSE)
                return PF_LOAD;
        else if (scause == PAGE_FAULT_STORE_SCAUSE)
                return PF_STORE;
        else if (scause == 12)
                return PF_INSTRUCTION;
        else
                return PF_INSTRUCTION;
}

static inline int pte_is_leaf(pte_t pte)
{
        return pte & (PTE_R | PTE_W | PTE_X);
}

/// @brief 递归拷贝一层页表的所有项，返回新分配的页表
/// @param src   源页表页
/// @param level 当前级别：2=L3, 1=L2, 0=L1（叶子层）
/// @return 新页表页；失败返回 NULL
/// @note 只拷贝页表项，不拷贝物理内存；叶子 PTE 共享原物理页
static page_table page_table_dup_level(page_table src, int level)
{
        page_table new_pg = pg_create();
        if (!new_pg)
        {
                return NULL;
        }

        pte_t pt;

        for (int i = 0; i < 512; i++)
        {
                if ((pt = src[i]) & PTE_V)
                {
                        if (level == 0 || pte_is_leaf(pt))
                        {
                                uint64_t pa = PTE2PA(pt);
                                // 跳过 trampoline 页：它是内核代码页
                                // （非 alloc_page 分配），不能 page_inc_ref/
                                // free_page，且所有进程共享同一份，由
                                // kfork 在 dump 后单独映射。
                                if (pa == (uint64_t)_trampoline_jump)
                                        continue;
                                // 叶子 PTE：只拷 PTE，物理页共享，不拷内存
                                new_pg[i] = pt;

                                page_inc_ref((void *)pa);
                        }
                        else
                        {
                                // 非叶子
                                // PTE：指向下一级页表页，必须新分配再递归拷贝
                                page_table child = (page_table)PTE2PA(pt);
                                page_table new_child =
                                    page_table_dup_level(child, level - 1);
                                if (!new_child)
                                {
                                        // 回滚 [0, i) 已处理项
                                        for (int k = 0; k < i; k++)
                                        {
                                                pte_t rollback_pt = new_pg[k];

                                                if (!(rollback_pt & PTE_V))
                                                        continue;

                                                if (pte_is_leaf(rollback_pt))
                                                {
                                                        // 叶子：之前
                                                        // page_inc_ref
                                                        // 过，现在要减回去
                                                        // 这里可写为
                                                        // page_dec_ref.
                                                        free_page((void *)PTE2PA(
                                                            rollback_pt));
                                                }
                                                else
                                                {
                                                        // 非叶子：释放新分配的下级页表页
                                                        free_page((void *)PTE2PA(
                                                            rollback_pt));
                                                }
                                        }

                                        free_page(new_pg);
                                        return NULL;
                                }
                                // 重建 PTE，保留原 flags
                                new_pg[i] =
                                    PA2PTE(new_child) | (pt & PTE_FLAGS_MASK);
                        }
                }
                else
                {
                        continue;
                }
        }
        return new_pg;
}

/// @brief 只拷贝页表项
/// @param src  源
/// @return 一个新的页表，和 src 完全一致
/// @note 为保证分配时的页表页数可控性，必须分配一个新的
page_table page_table_dup(page_table src)
{
        return page_table_dup_level(src, 2);
}

void static _do_page_fault_cow(uint64_t fault_addr)
{
        struct task_struct *ts = get_task();
        page_table pg = ts->pg;
        uint64_t va = PGROUNDDOWN(fault_addr);

        pte_t *p = pte_walk(pg, va, 0);
        if (p == NULL || !(*p & PTE_V))
        {
                to_kill(ts);
                return;
        }

        if (!(*p & PTE_C))
        {
                to_kill(ts);
                return;
        }

        // 分配新页
        char *chunk = kalloc();
        if (!chunk)
        {
                to_kill(ts);
                return;
        }

        // 拷贝原页内容
        char *pa = (void *)PTE2PA(*p);
        memcpy(chunk, pa, PG_4K_SIZE);

        // 直接改写当前 PTE：COW 页本就已映射，不能用 mappages
        // 新页可读写，清除 PTE_C 标记。
        *p = PA2PTE((uint64_t)chunk) | PTE_V | PTE_W | PTE_R | PTE_U;

        // 必须刷新 TLB：否则 CPU 仍持有旧的只读 PTE，
        // 返回用户态后会反复触发 store fault 死循环。
        sfence_vma();

        // 旧页引用计数减一；仍被其它进程共享时不会真正回收。
        free_page(pa);
}