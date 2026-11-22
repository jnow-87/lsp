/**
 * Copyright (C) 2026 Jan Nowotsch
 * Author Jan Nowotsch	<jan.nowotsch@gmail.com>
 *
 * Released under the terms of the GNU GPL v2.0
 */



#include <stdbool.h>
#include <fcntl.h>
#include <unistd.h>
#include <utils/string.h>
#include <dtsls/config.h>
#include <dtsls/symtab.h>
#include <test.h>


/* macros */
#define TEST_DATA_DIR			TEST_SRC_TREE "/dtsls/"
#define FILE_URI(file)			"file://" TEST_DATA_DIR file

#define ATTR(_name, _type, _value) \
	(type_attr_t){ \
		.name = _name, \
		.type = _type, \
		.value = _value, \
	}

#define STREQ(s0, s1)	((s0) == (s1) || strcmp(s0, s1) == 0)


/* local/static prototypes */
static int reset();

static int cmp_type(type_t *type, size_t line, size_t column, size_t n, type_attr_t *attrs);
static int cmp_node(node_t *node, char const *type, size_t line, size_t column);


/* global variables */
config_t config = {
	.cwd = { .path = NULL, .fd = -1},
	.include_dirs = (dir_t[]){
		(dir_t){ .path = TEST_DATA_DIR, .fd = -1 },
	},
	.nincludes = 1,
	.log_file = NULL,
	.verbose = false,
};


/* local functions */
TEST(dtsls_parser_reset){
	int r = 0;


	ASSERT_INT_EQ(reset(), 0)

	r |= TEST_INT_EQ(symtab_update("simple.dts", NULL), 0);
	r |= TEST_PTR_NEQ(symtab_file_lookup(FILE_URI("simple.dts")), NULL);

	// clear symtab
	ASSERT_INT_EQ(reset(), 0)
	r |= TEST_PTR_EQ(symtab_file_lookup(FILE_URI("simple.dts")), NULL);

	r |= TEST_INT_EQ(reset(), 0);

	return -r;
}

TEST(dtsls_parser_single){
	int r = 0;
	file_t *file;
	type_t *type;


	ASSERT_INT_EQ(reset(), 0)

	r |= TEST_INT_EQ(symtab_update("simple.dts", NULL), 0);

	ASSERT_PTR_NEQ((file = symtab_file_lookup(FILE_URI("simple.dts"))), NULL);

	r |= TEST_PTR_NEQ((type = symtab_type(file, "simple_t")), NULL);
	r |= cmp_type(type, 10, 1, 2, (type_attr_t[]){
		ATTR("ptr", "addr", NULL),
		ATTR("arr", "int32[2]", NULL) }
	);

	r |= TEST_INT_EQ(reset(), 0);

	return -r;
}

TEST(dtsls_parser_include){
	int r = 0;
	file_t *file;
	node_t *node;


	ASSERT_INT_EQ(reset(), 0)

	r |= TEST_INT_EQ(symtab_update("nodes.dts", NULL), 0);

	ASSERT_PTR_NEQ((file = symtab_file_lookup(FILE_URI("nodes.dts"))), NULL);

	r |= TEST_PTR_NEQ(symtab_file_lookup(FILE_URI("simple.dts")), NULL);
	r |= TEST_PTR_NEQ(symtab_file_lookup(FILE_URI("defaults.dts")), NULL);
	r |= TEST_PTR_NEQ(symtab_type(file, "simple_t"), NULL);
	r |= TEST_PTR_NEQ(symtab_type(file, "defaults_t"), NULL);

	r |= TEST_PTR_NEQ((node = symtab_node(file, "a")), NULL);
	r |= TEST_INT_EQ(cmp_node(node, "simple_t", 14, 1), 0);

	r |= TEST_PTR_NEQ((node = symtab_node(file, "b")), NULL);
	r |= TEST_INT_EQ(cmp_node(node, "defaults_t", 15, 1), 0);

	r |= TEST_INT_EQ(reset(), 0);

	return -r;
}

static int reset(){
	dir_t *dir;


	symtab_free();
	str_cache_reset();

	for(size_t i=0; i<config.nincludes; i++){
		dir = config.include_dirs + i;

		if(dir->fd < 0)
			dir->fd = open(dir->path, O_RDONLY);

		if(dir->fd < 0)
			return -1;
	}

	return 0;
}

static int cmp_type(type_t *type, size_t line, size_t column, size_t n, type_attr_t *attrs){
	int r = 0;
	bool match;
	type_attr_t *a,
				*e;


	if(type == NULL)
		return -1;

	r |= TEST_INT_EQ(type->attrs.size, n);
	r |= TEST_INT_EQ(type->line, line);
	r |= TEST_INT_EQ(type->column, column);

	for(size_t i=0; i<n; i++){
		match = false;
		e = attrs + i;
		TEST_LOG("attr: name=%s, type=%s, value=%s\n", e->name, e->type, e->value);

		vector_for_each(&type->attrs, a){
			match = STREQ(a->name, e->name) && STREQ(a->type, e->type) && STREQ(a->value, e->value);

			if(match)
				break;
		}

		r |= TEST_INT_EQ(match, true);
	}

	return -r;
}

static int cmp_node(node_t *node, char const *type, size_t line, size_t column){
	int r = 0;


	if(node == NULL)
		return -1;

	r |= TEST_STR_EQ(node->type, type);
	r |= TEST_INT_EQ(node->line, line);
	r |= TEST_INT_EQ(node->column, column);

	return -r;
}
