# Apple 1

Configuration: `machines/apple1/config/apple1.js`

## Running the systems

    em apple1                       6502, X11 console (40 columns)
    em -D cpu=65c02 apple1          6502, 65c02, r65c02, w65c02, 6800 or 6809
    em -net apple1                  console on the network (telnet, port 8000)

The Woz monitor starts at the reset (prompt `\`). Example: `FF00.FF0F` dumps 16 bytes of the rom, `FF00R` runs a program.
The keyboard is upper case only (the device converts what is typed) and the display is 40 columns.
On a network line, BS or DEL erases with `_` as the Apple 1 does, and the end of line is CR LF.

## Files and sources

| File | What | Source |
|------|------|--------|
| `roms/wozmon6502.bin` | Woz monitor, 256 bytes at $FF00 | Steve Wozniak, 1976 |
| `roms/wozmon6800.bin` | the same ported to the 6800 | Eric Smith, 2011 (GPL v3) |
| `roms/wozmon6809.bin` | the same ported to the 6809 | converted from the version of Eric Smith (GPL v3) |

Device written for em: `apple1_pia.c` (the PIA of the keyboard and display at $D010).