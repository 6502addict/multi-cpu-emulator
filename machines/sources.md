# Sources of the files used by the machines

What each file is and where it comes from. The column "Distribution" says what is known. "Tolerated" means that no written
licence exists. A file marked "to check" must not be published before the check.

| Machine | Files | Origin | Distribution |
|---------|-------|--------|--------------|
| altair | ALTMON, CP/M disk images (`cpm22b23-56k.dsk`, `CPM22-48K-SSSD.DSK`), Tarbell boot loader | deramp.com | agreement of Mike |
| altair | Tarbell documents and sources (`softwares/src/tarbell`) | deramp.com | agreement of Mike |
| altair | `boot_dcdd.hex`, `dcdd_boot.asm` | written for em | free (em) |
| swtpc (6800) | FLEX 6800, FDOS, DOS68, CP/68, `dos68_loader.s19` | deramp.com | agreement of Mike |
| swtpc | SWTBUG (6800), SBUG 1.8 (6809) | Michael Holley's SWTPC resources (unmodified sources), mirrored on deramp.com and by the new owner of swtpc.com | tolerated : given to the community by Michael Holley (deceased) |
| swtpc (6809) | FLEX 9 minimal image `flex6809.dsk`, `WORK.IMA` | reduced from an image sent by Mike for em, to remove his personal work | implicit agreement of Mike (asked on the FUFU mailing list for a distributable image) |
| apple1 | `wozmon6502.bin` | Steve Wozniak, 1976 ; widely available | tolerated : used by many Apple 1 emulators and clones |
| apple1 | `wozmon6800.bin` | port to the 6800 by Eric Smith, 2011 | GPL v3, with the source |
| apple1 | `wozmon6809.bin` | converted to the 6809 from the port of Eric Smith | GPL v3, with the source |
| 2650 | `pipbug.bin`, `pipbug2651.bin` (version for the 2651) | source printed in a Signetics datasheet (PDF) | tolerated : discontinued processor |
| 2650 | `basic2650.pip` | built from `src/tool/basic2650` | free (em) |
| scmp | `nibl.bin`, `nible.hex` (NIBL, NIBLE) | source found on several web sites and on Facebook | tolerated : widely available |
| scmp | `scmon.bin` | written for em | free (em) |
| tavernier | `tavbug09.bin` | original Tavernier monitor, derived from ASSIST09 | tolerated : the author no longer deals with it |
| tavernier | `tavdos.dsk` | minimal disk made from a private Tavernier disk, with TSC commands | tolerated : abandonware ; Michel and Michel know it goes with em |
| cpu8 | monitor (`cmon.hex`), assembler, cpu8 tools | the cpu8 project | free (em) |

The devices and the configurations are part of em.