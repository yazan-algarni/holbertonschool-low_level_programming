#include <stdlib.h>
#include <stdio.h>
/**
* main - print name of program
* @argc: number of argv
* @argv: value of argc
*
* Return: main
*/
int main(int argc, char **argv)
{
        if (argc != 3)
        {
		printf("Error\n");
		return (1);
	}

	printf("%d\n", atoi(argv[1]) * atoi(argv[2]));
        return (0);
}


