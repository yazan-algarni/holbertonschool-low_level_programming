#include "function_pointers.h"
/**
* int_index - search for intger number
* @array: the array
* @size: the number of element
* @cmp: pointer to the function
*
* Return: void
*/
int int_index(int *array, int size, int (*cmp)(int))
{
	int i;

	if (array == NULL || cmp == NULL || size <= 0)
		return (-1);
	for (i = 0; i < size; i++)
	{
		if (cmp(array[i]))
			return (i);
	}
	return (-1);
}
