# SC/MP (INS8060)

Configuration: `machines/scmp/config/scmp.js`

## Running the systems

    em scmp                         SCMON, X11 console
    em -D software=nibl scmp        NIBL (tiny basic)
    em -D uart=6850 scmp            6850 ACIA at $FF00 instead of the serial line made by software
    em -D baud=300 scmp             speed of the serial line made by software (110 by default)
    em -net scmp                    console on the network (telnet, port 8000)

SCMON (prompt `> `) loads any program (the monitor commands), `G 1000` runs a program at $1000.
NIBL only understands upper case: the letters typed are changed to upper case (option `upper`, on for NIBL only).
NIBL and SCMON are in the rom at $0000-$0FFF, the ram is above.

## Files and sources

| File | What | Source |
|------|------|--------|
| `roms/scmon.bin` | SCMON | written for em |
| `roms/nibl.bin` | NIBL, tiny basic | NIBL source, widely available |
| `softwares/nible.hex` | NIBL extended | NIBLE source, widely available |

Device written for em: `scmp_tty.c` (serial line made by software with the flag F0 and the sense input SB, timed by the
microcycles of the core).