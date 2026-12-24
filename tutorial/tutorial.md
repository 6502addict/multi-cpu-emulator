# em tutorial : start each machine and check that it works

Each section gives the command, what to type and what the window shows. In the tables, ⏎ is the
Return key. Every screen below was captured from em itself, in its X11 window.

em looks for its files in `$EMPATH` (default `~/em`).

**Keyboard.** The X11 console follows the layout of your keyboard. The letters are sent in upper case.

**Disks.** em writes into the disk images : keep a copy of the originals.

| Machine | Command |
|---|---|
| Apple 1 | `em apple1` |
| SWTPC 6800 | `em swtpc-6800` |
| SWTPC 6809 | `em swtpc-6809` |
| Altair 8800 | `em altair` |
| Tavernier | `em tavernier` |
| Signetics 2650 | `em 2650/pipbug` |
| SC/MP | `em scmp` |
| CPU8 | `em cpu8` |

## Apple 1 (Woz monitor)

    em apple1
    em -D cpu=65c02 apple1
    em -D cpu=6800 apple1
    em -D cpu=6809 apple1

The prompt is `\`. Dump the first 16 bytes of the monitor :

| Type | Effect |
|---|---|
| `FF00.FF0F` ⏎ | the bytes from $FF00 to $FF0F |

6502 (the default) :

![Apple 1, 6502](images/apple1_6502.png)

65C02 (the same ROM as the 6502) :

![Apple 1, 65C02](images/apple1_65c02.png)

6800 :

![Apple 1, 6800](images/apple1_6800.png)

6809 :

![Apple 1, 6809](images/apple1_6809.png)

The options `cpu=r65c02` and `cpu=w65c02` also exist.

## SWTPC 6800 (SWTBUG)

The monitor prompt is `$`. The operating system is chosen with `-D disk=`.

### FLEX 2

    em swtpc-6800

| Type | Effect |
|---|---|
| `U` | boots FLEX 2 |
| `12,23,26` ⏎ | the date (month, day, year) |
| `CAT` ⏎ | the directory |

FLEX 2 has no `DIR` command : it answers `NOT FOUND`, this is normal.

![FLEX 2](images/swtpc6800_flex2.png)

### FDOS

    em -D disk=fdos swtpc-6800

| Type | Effect |
|---|---|
| `D` | boots FDOS |
| `CATALOG` ⏎ | the directory |

`NOT READY - DISK ERROR` is sometimes shown : type the command again.

![FDOS](images/swtpc6800_fdos.png)

### DOS68

    em -D disk=dos68 swtpc-6800

| Type | Effect |
|---|---|
| `G` | runs the boot loader, DOS68 starts |
| `EXIT` ⏎ | back to SWTBUG |

This disk has no directory command : `DIR` answers `CMD NOT FOUND`.

![DOS68](images/swtpc6800_dos68.png)

### CP/68

    em -D disk=cp68 swtpc-6800

| Type | Effect |
|---|---|
| `D` | boots CP/68, the prompt is `.` |
| `DIR` ⏎ | the directory |

![CP/68](images/swtpc6800_cp68.png)

## SWTPC 6809 (SBUG 1.8, FLEX 9)

    em swtpc-6809

| Type | Effect |
|---|---|
| `U` | boots FLEX |
| `12/23/26 15/30/00` ⏎ | date and time |
| `DIR` ⏎ | the directory |

![Boot of FLEX 9](images/swtpc6809_boot.png)

End of the directory (the beginning has scrolled : Shift + Page Up shows it) :

![Directory](images/swtpc6809_dir.png)

## Altair 8800 (ALTMON, CP/M 2.2)

The monitor prompt is `*`. `J FF00` jumps to the boot loader of the disk controller : type `J`
then the address, ALTMON adds the rest.

| Type | Effect |
|---|---|
| `JFF00` | boots CP/M |
| `DIR` ⏎ | the directory |

### 88-DCDD controller

    em altair

![CP/M with the 88-DCDD](images/altair_dcdd.png)

### Tarbell controller

    em -D disk=tarbell altair

![CP/M with the Tarbell](images/altair_tarbell.png)

The option `-sio` adds the 88-SIO board.

## Tavernier 6809 (TAVBUG09, TAVDOS)

    em tavernier
    em -D speed=ivg tavernier

The second command uses the IVG09 video board instead of the serial line.

| Type | Effect |
|---|---|
| `X` ⏎ | boots TAVDOS |
| `23.12.26` ⏎ | the date (day, month, year) |
| `DIR` ⏎ or `CAT` ⏎ | the directory |

Serial line :

![TAVDOS](images/tavernier.png)

IVG09 (end of the `CAT` command) :

![TAVDOS on the IVG09](images/tavernier_ivg.png)

## Signetics 2650 (PIPBUG)

    em 2650/pipbug          serial line made by software (FLAG and SENSE)
    em 2650/pipbug2651      with a 2651 serial circuit

The prompt is `*`.

| Type | Effect |
|---|---|
| `D 0 1F` ⏎ | dumps $0000 to $001F in the paper tape format |

![PIPBUG](images/pipbug.png)

![PIPBUG 2651](images/pipbug2651.png)

## SC/MP

### SCMON

    em scmp

| Type | Effect |
|---|---|
| `D 0 1F` ⏎ | dumps the memory |

![SCMON](images/scmp_scmon.png)

### NIBL (tiny BASIC)

    em -D software=nibl scmp

| Type | Effect |
|---|---|
| `PRINT 2+3*4` ⏎ | prints 14 |

![NIBL](images/scmp_nibl.png)

## CPU8

    em cpu8

The prompt is `\`.

| Type | Effect |
|---|---|
| `0.F` ⏎ | the first 16 bytes of the monitor |

![CPU8](images/cpu8.png)

## Terminal on the network

With `-net`, the console leaves the X11 window and is reached with telnet (see the header of the
`.js` file of each machine) :

    em -net swtpc-6800
    telnet localhost 8001
