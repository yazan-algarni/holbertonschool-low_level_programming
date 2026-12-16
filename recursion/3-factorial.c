#include "main.h"
/**
* factorial - calculate the factorial
* @n: number to calculate
*
* Return: the factorial
*/
int factorial(int n)
{
	if (n == 1 || n == 0)
		return (-1);

	else
		return (n * factorial (n - 1));
}
