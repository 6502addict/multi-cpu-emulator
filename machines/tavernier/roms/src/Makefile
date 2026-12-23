# swtpc romr for the 6800 and 6809

AS68   = as68
AS09   = as09
S19BIN = s19bin
TARGET = ..
BINS = $(TARGET)/tavbug09.bin


.PHONY: all clean distclean
.DELETE_ON_ERROR:

all: $(BINS)

tavbug09.s19: tavbug09.asm
	$(AS09) $< -v -s -o  $@ -l tavbug09.lst

$(TARGET)/tavbug09.bin: tavbug09.s19
	$(S19BIN) tavbug09.s19 $(TARGET)/tavbug09.bin

clean:
	rm -f *.o *.lst *.s19

distclean: clean
	rm -f $(BINS)
