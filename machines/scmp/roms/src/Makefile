# Makefile - builds the SC/MP ROM images: SCMON and NIBL
#
#   make            ../scmon.bin and ../nibl.bin
#   make clean      remove what was built, the .bin files included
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

all: $(OUT)/scmon.bin $(OUT)/nibl.bin

# SCMON
scmon_$(BAUD).asm: scmon.asm
	$(PREPARE)

scmon.hex: scmon_$(BAUD).asm
	$(ASM) --kas -x $@ -l scmon.lst $<

$(OUT)/scmon.bin: scmon.hex
	$(OBJCOPY) -I ihex -O binary $< $@

# NIBL
nibl_$(BAUD).asm: nibl.asm
	$(PREPARE)

nibl.hex: nibl_$(BAUD).asm
	$(ASM) --kas -x $@ -l nibl.lst $<

$(OUT)/nibl.bin: nibl.hex
	$(OBJCOPY) -I ihex -O binary $< $@

clean:
	rm -f scmon_*.asm scmon.hex scmon.lst
	rm -f nibl_*.asm nibl.hex nibl.lst
	rm -f $(OUT)/scmon.bin $(OUT)/nibl.bin

.PHONY: all clean
