# Makefile for Rogue 5.4.4 with beebcurses
#   make pc     builds ./rogue_pc  (play-test in a Linux terminal)
#   make beeb   builds ROGUE + ROGUE.inf for the BBC Micro (PiTubeDirect Native ARM)
#   make clean
# Expects ../beebcurses and ../beebrt next to this folder.

BC       = ../beebcurses
RT       = ../beebrt

SRCS     = vers.c extern.c armor.c chase.c command.c daemon.c daemons.c \
           fight.c init.c io.c list.c mach_dep.c main.c mdbeeb.c misc.c \
           monsters.c move.c new_level.c options.c pack.c passages.c potions.c \
           rings.c rip.c rooms.c save.c scrolls.c state.c sticks.c things.c \
           weapons.c wizard.c xcrypt.c

DEFS     = -DHAVE_CONFIG_H
WARN     = -Wno-implicit-function-declaration -Wno-implicit-int -Wno-return-type \
           -Wno-int-conversion -Wno-incompatible-pointer-types -Wno-format-security

PCCC     = gcc
PCFLAGS  = -O2 -g -std=gnu99 $(WARN) $(DEFS) -I. -I$(BC)

ARMCC    = arm-none-eabi-gcc
OBJCOPY  = arm-none-eabi-objcopy
ARMFLAGS = -Os -ffunction-sections -fdata-sections -std=gnu99 -marm -march=armv6 -mno-unaligned-access $(WARN) $(DEFS) \
           -DBEEB -I. -I$(BC) -I$(RT)
ARMLD    = --specs=nano.specs -nostartfiles -T $(RT)/beeb.ld -Wl,--gc-sections -Wl,-Map=rogue.map
ARMLIBS  = -Wl,--start-group -lc -lgcc -Wl,--end-group

all: pc

pc: rogue_pc

rogue_pc: $(SRCS) *.h $(BC)/curses.c $(BC)/backend_pc.c $(BC)/curses.h
	$(PCCC) $(PCFLAGS) -o $@ $(SRCS) $(BC)/curses.c $(BC)/backend_pc.c

beeb: ROGUE ROGUE.inf

rogue.elf: $(SRCS) *.h beebstart.c $(BC)/curses.c $(BC)/backend_beeb.c $(BC)/curses.h
	$(ARMCC) $(ARMFLAGS) $(ARMLD) -o $@ $(RT)/crt0.S $(RT)/beeb_os.c $(RT)/syscalls.c $(RT)/lzss.c \
		beebstart.c $(SRCS) $(BC)/curses.c $(BC)/backend_beeb.c $(ARMLIBS)

ROGUE: rogue.elf
	$(OBJCOPY) -O binary $< $@
	@ls -l $@
	@size=$$(stat -c %s $@); \
	 if [ $$size -gt 163840 ]; then \
	   echo "WARNING: ROGUE is $$size bytes - too big to leave room for saved games on a 200K DFS disc"; \
	 else \
	   echo "ROGUE is $$size bytes - fits on a DFS disc with room for saves"; \
	 fi

ROGUE.inf:
	echo '$$.ROGUE 8000 8000' > $@

clean:
	rm -f rogue_pc rogue.elf rogue.map ROGUE ROGUE.inf
