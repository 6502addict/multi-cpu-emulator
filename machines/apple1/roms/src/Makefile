# Woz monitor for the 6502, 6800 and 6809

CA65   = ca65
LD65   = ld65
AS68   = as68
AS09   = as09
S19BIN = s19bin

BINS = ../wozmon6502.bin ../wozmon6800.bin ../wozmon6809.bin

.PHONY: all clean distclean
.DELETE_ON_ERROR:

all: $(BINS)

# 6502: ca65 + ld65, the configuration file puts the code at $FF00
wozmon6502.o: wozmon6502.asm
	$(CA65) -l wozmon6502.lst -o $@ $<

../wozmon6502.bin: wozmon6502.o wozmon6502.cfg
	$(LD65) -C wozmon6502.cfg -o $@ wozmon6502.o

# 6800
wozmon6800.s19: wozmon6800.asm
	$(AS68) $< -v -s -o $@ -l wozmon6800.lst

../wozmon6800.bin: wozmon6800.s19
	$(S19BIN) wozmon6800.s19 ../wozmon6800.bin

# 6809
wozmon6809.s19: wozmon6809.asm
	$(AS09) $< -v -s -o  $@ -l wozmon6809.lst

../wozmon6809.bin: wozmon6809.s19
	$(S19BIN) wozmon6809.s19 ../wozmon6809.bin

clean:
	rm -f *.o *.lst *.s19

distclean: clean
	rm -f $(BINS)
