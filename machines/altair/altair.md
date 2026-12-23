# Altair 8800 (8080)

Configuration: `machines/altair/config/altair.js`

## Running the systems

    em altair                       X11 console, 88-DCDD controller, CP/M 2.2b
    em -net altair                  console on the network (telnet, port 8000)
    em -D disk=tarbell altair       Tarbell controller instead of the 88-DCDD
    em -sio altair                  adds the 88-SIO board (telnet, port 8001)

ALTMON starts at the reset (prompt `*`). `B` jumps to the boot loader at $FF00, which loads CP/M from the disk:
`BOOT`, then `56K CP/M 2.2b v2.3`, prompt `A>`.

Serial boards: 88-2SIO at ports $10-$13 (channel A is the console), 88-SIO at ports $00-$01 (option `-sio`).

## Files and sources

| File | What | Source |
|------|------|--------|
| `softwares/altmon.hex` | ALTMON 1.3, loaded in ram at $F800 | deramp.com, with the agreement of Mike |
| `softwares/boot_dcdd.hex` | boot loader of the 88-DCDD at $FF00 | written for em, source `softwares/src/dcdd_boot.asm` |
| `softwares/boot_tarbell.hex` | boot loader of the Tarbell controller at $FF00 | deramp.com, with the agreement of Mike |
| `disks/cpm22b23-56k.dsk` | CP/M 2.2b v2.3, 56K, 8 inch, 337,568 bytes | deramp.com, with the agreement of Mike |
| `disks/CPM22-48K-SSSD.DSK` | CP/M 2.2, 48K, Tarbell single density | deramp.com, with the agreement of Mike |

Devices written for em: `mits-88-dcdd.c` (disk controller, 77 tracks of 32 sectors, 137 bytes), `mits-88-2sio.c`, `mits-88-sio.c`, `tarbell_sdfdc.c`.