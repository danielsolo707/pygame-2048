# 2048 in pure x86-64 assembly — GNU assembler + linker, no libc.
AS      := as
LD      := ld
ASFLAGS := --64

all: 2048

2048: 2048.o
	$(LD) -o $@ $<

2048.o: 2048.s
	$(AS) $(ASFLAGS) -o $@ $<

strip: 2048
	strip 2048

run: 2048
	./2048

clean:
	rm -f 2048 2048.o

.PHONY: all strip run clean
