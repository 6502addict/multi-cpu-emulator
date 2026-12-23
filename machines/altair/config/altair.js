"use strict";

/* ALTAIR 8800 (8080) with a 88-2SIO serial board and a disk controller
 *
 *   em altair                      X11 console, 88-DCDD controller, CP/M 2.2b
 *   em -net altair                 everything on the network (telnet) : the monitor on the port 8000,
 *                                  the console of the 88-2SIO on 8001, the 88-SIO board (if any) on 8002.
 *                                  em stops in the monitor : connect to 8001, then G in the monitor
 *   em --daemon                    em in the background, the monitor on 8000 : MACHINE altair -net ...
 *   em -D console=net:8001 altair  any channel for the console (net:8001, tty:/dev/ttyS3:9600, file:log.txt ...)
 *   em -monitor altair             the monitor on the port 8000 (telnet), the console stays in the X11 window
 *   em -D monitor=8002 altair      the monitor on another port
 *   em -D monitor=tty:/dev/ttyS3:9600 altair   any channel for the monitor (Ctrl-C stops the machine, X leaves em)
 *                                  (with a monitor on a channel, em stops in the monitor : G starts the machine)
 *   em -D disk=tarbell altair      Tarbell controller instead of the 88-DCDD
 *   em -sio altair                 adds the 88-SIO board
 */
// ===================== user selection : change here =====================
var disk_list     = [ "dcdd",           // 0 : 88-DCDD controller, CP/M 2.2b
                      "tarbell" ];      // 1 : Tarbell controller, CP/M 2.2
var disk_selected = 0;
// ========================================================================

loadlib("mmu");
loadlib("processor");
loadlib("device");
loadlib("monitor");
loadlib("console");

monitor.target("altair");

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

check_options(["net", "console", "monitor", "sio", "disk"]);

// where the serial line of the console goes : the X11 window ("console") or a channel
function serial_line() {
    if (options.console)
        return options.console;
    if (options.net)
        return "net:" + net_port() + ":any";
    return "console";
}

// the monitor is attached by em itself (-net, -monitor, --daemon) : net_port() gives the next free port
var line = serial_line();
var sio_line = options.sio ? "net:" + net_port() + ":any" : null;
var disk = options.disk || disk_list[disk_selected];

// the machine : 8080 CPU, no MMU, 64K of ram, ALTMON loaded in the ram
function build_altair() {
    mmu.attach("flat.so");
    processor.attach("8080.so");
    // by default everything is void (needed for the uninitialized area), it must be first
    device.attach("void.so", 0x0000, 0xFFFF, null);
    device.attach("ram.so",  0x0000, 0xFFFF, null);

    // the jump at $0000 to start ALTMON, as toggled on the front panel
    monitor.deposit(0x0000, [0xC3, 0x00, 0xF8]);
    monitor.load("altmon.hex");
}

// the X11 window is only needed when the serial line is the console
function attach_console() {
    if (line == "console") {
        console.attach("std_console.so", {
            cols: 80, rows: 50,
            title: "ALTAIR 8080 ANSI",
            cursor: "block",                 // block, underline, none or one character
            font: "tvi950",                  // looked for in $EMPATH/common/consoles/fonts
            term: "ansi",                    // tty, ansi, tvi950, vt100
            scale: 1.5
        });
    }
}

// the serial boards : the line A of the 88-2SIO is the console
function attach_serial() {
    device.attach_io("mits-88-2sio.so", 0x10, 0x13, "attach_a=" + line + ",attach_b=null");
    if (sio_line)
        device.attach_io("mits-88-sio.so", 0x00, 0x01, "attach=" + sio_line);
}

function attach_disk_drives() {
    if (disk == "dcdd") {
        monitor.load("boot_dcdd.hex");
        device.attach_io("mits-88-dcdd.so", 0x08, 0x0A, "machines/altair/disks/dcdd/cpm22b23-56k.dsk");
    } else if (disk == "tarbell") {
        monitor.load("boot_tarbell.hex");
        device.attach_io("wd1795.so",        0xF8, 0xFB, "machines/altair/disks/tarbell/CPM22-48K-SSSD.DSK");
        device.attach_io("tarbell_sdfdc.so", 0xFC, 0xFC, null);    // "trace=1" shows the drive selections
    } else {
        print("disk type '" + disk + "' not recognized (dcdd or tarbell), no disk attached");
    }
}

build_altair();
attach_console();
attach_serial();
attach_disk_drives();

mmu.enable(1);
monitor.set_speed(1);          // 0 for full speed
processor.reset();
monitor.start();
