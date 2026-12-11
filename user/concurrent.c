#include <stdio.h>
#include <ulib.h>

int main(int argc, char const *argv[])
{
        int p = fork();
        int counter = 0;
        if (p == 0)
        {
                while (1)
                {
                        printf("child. here.\n");

                        while (counter <= 50000)
                        {
                                counter++;
                        };
                        counter = 0;
                }
        }
        else
        {
                while (1)
                {
                        printf("father. here.\n");
                        while (counter <= 50000)
                        {
                                counter++;
                        };
                        counter = 0;
                }
        }

        return 0;
}
