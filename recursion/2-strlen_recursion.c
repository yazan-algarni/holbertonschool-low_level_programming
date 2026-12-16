#include <stdio.h>
#include "main.h"
/**
* _strlen_recursion - to calculate length of a string
* @s: pointer to a char
*
* Return: length of string
*/
int _strlen_recursion(char *s)
{
	int i = 1;

	if (*s == '\0')
		return (0);

	s++;

	i = i + _strlen_recursion(s);

	return (i);
}
