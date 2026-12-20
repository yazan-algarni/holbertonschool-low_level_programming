#include <stdlib.h>
#include <stdio.h>
/**
* main - print name of program
* @argc: number of argv
* @argv: value of argc
*
* Return: void
*/
int main(int argc, char **argv)
{
        int i;

        if (argc > 1)
        {
                printf("%c\n", argv[1] * argv[2]);
        }

        return (0);
}


