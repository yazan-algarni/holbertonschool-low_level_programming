#include "function_pointers.h"
/**
* array_iterator - execute on each element
* @array: array
* @size: size of array
* @action: pointer to the function
*
* Return: void
*/
void array_iterator(int *array, size_t size, void (*action)(int))
{
	size_t i;

	if (action == NULL || array == NULL)
		return;

	for (i = 0; i < size; i++)
		action(array[i]);
}
