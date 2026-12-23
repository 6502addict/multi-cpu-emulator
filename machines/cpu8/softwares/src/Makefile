# Makefile - builds the cpu8 monitor from its PL/M source
#
#   make            ../cmon.hex
#   make clean      remove what was built, ../cmon.hex included

TOOLS    ?= $(HOME)/bin
PLM8     ?= $(TOOLS)/plm8
OPT      ?= $(TOOLS)/cpu8opt
ASM      ?= $(TOOLS)/cpu8asm
INCLUDES ?= $(HOME)/lib/cpu8/includes
OUT      ?= ..

NAME      = cmon
BUILD     = build

# options read from the first line of the program :  /* PLM8ARGS: -o 0 */
PLM8ARGS  = $(shell sed -n '1s/.*PLM8ARGS: *\(.*[^ ]\) *\*\/.*/\1/p' $(NAME).plm)

# a failed command must not leave an empty file behind
.DELETE_ON_ERROR:

all: $(OUT)/$(NAME).hex

$(BUILD)/$(NAME).raw.asm: $(NAME).plm $(wildcard $(INCLUDES)/*.inc)
	mkdir -p $(BUILD)
	$(PLM8) $(PLM8ARGS) -I $(INCLUDES) -s $(NAME).plm > $@

$(BUILD)/$(NAME).asm: $(BUILD)/$(NAME).raw.asm
	$(OPT) < $< > $@

# the assembler writes its files next to the source, so it runs in $(BUILD)
$(BUILD)/$(NAME).hex: $(BUILD)/$(NAME).asm
	cd $(BUILD) && $(ASM) -I$(INCLUDES) $(NAME).asm

$(OUT)/$(NAME).hex: $(BUILD)/$(NAME).hex
	cp $< $@

clean:
	rm -rf $(BUILD)
	rm -f $(OUT)/$(NAME).hex

.PHONY: all clean
