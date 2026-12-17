/**
 * Copyright (C) 2024 Jan Nowotsch
 * Author Jan Nowotsch	<jan.nowotsch@gmail.com>
 *
 * Released under the terms of the GNU GPL v2.0
 */



%option prefix="devtree"
%option noyywrap
%option noinput
%option never-interactive

%{
	#include <dtsls/macro.h>
	#include <dtsls/parser/devtree.tab.h>
	#include <stdlib.h>


	/* macros */
	// define YY_USER_ACTION, executed for every token, before excuting its action code
	#define YY_USER_ACTION { \
		/* update location based on current token */ \
		devtreelloc.first_line = devtreelloc.last_line = devtree_line; \
		devtreelloc.first_column = devtree_col; \
		devtreelloc.last_column = devtree_col + devtreeleng; \
		devtree_col += devtreeleng; \
	}

	#define INC_LINE { devtree_col = 1; devtree_line++; }

	#define STRCPY(len_mod, retval)({ \
		((void)devtree_parser_strcpy(devtreelval.s, devtreetext, devtreeleng + len_mod, IDFR)); \
		\
		retval; \
	})

	#define STRVAL(token)	devtree_parser_strcpy(devtreelval.s, devtreetext, devtreeleng, token)

	#define LEXERR(expr){ \
		if(expr) \
			return DEVTREE_ERRSYM; \
	}


	/* local/static prototypes */
	// make yyunput available outside of the lexer
	static void yyunput(int c, char *buf_ptr);


	/* static variables */
	static unsigned int devtree_col = 1;
	static unsigned int devtree_line = 1;
%}

/* start states */
%x PREPROC
%x PP_INC
%x PP_DEF
%x PP_ARGS
%x PP_TEXT

%x MULTI_LINE_COMMENT

%x MACRO_ARGS_START
%x MACRO_ARGS


%%


	/* preprocessor */
#[ \t]*							{ BEGIN PREPROC; }
<PREPROC>include[ \t]*			{ BEGIN PP_INC; return INCLUDE; }
<PREPROC>define[ \t]*			{ BEGIN PP_DEF; return DEFINE; }
<PREPROC>\\\r?\n				{ INC_LINE; /* skip over line concatenations using '\\' */}
<PREPROC>\n						{ INC_LINE; BEGIN INITIAL; }
<PREPROC>.						{ }

<PP_INC>[<>\"]					{ return devtreetext[0]; }
<PP_INC>[a-zA-Z0-9\/\._-]+		{ return STRVAL(HEADER); }
<PP_INC>\n						{ INC_LINE; BEGIN INITIAL; }

<PP_DEF>[a-zA-Z][a-zA-Z_0-9]*	{ BEGIN PP_TEXT; return STRVAL(IDFR); }
<PP_DEF>[a-zA-Z][a-zA-Z_0-9]*\(	{ BEGIN PP_ARGS; devtreeunput('('); return STRCPY(-1, IDFR); }
<PP_ARGS>[(,]					{ return devtreetext[0]; }
<PP_ARGS>\\\r?\n				{ INC_LINE; }
<PP_ARGS>\n						{ INC_LINE; BEGIN INITIAL; }
<PP_ARGS>[a-zA-Z][a-zA-Z_0-9]*	{ return STRVAL(IDFR); }
<PP_ARGS>\)						{ BEGIN PP_TEXT; return ')'; }
<PP_TEXT>\\\r?\n				{ INC_LINE; }
<PP_TEXT>\n						{ INC_LINE; BEGIN INITIAL; return PP_TEXT_END; }
<PP_TEXT>[^\r\n\\]*				{ STRVAL(IDFR); return STRVAL(STRING); }

	/* typedef */
"typedef"						{ return TYPEDEF; }

	/* node attributes */
"addr"							{ return STRVAL(ATTR_TYPE); }
"int8"							{ return STRVAL(ATTR_TYPE); }
"int16"							{ return STRVAL(ATTR_TYPE); }
"int32"							{ return STRVAL(ATTR_TYPE); }
"int64"							{ return STRVAL(ATTR_TYPE); }
"string"						{ return STRVAL(ATTR_TYPE); }

	/* asserts */
"assert"						{ return ASSERT; }

	/* operators */
=								{ return ASSIGN; }
==								{ return EQUAL; }
!=								{ return UNEQUAL; }
\<								{ return LESSER; }
>								{ return GREATER; }
\<<								{ return LEFTSHIFT; }
>>								{ return RIGHTSHIFT; }
\+								{ return PLUS; }
-								{ return MINUS; }
\*								{ return MULTIPLY; }
\/								{ return DIVIDE; }
%								{ return MODULO; }
&&								{ return LOGAND; }
\|\|							{ return LOGOR; }
!								{ return LOGNOT; }
&								{ return BITAND; }
\|								{ return BITOR; }
\^								{ return BITXOR; }
~								{ return BITNOT; }
\<=								{ return LESSEREQ; }
>=								{ return GREATEREQ; }
\<<=							{ return LSHIFTEQ; }
>>=								{ return RSHIFTEQ; }
\+=								{ return PLUSEQ; }
-=								{ return MINUSEQ; }
\*=								{ return MULTIPLYEQ; }
\/=								{ return DIVIDEEQ; }
%=								{ return MODULOEQ; }
\+\+							{ return UNARYPLUS; }

	/* comments */
\/\/.*\r?\n						{ INC_LINE }
\/\*							{ BEGIN MULTI_LINE_COMMENT; }
<MULTI_LINE_COMMENT>\*\/		{ BEGIN INITIAL; }
<MULTI_LINE_COMMENT>.			{ }
<MULTI_LINE_COMMENT>\r?\n		{ INC_LINE }

	/* identifier */
[a-zA-Z][a-zA-Z_\-0-9]*			{
	STRCPY(0, 0);

	switch(macro_check(devtreelval.s)){
	case MACRO_REQ_ARGS:	BEGIN MACRO_ARGS_START; break;
	case MACRO_EXPANDED: 	break;
	case MACRO_NONE:		return IDFR;
	default:				return DEVTREE_ERRSYM;
	}
								}
<MACRO_ARGS_START>\(			{ BEGIN MACRO_ARGS; }
<MACRO_ARGS_START>[ \t]			{ }
<MACRO_ARGS_START>\r?\n			{ INC_LINE }
<MACRO_ARGS_START>.				{ return DEVTREE_ERRSYM; }
<MACRO_ARGS>\r?\n				{ INC_LINE }
<MACRO_ARGS>[ \t,]				{ }
<MACRO_ARGS>[^ \)\t\r\n,]+		{ LEXERR(macro_arg_val(STRCPY(0, devtreelval.s)) != 0); }
<MACRO_ARGS>\)					{ BEGIN INITIAL; LEXERR(macro_instantiate() != MACRO_EXPANDED); }
<MACRO_ARGS>.					{ return DEVTREE_ERRSYM; }

	/* string */
\"[^"]*\"						{ return STRVAL(STRING); }

	/* integer */
(0x)?[0-9a-fA-F]+				{ return STRVAL(INT); }

	/* general patterns */
\r?\n							{ INC_LINE }
[ \t]							{ }

	/* default */
.								{ return devtreetext[0]; }


%%


void devtree_lex_reset(){
	devtree_col = 1;
	devtree_line = 1;
}

void devtreeunput(char c){
	yyunput(c, (yytext_ptr));
}

void devtreeunputs(char const *s){
	size_t n = strlen(s);


	while(n > 0)
		yyunput(s[--n], (yytext_ptr));
}
