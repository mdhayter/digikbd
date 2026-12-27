# Copyright Mark Hayter.
# SPDX-License-Identifier: GPL-2.0-only
#
# Host tests:  make -C test
#   run       the protocol logic (test_proto)
#   run-tune the OSCCAL search (test_tune)
#   run-osccal  the vendored oscillator calibration (test_osccal)
#   run-sketch  the sketch and the vendored USB driver, against a simulated host
#   check-py  check.py's decoding and checks, on the firmware's reports

CFLAGS = -std=c11 -Wall -Wextra -Werror -O2 -g

all: run run-tune run-osccal run-sketch check-py

test_proto: test_proto.c ../digikbd/proto.c ../digikbd/proto.h
	$(CC) $(CFLAGS) -o $@ test_proto.c ../digikbd/proto.c

test_tune: test_tune.c ../digikbd/tune.c ../digikbd/tune.h
	$(CC) $(CFLAGS) -o $@ test_tune.c ../digikbd/tune.c

test_osccal: test_osccal.c ../libraries/DigiKeyboard/osccal.c stub/avr/io.h
	$(CC) $(CFLAGS) -Istub -o $@ test_osccal.c ../libraries/DigiKeyboard/osccal.c

# V-USB and DigiKeyboard.h are not written for a 64-bit PC, hence the fewer warnings.
DK = ../libraries/DigiKeyboard
SKETCH_FLAGS = -O1 -g -w -Istub/sketch -I$(DK) -I../digikbd -DF_CPU=16500000L -D__AVR_ATtiny85__

usbdrv_pc.o: $(DK)/usbdrv.c $(DK)/usbdrv.h $(DK)/usbconfig.h stub/sketch/sim.h
	$(CC) -std=gnu11 $(SKETCH_FLAGS) -c -o $@ $(DK)/usbdrv.c

test_sketch: test_sketch.cpp ../digikbd/digikbd.ino usbdrv_pc.o ../digikbd/proto.c ../digikbd/tune.c \
		../digikbd/proto.h ../digikbd/tune.h $(DK)/DigiKeyboard.h stub/sketch/sim.h
	$(CC) $(CFLAGS) -c -o proto_pc.o ../digikbd/proto.c
	$(CC) $(CFLAGS) -c -o tune_pc.o ../digikbd/tune.c
	$(CXX) -std=gnu++17 -fpermissive $(SKETCH_FLAGS) -o $@ test_sketch.cpp usbdrv_pc.o proto_pc.o tune_pc.o

run: test_proto
	./test_proto

run-tune: test_tune
	./test_tune

run-osccal: test_osccal
	./test_osccal

run-sketch: test_sketch
	./test_sketch

check-py: test_proto
	python3 test_check.py

reports.json: test_proto
	./test_proto --dump > $@

clean:
	rm -f test_proto test_tune test_osccal test_sketch *.o reports.json

.PHONY: all run run-tune run-osccal run-sketch check-py clean
