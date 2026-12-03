#include "src/dlist.h"

#include <assert.h>
#include <stdbool.h>
#include <stddef.h>

bool debuglog = false;

typedef struct {
	int key;
	int seq;
} item_t;

static int
cmp_items(dlist *a, dlist *b, void *data) {
	int dir = data ? *(const int *)data : 1;
	const item_t *ia = (const item_t *)a->data;
	const item_t *ib = (const item_t *)b->data;
	if (ia->key < ib->key)
		return -dir;
	if (ia->key > ib->key)
		return dir;
	return 0;
}

static void
assert_valid_list(dlist *head, size_t expected_len) {
	if (expected_len == 0) {
		assert(head == NULL);
		return;
	}
	assert(head != NULL);
	assert(head->prev == NULL);

	size_t count = 0;
	dlist *prev = NULL;
	for (dlist *cur = head; cur; cur = cur->next) {
		assert(cur->prev == prev);
		prev = cur;
		count++;
	}
	assert(count == expected_len);
	assert(dlist_last(head) == prev);
	assert(dlist_first(prev) == head);
}

static void
test_edge_cases(void) {
	assert(dlist_sort(NULL, cmp_items, NULL) == NULL);

	item_t single = { .key = 42, .seq = 0 };
	dlist *l = dlist_add(NULL, &single);
	dlist *sorted = dlist_sort(l, cmp_items, NULL);
	assert_valid_list(sorted, 1);
	assert(sorted->data == &single);
	assert(dlist_sort(sorted, NULL, NULL) == sorted);
	dlist_free(sorted);
}

static void
test_stability_and_non_head_input(void) {
	item_t items[] = {
		{ 3, 0 }, { 1, 1 }, { 2, 2 }, { 1, 3 },
		{ 3, 4 }, { 0, 5 }, { 2, 6 }, { 1, 7 },
		{ 3, 8 },
	};
	const size_t n = sizeof(items) / sizeof(items[0]);

	dlist *tail = NULL;
	for (size_t i = 0; i < n; i++)
		tail = dlist_add(tail, &items[i]);

	/* Pass tail directly (mirrors dlist_dup() returning the tail node). */
	dlist *head = dlist_sort(tail, cmp_items, NULL);
	assert_valid_list(head, n);

	const item_t *prev = NULL;
	for (dlist *cur = head; cur; cur = cur->next) {
		const item_t *it = (const item_t *)cur->data;
		if (prev) {
			assert(prev->key <= it->key);
			if (prev->key == it->key)
				assert(prev->seq < it->seq);
		}
		prev = it;
	}

	/* Sort descending from a middle node, checking stability again. */
	int desc = -1;
	dlist *mid = dlist_nth(head, 4);
	assert(mid != NULL);
	head = dlist_sort(mid, cmp_items, &desc);
	assert_valid_list(head, n);

	prev = NULL;
	for (dlist *cur = head; cur; cur = cur->next) {
		const item_t *it = (const item_t *)cur->data;
		if (prev) {
			assert(prev->key >= it->key);
			if (prev->key == it->key)
				assert(prev->seq < it->seq);
		}
		prev = it;
	}

	dlist_free(head);
}

static void
test_various_lengths(void) {
	item_t pool[64];
	for (size_t n = 2; n <= 64; n++) {
		dlist *l = NULL;
		for (size_t i = 0; i < n; i++) {
			pool[i].key = (int)(((n - i) * 7u + i * 3u) % 11u);
			pool[i].seq = (int)i;
			l = dlist_add(l, &pool[i]);
		}
		dlist *head = dlist_sort(l, cmp_items, NULL);
		assert_valid_list(head, n);

		const item_t *prev = NULL;
		for (dlist *cur = head; cur; cur = cur->next) {
			const item_t *it = (const item_t *)cur->data;
			if (prev) {
				assert(prev->key <= it->key);
				if (prev->key == it->key)
					assert(prev->seq < it->seq);
			}
			prev = it;
		}
		dlist_free(head);
	}
}

int
main(void) {
	test_edge_cases();
	test_stability_and_non_head_input();
	test_various_lengths();
	return 0;
}
