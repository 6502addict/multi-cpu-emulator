"use strict";

/* SWTPC S/09 : MP-09 (6809) board with SBUG 1.8, a MP-S serial board and the FD-2 floppy controller
 * (16 addresses per SS-30 slot, a DAT for the 1 Mbyte address space)
 *
 *   em swtpc-6809                     FLEX 9, the window of the console (X11)
 *   em -net swtpc-6809                everything on the network (telnet): the monitor on the port 8000, the console on 8001
 *   em -D console=tty:/dev/ttyS3:9600 swtpc-6809      any channel (net:8001, tty:..., file:log.txt)
 *   em -D drives=A.IMA,WORK.IMA swtpc-6809            the disk images of the drives 0 and 1
 */
// ===================== user selection : change here =====================
// drive 0, drive 1 ... separated by commas
// a disk name with a "/" starts from the root of em ($EMPATH), so the whole path is needed
var drive_list     = [ "machines/swtpc/disks/flex9/flex6809.dsk,WORK.IMA" ];    // 0 : FLEX 9
var drive_selected = 0;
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

check_options(["net", "monitor", "console", "drives"]);

// where the terminal goes : the X11 window ("console") or a channel
function serial_line() {
    if (options.console)
        return options.console;
    if (options.net)
        return "net:" + net_port() + ":any";
    return "console";
}

var line   = serial_line();
var drives = (typeof options.drives == "string") ? options.drives : drive_list[drive_selected];

// the X11 window is only needed when the line is the console
function attach_console() {
    if (line == "console") {
        console.attach("std_console.so", {
            cols: 80, rows: 50,
            title: "SWTPC 6809 TVI950",
            cursor: "block",                 // block, underline, none or one character
            font: "tvi950.fnt",
            term: "tvi950",                  // tty, ansi, tvi950, vt100
            scale: 2
        });
    }
}

// the machine : 6809, DAT, ram, SBUG in rom, MP-S serial board at $E004
function build_swtpc6809() {
    mmu.attach("dat.so");
    processor.attach("6809.so");
    // by default everything is void
    device.attach("void.so", 0x00000, 0xFFFFF, null);
    // ram from $0000 to $DFFF (SBUG keeps its vectors and variables at $DFC0)
    device.attach("ram.so",  0x00000, 0x0DFFF, null);
    // dat ram from $10000 to $FFFFF
    device.attach("ram.so",  0x10000, 0xFFFFF, null);
    // dump I/O area
    device.attach("dump.so", 0x0E000, 0x0E09F, null);
    // SBUG uses the serial port at $E004
    device.attach("swtpc_mps.so", 0x0E004, 0x0E007, "attach=" + line);
    // SBUG 1.8, 2048 bytes for $F800-$FFFF and its shadow copy
    device.attach("rom.so",  0x0F800, 0x0FFFF, "sbug18.bin");
    device.attach("ram.so",  0x0F000, 0x0F7FF, null);   // RAM for the BIOS of FLEX 2.9 (SWTPC S/09) 
    device.attach("rom.so",  0x0E800, 0x0EFFF, "sbug18.bin");
    monitor.rom_protect(1);
}

// the floppy controller (FD-2 / DC-x register map), drives 0 and 1 : raw images
function attach_disk_drives() {
    device.attach("swtpc_fd2.so", 0x0E014, 0x0E01B, drives);
}

attach_console();
build_swtpc6809();
attach_disk_drives();

mmu.enable(1);
processor.reset();
monitor.start();
