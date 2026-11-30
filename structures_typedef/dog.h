#ifndef DOG_H
#define DOG_H
/**
* struct dog - dog info
* @name: name of dog
* @age: age of dog
* @owner: name of the dog owner
*
* Description: save the name, ageand owner of the dog
*/

struct dog
{
	char *name;
	float age;
	char *owner;

};

typedef struct dog dog_t;

void init_dog(struct dog *d, char *name, float age, char *owner);
void print_dog(struct dog *d);
dog_t *new_dog(char *name, float age, char *owner);
char *_strdup_dog(char *str);
void free_dog(dog_t *d);

#endif /* DOG_H */
