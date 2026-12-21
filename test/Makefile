# Copyright Mark Hayter.
# SPDX-License-Identifier: GPL-2.0-only
#
# Host tests:  make -C test
#   run       the protocol logic (test_proto)
#   check-py  check.py's decoding and checks, on the firmware's reports

CFLAGS = -std=c11 -Wall -Wextra -Werror -O2 -g

all: run check-py

test_proto: test_proto.c ../digikbd/proto.c ../digikbd/proto.h
	$(CC) $(CFLAGS) -o $@ test_proto.c ../digikbd/proto.c

run: test_proto
	./test_proto

check-py: test_proto
	python3 test_check.py

reports.json: test_proto
	./test_proto --dump > $@

clean:
	rm -f test_proto reports.json

.PHONY: all run check-py clean
