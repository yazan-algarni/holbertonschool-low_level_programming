#include "lists.h"
/**
* free_dlistint - free the dlistint from memory
* @head: head of dlistint
*
* Return: void
*/
void free_dlistint(dlistint_t *head)
{
	dlistint_t *i;

	while (head)
	{
		i = head->next;
		free(head);
		head = i;
	}
}
