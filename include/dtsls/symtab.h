/**
 * Copyright (C) 2024 Jan Nowotsch
 * Author Jan Nowotsch	<jan.nowotsch@gmail.com>
 *
 * Released under the terms of the GNU GPL v2.0
 */



#ifndef DTSLS_SYMTAB_H
#define DTSLS_SYMTAB_H


#include <stdbool.h>
#include <utils/map.h>
#include <utils/vector.h>


/* types */
typedef struct file_t{
	char const *uri,
			   *path,
			   *text;
	bool staged;

	vector_t header;
	map_t macros,
		  types,
		  nodes;
} file_t;

typedef struct{
	char const *name,
			   *text,
			   *signature;
	vector_t args;

	file_t *file;
	size_t line,
		   column;
} macro_t;

typedef struct{
	char const *name,
			   *type,
			   *value;
} type_attr_t;

typedef struct{
	char const *name,
			   *signature,
			   *signature_no_defaults;
	vector_t attrs;

	file_t *file;
	size_t line,
		   column;
} type_t;

typedef struct{
	char const *name,
			   *type;

	file_t *file;
	size_t line,
		   column;
} node_t;


/* prototypes */
int symtab_update(char const *file_name, char const *text);
void symtab_free();

int symtab_file_stage(char const *name, file_t *parent, char const *text);
file_t *symtab_file_lookup(char const *uri);

int symtab_macro_add(char const *name, vector_t *text, vector_t *args, file_t *file, size_t line, size_t column);
int symtab_macro_arg_add(vector_t *args, char const *name);
int symtab_type_add(char const *name, vector_t *attrs, file_t *file, size_t line, size_t column);
int symtab_type_attr_add(vector_t *attrs, char const *name, char const *type, char const *value);
int symtab_node_add(char const *name, char const *type, file_t *file, size_t line, size_t column);

macro_t *symtab_macro(file_t *file, char const *name);
type_t *symtab_type(file_t *file, char const *name);
node_t *symtab_node(file_t *file, char const *name);


#endif // DTSLS_SYMTAB_H
