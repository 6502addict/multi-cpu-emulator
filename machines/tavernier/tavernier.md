# Tavernier (6809)

Configuration: `machines/tavernier/config/tavernier.js`

## Running the systems

    em tavernier                    TAVDOS, X11 console
    em -D disk=other.dsk tavernier      another disk image
    em -D speed=300 tavernier       110, 300, 1200 (default) or ivg : the switches PA5 and PA6 of the PIA
    em -net tavernier               console on the network (telnet, port 8000)

TAVBUG starts at the reset (prompt `>`, `H` for the help). `X` loads the DOS from the cold start, `Y` returns to it.

## Files and sources

| File | What | Source |
|------|------|--------|
| `roms/tavbug09.bin` | TAVBUG09, 4096 bytes at $F000 (serial line and video board) | original Tavernier monitor, itself derived from ASSIST09 |
| `disks/tavdos.dsk` | TAVDOS, English commands and messages | minimal disk made from a private Tavernier disk, with TSC commands |

The default ROM and disk are chosen at the top of `tavernier.js`.

Devices written for em: `tavernier_pia.c`, `tavernier_drvsel.c`. Shared devices: `mc6850.c`, `mc6840.c`, `wd1795.c`.