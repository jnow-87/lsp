/**
 * Copyright (C) 2016 Jan Nowotsch
 * Author Jan Nowotsch	<jan.nowotsch@gmail.com>
 *
 * Released under the terms of the GNU GPL v2.0
 */



#ifndef MATH_H
#define MATH_H


#include <stdbool.h>


/* macros */
#define CMP(x, y, op)({ \
	typeof(x) _x = x; \
	typeof(y) _y = y; \
	\
	\
	(_x op _y) ? _x : _y; \
})

#define MIN(x, y)	CMP(x, y, <)
#define MAX(x, y)	CMP(x, y, >)

#define SQUARE(x)({ \
	typeof(x) _x = x; \
	\
	\
	_x * _x; \
})


/* prototypes */
size_t prime_next(size_t n);
bool isprime(size_t n);


#endif // MATH_H
