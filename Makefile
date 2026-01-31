
CC = gcc
CXX = g++

CFLAGS = -W -Wall -g -no-pie

.PHONY: clean all

all: mini_patch

mini_patch: mini_kernel_patch.c
	$(CC) $(CFLAGS) $^ -o $@

clean:
	rm -rf mini_patch