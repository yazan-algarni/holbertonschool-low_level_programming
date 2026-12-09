#include <stdlib.h>
#include <string.h>
#include "store.h"

void store_init(store_t *st)
{
	if (st)
		st->head = NULL;
}

static node_t *node_create(session_t *s)
{
	node_t *n;

	n = (node_t *)malloc(sizeof(*n));
	if (!n)
		return NULL;
	n->sess = s;
	n->next = NULL;
	return n;
}

/*
* store_add: Takes ownership of s, provided that both st and s are non-NULL. 
*   - Success: s is stored in the list. 
*   - Failure (missing ID / duplicate ID / node_create failure): s is destroyed here. 
*   - If st or s == NULL: s remains untouched (the caller retains ownership). 
*/
int store_add(store_t *st, session_t *s)
{
	node_t *n, *cur;

	if (!st || !s)
		return 0;

	if (!s->id) {
		session_destroy(s);
		return 0;
	}

	cur = st->head;
	while (cur) {
		if (cur->sess && cur->sess->id &&
		    strcmp(cur->sess->id, s->id) == 0) {
			session_destroy(s);
			return 0;
		}
		cur = cur->next;
	}

	n = node_create(s);
	if (!n) {
		session_destroy(s);
		return 0;
	}

	n->next = st->head;
	st->head = n;
	return 1;
}

session_t *store_get(store_t *st, const char *id)
{
	node_t *cur;

	if (!st || !id)
		return NULL;

	cur = st->head;
	while (cur) {
		if (cur->sess && cur->sess->id &&
		    strcmp(cur->sess->id, id) == 0)
			return cur->sess;
		cur = cur->next;
	}
	return NULL;
}

/*
* store_delete: Removes the node from the list. 
*   - out == NULL  → Delete and immediately destroy. 
*   - out != NULL  → Transfer ownership to the caller (delete and return). 
* The node is always deallocated; the session is deallocated only in the "destroy" mode. 
*/
int store_delete(store_t *st, const char *id, session_t **out)
{
	node_t *cur, *prev;
	session_t *sess;

	if (!st || !id)
		return 0;

	prev = NULL;
	cur = st->head;

	while (cur) {
		if (cur->sess && cur->sess->id &&
		    strcmp(cur->sess->id, id) == 0) {

			sess = cur->sess;

			if (prev)
				prev->next = cur->next;
			else
				st->head = cur->next;

			free(cur);

			if (out)
				*out = sess;
			else
				session_destroy(sess);

			return 1;
		}
		prev = cur;
		cur = cur->next;
	}

	return 0;
}

/*
* store_destroy: Completely empties the store, leaving it in a valid state. 
*
* Guarantees:
*   - st->head == NULL after the call (always). 
*   - Safe to use on an empty store. 
*   - Safe to call multiple times (idempotent). 
*   - Does not crash if individual nodes (sess == NULL) are encountered. 
*   - Does not affect sessions whose ownership has been transferred via store_delete(..., out). 
*   - If st == NULL, the function performs no operation (no-op). 
*/
void store_destroy(store_t *st)
{
	node_t *cur, *next;

	if (!st)
		return;

	cur = st->head;
	while (cur) {
		next = cur->next;

		if (cur->sess)
			session_destroy(cur->sess);

		free(cur);
		cur = next;
	}

	st->head = NULL;
}