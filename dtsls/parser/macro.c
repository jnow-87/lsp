/**
 * Copyright (C) 2026 Jan Nowotsch
 * Author Jan Nowotsch	<jan.nowotsch@gmail.com>
 *
 * Released under the terms of the GNU GPL v2.0
 */


#include <stdbool.h>
#include <ctype.h>
#include <dtsls/parser/devtree.tab.h>
#include <dtsls/macro.h>
#include <dtsls/symtab.h>
#include <utils/log.h>
#include <utils/string.h>
#include <utils/vector.h>


/* macros */
#define ISIDFRCHAR(c) (isalnum(c) || ((c) == '_'))


/* local/static prototypes */
static int match_arg(vector_t *args, char const *name, size_t n, size_t *idx);
static bool is_preproc_concat(char const *s, size_t n);


/* static variables */
static struct{
	char const *name;
	vector_t args;
	string_t text;
	file_t *file;
	macro_t *src;
} macro = {
	.name = NULL,
	.args = VECTOR_INITIALISER(sizeof(char*)),
	.text = STRING_INITIALISER(),
	.file = NULL,
	.src = NULL,
};


/* global functions */
void macro_free(){
	strreset(&macro.text);
	vector_reset(&macro.args);
}

macro_status_t macro_check(char const *name){
	if(macro.file == NULL)
		return MACRO_ERROR;

	macro.src = symtab_macro(macro.file, name);

	if(macro.src == NULL)
		return MACRO_NONE;

	if(macro.src->args.size == 0){
		devtreeunputs(macro.src->text);

		return MACRO_EXPANDED;
	}

	macro.name = strcache(name);
	strclear(&macro.text);
	vector_clear(&macro.args);

	return MACRO_REQ_ARGS;
}

int macro_arg_val(char const *val){
	val = strcache(val);

	if(val == NULL)
		return -1;

	return vector_add(&macro.args, &val);
}

void macro_file(file_t *file){
	macro.file = file;
}

macro_status_t macro_instantiate(){
	string_t *text = &macro.text;
	macro_t *src = macro.src;
	size_t s = 0,
		   e = 0;
	size_t i;
	char const **arg;


	if(macro.args.size != src->args.size){
		ERROR("macro %s: mismatching number of arguments", macro.name);

		return MACRO_ERROR;
	}

	while(src->text[e] != 0){
		s = e;

		/* find identifier */
		while(ISIDFRCHAR(src->text[e]))
			e++;

		/* handle identifier */
		if(match_arg(&src->args, src->text + s, e - s, &i) == 0){
			arg = vector_get(&macro.args, i);

			if(stradd(text, *arg) != 0)
				return MACRO_ERROR;
		}
		else{
			if(strnadd(text, src->text + s, e - s) != 0)
				return MACRO_ERROR;
		}

		/* copy non-identifier characters */
		s = e;

		while(!ISIDFRCHAR(src->text[e]) && src->text[e] != 0)
			e++;

		if(!is_preproc_concat(src->text + s, e - s) && strnadd(text, src->text + s, e - s) != 0)
			return MACRO_ERROR;
	}

	devtreeunputs(text->buf);

	return MACRO_EXPANDED;
}


/* local functions */
static int match_arg(vector_t *args, char const *name, size_t n, size_t *idx){
	char const **arg;


	*idx = 0;

	vector_for_each(args, arg){
		if(n == strlen(*arg) && strncmp(name, *arg, n) == 0)
			return 0;

		(*idx)++;
	}

	return -1;
}

static bool is_preproc_concat(char const *s, size_t n){
	size_t i = 0;


	while(i < n && isspace(s[i])) i++;

	if(n - i < 2 || strncmp(s + i, "##", 2) != 0)
		return false;

	i += 2;

	while(i < n && isspace(s[i])) i++;

	return (i == n);
}
