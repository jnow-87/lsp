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
#include <utils/string.h>
#include <utils/vector.h>


/* macros */
#define CAPA_INC(sz, inc)		((sz + inc) * 2)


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

char *strvalloc(vector_t *v){
	size_t n = 0;
	char *s;
	char **e;


	vector_for_each(v, e)
		n += strlen(*e);

	s = malloc((n + 1) * sizeof(char));

	if(s == NULL)
		return NULL;

	n = 0;

	vector_for_each(v, e){
		strcpy(s + n, *e);
		n += strlen(*e);
	}

	s[n] = 0;

	return s;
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

void strreset(string_t *s){
	free(s->buf);
	*s = STRING_INITIALISER();
}

void strclear(string_t *s){
	s->size = 0;
}

int stradd(string_t *s, char const *v){
	return strnadd(s, v, strlen(v));
}

int strnadd(string_t *s, char const *v, size_t n){
	char *b;


	if(n == 0)
		return 0;

	if(s->size + n + 1 > s->capacity){
		b = realloc(s->buf, CAPA_INC(s->capacity, n));

		if(b == NULL)
			return -1;

		s->capacity = CAPA_INC(s->capacity, n);
		s->buf = b;
	}

	strncpy(s->buf + s->size, v, n);
	s->size += n;
	s->buf[s->size] = 0;

	return 0;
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
