/**
 * Copyright (C) 2026 Jan Nowotsch
 * Author Jan Nowotsch	<jan.nowotsch@gmail.com>
 *
 * Released under the terms of the GNU GPL v2.0
 */



#ifndef DTSLS_MACRO_H
#define DTSLS_MACRO_H


#include <dtsls/symtab.h>


/* types */
typedef enum{
	MACRO_ERROR = -1,
	MACRO_NONE = 0,
	MACRO_REQ_ARGS,
	MACRO_EXPANDED,
} macro_status_t;


/* prototypes */
void macro_free();

macro_status_t macro_check(char const *name);
macro_status_t macro_instantiate();

void macro_file(file_t *file);
int macro_arg_val(char const *val);


#endif // DTSLS_MACRO_H
