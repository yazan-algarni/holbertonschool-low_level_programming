#include <stdlib.h>
#include "dog.h"
/**
* free_dog - free them memory of dog
* @d: pointer of data
*
* Return: void
*/
void free_dog(dog_t *d)
{
	if (d == NULL)
		return;

	free(d->name);
	free(d->owner);
	free(d);
}
