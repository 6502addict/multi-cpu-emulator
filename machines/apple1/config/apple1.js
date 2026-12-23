"use strict";

/* APPLE 1 with the Woz monitor, on a 6502, 65C02, 6800 or 6809
 *
 *   em apple1                         6502, the window of the console (X11)
 *   em -D cpu=65c02 apple1            6502, 65c02, r65c02, w65c02, 6800 or 6809
 *   em -net apple1                    everything on the network (telnet): the monitor on the port 8000, the console on 8001
 *   em -D console=tty:/dev/ttyS3:9600 apple1     any channel (net:8001, tty:..., file:log.txt)
 */
// ===================== user selection : change here =====================
var cpu_list     = [ "6502",            // 0
                     "65c02",           // 1
                     "r65c02",          // 2
                     "w65c02",          // 3
                     "6800",            // 4
                     "6809" ];          // 5
var cpu_selected = 0;
// ========================================================================

loadlib("mmu");
loadlib("processor");
loadlib("device");
loadlib("monitor");
loadlib("console");

monitor.target("apple1");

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

check_options(["net", "monitor", "console", "cpu"]);

// the processors : the plugin and the Woz monitor of its instruction set
var processors = {
    "6502":   { plugin: "6502.so",   rom: "wozmon6502.bin" },
    "65c02":  { plugin: "65c02.so",  rom: "wozmon6502.bin" },
    "r65c02": { plugin: "R65c02.so", rom: "wozmon6502.bin" },
    "w65c02": { plugin: "W65c02.so", rom: "wozmon6502.bin" },
    "6800":   { plugin: "6800.so",   rom: "wozmon6800.bin" },
    "6809":   { plugin: "6809.so",   rom: "wozmon6809.bin" }
};

var cpu = String(options.cpu || cpu_list[cpu_selected]).toLowerCase();

if (!processors[cpu]) {
    print("unknown processor '" + cpu + "' : 6502, 65c02, r65c02, w65c02, 6800 or 6809");
    cpu = "6502";
}

// where the keyboard and the display go : the X11 window ("console") or a channel
function serial_line() {
    if (options.console)
        return options.console;
    if (options.net)
        return "net:" + net_port() + ":any";
    return "console";
}

var line = serial_line();

// the X11 window (40 columns like the Apple 1) is only needed when the line is the console
function attach_console() {
    if (line == "console") {
        console.attach("std_console.so", {
            cols: 40, rows: 50,
            title: "APPLE1 " + cpu.toUpperCase(),
            cursor: "@",                     // block, underline, none or one character
            font: "signetics_2513.fnt",
            term: "tty"                      // tty, ansi, tvi950, vt100
        });
    }
}

// the machine : no MMU, 32K of ram, the PIA of the keyboard and display, the Woz monitor in rom
function build_apple1() {
    mmu.attach("flat.so");
    processor.attach(processors[cpu].plugin);
    // by default everything is void (needed for the uninitialized area), it must be first
    device.attach("void.so", 0x0000, 0xFFFF, null);
    device.attach("ram.so",  0x0000, 0x7FFF, null);
    // the PIA of the screen and the keyboard at $D010
    device.attach("apple1_pia.so", 0xD010, 0xD013, "attach=" + line);
    // the Woz monitor (the Replica 1 rom, with Applesoft : "replica1.bin" at $E000)
    device.attach("rom.so", 0xFF00, 0xFFFF, processors[cpu].rom);
    monitor.rom_protect(1);
}

attach_console();
build_apple1();

mmu.enable(1);
processor.reset();
monitor.start();
