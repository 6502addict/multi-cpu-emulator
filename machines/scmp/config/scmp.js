"use strict";

/* SC/MP (INS8060) with NIBL or SCMON in the rom, and a serial line made by software or a 6850
 *
 *   em scmp                           SCMON, the window of the console (X11) : load a program with SCMON, run it with G 1000
 *   em -D software=nibl scmp          NIBL (tiny basic) in the rom
 *   em -D uart=6850 scmp              the 6850 at $FF00 (programs built by plm8 with --target scmp6850)
 *   em -net scmp                      everything on the network (telnet): the monitor on the port 8000, the console on 8001
 *   em -D console=tty:/dev/ttyS3:9600 scmp      any channel (net:8001, tty:..., file:log.txt)
 *   em -D baud=300 scmp               speed of the serial line made by software (110 by default)
 *   em -D upper=0 scmp                letters are sent as typed (NIBL only understands upper case, so
 *                                     the default is upper case for NIBL and as typed for SCMON)
 */
// ===================== user selection : change here =====================
var software_list     = [ "scmon",      // 0 : SCMON, serial monitor
                          "nibl" ];     // 1 : NIBL, tiny basic
var software_selected = 0;
// ========================================================================

loadlib("mmu");
loadlib("processor");
loadlib("device");
loadlib("monitor");
loadlib("console");

monitor.target("scmp");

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

check_options(["net", "monitor", "console", "software", "uart", "baud", "upper"]);

// the programs of the rom : the file and the end of the ram (the ram of SCMON goes up to $FEFF,
// its variables MONRAM are at $FE00 and the 6850 is at $FF00)
var softwares = {
    "scmon": { title: "SC/MP SCMON", rom: "scmon.bin", ram_last: 0xFEFF, upper: 0 },
    "nibl":  { title: "SC/MP NIBL",  rom: "nibl.bin",  ram_last: 0xEFFF, upper: 1 }
};

var software = String(options.software || software_list[software_selected]).toLowerCase();
var uart     = String(options.uart || "soft").toLowerCase();
var baud     = (typeof options.baud == "string") ? options.baud : "110";

if (!softwares[software]) {
    print("unknown software '" + software + "' : scmon or nibl");
    software = "scmon";
}

if (uart != "soft" && uart != "6850") {
    print("unknown uart '" + uart + "' : soft or 6850");
    uart = "soft";
}

// where the serial line goes : the X11 window ("console") or a channel
function serial_line() {
    if (options.console)
        return options.console;
    if (options.net)
        return "net:" + net_port() + ":any";
    return "console";
}

var line = serial_line();

// the X11 window (40 columns) is only needed when the line is the console
function attach_console() {
    if (line == "console") {
        console.attach("std_console.so", {
            cols: 40, rows: 50,
            title: softwares[software].title,
            cursor: "@",                     // block, underline, none or one character
            font: "signetics_2513.fnt",
            term: "tty"                      // tty, ansi, tvi950, vt100
        });
    }
}

// the serial line : made by software with the flag F0 and the sense input SB (it needs the processor
// first), or a 6850 ACIA at $FF00
function attach_serial() {
    var upper = (options.upper === undefined) ? softwares[software].upper : (options.upper ? 1 : 0);

    if (uart == "6850")
        device.attach("mc6850.so", 0xFF00, 0xFF01, "attach=" + line);
    else
        device.attach("scmp_tty.so", 0xFFFF, 0xFFFF, "baud=" + baud + ",clock=500000,upper=" + upper + ",attach=" + line);
}

// the machine : INS8060, no MMU, the program in the rom, the ram on top of it from $1000
function build_scmp() {
    mmu.attach("flat.so");
    processor.attach("ins8060.so");
    device.attach("void.so", 0x0000, 0xFFFF, null);
    // the program is copied by rom.so, then the RAM is put on top of it : the variables of the
    // program live in the same area, so it must stay writable (the contents of the memory stay)
    device.attach("rom.so",  0x0000, 0x0FFF, softwares[software].rom);
    device.attach("ram.so",  0x1000, softwares[software].ram_last, null);
    attach_serial();
    monitor.rom_protect(1);
}

attach_console();
build_scmp();

mmu.enable(1);
processor.reset();
monitor.start();
