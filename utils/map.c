/**
 * Copyright (C) 2026 Jan Nowotsch
 * Author Jan Nowotsch	<jan.nowotsch@gmail.com>
 *
 * Released under the terms of the GNU GPL v2.0
 */



#include <stddef.h>
#include <stdlib.h>
#include <utils/list.h>
#include <utils/map.h>
#include <utils/math.h>


/* macros */
#define OVERLOADED(size, capa)	((size) >= ((8 * (capa)) / 9))
#define HASH(map, key)			((map)->hash(key) % (map)->capacity)


/* local/static prototypes */
static int add(map_t *map, map_entry_t *e);
static int rehash(map_t *map);


/* global functions */
void map_reset(map_t *map){
	map_entry_t *e;


	for(size_t i=0; i<map->capacity; i++){
		list_for_each(map->table[i], e){
			map->kvfree(e->key, e->value);
			free(e);
		}

		list_free(&map->table[i]);
	}

	free(map->table);
	*map = MAP_INITIALISER(map->hash, map->kmatch, map->kvalloc, map->kvfree);
}

void *map_add(map_t *map, void *key, void *value){
	void *v;
	map_entry_t *e;


	if(OVERLOADED(map->size + 1, map->capacity)){
		if(rehash(map) != 0)
			goto err_0;
	}

	v = map_lookup(map, key);

	if(v != NULL)
		return v;

	e = malloc(sizeof(map_entry_t));

	if(e == NULL)
		goto err_0;

	e->key = key;
	e->value = value;

	if(map->kvalloc(&e->key, &e->value) != 0)
		goto err_1;

	if(add(map, e) != 0)
		goto err_2;

	return e->value;


err_2:
	map->kvfree(e->key, e->value);

err_1:
	free(e);

err_0:
	return NULL;
}

void *map_lookup(map_t *map, void *key){
	size_t i = HASH(map, key);
	map_entry_t *e;


	list_for_each(map->table[i], e){
		if(map->kmatch(key, e->key) == 0)
			return e->value;
	}

	return NULL;
}


/* local functions */
static int add(map_t *map, map_entry_t *e){
	size_t i = HASH(map, e->key);


	if(list_add(&map->table[i], e) != 0)
		return -1;

	map->size++;

	return 0;
}

static int rehash(map_t *map){
	map_t old = *map;
	map_entry_t *e;


	while(OVERLOADED(map->size + 1, map->capacity))
		map->capacity = prime_next(MAX(map->capacity, (size_t)7));

	map->table = calloc(map->capacity, sizeof(list_t*));

	if(map->table == NULL)
		goto err_0;

	map->size = 0;

	for(size_t i=0; i<old.capacity; i++){
		list_for_each(old.table[i], e){
			if(add(map, e) != 0)
				goto err_1;
		}
	}

	for(size_t i=0; i<old.capacity; i++)
		list_free(&old.table[i]);

	free(old.table);

	return 0;


err_1:
	for(size_t i=0; i<map->capacity; i++)
		list_free(&map->table[i]);

	free(map->table);

err_0:
	map->capacity = old.capacity;
	map->table = old.table;

	return -1;
}
