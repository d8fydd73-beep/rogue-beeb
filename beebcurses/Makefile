# Makefile for beebcurses and its test program.
#   make pc     builds cursestest_pc   - run it in the Linux terminal: ./cursestest_pc
#   make beeb   builds CTEST + CTEST.inf for the Beeb (load/exec 8000)
#   make clean
# Expects the Beeb runtime in ../beebrt (crt0.S, beeb_os.c, beeb_os.h, syscalls.c, beeb.ld)

RT       = ../beebrt

PCCC     = gcc
PCFLAGS  = -O2 -g -Wall -I.

ARMCC    = arm-none-eabi-gcc
OBJCOPY  = arm-none-eabi-objcopy
ARMFLAGS = -O2 -g -Wall -marm -march=armv6 -mno-unaligned-access -I. -I$(RT)
ARMLD    = -nostartfiles -T $(RT)/beeb.ld
ARMLIBS  = -Wl,--start-group -lc -lgcc -Wl,--end-group

all: pc beeb

pc: cursestest_pc

cursestest_pc: curses.c backend_pc.c cursestest.c curses.h backend.h
	$(PCCC) $(PCFLAGS) -o $@ curses.c backend_pc.c cursestest.c

beeb: CTEST CTEST.inf

ctest.elf: curses.c backend_beeb.c cursestest.c curses.h backend.h
	$(ARMCC) $(ARMFLAGS) $(ARMLD) -o $@ $(RT)/crt0.S $(RT)/beeb_os.c $(RT)/syscalls.c $(RT)/lzss.c \
		curses.c backend_beeb.c cursestest.c $(ARMLIBS)

CTEST: ctest.elf
	$(OBJCOPY) -O binary $< $@
	@ls -l $@

CTEST.inf:
	echo '$$.CTEST 8000 8000' > $@

keytest: KEYTEST KEYTEST.inf

keytest.elf: curses.c backend_beeb.c keytest.c curses.h backend.h
	$(ARMCC) $(ARMFLAGS) $(ARMLD) -o $@ $(RT)/crt0.S $(RT)/beeb_os.c $(RT)/syscalls.c $(RT)/lzss.c \
		curses.c backend_beeb.c keytest.c $(ARMLIBS)

KEYTEST: keytest.elf
	$(OBJCOPY) -O binary $< $@
	@ls -l $@

KEYTEST.inf:
	echo '$$.KEYTEST 8000 8000' > $@

clean:
	rm -f cursestest_pc ctest.elf CTEST CTEST.inf keytest.elf KEYTEST KEYTEST.inf
