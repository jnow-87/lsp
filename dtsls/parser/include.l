/**
 * Copyright (C) 2026 Jan Nowotsch
 * Author Jan Nowotsch	<jan.nowotsch@gmail.com>
 *
 * Released under the terms of the GNU GPL v2.0
 */



%option prefix="include"
%option noyywrap
%option noinput
%option never-interactive
%option reentrant
%option extra-type="struct state_t *"

%{
	#include <string.h>
	#include <dtsls/symtab.h>
	#include <utils/log.h>


	/* macros */
	#define STATE_INITIALISER(_parent)	(state_t){ .parent = _parent, .line = 1, }
	#define INC_LINE 					{ yyextra->line++; }
	#define LOCARGS(state, fmt, ...)	"%s:%zu: " fmt, state->parent->path, state->line, ##__VA_ARGS__


	/* types */
	typedef struct state_t{
		file_t *parent;
		size_t line;
	} state_t;


	/* local/static prototypes */
	static int stage_file(char const *name, size_t n, state_t *state);
%}

/* start states */
%x INCLUDE
%x MULTI_LINE_COMMENT


%%


	/* include preprocessor */
#[ \t]*include[ \t]*					{ BEGIN INCLUDE; }
<INCLUDE>[<\"][a-zA-Z0-9\/\._-]+[>\"]	{ if(stage_file(yytext, yyleng, yyextra) != 0) return -1; }
<INCLUDE>\n								{ INC_LINE; BEGIN INITIAL; }

	/* comments */
\/\/.*\r?\n								{ INC_LINE }
\/\*									{ BEGIN MULTI_LINE_COMMENT; }
<MULTI_LINE_COMMENT>\*\/				{ BEGIN INITIAL; }
<MULTI_LINE_COMMENT>.					{ }
<MULTI_LINE_COMMENT>\r?\n				{ INC_LINE }

	/* default */
\r?\n									{ INC_LINE }
.										{ }


%%


/* global functions */
int include_parse(file_t *file){
	state_t state = STATE_INITIALISER(file);
	int r;
	yyscan_t scanner;


	VERBOSE("parse includes for %s", file->path);

	if(includelex_init_extra(&state, &scanner) != 0)
		return ERROR("initialising lexer");

	include_scan_string(file->text, scanner);
	r = includelex(scanner);

	includelex_destroy(scanner);

	return r;
}


/* local functions */
static int stage_file(char const *s, size_t n, state_t *state){
	char name[n];


	if((s[0] == '<' && s[n - 1] != '>') && (s[0] != s[n - 1]))
		return ERROR(LOCARGS(state, "invalid include statement '%.*s'", n, s));

	strncpy(name, s + 1, n - 2);
	name[n - 2] = 0;

	VERBOSE(LOCARGS(state, "identified header: %s", name));

	return symtab_file_stage(name, state->parent, NULL);
}
