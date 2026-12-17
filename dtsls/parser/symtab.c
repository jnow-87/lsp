/**
 * Copyright (C) 2024 Jan Nowotsch
 * Author Jan Nowotsch	<jan.nowotsch@gmail.com>
 *
 * Released under the terms of the GNU GPL v2.0
 */


#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <alloca.h>
#include <errno.h>
#include <fcntl.h>
#include <libgen.h>
#include <limits.h>
#include <string.h>
#include <unistd.h>
#include <dtsls/config.h>
#include <dtsls/include.h>
#include <dtsls/parser/devtree.tab.h>
#include <dtsls/symtab.h>
#include <utils/file.h>
#include <utils/log.h>
#include <utils/map.h>
#include <utils/string.h>
#include <utils/vector.h>


/* macros */
#define ERRORLOC(file, line, fmt, ...) \
	"%s:%zu: " fmt, file->path, line, ##__VA_ARGS__


/* local/static prototypes */
static int file_reset(file_t *file, char const *text);
static char const *file_resolve(char const *name, size_t name_len, file_t *parent);

static void *search(file_t *file, size_t map_offset, char const *name);

static char const *fmt_type_signature(vector_t *attrs, bool no_defaults);
static char const *fmt_macro_signature(vector_t *args);

static int file_kvalloc(void const **key, void **val);
static void file_kvfree(void *key, void *val);

static int macro_kvalloc(void const **key, void **val);
static void macro_kvfree(void *key, void *val);

static int type_kvalloc(void const **key, void **val);
static void type_kvfree(void *key, void *val);

static int node_kvalloc(void const **key, void **val);
static void node_kvfree(void *key, void *val);


/* static variables */
static map_t files = MAP_INITIALISER(map_hash_str, map_kmatch_str, file_kvalloc, file_kvfree);
static vector_t staged_files = VECTOR_INITIALISER(sizeof(file_t*));


/* global functions */
int symtab_update(char const *file_name, char const *text){
	file_t **file;


	if(symtab_file_stage(file_name, NULL, text) != 0)
		return -1;

	vector_for_each(&staged_files, file){
		VERBOSE("parse file %s", (*file)->path);

		(*file)->staged = false;
		devtreeparse(*file);
	}

	vector_clear(&staged_files);

	return 0;
}

void symtab_free(){
	vector_reset(&staged_files);
	map_reset(&files);
}

int symtab_file_stage(char const *name, file_t *parent, char const *text){
	size_t name_len = strlen(name);
	char const *uri;
	file_t *file;


	// ignore non-dts files
	if(name_len <= 4 || strncmp(name + name_len - 4, ".dts", 4) != 0)
		return VERBOSE("ignore non-dts file %.*s", (int)name_len, name);

	uri = file_resolve(name, name_len, parent);

	if(uri == NULL)
		return ERROR("resolving file \"%s\"", name);

	file = symtab_file_lookup(uri);

	if(file == NULL)
		file = map_add(&files, uri, &((file_t){ .uri = uri }));

	if(file == NULL)
		goto err;

	if(parent != NULL && vector_add(&parent->header, &file) != 0)
		goto  err;

	// do not stage files that haven't been modified
	if(file->staged || (file->text != NULL && (text == NULL || (strcmp(file->text, text) == 0))))
		return 0;

	if(file_reset(file, text) != 0 || include_parse(file) != 0 || vector_add(&staged_files, &file) != 0)
		goto err;

	VERBOSE("stage file: %s", file->uri);
	file->staged = true;

	return 0;


err:
	return ERROR("staging file \"%s\"", uri);
}

file_t *symtab_file_lookup(char const *uri){
	return map_lookup(&files, uri);
}

int symtab_macro_add(char const *name, vector_t *text, vector_t *args, file_t *file, size_t line, size_t column){
	int r = -1;
	macro_t macro;


	macro.name = name;
	macro.text = (text != NULL) ? strvalloc(text) : NULL;
	macro.signature = (args != NULL) ? fmt_macro_signature(args) : strcache("");
	macro.args = (args != NULL) ? *args : VECTOR_INITIALISER(sizeof(char*));
	macro.file = file;
	macro.line = line;
	macro.column = column;

	if(text != NULL)
		vector_reset(text);

	if(map_lookup(&file->macros, name) != NULL)
		goto_err(err_1, ERRORLOC(file, line, "macro %s already defined", name));

	if(macro.text == NULL || macro.signature == NULL || map_add(&file->macros, name, &macro) == NULL)
		goto_err(err_0, ERRORLOC(file, line, "macro allocation failed"));

	VERBOSE(
		"macro: name=%s, line=%zu, column=%zu\n"
		"  signature: %s\n"
		"  text: %s\n"
		, name, line, column
		, macro.signature
		, macro.text
	);

	return 0;


err_1:
	r = 0;	// treat an error as warning

err_0:
	vector_reset(&macro.args);
	free((void*)macro.text);

	return r;
}

int symtab_macro_arg_add(vector_t *args, char const *name){
	if(vector_add(args, &name) != 0)
		return devtree_parser_error("arg allocation failed");

	return 0;
}

int symtab_type_add(char const *name, vector_t *attrs, file_t *file, size_t line, size_t column){
	type_t type;


	if(map_lookup(&file->types, name) != NULL)
		goto_err(err, ERRORLOC(file, line, "type %s already defined", name));

	type.name = name;
	type.attrs = *attrs;
	type.file = file;
	type.line = line;
	type.column = column;
	type.signature = fmt_type_signature(attrs, false);
	type.signature_no_defaults = fmt_type_signature(attrs, true);

	if(type.signature == NULL || type.signature_no_defaults == NULL || map_add(&file->types, name, &type) == NULL)
		goto_err(err, ERRORLOC(file, line, "type allocation failed", name));

	VERBOSE(
		"type: name=%s, line=%zu, column=%zu\n"
		"  signature: %s\n"
		"  signature-no-defaults: %s"
		, name, line, column
		, type.signature
		, type.signature_no_defaults
	);

	return 0;


err:
	vector_reset(attrs);

	return -1;
}

int symtab_type_attr_add(vector_t *attrs, char const *name, char const *type, char const *value){
	type_attr_t attr;


	attr.name = name;
	attr.type = type;
	attr.value = value;

	if(vector_add(attrs, &attr) != 0)
		return devtree_parser_error("attribute allocation failed");

	VERBOSE("attr: name=%s, type=%s", name, type);

	return 0;
}

int symtab_node_add(char const *name, char const *type, file_t *file, size_t line, size_t column){
	node_t node;


	if(map_lookup(&file->nodes, name) != NULL)
		return ERROR(ERRORLOC(file, line, "node %s already defined", name));

	node.name = name;
	node.type = type;
	node.file = file;
	node.column = column;
	node.line = line;

	if(map_add(&file->nodes, name, &node) == NULL)
		return ERROR(ERRORLOC(file, line, "node allocation failed", name));

	VERBOSE("node: name=%s, type=%s, line=%zu, column=%zu", name, type, line, column);

	return 0;
}

macro_t *symtab_macro(file_t *file, char const *name){
	return search(file, offsetof(file_t, macros), name);
}

type_t *symtab_type(file_t *file, char const *name){
	return search(file, offsetof(file_t, types), name);
}

node_t *symtab_node(file_t *file, char const *name){
	return search(file, offsetof(file_t, nodes), name);
}


/* local functions */
static int file_reset(file_t *file, char const *text){
	vector_clear(&file->header);
	map_clear(&file->macros);
	map_clear(&file->types);
	map_clear(&file->nodes);

	free((void*)file->text);
	file->text = (text != NULL) ? stralloc(text) : file_read(file->path);

	return (file->text == NULL) ? -1 : 0;
}

static char const *file_resolve(char const *name, size_t name_len, file_t *parent){
	static char real[PATH_MAX + 8] = "file://";
	static char path[PATH_MAX + 1];
	int fd = -1;
	char const *dir = NULL;
	char ppath[((parent != NULL) ? strlen(parent->path) : 0) + 1],
		 _name[name_len + 1];


	strcpy(_name, name);

	/* open file */
	if(name[0] != '/'){
		// open file relative to parent
		if(parent != NULL){
			dir = ppath;
			strcpy(ppath, parent->path);
			fd = openat(open(dirname(ppath), O_RDONLY), _name, O_RDONLY);
		}

		// search file in include directories
		for(size_t i=0; fd<0 && i<config.nincludes; i++){
			dir = config.include_dirs[i].path;
			fd = openat(config.include_dirs[i].fd, _name, O_RDONLY);
		}
	}
	else{
		// absolute path
		fd = open(_name, O_RDONLY);
	}

	if(fd < 0)
		return NULL;

	close(fd);

	/* set path */
	if(dir == NULL){
		strncpy(path, _name, sizeof(path) - 1);
		path[sizeof(path) - 1] = 0;
	}
	else
		snprintf(path, sizeof(path), "%s/%s", dir, _name);

	realpath(path, real + 7);

	return real;
}

static void *search(file_t *file, size_t map_offset, char const *name){
	void *obj;
	file_t **hdr;


	obj = map_lookup((map_t*)((char*)file + map_offset), name);

	if(obj != NULL)
		return obj;

	vector_for_each(&file->header, hdr){
		obj = search(*hdr, map_offset, name);

		if(obj != NULL)
			return obj;
	}

	return NULL;
}

static char const *fmt_type_signature(vector_t *attrs, bool no_defaults){
	size_t n = 2;
	char *sig;
	type_attr_t *attr;


	/* determine signature length */
	vector_for_each(attrs, attr){
		if(strcmp(attr->name, "compatible") == 0 || (no_defaults && attr->value != NULL))
			continue;

		n += strlen(attr->name);
		n += 1 /* '=' */ + 2;	/* ", " */
		n += (attr->value == NULL) ? strlen(attr->type) + 2 /* "<>" */ : strlen(attr->value);
	}

	sig = alloca(n + 1);

	/* assemble signature */
	sig[0] = '(';
	n = 1;

	vector_for_each(attrs, attr){
		if(strcmp(attr->name, "compatible") == 0 || (no_defaults && attr->value != NULL))
			continue;

		if(attr->value != NULL)	n += sprintf(sig + n, "%s=%s", attr->name, attr->value);
		else					n += sprintf(sig + n, "%s=<%s>", attr->name, attr->type);

		n += sprintf(sig + n, ", ");
	}

	strcpy(sig + n - 2, ")");

	return strcache(sig);
}

static char const *fmt_macro_signature(vector_t *args){
	size_t n = 2;
	char *sig;
	char **arg;


	/* determine signature length */
	vector_for_each(args, arg)
		n += strlen(*arg) +  2 /* ", " */;

	sig = alloca(n + 1);

	/* assemble signature */
	sig[0] = '(';
	n = 1;

	vector_for_each(args, arg)
		n += sprintf(sig + n, "%s, ", *arg);

	strcpy(sig + n - 2, ")");

	return strcache(sig);
}

static int file_kvalloc(void const **key, void **val){
	char const *uri = (char const*)(*key);
	file_t *file;


	file = calloc(1, sizeof(file_t));

	if(file == NULL)
		goto err_0;

	file->uri = strcache(uri);

	if(file->uri == NULL)
		goto err_1;

	file->text = NULL;
	file->path = file->uri + 7;
	file->staged = false;
	file->header = VECTOR_INITIALISER(sizeof(file_t*));
	file->macros = MAP_INITIALISER(map_hash_str, map_kmatch_str, macro_kvalloc, macro_kvfree);
	file->types = MAP_INITIALISER(map_hash_str, map_kmatch_str, type_kvalloc, type_kvfree);
	file->nodes = MAP_INITIALISER(map_hash_str, map_kmatch_str, node_kvalloc, node_kvfree);

	*key = file->uri;
	*val = file;

	return 0;


err_1:
	free(file);

err_0:
	return ERROR("file allocation failed \"%s\"", *key);
}

static void file_kvfree(void *key, void *val){
	file_t *file = (file_t*)val;


	vector_reset(&file->header);
	map_reset(&file->macros);
	map_reset(&file->types);
	map_reset(&file->nodes);

	free((void*)file->text);
	free(file);
}

static int macro_kvalloc(void const **key, void **val){
	return map_alloc_dup(val, sizeof(macro_t));
}

static void macro_kvfree(void *key, void *val){
	macro_t *macro = (macro_t*)val;


	vector_reset(&macro->args);
	free((void*)macro->text);
	free(macro);
}

static int type_kvalloc(void const **key, void **val){
	return map_alloc_dup(val, sizeof(type_t));
}

static void type_kvfree(void *key, void *val){
	vector_reset(&((type_t*)val)->attrs);
	free(val);
}

static int node_kvalloc(void const **key, void **val){
	return map_alloc_dup(val, sizeof(node_t));
}

static void node_kvfree(void *key, void *val){
	free(val);
}
