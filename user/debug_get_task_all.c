#include "ulib.h"
#include "stdio.h"
void hexdump(const void *data, size_t len);

int main()
{
        const char *buf = sbrk(2048 * 128);
        int res = get_all_task(buf);
        printf("syscall result: %d\n", res);
        hexdump(buf, 512);
        return 0;
}

void hexdump(const void *data, size_t len)
{
        const unsigned char *p = data;
        for (size_t i = 0; i < len; i += 16)
        {
                printf("%08lx  ", (unsigned long)i);
                for (size_t j = 0; j < 16; j++)
                {
                        if (i + j < len)
                                printf("%02x ", p[i + j]);
                        else
                                printf("   ");
                        if (j == 7)
                                printf(" ");
                }
                printf(" |");
                for (size_t j = 0; j < 16 && i + j < len; j++)
                {
                        unsigned char c = p[i + j];
                        printf("%c", (c >= 32 && c < 127) ? c : '.');
                }
                printf("|\n");
        }
}
