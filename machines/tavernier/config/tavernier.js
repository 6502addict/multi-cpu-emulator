"use strict";

/* TAVERNIER (6809) : CPU board with TAVBUG, MC6821 PIA, MC6850 ACIA, MC6840 timer and a WD1795 floppy controller
 *
 *   em tavernier                      the window of the console (X11)
 *   em -D disk=other.dsk tavernier    another disk image of the disks directory
 *   em -D speed=300 tavernier         serial speed set by the switches PA5 and PA6 : 110, 300, 1200 or ivg
 *   em -D speed=ivg tavernier         video board IVG09, -D scan=simple for a screen without the double scan
 *   em -trace tavernier               shows the changes of the memory page (command U of TAVBUG)
 *   em -net tavernier                 everything on the network (telnet): the monitor on the port 8000, the console on 8001
 *   em -D console=tty:/dev/ttyS3:9600 tavernier      any channel (net:8001, tty:..., file:log.txt)
 */
// ===================== user selection : change here =====================
var rom_list  = [ "tavbug09.bin" ];     // 0 : TAVBUG09, serial line and video board
var disk_list = [ "tavdos.dsk" ];       // 0 : TAVDOS, English

var rom_selected  = 0;
var disk_selected = 0;
// ========================================================================

loadlib("mmu");
loadlib("processor");
loadlib("device");
loadlib("monitor");
loadlib("console");

monitor.target("tavernier");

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

check_options(["net", "monitor", "console", "disk", "speed", "trace", "ivg_trace", "type", "type_delay", "scan", "ivg_term"]);

// -D disk=file takes the place of the disk selected above
var disk  = options.disk ? String(options.disk) : disk_list[disk_selected];
var speed = (options.speed === undefined) ? "1200" : String(options.speed);

// where the serial line goes : the X11 window ("console") or a channel
function serial_line() {
    if (speed == "ivg")
        return "null";                  // the console is the screen of the video board, not a serial line
    if (options.console)
        return options.console;
    if (options.net)
        return "net:" + net_port() + ":any";
    return "console";
}

var line = serial_line();

// the X11 window is only needed when the line is the console
function attach_console() {
    if (speed == "ivg" && !options.net) {
        // the screen of the video board IVG09 (device ivg_console, attached with the board) :
        // 80 x 24 characters, the cursor of the 6845 is drawn with the cursor of the console
        console.attach("std_console.so", {
            cols: 80, rows: 24,
            title: "TAVERNIER IVG09",
            cursor: "block",
            font: "tvi950",
            term: "tvi950",                  // the sequences used to move the cursor
            scale: 1.5,
            scan: String(options.scan || "double")   // simple : each line of the font once, double : twice
        });
    } else if (line == "console") {
        console.attach("std_console.so", {
            cols: 80, rows: 50,
            title: "TAVERNIER 6809 TVI950",
            cursor: "block",                 // block, underline, none or one character
            font: "tvi950",
            term: "tvi950",                  // tty, ansi, tvi950, vt100
            scale: 1.5
        });
    }
}

// the machine : 6809, the memory pages, ram, TAVBUG in rom
//
// The area $0000-$DFFF is in 4 pages chosen by PA0 and PA1 of the PIA (command U of TAVBUG) : the mmu
// "tavernier" gives them the physical addresses $00000 (page 0), $10000, $20000 and $30000.  The area
// $E000-$FFFF (i/o and rom) is in every page.  The page 0 is the one of the reset : the video board
// IVG09 is there, the page 1 is the ram of FLEX.
function build_tavernier() {
    var page;

    mmu.attach("tavernier_mmu.so");
    processor.attach("6809.so");
    // by default everything is void
    device.attach("void.so", 0x00000, 0x3FFFF, null);
    // ram from $0000 to $DFFF in each of the 4 pages (the video board will take its place in the page 0)
    for (page = 0; page < 4; page++)
        device.attach("ram.so", page * 0x10000, page * 0x10000 + 0xDFFF, null);
    // system ram from $EC00 to $EFFF : TAVBUG has its work area and its stack in $EF00-$EFFF
    device.attach("ram.so",  0x0EC00, 0x0EFFF, null);
    // dump I/O area
    device.attach("dump.so", 0x0E000, 0x0EBFF, null);
}

// the I/O of the board : a device is mapped up to start + length, the PIA comes before the ACIA so the
// ACIA wins at $EB04
function attach_io() {
    // the PIA at $EB00, speed= is the position of the two switches PA5 and PA6 : 110, 300, 1200 bauds
    // or ivg (the video board, TAVBUG then does not use the serial port), trace=1 prints the changes
    // of the memory page
    device.attach("tavernier_pia.so", 0xEB00, 0xEB03, "speed=" + speed + (options.trace ? ",trace=1" : ""));
    // the serial port at $EB04
    device.attach("mc6850.so",        0xEB04, 0xEB05, "attach=" + line);
    // the timer at $EB08-$EB0F (3 bits of register)
    device.attach("mc6840.so",        0xEB08, 0xEB0F, null);
}

// the video board IVG09 : in the page 0 (the one of the reset), over the ram.  The ram of the board is
// 4096 words of 12 bits at $1000-$1FFF (8 bits of data, and the 4 bits of attribute that come from the
// port A of the PIA when a byte is written), the PIA is at $2000 and the 6845 at $2080.
// Used when the serial port is the video board (speed=ivg), the keyboard is the one of the board.
function attach_ivg() {
    var trace = options.ivg_trace ? "trace=1" : "";

    device.attach("ivg_pia.so", 0x2000, 0x2003, trace + (options.type ? ",delay=" + (options.type_delay || 0) + ",type=" + options.type : ""));
    device.attach("ivg_ram.so", 0x1000, 0x1FFF, "pia=ivg_pia");
    device.attach("mc6845.so",  0x2080, 0x2081, trace);
    // the window of the console shows the board and its keyboard is the one of the board, or with -net
    // a terminal on the next port (8001) : only what changes is sent (ivg_term=ansi for an ansi terminal)
    if (options.net)
        device.attach("ivg_net.so", 0, 0, "attach=net:" + net_port() + ":any:nohold,term=" + String(options.ivg_term || "tvi950"));
    else
        device.attach("ivg_console.so", 0, 0, null);
}

// the floppy controller (WD1795) and its drive selection
function attach_disk_drives() {
    device.attach("wd1795.so",           0xE000, 0xE003, disk);
    device.attach("tavernier_drvsel.so", 0xE080, 0xE080, "trace=0");
}

// TAVBUG : the ROM is in the top of the memory, the reset vector is in $FFFE
// 4096 bytes in $F000-$FFFF (a ROM of 2048 bytes goes in $F800-$FFFF)
function attach_rom() {
    device.attach("rom.so", 0xF000, 0xFFFF, rom_list[rom_selected]);
    monitor.rom_protect(1);
}

attach_console();
build_tavernier();
attach_io();
if (speed == "ivg")
    attach_ivg();
attach_disk_drives();
attach_rom();

mmu.enable(1);
processor.reset();
monitor.set_speed(1);          // 1 MHz
monitor.start();
