/**
 * Copyright (C) 2019 Jan Nowotsch
 * Author Jan Nowotsch	<jan.nowotsch@gmail.com>
 *
 * Released under the terms of the GNU GPL v2.0
 */



#include <utils/vector.h>
#include <test.h>


/* local/static prototypes */
static int init(vector_t *v);


/* local functions */
TEST(vector_init){
	int r = 0;
	vector_t v;


	r |= TEST_INT_EQ(vector_init(&v, sizeof(int), 20), 0);
	r |= TEST_INT_EQ(v.capacity, 20);
	r |= TEST_INT_EQ(v.size, 0);
	r |= TEST_INT_EQ(v.dt_size, sizeof(int));

	vector_reset(&v);

	return -r;
}

TEST(vector_reset){
	int r = 0;
	vector_t v;


	r |= TEST_INT_EQ(vector_init(&v, sizeof(int), 20), 0);
	vector_reset(&v);

	r |= TEST_PTR_EQ(v.buf, NULL);
	r |= TEST_INT_EQ(v.capacity, 0);
	r |= TEST_INT_EQ(v.size, 0);
	r |= TEST_INT_EQ(v.dt_size, sizeof(int));

	return -r;
}

TEST(vector_clear){
	int r = 0;
	vector_t v;


	r |= TEST_INT_EQ(vector_init(&v, sizeof(int), 20), 0);
	vector_clear(&v);

	r |= TEST_PTR_NEQ(v.buf, NULL);
	r |= TEST_INT_NEQ(v.capacity, 0);
	r |= TEST_INT_EQ(v.size, 0);
	r |= TEST_INT_EQ(v.dt_size, sizeof(int));

	vector_reset(&v);
	return -r;
}

TEST(vector_add){
	int r = 0;
	int x;
	vector_t v;


	r |= vector_init(&v, sizeof(int), 2);

	x = 10;
	r |= TEST_INT_EQ(vector_add(&v, &x), 0);
	r |= TEST_INT_EQ(v.capacity, 2);
	r |= TEST_INT_EQ(v.size, 1);

	x = 20;
	r |= TEST_INT_EQ(vector_add(&v, &x), 0);
	r |= TEST_INT_EQ(v.capacity, 2);
	r |= TEST_INT_EQ(v.size, 2);

	x = 30;
	r |= TEST_INT_EQ(vector_add(&v, &x), 0);
	r |= TEST_INT_EQ(v.capacity, 10);
	r |= TEST_INT_EQ(v.size, 3);

	r |= TEST_INT_EQ(((int*)v.buf)[0], 10);
	r |= TEST_INT_EQ(((int*)v.buf)[1], 20);
	r |= TEST_INT_EQ(((int*)v.buf)[2], 30);

	r |= TEST_INT_EQ(vector_add(&v, &x), 0);

	vector_reset(&v);

	return -r;
}

TEST(vector_rm){
	int r = 0;
	vector_t v;


	r |= init(&v);

	vector_rm(&v, 0);
	r |= TEST_INT_EQ(v.capacity, 20);
	r |= TEST_INT_EQ(v.size, 4);
	r |= TEST_INT_EQ(((int*)v.buf)[0], 20);
	r |= TEST_INT_EQ(((int*)v.buf)[1], 30);
	r |= TEST_INT_EQ(((int*)v.buf)[2], 40);
	r |= TEST_INT_EQ(((int*)v.buf)[3], 50);

	vector_rm(&v, 3);
	r |= TEST_INT_EQ(v.capacity, 20);
	r |= TEST_INT_EQ(v.size, 3);
	r |= TEST_INT_EQ(((int*)v.buf)[0], 20);
	r |= TEST_INT_EQ(((int*)v.buf)[1], 30);
	r |= TEST_INT_EQ(((int*)v.buf)[2], 40);

	vector_rm(&v, 1);
	r |= TEST_INT_EQ(v.capacity, 20);
	r |= TEST_INT_EQ(v.size, 2);
	r |= TEST_INT_EQ(((int*)v.buf)[0], 20);
	r |= TEST_INT_EQ(((int*)v.buf)[1], 40);

	vector_rm(&v, 3);

	vector_reset(&v);

	return -r;
}

TEST(vector_get){
	int r = 0;
	vector_t v;


	r |= init(&v);

	r |= TEST_INT_EQ(*((int*)vector_get(&v, 0)), 10);
	r |= TEST_INT_EQ(*((int*)vector_get(&v, 2)), 30);
	r |= TEST_INT_EQ(*((int*)vector_get(&v, 4)), 50);

	r |= TEST_PTR_EQ(vector_get(&v, 5), NULL);

	vector_reset(&v);

	return -r;
}

TEST(vector_index){
	int r = 0;
	vector_t v;


	r |= init(&v);
	r |= TEST_INT_NEQ(v.size, 0);

	for(size_t i=0; i<v.size; i++)
		r |= TEST_INT_EQ(vector_index(&v, vector_get(&v, i)), i);

	vector_reset(&v);

	return -r;
}

TEST(vector_foreach){
	int r = 0;
	int x;
	int *p;
	vector_t v;


	r |= init(&v);

	x = 10;

	vector_for_each(&v, p){
		r |= TEST_INT_EQ(x, *p);
		x += 10;
	}

	vector_reset(&v);

	return -r;
}

static int init(vector_t *v){
	int r = 0;
	int x;


	r |= TEST_INT_EQ(vector_init(v, sizeof(int), 20), 0);

	x = 10; r |= TEST_INT_EQ(vector_add(v, &x), 0);
	x = 20; r |= TEST_INT_EQ(vector_add(v, &x), 0);
	x = 30; r |= TEST_INT_EQ(vector_add(v, &x), 0);
	x = 40; r |= TEST_INT_EQ(vector_add(v, &x), 0);
	x = 50; r |= TEST_INT_EQ(vector_add(v, &x), 0);

	return -r;
}
