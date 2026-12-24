# em : sources in common/ (the program and the plugins shared by the machines) and machines/<machine>/
#
# em is built and installed in $(EMPATH) (default ~/em), with the same layout as the sources :
#   $(EMPATH)/em
#   $(EMPATH)/common/{processors,mmu,devices,consoles,consoles/fonts,js}
#   $(EMPATH)/machines/<machine>/{config,devices,roms,softwares,disks}
# so that em finds its files there from any directory.
#
# The sources of the devices are all the .c files of common/devices/ and of machines/*/devices/ :
# a new device is built as soon as its file is there.

#CC = cc -O3 -pipe -ftree-loop-vectorize -fno-strict-aliasing -ffast-math -fstack-protector-all -fomit-frame-pointer -mtune=native
CC = cc -O3 -pipe -ftree-loop-vectorize -fno-strict-aliasing -fomit-frame-pointer -mtune=native
#CC = cc -O3 -pipe -fprofile-use
#CC = cc -pg
#CC = cc -g

EMPATH ?= $(HOME)/em
TARGET  = $(EMPATH)

# the headers of common/ are found by the plugins of the machines too
INCLUDES = -Icommon
PLUGIN   = -Wall -shared -fPIC $(INCLUDES)
HEADERS  = $(wildcard common/*.h)

.PHONY: all dirs duktape processors devices channels mmus consoles install clean

all: dirs duktape processors devices channels mmus consoles $(TARGET)/em

dirs:
	mkdir -p $(TARGET)/common/js $(TARGET)/common/devices $(TARGET)/common/mmu \
	         $(TARGET)/common/processors $(TARGET)/common/channels $(TARGET)/common/consoles/fonts obj

# ---------------------------------------------------------------------------------------------
# the program.  libjs.so is found next to em ($ORIGIN/common/js), so em can be run from any directory
# ---------------------------------------------------------------------------------------------
OBJS = obj/em.o obj/empath.o obj/mmu.o obj/processor.o obj/monitor.o obj/device.o obj/console.o \
       obj/sysdep.o obj/s19.o obj/ihex.o obj/channel.o obj/monchan.o

$(TARGET)/em: $(OBJS) common/js/libjs.so
	$(CC) -o $@ -export-dynamic $(OBJS) -Lcommon/js -ljs -Wl,-rpath,'$$ORIGIN/common/js' -lm -ldl

obj/%.o: common/%.c $(HEADERS)
	@mkdir -p obj
	$(CC) -Wall -c $(INCLUDES) -o $@ $<

# ---------------------------------------------------------------------------------------------
# duktape and the javascript bindings
# ---------------------------------------------------------------------------------------------
JS_SOURCES = $(addprefix common/js/,js.c jsprocessor.c jsdevice.c jsmmu.c jsconsole.c jsmonitor.c \
             duktape.c duk_trans_socket_unix.c duk_module_duktape.c)

duktape: common/js/libjs.so
	cp common/js/libjs.so $(TARGET)/common/js/

common/js/libjs.so: $(JS_SOURCES) $(HEADERS) $(wildcard common/js/*.h)
	$(CC) -shared -fPIC -Wl,-soname,libjs.so -o $@ $(JS_SOURCES)

# ---------------------------------------------------------------------------------------------
# consoles (loaded from the script with console.attach("std_console.so"))
# only console_init is exported, the font builder helpers stay private to the .so
# ---------------------------------------------------------------------------------------------
consoles: $(TARGET)/common/consoles/std_console.so

$(TARGET)/common/consoles/std_console.so: common/consoles/std_console.c common/consoles/font.c \
		common/consoles/terminal.c common/consoles/dnd.c $(wildcard common/consoles/*.h) $(HEADERS)
	$(CC) -Wall -shared -fPIC -fvisibility=hidden -o $@ \
	common/consoles/std_console.c common/consoles/font.c common/consoles/terminal.c common/consoles/dnd.c -lX11

# ---------------------------------------------------------------------------------------------
# devices : common/devices/<name>.c -> $(EMPATH)/common/devices/<name>.so
#           machines/<m>/devices/<name>.c -> $(EMPATH)/machines/<m>/devices/<name>.so
# ---------------------------------------------------------------------------------------------
COMMON_DEVICES  = $(patsubst common/devices/%.c,$(TARGET)/common/devices/%.so,$(wildcard common/devices/*.c))
MACHINE_DEVICES = $(patsubst machines/%.c,$(TARGET)/machines/%.so,$(wildcard machines/*/devices/*.c))

devices: $(COMMON_DEVICES) $(MACHINE_DEVICES)

$(TARGET)/common/devices/%.so: common/devices/%.c $(HEADERS)
	@mkdir -p $(@D)
	$(CC) $(PLUGIN) -o $@ $<

# the stem is <machine>/devices/<name>
$(TARGET)/machines/%.so: machines/%.c $(HEADERS)
	@mkdir -p $(@D)
	$(CC) $(PLUGIN) -o $@ $<

# ---------------------------------------------------------------------------------------------
# channels (serial lines of the devices) : common/channels/<scheme>.c -> $(EMPATH)/common/channels/<scheme>.so
# used with attach=<scheme>:... (net:8000, tty:/dev/ttyS0, file:capture.txt)
# ---------------------------------------------------------------------------------------------
CHANNELS = $(patsubst common/channels/%.c,$(TARGET)/common/channels/%.so,$(wildcard common/channels/*.c))

channels: $(CHANNELS)

$(TARGET)/common/channels/%.so: common/channels/%.c $(HEADERS)
	@mkdir -p $(@D)
	$(CC) $(PLUGIN) -o $@ $<

# ---------------------------------------------------------------------------------------------
# mmu
# ---------------------------------------------------------------------------------------------
mmus: $(TARGET)/common/mmu/flat.so $(TARGET)/common/mmu/dat.so $(TARGET)/common/mmu/tavernier_mmu.so

$(TARGET)/common/mmu/flat.so: common/mmu/flat.c $(HEADERS)
	$(CC) $(PLUGIN) -o $@ $<

$(TARGET)/common/mmu/dat.so: common/mmu/dat.c $(HEADERS)
	$(CC) $(PLUGIN) -DDAT_ADDRESS_BITS=20 -o $@ $<

$(TARGET)/common/mmu/tavernier_mmu.so: common/mmu/tavernier_mmu.c $(HEADERS)
	$(CC) $(PLUGIN) -o $@ $<

# ---------------------------------------------------------------------------------------------
# processors
# ---------------------------------------------------------------------------------------------
PROCESSORS     = 6502 65c02 6800 6809 ins8060 cpu8 8080 8085 2650
PROCESSORS_DIR = $(TARGET)/common/processors
PROC_CFLAGS    = $(PLUGIN)

# special definitions of one processor, named after its file (for example CFLAGS_6502 = -DSOMETHING)
CFLAGS_6502    =

processors: $(addprefix $(PROCESSORS_DIR)/,$(addsuffix .so,$(PROCESSORS))) \
            $(PROCESSORS_DIR)/R65c02.so $(PROCESSORS_DIR)/W65c02.so

# the variants of the 65c02 come from the same source
$(PROCESSORS_DIR)/R65c02.so: common/processors/65c02/65c02.c common/processors/65c02/65c02.h $(HEADERS)
	$(CC) $(PROC_CFLAGS) -DROCKWELL -o $@ $<

$(PROCESSORS_DIR)/W65c02.so: common/processors/65c02/65c02.c common/processors/65c02/65c02.h $(HEADERS)
	$(CC) $(PROC_CFLAGS) -DWDC -o $@ $<

.SECONDEXPANSION:

# one rule for all the processors : common/processors/<name>/<name>.c  ->  <name>.so
$(PROCESSORS_DIR)/%.so: common/processors/$$*/$$*.c common/processors/$$*/$$*.h $(HEADERS)
	$(CC) $(PROC_CFLAGS) $(CFLAGS_$*) -o $@ $<

# ---------------------------------------------------------------------------------------------
# install : the files em needs at run time, in $(EMPATH).  The config, roms and softwares of each
# machine always replace the installed ones (the sources of the ROMs, src/, are not installed).
# The disk images are only copied when they are newer : em writes in them, an image changed
# by em must not be lost.
# ---------------------------------------------------------------------------------------------
install: all
	cp common/consoles/fonts/*.fnt $(TARGET)/common/consoles/fonts/
	@for m in machines/*/; do \
	  name=$$(basename $$m); \
	  mkdir -p $(TARGET)/machines/$$name; \
	  for d in config roms softwares; do \
	    if [ -d $$m$$d ]; then tar --exclude=src -C $$m -cf - $$d | tar -C $(TARGET)/machines/$$name -xf -; fi; \
	  done; \
	  if [ -d $${m}disks ]; then cp -ru $${m}disks $(TARGET)/machines/$$name/; fi; \
	  for f in $$m*.md $$m*.pdf; do if [ -f $$f ]; then cp $$f $(TARGET)/machines/$$name/; fi; done; \
	done
	cp machines/*.md $(TARGET)/machines/
	if [ -d tutorial ]; then cp -r tutorial $(TARGET)/; fi
	cp README.md LICENSE gpl-3.0.txt CHANGELOG.md keyboard.txt $(TARGET)/

clean:
	rm -rf obj
	rm -f common/js/*.so common/js/*.o *~
	rm -f $(TARGET)/em $(TARGET)/common/js/*.so $(TARGET)/common/consoles/*.so \
	      $(TARGET)/common/processors/*.so $(TARGET)/common/mmu/*.so $(TARGET)/common/devices/*.so
	rm -f $(TARGET)/machines/*/devices/*.so $(TARGET)/common/channels/*.so
