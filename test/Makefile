# Copyright Mark Hayter.
# SPDX-License-Identifier: GPL-2.0-only
#
# Host test of the protocol logic:  make -C test

CFLAGS = -std=c11 -Wall -Wextra -Werror -O2 -g

all: run

test_proto: test_proto.c ../digikbd/proto.c ../digikbd/proto.h
	$(CC) $(CFLAGS) -o $@ test_proto.c ../digikbd/proto.c

run: test_proto
	./test_proto

reports.json: test_proto
	./test_proto --dump > $@

clean:
	rm -f test_proto reports.json

.PHONY: all run clean
