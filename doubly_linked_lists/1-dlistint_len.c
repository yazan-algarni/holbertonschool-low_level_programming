#include "lists.h"
/**
* dlistint_len - count the long of dlistint
* @h: pointer of list
*
* Return: long of dlistint
*/
size_t dlistint_len(const dlistint_t *h)
{
	size_t long;

	while(h)
	{
		long++;
		h = h->next;
	}

	return (long);
}
