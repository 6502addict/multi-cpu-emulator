"use strict";

/* CPU8 : the 8 bit processor (12 bit addresses, 16 bit instructions) with 4K of ram, a MC6850 serial
 * line at $FF0 and its monitor loaded in the ram at $000 (no rom : JSR stores the return address
 * in the first two bytes of the subroutine, so nothing can be protected)
 *
 *   em cpu8                           the window of the console (X11)
 *   em -net cpu8                      everything on the network (telnet): the monitor on the port 8000, the console on 8001
 *   em -D console=tty:/dev/ttyS3:9600 cpu8      any channel (net:8001, tty:..., file:log.txt)
 *   em -D firmware=other.hex cpu8      another monitor, an Intel hex file of the softwares directory
 */
// ===================== user selection : change here =====================
var firmware_list     = [ "cmon.hex" ];     // 0 : the monitor
var firmware_selected = 0;
// ========================================================================

loadlib("mmu");
loadlib("processor");
loadlib("device");
loadlib("monitor");
loadlib("console");

monitor.target("cpu8");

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

check_options(["net", "console", "monitor", "firmware"]);

// where the serial line goes : the X11 window ("console") or a channel
function serial_line() {
    if (options.console)
        return options.console;
    if (options.net)
        return "net:" + net_port() + ":any";
    return "console";
}

var line    = serial_line();
var monitor_file = (typeof options.firmware == "string") ? options.firmware : firmware_list[firmware_selected];

// the X11 window is only needed when the line is the console
function attach_console() {

    if (line == "console") {
	console.attach("std_console.so", {
	    cols: 80, rows: 48,
            title: "CPU8",
	    cursor: "block",                 // block, underline, none or one character
	    font: "tvi950",                  // looked for in $EMPATH/common/consoles/fonts
	    term: "ansi",                    // tty, ansi, tvi950, vt100
	    scale: 1.5
	});

	/*
        console.attach("std_console.so", {
            cols: 80, rows: 25,
            title: "CPU8",
            cursor: "block",                 // block, underline, none or one character
            font: "tvi950.fnt",
            term: "ansi"                     // tty, ansi, tvi950, vt100
            });
	    */
    }
}

// the machine : cpu8, no MMU, 4K of ram, the serial line at $FF0
function build_cpu8() {
    mmu.attach("flat.so");
    processor.attach("cpu8.so");
    // by default everything is void (needed for the uninitialized area), it must be first
    device.attach("void.so", 0x000, 0xFFF, null);
    device.attach("ram.so",  0x000, 0xFFF, null);
    // the MC6850 serial line, the registers at $FF0 (control/status) and $FF1 (data)
    device.attach("mc6850.so", 0xFF0, 0xFF1, "attach=" + line);
}

// the monitor starts at $000 (reset : PC = $000), a program is run from $300
function load_monitor() {
    monitor.load(monitor_file);
}

attach_console();
build_cpu8();
load_monitor();

mmu.enable(1);
processor.reset();
monitor.start();
