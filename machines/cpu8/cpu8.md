# CPU8

Configuration: `machines/cpu8/config/cpu8.js`

## Running the systems

    em cpu8                         X11 console
    em -net cpu8                    console on the network (telnet, port 8000)
    em -D firmware=other.hex cpu8   another monitor (an Intel hex file of the softwares directory)

12-bit addresses, 4K of ram without protection (JSR stores the return address in the first two bytes of the subroutine),
MC6850 serial line at $FF0 (control/status) and $FF1 (data). The monitor is loaded at $000 and starts at the reset
(prompt `\`). A program is run from $300.

## Files and sources

| File | What | Source |
|------|------|--------|
| `softwares/cmon.hex` | the monitor (cmon), Intel hex | cpu8 project |

The monitor is rebuilt with `make` in `softwares/src` (plm8, cpu8opt, cpu8asm).