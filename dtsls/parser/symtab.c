/**
 * Copyright (C) 2024 Jan Nowotsch
 * Author Jan Nowotsch	<jan.nowotsch@gmail.com>
 *
 * Released under the terms of the GNU GPL v2.0
 */


#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <fcntl.h>
#include <libgen.h>
#include <limits.h>
#include <string.h>
#include <unistd.h>
#include <dtsls/config.h>
#include <dtsls/parser/parser.tab.h>
#include <dtsls/symtab.h>
#include <utils/file.h>
#include <utils/list.h>
#include <utils/log.h>
#include <utils/string.h>
#include <utils/vector.h>


/* macros */
#define offsetof(type, member)		((size_t)(&(((type*)(0))->member)))


/* static variables */
static list_t *files = NULL,
			  *staged_files = NULL;


/* local/static prototypes */
static file_t *file_realloc(file_t *file, char const *uri, char const *text, file_t *parent);
static void file_reset(file_t *file);
static void file_free(file_t *file);
static char const *file_resolve(char const *name, size_t name_len, file_t *parent);

static void type_free(type_t *type);
static void node_free(node_t *node);

static void *search(file_t *file, list_t *list, char const *name, size_t offset, void *(*cb)(file_t *, char const *));
static void *search_type(file_t *file, char const *name);
static void *search_node(file_t *file, char const *name);

static char const *fmt_signature(vector_t *attrs, bool no_defaults);
static size_t sig_count(vector_t *attrs, bool no_defaults);
static char const *sig_fmt(vector_t *attr, size_t sig_len, bool no_defaults);


/* global functions */
int symtab_update(char const *file_name, char const *text){
	if(symtab_file_stage(file_name, NULL, text) != 0)
		return -1;

	while(staged_files){
		VERBOSE("parse file %s", ((file_t*)staged_files->payload)->path);

		devtreeparse(staged_files->payload);
		list_rm(&staged_files, staged_files->payload);
	}

	return 0;
}

void symtab_free(){
	file_t *file;


	list_for_each(files, file)
		file_free(file);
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
		return devtree_parser_error("resolving file \"%s\" failed", name);

	file = symtab_file_lookup(uri);

	// do not stage files that haven't been modified
	if(file != NULL && (text == NULL || (strcmp(file->text, text) == 0)))
		return (parent != NULL) ? list_add(&parent->header, file) : 0;

	file = file_realloc(file, uri, text, parent);

	if(file == NULL)
		return ERROR("staging file \"%s\"", uri);

	VERBOSE("stage file %s", uri);

	return list_add(&staged_files, file);
}

file_t *symtab_file_lookup(char const *uri){
	file_t *file;


	list_for_each(files, file){
		if(strcmp(file->uri, uri) == 0)
			return file;
	}

	return NULL;
}

int symtab_type_add(char const *name, vector_t *attrs, file_t *file, size_t line, size_t column){
	type_t *type;


	type = malloc(sizeof(type_t));

	if(type == NULL)
		goto err_0;

	type->name = name;
	type->attrs = *attrs;
	type->file = file;
	type->line = line;
	type->column = column;
	type->signature = fmt_signature(attrs, false);
	type->signature_no_defaults = fmt_signature(attrs, true);

	if(type->signature == NULL || type->signature_no_defaults == NULL)
		goto err_1;

	if(list_add(&file->types, type) != 0)
		goto err_1;

	VERBOSE(
		"type: name=%s, line=%zu, column=%zu\n"
		"  signature: %s\n"
		"  signature-no-defaults: %s"
		, type->name, type->line, type->column
		, type->signature
		, type->signature_no_defaults
	);

	return 0;


err_1:
	type_free(type);

err_0:
	return devtree_parser_error("type allocation failed");
}

int symtab_type_attr_add(vector_t *attrs, char const *name, char const *type, char const *value){
	type_attr_t attr;


	attr.name = name;
	attr.type = type;
	attr.value = value;

	if(vector_add(attrs, &attr) != 0)
		goto err;

	VERBOSE("attr: name=%s, type=%s", name, type);

	return 0;


err:
	return devtree_parser_error("attribute allocation failed");
}

int symtab_node_add(char const *name, char const *type, file_t *file, size_t line, size_t column){
	node_t *node;


	node = malloc(sizeof(node_t));

	if(node == NULL)
		goto err_0;

	node->name = name;
	node->type = type;
	node->file = file;
	node->column = column;
	node->line = line;

	if(node->name == NULL || node->type == NULL)
		goto err_1;

	if(list_add(&file->nodes, node) != 0)
		goto err_1;

	VERBOSE("node: name=%s, type=%s, line=%zu, column=%zu", node->name, node->type, node->line, node->column);

	return 0;


err_1:
	node_free(node);

err_0:
	return devtree_parser_error("node allocation failed");
}

type_t *symtab_type(file_t *file, char const *name){
	return search_type(file, name);
}

node_t *symtab_node(file_t *file, char const *name){
	return search_node(file, name);
}


/* local functions */
static file_t *file_realloc(file_t *file, char const *uri, char const *text, file_t *parent){
	if(file == NULL)
		file = calloc(1, sizeof(file_t));

	if(file == NULL)
		goto err_0;

	file_reset(file);

	// only allocate uri when not reusing the file object
	if(file->uri == NULL)
		file->uri = strcache(uri);

	if(file->uri == NULL)
		goto err_1;

	file->path = file->uri + 7;
	file->text = (text != NULL) ? stralloc(text) : file_read(file->path);

	if(file->text == NULL)
		goto err_1;

	if(list_add(&files, file) != 0)
		goto err_1;

	if(parent != NULL && list_add(&parent->header, file) != 0)
		goto err_1;

	return file;


err_1:
	file_free(file);

err_0:
	ERROR("file allocation failed \"%s\"", uri);

	return NULL;
}

static void file_reset(file_t *file){
	type_t *type;
	node_t *node;


	list_rm(&files, file);

	list_for_each(file->types, type)
		type_free(type);

	list_for_each(file->nodes, node)
		node_free(node);

	list_free(&file->header);
	list_free(&file->types);
	list_free(&file->nodes);

	free((void*)file->text);
}

static void file_free(file_t *file){
	file_reset(file);
	free(file);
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

static void type_free(type_t *type){
	list_rm(&type->file->types, type);

	vector_reset(&type->attrs);
	free(type);
}

static void node_free(node_t *node){
	list_rm(&node->file->nodes, node);

	free(node);
}

static void *search(file_t *file, list_t *list, char const *name, size_t offset, void *(*cb)(file_t *, char const *)){
	void *obj;
	file_t *hdr;


	list_for_each(list, obj){
		if(strcmp(*((char**)obj) + offset, name) == 0)
			return obj;
	}

	list_for_each(file->header, hdr){
		obj = cb(hdr, name);

		if(obj != NULL)
			return obj;
	}

	return NULL;
}

static void *search_type(file_t *file, char const *name){
	return search(file, file->types, name, offsetof(type_t, name), search_type);
}

static void *search_node(file_t *file, char const *name){
	return search(file, file->nodes, name, offsetof(node_t, name), search_node);
}

static char const *fmt_signature(vector_t *attrs, bool no_defaults){
	return sig_fmt(attrs, sig_count(attrs, no_defaults), no_defaults);
}

static size_t sig_count(vector_t *attrs, bool no_defaults){
	size_t len = 2;
	type_attr_t *attr;


	vector_for_each(attrs, attr){
		if(strcmp(attr->name, "compatible") == 0 || (no_defaults && attr->value != NULL))
			continue;

		len += strlen(attr->name);
		len += 1 /* '=' */ + 2;	/* ", " */
		len += (attr->value == NULL) ? strlen(attr->type) + 2 /* "<>" */ : strlen(attr->value);
	}

	return len;
}

static char const *sig_fmt(vector_t *attrs, size_t sig_len, bool no_defaults){
	char sig[sig_len + 1];
	size_t pos;
	type_attr_t *attr;


	sig[0] = '(';
	pos = 1;

	vector_for_each(attrs, attr){
		if(strcmp(attr->name, "compatible") == 0 || (no_defaults && attr->value != NULL))
			continue;

		if(attr->value != NULL)	pos += sprintf(sig + pos, "%s=%s", attr->name, attr->value);
		else					pos += sprintf(sig + pos, "%s=<%s>", attr->name, attr->type);

		pos += sprintf(sig + pos, ", ");
	}

	strcpy(sig + pos - 2, ")");

	return strcache(sig);
}
