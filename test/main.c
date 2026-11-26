/**
 * Copyright (C) 2016 Jan Nowotsch
 * Author Jan Nowotsch	<jan.nowotsch@gmail.com>
 *
 * Released under the terms of the GNU GPL v2.0
 */



#include <stdio.h>
#include <stdarg.h>
#include <errno.h>
#include <string.h>
#include <fcntl.h>
#include <test.h>


/* macros */
// terminal colours
#define RESET_ATTR	"\033[0m"

#define FG_BLACK	"\033[30m"
#define FG_RED		"\033[31m"
#define FG_GREEN	"\033[32m"
#define FG_YELLOW	"\033[33m"
#define FG_BLUE		"\033[34m"
#define FG_PURPLE	"\033[35m"
#define FG_KOBALT	"\033[36m"
#define FG_WHITE	"\033[37m"

#define ATTR(s, attr)	attr s RESET_ATTR
#define FG(s, colour)	ATTR(s, FG_ ##colour)

// test config
#define RESULT_EXT	".log"


/* local/static prototypes */
static int test_log_open(char const *name);
static void test_log_close();


/* static variables */
static FILE *log = NULL;


/* global functions */
int main(int argc, char **argv){
	char log_file[strlen(argv[0]) + strlen(RESULT_EXT) + 1];
	int r;
	unsigned int results[2] = { 0 };
	test_t *test;


	/* init */
	strcpy(log_file, argv[0]);
	strcpy(log_file + strlen(argv[0]), RESULT_EXT);

	if(test_log_open(log_file) != 0)
		return 1;

	/* iterate through test cases */
	test_for_each(test){
		printf(" %s... ", test->name);

		r = (test->call() != 0);
		results[r]++;

		printf("%s%s" RESET_ATTR "\n",
			((char const *[]){ FG_GREEN, FG_RED }[r]),
			((char const *[]){ "passed", "failed" }[r])
		);
	}

	test_log_close();

	/* summary */
	printf(
		FG("\nsummary", PURPLE) " (cf. " FG("%s", PURPLE) ")\n"
		FG("    total", PURPLE) ": %u\n"
		FG("    passed", GREEN) ": %u\n"
		FG("    failed", RED) ": %u\n"
		,
		log_file,
		results[0] + results[1],
		results[0],
		results[1]
	);

	return results[1];
}

void test_log(char const *fmt, ...){
	va_list lst;


	va_start(lst, fmt);
	vdprintf(fileno(log), fmt, lst);
	va_end(lst);
}


/* local functions */
static int test_log_open(char const *name){
	log = fopen(name, "w");
	stderr = log;

	if(log == NULL)
		fprintf(stderr, "open log-file \"%s\" failed with %s\n", name, strerror(errno));

	return -(log == NULL);
}

static void test_log_close(){
	fclose(log);
}
