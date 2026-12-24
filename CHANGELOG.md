# Changelog

All the notable changes of em are written here, the most recent first.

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
