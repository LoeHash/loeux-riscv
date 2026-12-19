#include <stdio.h>
#include <ulib.h>

#define SIGUSR1 10
void handler(int sig);
static int counter = 3;
int main(void)
{
        int pid = fork();

        if (pid == 0)
        {
                // 子进程：注册 handler
                signal(SIGUSR1, handler);
                // 等父进程发信号
                while (counter)
                {
                }
        }
        else
        {
                int c = 10000000;
                for (int i = 0; i < 2; i++)
                {
                        // 父进程：发信号
                        kill(pid, SIGUSR1);
                        while (c--)
                        {
                        }
                        c = 10000000;
                }
                kill(pid, SIGKILL);

                exit(0);
        }
        return 0;
}

void handler(int sig)
{
        printf("child got signal, signo: %d\n", sig);

        counter--;
}
