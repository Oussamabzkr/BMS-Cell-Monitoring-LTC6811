# make test  -> host tests: CAN timing, frame packing, DBC cross-check, timing stats, control frame, fault-injection harness
CC=gcc
CFLAGS=-std=c11 -Wall -Wextra -DHOST_TEST -Ibms_master/Core/Inc $(EXTRA)
test: tests/test_can.c tests/test_a9_a10.c
	$(CC) $(CFLAGS) tests/test_can.c bms_master/Core/Src/can_timing.c bms_master/Core/Src/bms_can_pack.c -o tests/test_can
	cd tests && ./test_can && cd .. && mv tests/frames.txt .
	python3 tools/check_dbc.py dbc/bms.dbc frames.txt
	$(CC) $(CFLAGS) tests/test_a9_a10.c bms_master/Core/Src/timing_dwt.c bms_master/Core/Src/bms_control.c -o tests/test_a9_a10
	./tests/test_a9_a10
	python3 tests/fi_core.py --fake --out-dir /tmp/fi_fake
