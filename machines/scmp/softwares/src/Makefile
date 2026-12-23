# Makefile - builds the NIBLE hex file
#
#   make            ../nible.hex
#   make clean      remove what was built, the .hex files included
#
# The sources are timed for 500000 microcycles per second and 110 baud, as
# em expects (scmp.js) : they are then assembled unchanged.  For another
# machine the serial delays are recomputed, for example on the FPGA :
#   make clean && make UCYCLE_HZ=25000000 BAUD=9600

TOOLS     ?= $(HOME)/bin
ASM       ?= $(TOOLS)/cpu8060asm
RETIME    ?= $(TOOLS)/cpu8060baud
OBJCOPY   ?= objcopy
UCYCLE_HZ ?= 500000
BAUD      ?= 110
OUT       ?= ..

ifeq ($(UCYCLE_HZ)-$(BAUD),500000-110)
PREPARE    = cp $< $@
else
PREPARE    = $(RETIME) $(UCYCLE_HZ) $(BAUD) $< $@
endif

all: $(OUT)/nible.hex

# NIBLE
nible_$(BAUD).asm: nible.asm
	$(PREPARE)

$(OUT)/nible.hex: nible_$(BAUD).asm
	$(ASM) --kas -x $@ -l nible.lst $<

clean:
	rm -f nible_*.asm nible.hex nible.lst
	rm -f $(OUT)/nible.hex

.PHONY: all clean
