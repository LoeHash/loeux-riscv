#ifndef _INC_SYSCALL_
#define _INC_SYSCALL_
#include <type.h>
#define ARR_LEN(arr) (sizeof(arr) / sizeof(arr[0]))

#define BUFSZ 4096
#define MAX_PATH_LEN 128
#define MAX_ARGS 32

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
#define SYSCALL_SIGRETURN 22
#define SYSCALL_SIGNAL    23
#define SYSCALL_KILL      24
#define SYSCALL_RAISE     25
#define SYSCALL_SIGPROCMASK 26


#define SYSCALL_DEBUGGING_TRACING_COST_TIME_SWITCHER 0

typedef uint64_t (*syscall_func_t)(void);

int copy_data_addr(uint64_t addr, uint64_t *ip);
int copy_str_to_user(uint64_t addr, char *buf, int max);
int copy_data_str(uint64_t addr, char *buf, int max);
void get_arg_addr(int n, uint64_t *buf);
void get_arg_int(int n, int *buf);
void syscall();
void do_build_user_path(char *des_path, char *u_path, char *cwd);
void get_arg_i8(int n, int8_t *buf);
void get_arg_u8(int n, uint8_t *buf);
void get_arg_i16(int n, int16_t *buf);
void get_arg_u16(int n, uint16_t *buf);
void get_arg_i32(int n, int32_t *buf);
void get_arg_u32(int n, uint32_t *buf);
void get_arg_i64(int n, int64_t *buf);
void get_arg_u64(int n, uint64_t *buf);
#endif
