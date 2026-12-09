/**
 * Copyright (C) 2024 Jan Nowotsch
 * Author Jan Nowotsch	<jan.nowotsch@gmail.com>
 *
 * Released under the terms of the GNU GPL v2.0
 */



#ifndef STRUTILS_H
#define STRUTILS_H


#include <stdio.h>
#include <utils/vector.h>


/* macros */
#define STRING_INITIALISER() (string_t){ \
	.buf = NULL, \
	.capacity = 0, \
	.size = 0, \
}


/* types */
typedef struct{
	char *buf;
	size_t capacity,
		   size;
} string_t;


/* prototypes */
char *stralloc(char const *s);
char *strvalloc(vector_t *v);
char *strcache(char const *s);
int strmatch(char const *s, FILE *fp);

void strreset(string_t *s);
void strclear(string_t *s);
int stradd(string_t *s, char const *v);
int strnadd(string_t *s, char const *v, size_t n);

void str_cache_reset();


#endif // STRUTILS_H
