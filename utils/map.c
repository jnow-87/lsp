/**
 * Copyright (C) 2026 Jan Nowotsch
 * Author Jan Nowotsch	<jan.nowotsch@gmail.com>
 *
 * Released under the terms of the GNU GPL v2.0
 */



#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <utils/vector.h>
#include <utils/map.h>
#include <utils/math.h>


/* macros */
#define OVERLOADED(size, capa)	((size) >= ((8 * (capa)) / 9))
#define HASH(map, key)			((map)->hash(key) % (map)->capacity)


/* types */
typedef struct{
	void const *key;
	void *value;
} map_entry_t;


/* local/static prototypes */
static int add(map_t *map, map_entry_t *e);
static int rehash(map_t *map);
static map_entry_t *lookup(map_t *map, void const *key, size_t *table_idx);
static void cleanup(map_t *map, bool free_map, bool free_payload);


/* global functions */
void map_reset(map_t *map){
	cleanup(map, true, true);
	*map = MAP_INITIALISER(map->hash, map->kmatch, map->kvalloc, map->kvfree);
}

void map_clear(map_t *map){
	cleanup(map, false, true);
	map->size = 0;
}

void *map_add(map_t *map, void const *key, void *value){
	void *v;
	map_entry_t e;


	if(OVERLOADED(map->size + 1, map->capacity)){
		if(rehash(map) != 0)
			goto err_0;
	}

	v = map_lookup(map, key);

	if(v != NULL)
		return v;

	e.key = key;
	e.value = value;

	if(map->kvalloc != NULL && map->kvalloc(&e.key, &e.value) != 0)
		goto err_0;

	if(add(map, &e) != 0)
		goto err_1;

	return e.value;


err_1:
	map->kvfree((void*)e.key, e.value);

err_0:
	return NULL;
}

void map_rm(map_t *map, void const *key){
	size_t i;
	map_entry_t *e;


	e = lookup(map, key, &i);

	if(e != NULL){
		map->kvfree((void*)e->key, e->value);
		vector_rm(map->table[i], vector_index(map->table[i], e));
		map->size--;
	}
}

void *map_lookup(map_t *map, void const *key){
	map_entry_t *e = lookup(map, key, &(size_t){});


	return (e != NULL) ? e->value : NULL;
}

void *map_iter(map_t *map, map_iter_t *iter){
	vector_t *v;


	if(map->capacity == 0)
		return NULL;

	/* try accessing the element pointed to by iter */
	v = map->table[iter->table_idx];

	if(v != NULL && iter->vector_idx < v->size){
		iter->vector_idx++;

		return ((map_entry_t*)vector_get(v, iter->vector_idx - 1))->value;
	}

	/* search next valid table entry */
	iter->table_idx++;
	iter->vector_idx = 0;

	for(; iter->table_idx<map->capacity; iter->table_idx++){
		v = map->table[iter->table_idx];

		if(v != NULL && v->size > 0)
			return map_iter(map, iter);
	}

	return NULL;
}

size_t map_hash_str(void const *key){
	size_t h = 0;


	for(char const *s=key; *s!=0; s++)
		h += *s;

	return h;
}

int map_kmatch_str(void const *key0, void const *key1){
	return strcmp(key0, key1);
}

int map_alloc_dup(void **src, size_t n){
	void *x;


	x = malloc(n);

	if(x == NULL)
		return -1;

	memcpy(x, *src, n);
	*src = x;

	return 0;
}

void map_kvfree_nop(void *key, void *value){
}


/* local functions */
static int add(map_t *map, map_entry_t *e){
	size_t i = HASH(map, e->key);


	if(map->table[i] == NULL){
		map->table[i] = malloc(sizeof(vector_t));

		if(map->table[i] == NULL)
			return -1;

		*(map->table[i]) = VECTOR_INITIALISER(sizeof(map_entry_t));
	}

	if(vector_add(map->table[i], e) != 0)
		return -1;

	map->size++;

	return 0;
}

static int rehash(map_t *map){
	map_t old = *map;
	map_entry_t *e;


	while(OVERLOADED(map->size + 1, map->capacity))
		map->capacity = prime_next(MAX(map->capacity, (size_t)7));

	map->table = calloc(map->capacity, sizeof(vector_t*));

	if(map->table == NULL)
		goto err_0;

	map->size = 0;

	for(size_t i=0; i<old.capacity; i++){
		if(old.table[i] == NULL)
			continue;

		vector_for_each(old.table[i], e){
			if(add(map, e) != 0)
				goto err_1;
		}
	}

	cleanup(&old, true, false);

	return 0;


err_1:
	cleanup(map, true, false);

err_0:
	map->capacity = old.capacity;
	map->table = old.table;

	return -1;
}

static map_entry_t *lookup(map_t *map, void const *key, size_t *table_idx){
	size_t i;
	map_entry_t *e;


	if(map->capacity == 0)
		return NULL;

	i = HASH(map, key);

	if(map->table[i] == NULL)
		return NULL;

	*table_idx = i;

	vector_for_each(map->table[i], e){
		if(map->kmatch(key, e->key) == 0)
			return e;
	}

	return NULL;
}

static void cleanup(map_t *map, bool free_map, bool free_payload){
	map_entry_t *e;


	for(size_t i=0; i<map->capacity; i++){
		if(map->table[i] != NULL){
			if(free_payload){
				vector_for_each(map->table[i], e)
					map->kvfree((void*)e->key, e->value);
			}

			if(free_map){
				vector_reset(map->table[i]);
				free(map->table[i]);
			}
			else
				vector_clear(map->table[i]);
		}
	}

	if(free_map)
		free(map->table);
}
