/**
 * Copyright (C) 2024 Jan Nowotsch
 * Author Jan Nowotsch	<jan.nowotsch@gmail.com>
 *
 * Released under the terms of the GNU GPL v2.0
 */



#include <string.h>
#include <dtsls/symtab.h>
#include <utils/file.h>
#include <utils/log.h>
#include <utils/map.h>
#include <utils/vector.h>
#include <lsp.h>


/* local/static prototypes */
static void *doc_update(char const *path, char const *text);
static void *definition(char const *uri, size_t line, size_t column);
static void *symbols(char const *uri);
static void *completion(char const *uri, size_t line, size_t column);

static void *complete_symbols(file_t *file, size_t file_idx, lsp_list_t *items);
static void *complete_members(file_t *file, size_t file_idx, lsp_list_t *items);

static void match_symbol(lsp_list_t *items, char const *name, file_t *file);

static void fmt_definition(lsp_list_t *items, char const *name, file_t *file, size_t line, size_t column);
static void fmt_completion(lsp_list_t *items, char const *label, char const *insert, lsp_completionitem_kind_t kind);
static void fmt_symbol(lsp_list_t *symbols, char const *name, char const *detail, lsp_symbol_kind_t kind, size_t line, size_t column);


/* global functions */
void lsp_init(){
	lsp_ops_t ops;

	ops.doc_open = doc_update;
	ops.doc_changed = doc_update;
	ops.definition = definition;
	ops.completion = completion;
	ops.symbols = symbols;

	lsp_cmds_register(&ops);
}


/* local functions */
static void *doc_update(char const *path, char const *text){
	symtab_update(path, text);

	return NULL;
}

static void *definition(char const *uri, size_t line, size_t column){
	char name[64];
	file_t *file;
	macro_t *macro;
	type_t *type;
	node_t *node;
	lsp_list_t *items;


	file = symtab_file_lookup(uri);

	if(file == NULL)
		return lsp_result_error("file not in symbol table");

	if(file_locate_identifier(file->text, file_offset(file->text, line, column), name, sizeof(name), false) != 0)
		return lsp_list_init();

	items = lsp_list_init();

	macro = symtab_macro(file, name);

	if(macro != NULL)
		fmt_definition(items, name, macro->file, macro->line, macro->column);

	type = symtab_type(file, name);

	if(type != NULL)
		fmt_definition(items, name, type->file, type->line, type->column);

	node = symtab_node(file, name);

	if(node != NULL)
		fmt_definition(items, name, node->file, node->line, node->column);

	return items;
}

static void *symbols(char const *uri){
	file_t *file;
	macro_t *macro;
	type_t *type;
	node_t *node;
	lsp_list_t *items;


	file = symtab_file_lookup(uri);

	if(file == NULL)
		return lsp_result_error("file not in symbol table");

	items = lsp_list_init();

	map_for_each(&file->macros, macro)
		fmt_symbol(items, macro->name, macro->signature, LSP_SYM_KIND_STRING, macro->line, macro->column);

	map_for_each(&file->types, type){
		fmt_symbol(items, type->name, type->signature_no_defaults, LSP_SYM_KIND_FUNCTION, type->line, type->column);

		if(type->signature_no_defaults != type->signature)
			fmt_symbol(items, type->name, type->signature, LSP_SYM_KIND_FUNCTION, type->line, type->column);
	}

	map_for_each(&file->nodes, node)
		fmt_symbol(items, node->name, node->type, LSP_SYM_KIND_VARIABLE, node->line, node->column);

	return items;
}

static void *completion(char const *uri, size_t line, size_t column){
	size_t file_idx;
	file_t *file;
	lsp_list_t *items;


	file = symtab_file_lookup(uri);

	if(file == NULL)
		return lsp_result_error("file not in symbol table");

	items = lsp_list_init();
	file_idx = file_offset(file->text, line, column) - 1;
	file_idx = file_line_match(file->text, file_idx, '.', true);

	return (file->text[file_idx] == '.') ? complete_members(file, file_idx, items) : complete_symbols(file, file_idx, items);
}

static void *complete_symbols(file_t *file, size_t file_idx, lsp_list_t *items){
	char name[64];
	file_t **hdr;


	if(file_locate_identifier(file->text, file_idx, name, sizeof(name), true) != 0)
		return items;

	match_symbol(items, name, file);

	vector_for_each(&file->header, hdr)
		match_symbol(items, name, *hdr);

	return items;
}

static void *complete_members(file_t *file, size_t file_idx, lsp_list_t *items){
	char name[64];
	node_t *node;
	type_t *type;
	type_attr_t *attr;


	if(file_locate_identifier(file->text, file_idx - 1, name, sizeof(name), true) != 0)
		return items;

	node = symtab_node(file, name);

	if(node == NULL)
		return items;

	type = symtab_type(file, node->type);

	if(type == NULL)
		return items;

	vector_for_each(&type->attrs, attr)
		fmt_completion(items, attr->type, attr->name, LSP_COMPL_KIND_FIELD);

	return items;
}

static void match_symbol(lsp_list_t *items, char const *name, file_t *file){
	size_t name_len = strlen(name);
	macro_t *macro;
	type_t *type;
	node_t *node;


	map_for_each(&file->macros, macro){
		if(strncmp(macro->name, name, name_len) == 0)
			fmt_completion(items, macro->signature, macro->name, LSP_SYM_KIND_STRING);
	}

	map_for_each(&file->types, type){
		if(strncmp(type->name, name, name_len) == 0){
			fmt_completion(items, type->signature_no_defaults, type->name, LSP_COMPL_KIND_FUNCTION);

			if(type->signature_no_defaults != type->signature)
				fmt_completion(items, type->signature, type->name, LSP_COMPL_KIND_FUNCTION);
		}
	}

	map_for_each(&file->nodes, node){
		if(strncmp(node->name, name, name_len) == 0)
			fmt_completion(items, node->type, node->name, LSP_COMPL_KIND_VARIABLE);
	}
}

static void fmt_definition(lsp_list_t *items, char const *name, file_t *file, size_t line, size_t column){
	lsp_dict_t *item;


	item = lsp_dict_init();
	lsp_dict_add_string(item, "uri", file->uri);
	lsp_dict_add_dict(item, "range", lsp_fmt_range(line, column));

	lsp_list_add(items, item);
}

static void fmt_completion(lsp_list_t *items, char const *label, char const *insert, lsp_completionitem_kind_t kind){
	lsp_dict_t *item;


	item = lsp_dict_init();
	lsp_dict_add_string(item, "label", label);
	lsp_dict_add_string(item, "insertText", insert);
	lsp_dict_add_int(item, "kind", kind);

	lsp_list_add(items, item);
}

static void fmt_symbol(lsp_list_t *symbols, char const *name, char const *detail, lsp_symbol_kind_t kind, size_t line, size_t column){
	lsp_dict_t *item;


	item = lsp_dict_init();
	lsp_dict_add_string(item, "name", name);
	lsp_dict_add_string(item, "detail", detail);
	lsp_dict_add_int(item, "kind", kind);
	lsp_dict_add_dict(item, "range", lsp_fmt_range(line, column));
	lsp_dict_add_dict(item, "selectionRange", lsp_fmt_range(line, column));

	lsp_list_add(symbols, item);
}
