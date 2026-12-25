"use strict";

/* SWTPC 6800 with SWTBUG, a MP-S serial board and the FD-2 floppy controller (4 addresses per SS-30 slot)
 *
 *   em swtpc-6800                     FLEX, the window of the console (X11)
 *   em -D disk=dos68 swtpc-6800       flex, fdos, dos68 or cp68 (DOS68 has its own boot loader : after the
 *                                     reset type G BC00 in SWTBUG, the loader is in the ram at $BC00)
 *   em -net swtpc-6800                everything on the network (telnet): the monitor on the port 8000, the console on 8001
 *   em -D console=tty:/dev/ttyS3:9600 swtpc-6800      any channel (net:8001, tty:..., file:log.txt)
 */
// ===================== user selection : change here =====================
// a disk name with a "/" starts from the root of em ($EMPATH), so the whole path is needed
var disk_dir = "machines/swtpc/disks/";

var system_list     = [ "flex",         // 0 : FLEX 2
                        "fdos",         // 1 : FDOS
                        "dos68",        // 2 : DOS68
                        "cp68" ];       // 3 : CP/68
var system_selected = 0;

// the operating systems : the disk image (and its drives) and the ram that each one needs
// the ram runs from $0000 to $7FFF, "ram" is the second block (the first 32 bytes after the I/O are kept free)
var systems = {
    "flex":  { disk: disk_dir + "flex2/6800FLEX.DSK",         ram_first: 0xA000, ram_last: 0xBFFF },
    "fdos":  { disk: disk_dir + "fdos/FDOSMPS.DSK:0",         ram_first: 0xA000, ram_last: 0xBFFF },
    "dos68": { disk: disk_dir + "dos68/DOS68-v5.1-SS.DSK:0",  ram_first: 0x8020, ram_last: 0xDFFF, boot: "dos68_loader.s19" },
    "cp68":  { disk: disk_dir + "cp68/CP68.DSK:01",           ram_first: 0xA000, ram_last: 0xDFFF }
};
// ========================================================================

loadlib("mmu");
loadlib("processor");
loadlib("device");
loadlib("monitor");
loadlib("console");

monitor.target("swtpc");

// the options of this configuration : a name that is not in the list is a typing error
function check_options(known) {
    var name, i, found;

    for (name in options) {
        found = false;
        for (i = 0; i < known.length; i++)
            if (known[i] == name)
                found = true;
        if (!found)
            print("warning: unknown option '" + name + "' (known: " + known.join(", ") + ")");
    }
}

check_options(["net", "monitor", "console", "disk"]);


// -D disk=name takes the place of the system selected above
var system = String(options.disk || system_list[system_selected]).toLowerCase();

if (!systems[system]) {
    print("unknown disk '" + system + "' : flex, fdos, dos68 or cp68");
    system = "flex";
}

// where the terminal goes : the X11 window ("console") or a channel
function serial_line() {
    if (options.console)
        return options.console;
    if (options.net)
        return "net:" + net_port() + ":any";
    return "console";
}

var line = serial_line();

// the X11 window is only needed when the line is the console
function attach_console() {
    if (line == "console") {
    console.attach("std_console.so", {
	cols: 80, rows: 50,
        title: "SWTPC 6800 " + system.toUpperCase(),
	cursor: "block",                 // block, underline, none or one character
	font: "tvi950.fnt",              // looked for in $EMPATH/common/consoles/fonts
	term: "tvi950",                  // tty, ansi, tvi950, vt100
	scale: 1.5
    });

	/*
        console.attach("std_console.so", {
            cols: 80, rows: 50,
            title: "SWTPC 6800 " + system.toUpperCase(),
            cursor: "block",                 // block, underline, none or one character
            font: "tvi950.fnt",
            term: "tvi950"                   // tty, ansi, tvi950, vt100
            });
	    */
    }
}

// the machine : 6800, no MMU, ram, SWTBUG in rom, MP-S serial board at $8004
function build_swtpc6800() {
    mmu.attach("flat.so");
    processor.attach("6800.so");
    // by default everything is void (needed for the uninitialized area), it must be first
    device.attach("void.so", 0x0000, 0xFFFF, null);
    device.attach("ram.so",  0x0000, 0x7FFF, null);
    device.attach("ram.so",  systems[system].ram_first, systems[system].ram_last, null);
    // the MP-S serial board, slot 1 of the SS-30 bus
    device.attach("swtpc_mps.so", 0x8004, 0x8007, "attach=" + line);
    // SWTBUG at $E000 and its shadow copy at $FC00 for the vectors
    device.attach("rom.so",  0xE000, 0xE7FF, "swtbug.bin");
    device.attach("rom.so",  0xFC00, 0xFFFF, "swtbug.bin");
    monitor.rom_protect(1);
}

// the floppy controller, with the disk image of the system
function attach_disk_drives() {
    device.attach("swtpc_fd2.so", 0x8014, 0x801B, systems[system].disk);
    // a system with its own boot loader : it is loaded in the ram (SWTBUG D and U do not boot it)
    if (systems[system].boot)
        monitor.load(systems[system].boot);
}

attach_console();
build_swtpc6800();
attach_disk_drives();

mmu.enable(1);
processor.reset();
monitor.start();
