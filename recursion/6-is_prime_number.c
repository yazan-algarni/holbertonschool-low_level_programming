#include "main.h"
/**
* prime - calculate if the number integer is prime number or not
* @n: integer
* @i: integer
*
* Return: prime or not
*/
int prime(int n, int i)
{
	int j = 0;

	if (n == 1)
		return (j);
	else if ((n % i) == 0)
	{
		j++;
		return (j + prime((n / i), i));
	}

	return (prime(n, (i + 1)));
}

/**
* is_prime_number -  calculate if the number integer is prime number or not
* @n: an integer
*
* Return: 1 or 0
*/
int is_prime_number(int n)
{
	int r = 0;

	if ((n == 1) || (n < 0))
		return (r);

	r = prime(n, 2);

	if (r <= 1)
		return (1);

	return (0);
}
