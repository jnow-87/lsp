#
# Copyright (C) 2026 Jan Nowotsch
# Author Jan Nowotsch	<jan.nowotsch@gmail.com>
#
# Released under the terms of the GNU GPL v2.0
#



bin-y := test

test-y := \
	main.o \
	map.o \
	math.o \
	vector.o \
	dtsls/

test-cppflags := -DTEST_SRC_TREE=\"$(shell realpath $(loc_src_tree))\"


test: $(loc_build_tree)/test
