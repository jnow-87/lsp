/**
 * Copyright (C) 2026 Jan Nowotsch
 * Author Jan Nowotsch	<jan.nowotsch@gmail.com>
 *
 * Released under the terms of the GNU GPL v2.0
 */



#ifndef MAP_H
#define MAP_H


#include <stddef.h>
#include <utils/vector.h>


/* macros */
#define MAP_INITIALISER(hash_cb, key_match_cb, kv_alloc_cb, kv_free_cb) (map_t){ \
	.capacity = 0, \
	.size = 0, \
	.table = NULL, \
	.hash = hash_cb, \
	.kmatch = key_match_cb, \
	.kvalloc = kv_alloc_cb, \
	.kvfree = (((kv_free_cb) == NULL) ? map_kvfree_nop : (kv_free_cb)), \
}

#define map_for_each(map, el) \
	for(map_iter_t _it={}; (el=map_iter(map, &_it))!=NULL;)


/* types */
typedef struct{
	size_t table_idx,
		   vector_idx;
} map_iter_t;

typedef struct{
	size_t capacity,
		   size;

	vector_t **table;

	size_t (*hash)(void const *key);
	int (*kmatch)(void const *key0, void const *key1);
	int (*kvalloc)(void const **key, void **value);
	void (*kvfree)(void *key, void *value);
} map_t;


/* prototypes */
void map_reset(map_t *map);
void map_clear(map_t *map);

void *map_add(map_t *map, void const *key, void *value);
void map_rm(map_t *map, void const *key);
void *map_lookup(map_t *map, void const *key);

void *map_iter(map_t *map, map_iter_t *iter);

size_t map_hash_str(void const *key);
int map_kmatch_str(void const *key0, void const *key1);

int map_alloc_dup(void **src, size_t n);
void map_kvfree_nop(void *key, void *value);


#endif // MAP_H
