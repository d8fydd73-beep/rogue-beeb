# Makefile for the Beeb runtime test (PiTubeDirect Native ARM co-processor)
# Type:  make      to build RTTEST and RTTEST.inf
#        make clean

CC      = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy

CFLAGS  = -O2 -g -Wall -marm -march=armv6 -mno-unaligned-access
LDFLAGS = -nostartfiles -T beeb.ld -Wl,-Map=rttest.map
LIBS    = -Wl,--start-group -lc -lgcc -Wl,--end-group

OBJS    = crt0.o beeb_os.o syscalls.o lzss.o rttest.o

all: RTTEST RTTEST.inf

rttest.elf: $(OBJS) beeb.ld
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(OBJS) $(LIBS)

RTTEST: rttest.elf
	$(OBJCOPY) -O binary $< $@
	@ls -l $@

RTTEST.inf:
	echo '$$.RTTEST 8000 8000' > $@

%.o: %.c beeb_os.h
	$(CC) $(CFLAGS) -c -o $@ $<

%.o: %.S
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	rm -f *.o rttest.elf rttest.map RTTEST RTTEST.inf
