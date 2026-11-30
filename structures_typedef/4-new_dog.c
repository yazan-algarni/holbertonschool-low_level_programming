#include <stdlib.h>
#include "dog.h"
/**
* _strdup_dog - returns a newly allocated copy of a string
* @str: the string to copy
*
* Return: pointer to the copy, or NULL if malloc fails
*/
char *_strdup_dog(char *str)
{
	char *copy;
	int len, i;

	for (len = 0; str[len] != '\0'; len++)
		;

	copy = malloc(sizeof(char) * (len + 1));
	if (copy == NULL)
		return (NULL);

	for (i = 0; i <= len; i++)
		copy[i] = str[i];

	return (copy);
}
/**
* dog_t - creat new dog
* @name: name of dog
* @age: age of dog
* @owner: owner of dog
*
* return: data or null
*/


dog_t *new_dog(char *name, float age, char *owner)
{

        dog_t *dog;

        if (name == NULL || owner == NULL)
                return (NULL);

        dog = malloc(sizeof(dog_t));
        if (dog == NULL)
                return (NULL);

        dog->name = _strdup_dog(name);
        if (dog->name == NULL)
        {
                free(dog);
                return (NULL);
        }

        dog->owner = _strdup_dog(owner);
        if (dog->owner == NULL)
        {
                free(dog->name);
                free(dog);
                return (NULL);
        }

        dog->age = age;

        return (dog);


}
