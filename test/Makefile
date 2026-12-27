# Copyright Mark Hayter.
# SPDX-License-Identifier: GPL-2.0-only
#
# Host tests:  make -C test
#   run       the protocol logic (test_proto)
#   run-tune the OSCCAL search (test_tune)
#   run-osccal  the vendored oscillator calibration (test_osccal)
#   check-py  check.py's decoding and checks, on the firmware's reports

CFLAGS = -std=c11 -Wall -Wextra -Werror -O2 -g

all: run run-tune run-osccal check-py

test_proto: test_proto.c ../digikbd/proto.c ../digikbd/proto.h
	$(CC) $(CFLAGS) -o $@ test_proto.c ../digikbd/proto.c

test_tune: test_tune.c ../digikbd/tune.c ../digikbd/tune.h
	$(CC) $(CFLAGS) -o $@ test_tune.c ../digikbd/tune.c

test_osccal: test_osccal.c ../libraries/DigiKeyboard/osccal.c stub/avr/io.h
	$(CC) $(CFLAGS) -Istub -o $@ test_osccal.c ../libraries/DigiKeyboard/osccal.c

run: test_proto
	./test_proto

run-tune: test_tune
	./test_tune

run-osccal: test_osccal
	./test_osccal

check-py: test_proto
	python3 test_check.py

reports.json: test_proto
	./test_proto --dump > $@

clean:
	rm -f test_proto test_tune test_osccal reports.json

.PHONY: all run run-tune run-osccal check-py clean
