#include <stdio.h>
#include <stdlib.h>
#include "dog.h"
/**
* print_dog - print the data of the dog
* @d: the data of dog
*
* return: void
*/
void print_dog(struct dog *d)
{
	if (d == NULL)
		return;


	if (d->name == NULL)
		printf("nil");
	else
		printf("Name: %s\n", d->name);

	if (d->age == NULL)
		printf("nil");
	else
		printf("Age: %f\n", d->age);

	if (d->owner == NULL)
		printf("nil");
	else
		printf("Owner: %s\n", d->owner);
}
