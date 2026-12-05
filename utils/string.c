/**
 * Copyright (C) 2024 Jan Nowotsch
 * Author Jan Nowotsch	<jan.nowotsch@gmail.com>
 *
 * Released under the terms of the GNU GPL v2.0
 */



#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <utils/map.h>


/* local/static prototypes */
static int kvalloc(void const **key, void **value);
static void kvfree(void *key, void *value);


/* static variables */
static map_t cache = MAP_INITIALISER(map_hash_str, map_kmatch_str, kvalloc, kvfree);


/* global functions */
char *stralloc(char const *s){
	size_t n = strlen(s);
	char *x;


	x = malloc(n + 1);

	if(x != NULL)
		strcpy(x, s);

	return x;
}

char *strcache(char const *s){
	return map_add(&cache, s, (void*)s);
}

int strmatch(char const *s, FILE *fp){
	size_t len = strlen(s);
	char c;


	for(size_t i=0; i<len; i++){
		if(fread(&c, 1, 1, fp) != 1)
			return -1; // stream error

		if(c != s[i])
			return 1; // indicate retry
	}

	return 0; // success
}

void str_cache_reset(){
	map_reset(&cache);
}


/* local functions */
static int kvalloc(void const **key, void **val){
	*key = strdup(*key);
	*val = (void*)*key;

	return (*key != NULL) ? 0 : -1;
}

static void kvfree(void *key, void *val){
	free(key);
}
