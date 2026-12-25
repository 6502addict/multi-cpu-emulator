# em : a multi CPU emulator

em emulates several 8 bit machines. The processors, devices and consoles are
plugins, and each machine is described by a JavaScript configuration file.

| Machine | Processor |
|---------|-----------|
| apple1 | 6502, 65C02, 6800, 6809 |
| swtpc | 6800, 6809 |
| altair | 8080, 8085 |
| tavernier | 6809 |
| 2650 | Signetics 2650 |
| scmp | SC/MP (INS8060) |
| cpu8 | cpu8 |

The [tutorial](tutorial.pdf) shows how to boot each machine.

## Download

Linux x86_64 (needs libX11) and Windows 64 bits binaries are on the
[releases page](https://github.com/6502addict/multi-cpu-emulator/releases/latest).

### Linux

    tar -xzf em-1.2-linux-x86_64.tar.gz -C ~
    ~/em/em apple1

em looks for its files in `~/em`. If you extract it somewhere else, set
`EMPATH` to that directory:

    tar -xzf em-1.2-linux-x86_64.tar.gz -C /some/dir
    export EMPATH=/some/dir/em
    $EMPATH/em apple1

### Windows

Extract `em-1.2-windows-x86_64.zip` anywhere you can write (not under `Program Files`), then in a
command prompt :

    cd em
    em apple1

See [WINDOWS.md](WINDOWS.md).

## Build from the sources

You need a C compiler, make, the X11 headers and the X11 bitmaps
(on Debian and Ubuntu: `sudo apt install build-essential libx11-dev xbitmaps`).

    make install

This builds em and installs it in `~/em` (or in `$EMPATH`).

The Windows version is built under WSL : see [WINDOWS.md](WINDOWS.md).

## Keyboard

The console follows the keyboard layout of your system (QWERTY, AZERTY, ...).
The letters are sent in upper case.

The former built-in French AZERTY table is still available:

    export EMKEYMAP=azerty

`qwerty` and `system` both follow the layout of your system. The option
`keymap` of `console.attach()`, in the configuration of a machine, has
priority over `EMKEYMAP`.

## License

Copyright (c) Didier (6502addict).

em is free for **noncommercial** use, under the
[PolyForm Noncommercial License 1.0.0](LICENSE).
For commercial use, contact me.

This license does not cover the files written by other people, which keep
their own terms:

* Duktape, the JavaScript engine: MIT license (see the header of
  `common/js/duktape.c`).
* `wozmon6800` and `wozmon6809`: GPL v3 ([text](gpl-3.0.txt)), from the 6800
  port by Eric Smith. The sources are in `machines/apple1/roms/src`.
* The other ROMs, disk images, programs and documents under `machines/`
  belong to their authors.

If you hold the rights to one of these files and want it removed, contact me.