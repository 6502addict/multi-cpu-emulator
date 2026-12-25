# SWTPC 6800 and S/09 (6809)

Configurations: `machines/swtpc/config/swtpc-6800.js` (4 addresses per SS-30 slot) and `swtpc-6809.js` (16 addresses per slot, DAT).

## Running the systems

    em swtpc-6800                      FLEX
    em -D disk=fdos swtpc-6800         flex, fdos, dos68 or cp68
    em swtpc-6809                      FLEX 9, drives flex6809.dsk and WORK.IMA
    em -D drives=A.IMA,B.IMA swtpc-6809
    em -net swtpc-6800                 on the network (telnet) : monitor on port 8000, console on 8001

SWTBUG (6800, prompt `$`) and SBUG 1.8 (6809, prompt `>`) start at the reset.
The terminal is a TVI950: with `-net` the terminal program (ZOC) must emulate it.

| System | How to start |
|--------|--------------|
| FLEX, FDOS, CP/68 (6800) | `D` or `U` (boot of the disk) |
| DOS68 (6800) | does not start with `D` or `U` : it has its own boot loader, loaded in ram by the configuration, start it with `J BC00` |
| FLEX 9 (6809) | `U` at the SBUG prompt `>` (`D` is for the 8 inch DMAF2 controller) |

## Files and sources

| File | What | Source |
|------|------|--------|
| `roms/swtbug.bin` | SWTBUG, 1 Kbyte (E000, shadow at FC00) | Michael Holley's SWTPC site, unmodified source |
| `roms/sbug18.bin` | SBUG 1.8, 2 Kbytes | Michael Holley's SWTPC site, unmodified source |
| `softwares/dos68_loader.s19` | boot loader of DOS68 (ram $BC00, start vector in $A048) | deramp.com, with the agreement of Mike |
| `disks/flex2/6800FLEX.DSK` | FLEX 6800 | deramp.com, with the agreement of Mike |
| `disks/fdos/FDOSMPS.DSK` | FDOS | deramp.com, with the agreement of Mike |
| `disks/dos68/DOS68-v5.1-SS.DSK` | DOS68 5.1 | deramp.com, with the agreement of Mike |
| `disks/cp68/CP68.DSK` | CP/68 | deramp.com, with the agreement of Mike |
| `disks/flex9/flex6809.dsk`, `disks/WORK.IMA` | FLEX 9 (6809) and a work disk | minimal image made from an image sent by Mike |

Devices written for em: `swtpc_mps.c` (MP-S serial board, a 6850), `swtpc_fd2.c` (floppy controller).