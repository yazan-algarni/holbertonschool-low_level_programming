#include <stdlib.h>
#include "dog.h"
/**
* init_dog - initialize a variable from tybe struct dog
* @d: pointer to the struct dog
* @name: name of dog
* @age: age of dog
* @char: owner of dog
*
* return: nothing
*/
void init_dog(struct dog *d, char *name, float age, char *owner)
{
	if(d == NULL)
		return;

	d->name = name;
	d->age = age;
	d->owner = owner;

}
