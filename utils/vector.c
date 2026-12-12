/**
 * Copyright (C) 2019 Jan Nowotsch
 * Author Jan Nowotsch	<jan.nowotsch@gmail.com>
 *
 * Released under the terms of the GNU GPL v2.0
 */



#include <stdlib.h>
#include <string.h>
#include <utils/vector.h>


/* macros */
#define CAPA_INC	8


/* global functions */
int vector_init(vector_t *v, size_t dt_size, size_t capa){
	v->buf = malloc(dt_size * capa);

	if(v->buf == NULL)
		return -1;

	v->capacity = capa;
	v->size = 0;
	v->dt_size = dt_size;

	return 0;
}

void vector_reset(vector_t *v){
	if(v->capacity == 0)
		return;

	free(v->buf);
	*v = VECTOR_INITIALISER(v->dt_size);
}

void vector_clear(vector_t *v){
	v->size = 0;
}

int vector_add(vector_t *v, void *buf){
	void *t;


	if(v->size >= v->capacity){
		t = malloc((v->capacity + CAPA_INC) * v->dt_size);

		if(t == NULL)
			return -1;

		memcpy(t, v->buf, v->size * v->dt_size);
		free(v->buf);

		v->capacity += CAPA_INC;
		v->buf = t;
	}

	memcpy(v->buf + v->size * v->dt_size, buf, v->dt_size);
	v->size++;

	return 0;
}

void vector_rm(vector_t *v, size_t idx){
	if(idx >= v->size)
		return;

	memcpy(v->buf + idx * v->dt_size, v->buf + (idx + 1) * v->dt_size, (v->size - idx - 1) * v->dt_size);
	v->size--;
}

void *vector_get(vector_t *v, size_t idx){
	if(idx >= v->size)
		return NULL;

	return v->buf + idx * v->dt_size;
}

size_t vector_index(vector_t *v, void *el){
	size_t i = (el - v->buf) / v->dt_size;


	return (i > v->size) ? v->size : i;
}
