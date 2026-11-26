/**
 * Copyright (C) 2026 Jan Nowotsch
 * Author Jan Nowotsch	<jan.nowotsch@gmail.com>
 *
 * Released under the terms of the GNU GPL v2.0
 */



#include <stdlib.h>
#include <limits.h>
#include <string.h>
#include <utils/map.h>
#include <test.h>


/* local/static prototypes */
static size_t hash(void *key);

static int kmatch(void *key0, void *key1);
static int kvalloc(void **key, void **val);
static void kvfree(void *key, void *val);


/* static variables */
static struct{
	size_t kvalloc_called,
		   kvfree_called;
} stats;


/* local functions */
TEST(map_cycle){
	int r = 0;
	map_t map = MAP_INITIALISER(hash, kmatch, kvalloc, kvfree);
	char *s;


	memset(&stats, 0, sizeof(stats));

	// add multiple keys whereas one is attempted twice, which must fail
	r |= TEST_PTR_NEQ(map_add(&map, "ab", ""), NULL);
	r |= TEST_PTR_NEQ((s = map_add(&map, "ba", "")), NULL);
	r |= TEST_PTR_EQ(map_add(&map, "ba", ""), s);
	r |= TEST_INT_EQ(map.size, 2);

	// lookup a non-existing key
	r |= TEST_PTR_EQ(map_lookup(&map, "foo"), NULL);

	// lookup the successfully added keys
	ASSERT_PTR_NEQ((s = map_lookup(&map, "ab")), NULL); r |= TEST_STR_EQ(s, "ab");
	ASSERT_PTR_NEQ((s = map_lookup(&map, "ba")), NULL); r |= TEST_STR_EQ(s, "ba");

	map_reset(&map);

	r |= TEST_INT_EQ(stats.kvalloc_called, 2);
	r |= TEST_INT_EQ(stats.kvfree_called, 2);

	return -r;
}

TEST(map_rehash){
	int r = 0;
	map_t map = MAP_INITIALISER(hash, kmatch, kvalloc, kvfree);
	char text[] = "a";
	char *s;
	size_t capa;


	memset(&stats, 0, sizeof(stats));

	// ensure at least two keys map to the same map entry
	r |= TEST_PTR_NEQ(map_add(&map, "ab", ""), NULL);
	r |= TEST_PTR_NEQ(map_add(&map, "ba", ""), NULL);
	r |= TEST_INT_NEQ(map.capacity, 0);
	capa = map.capacity;

	// add new key until the map capacity changes, i.e. a rehash happened
	while(capa == map.capacity){
		r |= TEST_PTR_NEQ(map_add(&map, text, ""), NULL);
		text[0] += 1;
	}

	// ensure all previous keys are also in the rehashed table
	ASSERT_PTR_NEQ((s = map_lookup(&map, "ab")), NULL); r |= TEST_STR_EQ(s, "ab");
	ASSERT_PTR_NEQ((s = map_lookup(&map, "ba")), NULL); r |= TEST_STR_EQ(s, "ba");

	text[0] = 'a';

	for(size_t i=0; i<map.size-2; i++){
		ASSERT_PTR_NEQ((s = map_lookup(&map, text)), NULL);
		r |= TEST_STR_EQ(s, text);
		text[0] += 1;
	}

	// ensure rehash does not reallocate any keys
	r |= TEST_INT_EQ(stats.kvalloc_called, map.size);

	map_reset(&map);

	return -r;
}

static size_t hash(void *key){
	size_t v = 0;


	for(char *s=key; *s!=0; s++)
		v += *s;

	return v;
}

static int kmatch(void *key0, void *key1){
	return strcmp(key0, key1);
}

static int kvalloc(void **key, void **val){
	stats.kvalloc_called++;

	*key = strdup(*key);
	*val = *key;

	return (*key != NULL) ? 0 : -1;
}

static void kvfree(void *key, void *val){
	stats.kvfree_called++;

	free(key);
}
