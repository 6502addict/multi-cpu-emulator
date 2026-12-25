# Changelog

All the notable changes of em are written here, the most recent first.

## [1.2] - 2026-12-25

### Added

* Windows version (64 bits), built under WSL with `make -f Makefile.win` : see `WINDOWS.md`.
* A file dropped on the window is typed on the keyboard, line by line, for the program that runs
  in the machine. The memory images (`.hex` `.ihx` `.s19` `.srec` `.mot` `.bin`) are loaded as
  before. With Shift held down every file is typed.
* Files of WozMon lines (`.mon`) are loaded by the command `L` of the monitor.
* Windows : a right click or Shift + Insert types the text of the clipboard.
* `mkrelease.sh` builds the Windows package too.
* Windows : the monitor on the network (`-net`), and em as a service (`--install-service`).

## [1.1] - 2026-12-24

### Added

* The console follows the keyboard layout of the system (QWERTY, AZERTY, ...).
* Option `keymap` of `console.attach()` and environment variable `EMKEYMAP`.
* The Control keys are sent to the machine (Ctrl-C sends $03).
* `keyboard.txt`.

### Changed

* The default keyboard is now the layout of the system. The former French
  AZERTY table is selected with `keymap: "azerty"` or `EMKEYMAP=azerty`.

## [1.0] - 2026-12-23

* First public release.
