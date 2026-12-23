#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>

#include "../machine.h"

#define MC6829_TASKS      4
#define MC6829_PAGES      32     /* 32 x 2 KB = 64 KB */
#define MC6829_PAGE_SHIFT 11     /* 2^11 = 2048 bytes */
#define MC6829_PAGE_MASK  0x07FF

/* Exemple de fenêtre de registres MMU (à ajuster selon le décodage de la carte) */
#define MC6829_REG_BASE   0xFF90
#define MC6829_REG_END    0xFF93

static uint8_t  map_ram[MC6829_TASKS][MC6829_PAGES];
static uint8_t  task_reg = 0;        /* 0..3 */
static uint8_t  reg_index = 0;       /* index de page 0..31 pour chargement séquentiel */

static inline uint32_t mc6829_translate(uint16_t addr) {
    uint8_t task = task_reg & 0x03;
    uint8_t page = (addr >> MC6829_PAGE_SHIFT) & 0x1F;
    uint8_t phys_hi = map_ram[task][page];

    /* Combine les bits hauts de traduction et l'offset 2 Ko */
    return ((uint32_t)phys_hi << MC6829_PAGE_SHIFT) | (addr & MC6829_PAGE_MASK);
}

static void mc6829_reset(Machine *machine) {
    (void)machine;
    task_reg = 0;
    reg_index = 0;
    for (int t = 0; t < MC6829_TASKS; t++) {
        for (int p = 0; p < MC6829_PAGES; p++) {
            /* Identité par défaut au reset */
            map_ram[t][p] = p;
        }
    }
}

static uint8_t mc6829_read(Machine *machine, uint16_t addr) {
    if (addr >= MC6829_REG_BASE && addr <= MC6829_REG_END) {
        switch (addr & 0x03) {
            case 0: return task_reg;
            case 1: return reg_index;
            case 2: return map_ram[task_reg & 0x03][reg_index & 0x1F];
            default: return 0xFF;
        }
    }

    uint32_t paddr = mc6829_translate(addr);
    return (*machine->devicetable[machine->device[paddr]].read)(machine, paddr);
}

static void mc6829_write(Machine *machine, uint16_t addr, uint8_t value) {
    if (addr >= MC6829_REG_BASE && addr <= MC6829_REG_END) {
        switch (addr & 0x03) {
            case 0:
                task_reg = value & 0x03;
                break;
            case 1:
                reg_index = value & 0x1F;
                break;
            case 2:
                map_ram[task_reg & 0x03][reg_index & 0x1F] = value;
                reg_index = (reg_index + 1) & 0x1F;
                break;
            default:
                break;
        }
        return;
    }

    uint32_t paddr = mc6829_translate(addr);
    (*machine->devicetable[machine->device[paddr]].write)(machine, paddr, value);
}

static uint8_t mc6829_dump(Machine *machine, uint8_t **data) {
    (void)machine;
    *data = &map_ram[0][0];
    return sizeof(map_ram);
}
