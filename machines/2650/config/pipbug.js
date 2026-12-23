"use strict";

// Signetics 2650A running PIPBUG (application memo M20, April 1979)
//
//   $0000-$03FF  PIPBUG (roms/pipbug.bin), 1K ROM
//   $0400-$7FFF  RAM (PIPBUG uses $0400-$0436 for its variables)
//   serial line  FLAG (output) and SENSE (input) of the 2650, 110 bauds, bit banged by PIPBUG :
//                the device tty2650.so decodes them (see its header for the parameters)
//
// The console is the window of em.  With  em -net  the line goes to a terminal program on the
// port net_port() instead :
//
//   em -net pipbug.js    then   telnet localhost 8001    (or ZOC, raw TCP)
//
// PIPBUG commands (upper case) :  A aaaa  alter memory,  B i aaaa  set breakpoint i,  C i  clear it,
// D ssss eeee  dump to papertape,  G aaaa  goto,  L  load from papertape,  S n  see/set registers.

loadlib("mmu");
loadlib("processor");
loadlib("device");
loadlib("monitor");
loadlib("console");

monitor.target("2650");

var net = (typeof options !== "undefined" && options.net);

if (!net) {
    console.attach("std_console.so", {
	cols: 80, rows: 48,
        title: "SIGNETICS 2650 PIPBUG",
	cursor: "block",                 // block, underline, none or one character
	font: "tvi950",                  // looked for in $EMPATH/common/consoles/fonts
	term: "ansi",                    // tty, ansi, tvi950, vt100
	scale: 1.5
    });
}


mmu.attach("flat.so");
processor.attach("2650.so");
device.attach("void.so",  0x0000, 0x7FFF, null);
device.attach("rom.so",   0x0000, 0x03FF, "pipbug.bin");
device.attach("ram.so",   0x0400, 0x7FFE, null);
device.attach("tty2650.so", 0x7FFF, 0x7FFF,
              net ? "baud=110,clock=1000000,attach=net:" + net_port() + ":any:nohold" : "baud=110,clock=1000000");

monitor.rom_protect(1);
mmu.enable(1);
processor.reset();
monitor.start();
