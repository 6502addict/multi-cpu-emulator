# swtpc romr for the 6800 and 6809

AS68   = as68
AS09   = as09
S19BIN = s19bin
TARGET = ..
BINS = $(TARGET)/swtbug.bin $(TARGET)/sbug18.bin


.PHONY: all clean distclean
.DELETE_ON_ERROR:

all: $(BINS)


# 6800
swtbug.s19: swtbug.asm
	$(AS68) $< -v -s -o $@ -l swtbug.lst

$(TARGET)/swtbug.bin: swtbug.s19
	sed '/^S1[0-9A-F][0-9A-F][0-9A-D]/d' swtbug.s19 > swtbug.rom.s19
	$(S19BIN) swtbug.rom.s19 $(TARGET)/swtbug.bin

# 6809
sbug18.s19: sbug18.asm
	$(AS09) $< -v -s -o  $@ -l sbug18.lst

$(TARGET)/sbug18.bin: sbug18.s19
	$(S19BIN) sbug18.s19 $(TARGET)/sbug18.bin

clean:
	rm -f *.o *.lst *.s19

distclean: clean
	rm -f $(BINS)
