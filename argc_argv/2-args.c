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
		for (i = 0; i < argc; i++)
			printf("%c\n", argv[i]);
	}

	return (0);
}




