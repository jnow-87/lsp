/**
 * Copyright (C) 2024 Jan Nowotsch
 * Author Jan Nowotsch	<jan.nowotsch@gmail.com>
 *
 * Released under the terms of the GNU GPL v2.0
 */



%define api.prefix {devtree}
%define parse.error verbose
%define parse.lac full
%locations

/* header */
%{
	#include <stdbool.h>
	#include <stdio.h>
	#include <dtsls/parser/devtree.lex.h>
	#include <dtsls/macro.h>
	#include <dtsls/symtab.h>
	#include <utils/log.h>
	#include <utils/string.h>
	#include <utils/vector.h>


	/* macros */
	// yacc config
	#define YYDEBUG	1

	// parser abort on error
	#define EABORT(expr){ \
		if(expr) \
			YYERROR; \
	}

	#define EABORT_VAL(op, type, cmp, tmp_name)({ \
		type tmp_name = op; \
		EABORT(tmp_name cmp); \
		tmp_name; \
	})

	// helper
	#define STRCACHE(s)					EABORT_VAL(strcache(s), char const *, == NULL, _s)
	#define FMT_TYPE(type, array_limit)	EABORT_VAL(fmt_type(type, array_limit), char const *, == NULL, _t)

	#define INCOMPLETE_VALUE			STRCACHE("...")	// string to be used for non-literal expressions


	/* external prototypes */
	extern void devtree_lex_reset();


	/* local/static prototypes */
	static int devtreeerror(file_t *file, char const *s);
	static void cleanup();

	static char const *fmt_type(char const *base_type, char const *array_limit);


	/* static variables */
	static file_t *dt_script = NULL;
%}

%code requires{
	#include <stdarg.h>
	#include <dtsls/symtab.h>
	#include <utils/vector.h>


	/* macros */
	#define DEVTREE_STRMAX	256
	#define DEVTREE_ERRSYM	devtree_parser_errsym()


	/* prototypes */
	void devtreeunput(char c);
	void devtreeunputs(char const *s);

	int devtree_parser_errsym();
	int devtree_parser_error(char const *fmt, ...);
	int devtree_parser_strcpy(char *dst, char const *src, size_t n, int token);
}

/* parse paramters */
%parse-param { file_t *file }

/* init code */
%initial-action{
	dt_script = file;
	macro_file(file);

	// start lexer
	devtree_lex_reset();
	devtree_scan_string(file->text);
}

/* parser union type */
%union{
	char s[DEVTREE_STRMAX];
	char const *str_p;
	vector_t v;

	struct{
		char const *name,
				   *type;
	} type_attr;
}

%destructor { vector_reset(&$$); } <v>

/* terminals */
// preproc
%token INCLUDE
%token DEFINE
%token PP_TEXT_END
%token <s> HEADER

// general
%token <s> INT
%token <s> STRING
%token <s> IDFR

// typedef
%token TYPEDEF

// node attributes
%token <s> ATTR_TYPE

// operators
%token ASSIGN
%token EQUAL
%token UNEQUAL
%token LESSER
%token GREATER
%token LEFTSHIFT
%token RIGHTSHIFT
%token PLUS
%token MINUS
%token MULTIPLY
%token DIVIDE
%token MODULO
%token LOGAND
%token LOGOR
%token LOGNOT
%token BITAND
%token BITOR
%token BITXOR
%token BITNOT
%token LESSEREQ
%token GREATEREQ
%token LSHIFTEQ
%token RSHIFTEQ
%token PLUSEQ
%token MINUSEQ
%token MULTIPLYEQ
%token DIVIDEEQ
%token MODULOEQ
%token UNARYPLUS

// asserts
%token ASSERT

/* non-terminals */
%type <v> macro-args
%type <v> macro-text
%type <v> type-body
%type <type_attr> type-attr
%type assert

%type node
%type node-args

%type <str_p> builtin-type

%type <str_p> expression
%type <str_p> logor
%type <str_p> logand
%type <str_p> bitor
%type <str_p> bitxor
%type <str_p> bitand
%type <str_p> equality
%type <str_p> relational
%type <str_p> shift
%type <str_p> additive
%type <str_p> multiplicative
%type <str_p> unary
%type <str_p> value

%type attr-ref
%type array
%type array-body
%type <str_p> const
%type <str_p> idfr


%%


/* start */
start : devtree											{ cleanup(); }
	  |	error											{ cleanup(); }
	  ;

/* sections */
devtree : %empty										{ }
		| error	';'										{ yyerrok; }
		| devtree INCLUDE '<' HEADER '>'				{ symtab_file_stage($4, file, NULL); }
		| devtree INCLUDE '"' HEADER '"'				{ symtab_file_stage($4, file, NULL); }
		| devtree DEFINE macro PP_TEXT_END				{ }
		| devtree ';'									{ }
		| devtree typedef ';'							{ }
		| devtree node ';'								{ }
		;

/* macro */
macro : idfr macro-text									{ EABORT(symtab_macro_add($1, &$2, NULL, file, @1.first_line, @1.first_column)); }
	  | idfr '(' macro-args ')' macro-text				{ EABORT(symtab_macro_add($1, &$5, &$3, file, @1.first_line, @1.first_column)); }
	  ;

macro-args : %empty										{ $$ = VECTOR_INITIALISER(sizeof(char*)); devtreeunput(','); }
		   | macro-args ',' idfr						{ $$ = $1; EABORT(symtab_macro_arg_add(&$$, $3)); }
		   ;

macro-text : %empty										{ $$ = VECTOR_INITIALISER(sizeof(char*)); }
		   | macro-text STRING							{ $$ = $1; EABORT(vector_add(&$$, &(char const*){ STRCACHE($2) })); }
		   ;

/* typedef */
typedef : TYPEDEF '{' type-body '}' idfr				{ EABORT(symtab_type_add($5, &$3, file, @1.first_line, @1.first_column)); }
		;

type-body : %empty										{ $$ = VECTOR_INITIALISER(sizeof(type_attr_t)); }
		  | type-body ';'								{ $$ = $1; }
		  | type-body assert ';'						{ $$ = $1; }
		  | type-body type-attr ';'						{ $$ = $1; EABORT(symtab_type_attr_add(&$$, $2.name, $2.type, NULL)); }
		  | type-body type-attr ASSIGN expression ';'	{ $$ = $1; EABORT(symtab_type_attr_add(&$$, $2.name, $2.type, $4)); }
		  ;

type-attr : builtin-type idfr							{ $$.type = FMT_TYPE($1, NULL); $$.name = $2; }
		  | builtin-type idfr '[' INT ']'				{ $$.type = FMT_TYPE($1, $4); $$.name = $2; }
		  ;

builtin-type : ATTR_TYPE								{ EABORT(($$ = strcache($1)) == NULL); };

assert : ASSERT '(' expression ',' STRING ')'			{ };

/* nodes */
node : idfr ASSIGN idfr '(' node-args ')'				{ EABORT(symtab_node_add($1, $3, file, @1.first_line, @1.first_column)); }
	 | idfr ASSIGN idfr '(' node-args ',' ')'			{ EABORT(symtab_node_add($1, $3, file, @1.first_line, @1.first_column)); }
	 ;

node-args : %empty										{ devtreeunput(','); }
		  | node-args ',' node							{ }
		  | node-args ',' idfr ASSIGN expression		{ }
		  ;

/* expression */
expression : logor										{ $$ = $1; };

logor : logand											{ $$ = $1; }
	  | logor LOGOR logand								{ $$ = INCOMPLETE_VALUE; }
	  ;

logand : bitor											{ $$ = $1; }
	   | logand LOGAND bitor							{ $$ = INCOMPLETE_VALUE; }
	   ;

bitor : bitxor											{ $$ = $1; }
	  | bitor BITOR bitxor								{ $$ = INCOMPLETE_VALUE; }

bitxor : bitand											{ $$ = $1; }
	   | bitxor BITXOR bitand							{ $$ = INCOMPLETE_VALUE; }
	   ;

bitand : equality										{ $$ = $1; }
	   | bitand BITAND equality							{ $$ = INCOMPLETE_VALUE; }
	   ;

equality : relational									{ $$ = $1; }
		 | equality EQUAL relational					{ $$ = INCOMPLETE_VALUE; }
		 | equality UNEQUAL relational					{ $$ = INCOMPLETE_VALUE; }
		 ;

relational : shift										{ $$ = $1; }
		   | relational LESSER shift					{ $$ = INCOMPLETE_VALUE; }
		   | relational LESSEREQ shift					{ $$ = INCOMPLETE_VALUE; }
		   | relational GREATER shift					{ $$ = INCOMPLETE_VALUE; }
		   | relational GREATEREQ shift					{ $$ = INCOMPLETE_VALUE; }
		   ;

shift : additive										{ $$ = $1; }
	  | shift LEFTSHIFT additive						{ $$ = INCOMPLETE_VALUE; }
	  | shift RIGHTSHIFT additive						{ $$ = INCOMPLETE_VALUE; }
	  ;

additive : multiplicative								{ $$ = $1; }
		 | additive PLUS multiplicative					{ $$ = INCOMPLETE_VALUE; }
		 | additive MINUS multiplicative				{ $$ = INCOMPLETE_VALUE; }
		 ;

multiplicative : unary									{ $$ = $1; }
			   | multiplicative MULTIPLY unary			{ $$ = INCOMPLETE_VALUE; }
			   | multiplicative DIVIDE unary			{ $$ = INCOMPLETE_VALUE; }
			   | multiplicative MODULO unary			{ $$ = INCOMPLETE_VALUE; }
			   ;

unary : attr-ref UNARYPLUS								{ $$ = INCOMPLETE_VALUE; }
	  | UNARYPLUS attr-ref								{ $$ = INCOMPLETE_VALUE; }
	  | LOGNOT value									{ $$ = INCOMPLETE_VALUE; }
	  | BITNOT value									{ $$ = INCOMPLETE_VALUE; }
	  | value											{ $$ = $1; }
	  ;

value : const											{ $$ = $1; }
	  | array											{ $$ = INCOMPLETE_VALUE; }
	  | attr-ref										{ $$ = INCOMPLETE_VALUE; }
	  | idfr											{ $$ = $1; }
	  | '(' expression ')'								{ $$ = $2; }
	  | '(' builtin-type ')' value						{ $$ = $4; }
	  ;

/* values */
attr-ref : idfr '.' idfr								{ };

array : '[' array-body ']'								{ }
	  | '[' array-body ',' ']'							{ }
	  ;

array-body : %empty										{ devtreeunput(','); }
		   | array-body ',' expression					{ }
		   ;

const : INT												{ $$ = STRCACHE($1); }
	  | STRING											{ $$ = STRCACHE($1); }
	  ;

idfr : IDFR												{ $$ = STRCACHE($1); }


%%


/* global functions */
int devtree_parser_errsym(){
	return YYSYMBOL_YYEOF;
}

int devtree_parser_error(char const *fmt, ...){
	va_list lst;


	if(dt_script != NULL){
		dprintf(log_filed(), "%s:%d:%d token \"%s\" -- ",
			dt_script->path,
			devtreelloc.first_line,
			devtreelloc.first_column,
			devtreetext
		);
	}

	va_start(lst, fmt);
	vdprintf(log_filed(), fmt, lst);
	va_end(lst);

	if(errno)
		dprintf(log_filed(), ": %s", strerror(errno));

	dprintf(log_filed(), "\n");
	errno = 0;

	return -1;
}

int devtree_parser_strcpy(char *dst, char const *src, size_t n, int token){
	if(n >= DEVTREE_STRMAX){
		devtree_parser_error("string too long, max=%u", DEVTREE_STRMAX);

		// trigger a parser error
		// this is not the nicest way to trigger an error since it will cause a syntax
		// error even though it is not a syntax error and therefor confuse the user
		return devtree_parser_errsym();
	}

	strncpy(dst, src, n);
	dst[n] = 0;

	return token;
}


/* local functions */
static int devtreeerror(file_t *file, char const *s){
	devtree_parser_error(s);

	return 0;
}

static void cleanup(){
	devtreelex_destroy();
	dt_script = NULL;
	errno = 0;
}

static char const *fmt_type(char const *base_type, char const *array_limit){
	bool is_array = (array_limit != NULL && array_limit[0] != 0);
	char type[strlen(base_type) + (is_array ? strlen(array_limit) : 0) + 3];


	if(!is_array)
		return strcache(base_type);

	sprintf(type, "%s[%s]", base_type, array_limit);

	return strcache(type);
}
