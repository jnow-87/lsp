#
# Copyright (C) 2024 Jan Nowotsch
# Author Jan Nowotsch	<jan.nowotsch@gmail.com>
#
# Released under the terms of the GNU GPL v2.0
#



obj-y := \
	devtree.lex.o \
	devtree.tab.o \
	include.lex.o \
	macro.o \
	symtab.o


$(loc_build_tree)/devtree.tab.o: $(loc_build_tree)/devtree.lex.o
$(loc_build_tree)/devtree.lex.o: $(loc_build_tree)/devtree.tab.c

$(loc_build_tree)/symtab.o: $(loc_build_tree)/devtree.tab.c $(loc_build_tree)/include.lex.c
