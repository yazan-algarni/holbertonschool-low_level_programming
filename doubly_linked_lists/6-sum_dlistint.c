#include "lists.h"
/**
* sum_dlistint - sum of value of element
* @head: pointer of dlistint
*
* Return: sum or 0
*/
int sum_dlistint(dlistint_t *head)
{
	int sum = 0;

	while (head)
	{
		sum = sum + head->n;
		head = head->next;
	}
	return (sum);

}
