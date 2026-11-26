/**
 * Copyright (C) 2024 Jan Nowotsch
 * Author Jan Nowotsch	<jan.nowotsch@gmail.com>
 *
 * Released under the terms of the GNU GPL v2.0
 */



#ifndef FILE_H
#define FILE_H


#include <stdbool.h>
#include <sys/types.h>


/* prototypes */
char *file_read(char const *path);
size_t file_offset(char const *text, size_t line, size_t column);
int file_locate_identifier(char const *text, size_t offset, char *idfr, size_t idfr_max, bool trunc);
size_t file_line_match(char const *text, size_t offset, char needle, bool backwards);
char const *file_stem(char const *path);


#endif // FILE_H
