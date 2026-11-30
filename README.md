# loeux — Loe's Unix

A from-scratch RISC-V operating system kernel.

---

## Overview

loeux is a hobby operating system kernel for the RISC-V architecture, written from scratch.

The name is **Loe** + **Unix**. The goal is to understand how a real system works, from the first instruction after reset to a user-mode shell — and beyond, into copy-on-write, signals, graphics and a self-hosted compiler.

---

## Origin

This project started in the summer of 2026, after my freshman year.

Before loeux, I spent weeks on xv6 trying to implement copy-on-write and semaphores. I did not get them working. One commit from that period reads:

> *"i closed the c.o.w. ... fuck it! i've spend a week for the bullshit semaphore thing, i will fix it! besides, if you extremly want to use cow, go ahead ... this is very dangerous"*

That was June 12, 2026.

Rather than continue fighting a system I did not fully own, I decided to build one from scratch on RISC-V — no legacy, no 32-bit cruft, no code I did not understand.

On July 24, 2026, I wrote the first commit:

> *`<init> init....`*

25 days later, on August 17, 2026, loeux ran its first user program.

> *`<feat> we are finally running the user program! the kernel executing stream and exception controling stream had been verified! enjoy it!`*

There was no single breakthrough. Just consistent progress, one commit at a time.

---

## Milestones

| Date | Milestone |
|---|---|
| 2026-07-24 | First commit `<init> init....` |
| 2026-07-30 | Sv39 paging, `alloc_page` / `free_page` / `pte_walk` / `kvminit` |
| 2026-08-01 | Kernel trap, `task_struct`, trampoline |
| 2026-08-02 | Scheduler + CLINT timer |
| 2026-08-08 | VirtIO block driver |
| 2026-08-12 | VFS + FAT12, `stdin`/`stdout`/`stderr` |
| 2026-08-17 | **First user program runs** |
| 2026-09-07 | `kfork`, per-process fd table, file refcount |
| 2026-09-10 | `exit`/`wait`, ZOMBIE state, shell (lsh) |
| 2026-09-13 | **Slab allocator** |
| 2026-09-18 | **EXT2 + VFS rewrite**, **TTY layer** |
| 2026-09-20 | VirtIO GPU, 16 MB DMA area, framebuffer |
| 2026-09-21 | **kgfx** image library, bitmap font, GPU TTY, keyboard driver |
| 2026-09-23 | ANSI color terminal |
| 2026-09-24 | **lcc** C compiler ported, `copy_to/from_user` lazy allocation |
| 2026-11-08 | **Copy-on-Write** |
| 2026-11-09 | `unlink` / `rmdir`, `get_sys_tick` |
| 2026-11-10 | vim paging (PageUp/PageDown), syscall timing |
| 2026-11-15 | Function plotter, lsh tab-completion / history / clear |
| 2026-11-21 | **Signal struct** & `task_struct` integration, secondary-core FPU setup |

---

## Architecture

```
User programs (shell, ls, cat, mkdir, touch, echo, pwd, vim, lcc, plotter)
        │
        ▼
System call interface (open/read/write/close/mkdir/unlink/rmdir/sbrk/...)
        │
        ▼
VFS layer ──────────┬──────────────┬──────────────┐
        │           │              │              │
        ▼           ▼              ▼              ▼
      EXT2        FAT12           TTY            GPU
        │           │              │              │
        └─────┬─────┘              ▼              ▼
              ▼              UART / console   kgfx / bitmap font
        VirtIO block driver                    VirtIO GPU (DMA)
              │
              ▼
        Physical memory (alloc_page / free_page)
              │
              ▼
        Slab allocator
```

---

## Features

- **Multi-core boot** — Brings up all available RISC-V harts; secondary cores get their own kernel stacks and FPU setup.
- **Virtual memory** — Sv39 page tables with kernel/user address space separation.
- **Preemptive scheduling** — Round-robin scheduler driven by CLINT timer interrupts, SMP-safe (`tp` corrected after cross-hart migration).
- **Copy-on-Write** — Page-level COW for `fork`.
- **Signals** — `signal` struct defined and integrated with `task_struct` (in progress).
- **Block I/O** — VirtIO block device driver with synchronous read/write.
- **Filesystems** — FAT12 and EXT2, both behind a common VFS abstraction layer.
- **VFS** — `open`, `read`, `write`, `close`, `mount`, path resolution following POSIX lexical rules; `unlink` / `rmdir`.
- **Memory management** — `alloc_page` / `free_page` for physical pages, Slab allocator for small objects, `sbrk` with lazy allocation, lazy `copy_to/from_user`.
- **TTY layer** — Unified interface for terminal devices; `VFS_STD_DEVICE` macro switches stdio between GPU and UART.
- **Standard I/O** — `stdin`, `stdout`, `stderr` exposed through the VFS layer.
- **Graphics** — VirtIO GPU driver, 16 MB DMA area, framebuffer, `kgfx` kernel image library, bitmap font, GPU-backed TTY.
- **Color terminal** — ANSI color escape sequences.
- **User mode** — Loads and executes user programs; handles system calls.
- **Shell** — lsh with tab-completion, arrow-key history, Ctrl+L clear.
- **User-space vim** — Cursor movement, paging, colors.
- **lcc compiler** — A small C compiler ported to run on loeux.
- **Debugging tools** — `vmprint` for page-table dump (PTE contents only), `printk` with float support, syscall latency tracing (`get_sys_tick`), built-in test suites.

---

## Notable Bugs Fixed

- **Timer one-shot re-arm** — SBI timer is one-shot; every timer trap must call `sbi_set_timer()` or the CPU loops in timer traps (looks like a hang under high-frequency syscalls).
- **SMP `get_task()` TOCTOU** — `tp` (hart id) must be re-set by the scheduler after cross-hart migration; the old trap frame must not restore a stale `tp`.
- **sleeplock initialization** — Uninitialized wait queues caused NULL-dereference panics; all file locks must be initialized and released on every path.
- **VirtIO GPU black screen** — Must `TRANSFER_TO_HOST_2D` before `FLUSH`, otherwise QEMU flushes an all-zero resource image.
- **FAT12 directory semantics** — Fixed directory creation, `size == 0` traversal, and parent-cluster inference.
- **Multi-core `alloc_page`/`free_page` race** — Fixed with proper locking.

---

## Build & Run

```bash
make
make qemu
```

Builds the kernel and launches it in QEMU with a 64 MB disk image.

Requirements: RISC-V cross-compiler, QEMU, OpenSBI.

---

## Project Structure

```
.
├── asm/            # Assembly: entry, trampoline, context switch
├── boot/           # Boot code for primary and secondary cores
├── drivers/        # Device drivers
│   └── gpu/        #   VirtIO GPU driver
├── fs/             # Filesystems (VFS, FAT12, EXT2)
├── include/        # All headers
│   └── kgfx/       #   Kernel graphics library
├── kernel/         # Core kernel (start, trap, proc, spinlock, printk, syscall)
├── mm/             # Memory management (physical, virtual, paging, slab)
├── test/           # Test routines
├── user/           # User programs and libraries
└── Makefile
```

---

## Status

- [x] Multi-core boot
- [x] Sv39 virtual memory
- [x] Process scheduler (SMP-safe)
- [x] Timer interrupts
- [x] VirtIO block driver
- [x] VFS abstraction layer
- [x] FAT12 filesystem
- [x] EXT2 filesystem
- [x] TTY layer
- [x] Slab allocator
- [x] `sbrk` with lazy allocation
- [x] `stdin` / `stdout` / `stderr`
- [x] User programs
- [x] Shell (tab-completion, history, clear)
- [x] Copy-on-Write
- [x] Graphics driver (VirtIO GPU + kgfx + bitmap font)
- [x] Color terminal
- [x] User-space vim
- [x] lcc C compiler
- [x] `unlink` / `rmdir`
- [ ] Signal mechanism (in progress)
- [ ] Network stack

---

## Acknowledgements

This project includes code and ideas from the following sources:

- **[brenns10/lsh](https://github.com/brenns10/lsh)** — A simple shell implementation in C by Stephen Brennan. The user-space shell in loeux is adapted from this project.

---

## License

MIT License. See `LICENSE` for details.

---

**LoeHash** · 2026
