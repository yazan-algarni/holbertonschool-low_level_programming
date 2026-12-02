#include "function_pointers.h"
/**
* print_name - function print name
* @name: the name to print it
* @f: pointer to function
*
* Return: void
*/

void print_name(char *name, void (*f)(char *))
{
	if (name == NULL || p == NULL)
		return;
	f(name);
}
