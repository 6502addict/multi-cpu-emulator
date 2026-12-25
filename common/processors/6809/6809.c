/*
 * 6809.c - Motorola 6809 processor core for the em emulator
 *
 * Written in the same spirit as 6800.c: one instruction per exec() call,
 * every memory access goes through MMURead / MMUWrite.
 * Cycle counts are the official ones from the Motorola datasheet
 * (machine->ticks holds the cycles of the last instruction).
 *
 * Registers : A B (D = A:B) X Y U S PC DP CC
 * Interrupts: machine->pending bits I_IRQ I_FIRQ I_NMI, set by devices
 *             (a device can raise FIRQ with machine->pending |= I_FIRQ)
 * SYNC and CWAI halt the CPU with I_WAI set in machine->pending.
 */

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/types.h>
#include <string.h>
#include <strings.h>
#include <assert.h>
#include <ctype.h>

#include "../../machine.h"
#include "../../sysdep.h"
#include "../../monitor.h"
#include "6809.h"

/* ------------------------------------------------------------------ */
/* opcode tables (generated, see gentab.py): page 0, page 1 ($10), page 2 ($11) */

static Opcode optable0[256] = {
  { "NEG", 6, 2, A_DIR }, /* 00 */
  { "???", 0, 1, A_ILL }, /* 01 */
  { "???", 0, 1, A_ILL }, /* 02 */
  { "COM", 6, 2, A_DIR }, /* 03 */
  { "LSR", 6, 2, A_DIR }, /* 04 */
  { "???", 0, 1, A_ILL }, /* 05 */
  { "ROR", 6, 2, A_DIR }, /* 06 */
  { "ASR", 6, 2, A_DIR }, /* 07 */
  { "ASL", 6, 2, A_DIR }, /* 08 */
  { "ROL", 6, 2, A_DIR }, /* 09 */
  { "DEC", 6, 2, A_DIR }, /* 0A */
  { "???", 0, 1, A_ILL }, /* 0B */
  { "INC", 6, 2, A_DIR }, /* 0C */
  { "TST", 6, 2, A_DIR }, /* 0D */
  { "JMP", 3, 2, A_DIR }, /* 0E */
  { "CLR", 6, 2, A_DIR }, /* 0F */
  { "???", 0, 1, A_ILL }, /* 10 */
  { "???", 0, 1, A_ILL }, /* 11 */
  { "NOP", 2, 1, A_INH }, /* 12 */
  { "SYNC", 4, 1, A_INH }, /* 13 */
  { "???", 0, 1, A_ILL }, /* 14 */
  { "???", 0, 1, A_ILL }, /* 15 */
  { "LBRA", 5, 3, A_LREL }, /* 16 */
  { "LBSR", 9, 3, A_LREL }, /* 17 */
  { "???", 0, 1, A_ILL }, /* 18 */
  { "DAA", 2, 1, A_INH }, /* 19 */
  { "ORCC", 3, 2, A_IMM }, /* 1A */
  { "???", 0, 1, A_ILL }, /* 1B */
  { "ANDCC", 3, 2, A_IMM }, /* 1C */
  { "SEX", 2, 1, A_INH }, /* 1D */
  { "EXG", 8, 2, A_REG }, /* 1E */
  { "TFR", 6, 2, A_REG }, /* 1F */
  { "BRA", 3, 2, A_REL }, /* 20 */
  { "BRN", 3, 2, A_REL }, /* 21 */
  { "BHI", 3, 2, A_REL }, /* 22 */
  { "BLS", 3, 2, A_REL }, /* 23 */
  { "BCC", 3, 2, A_REL }, /* 24 */
  { "BCS", 3, 2, A_REL }, /* 25 */
  { "BNE", 3, 2, A_REL }, /* 26 */
  { "BEQ", 3, 2, A_REL }, /* 27 */
  { "BVC", 3, 2, A_REL }, /* 28 */
  { "BVS", 3, 2, A_REL }, /* 29 */
  { "BPL", 3, 2, A_REL }, /* 2A */
  { "BMI", 3, 2, A_REL }, /* 2B */
  { "BGE", 3, 2, A_REL }, /* 2C */
  { "BLT", 3, 2, A_REL }, /* 2D */
  { "BGT", 3, 2, A_REL }, /* 2E */
  { "BLE", 3, 2, A_REL }, /* 2F */
  { "LEAX", 4, 2, A_IND }, /* 30 */
  { "LEAY", 4, 2, A_IND }, /* 31 */
  { "LEAS", 4, 2, A_IND }, /* 32 */
  { "LEAU", 4, 2, A_IND }, /* 33 */
  { "PSHS", 5, 2, A_STK }, /* 34 */
  { "PULS", 5, 2, A_STK }, /* 35 */
  { "PSHU", 5, 2, A_STK }, /* 36 */
  { "PULU", 5, 2, A_STK }, /* 37 */
  { "???", 0, 1, A_ILL }, /* 38 */
  { "RTS", 5, 1, A_INH }, /* 39 */
  { "ABX", 3, 1, A_INH }, /* 3A */
  { "RTI", 6, 1, A_INH }, /* 3B */
  { "CWAI", 20, 2, A_IMM }, /* 3C */
  { "MUL", 11, 1, A_INH }, /* 3D */
  { "???", 0, 1, A_ILL }, /* 3E */
  { "SWI", 19, 1, A_INH }, /* 3F */
  { "NEGA", 2, 1, A_INH }, /* 40 */
  { "???", 0, 1, A_ILL }, /* 41 */
  { "???", 0, 1, A_ILL }, /* 42 */
  { "COMA", 2, 1, A_INH }, /* 43 */
  { "LSRA", 2, 1, A_INH }, /* 44 */
  { "???", 0, 1, A_ILL }, /* 45 */
  { "RORA", 2, 1, A_INH }, /* 46 */
  { "ASRA", 2, 1, A_INH }, /* 47 */
  { "ASLA", 2, 1, A_INH }, /* 48 */
  { "ROLA", 2, 1, A_INH }, /* 49 */
  { "DECA", 2, 1, A_INH }, /* 4A */
  { "???", 0, 1, A_ILL }, /* 4B */
  { "INCA", 2, 1, A_INH }, /* 4C */
  { "TSTA", 2, 1, A_INH }, /* 4D */
  { "???", 0, 1, A_ILL }, /* 4E */
  { "CLRA", 2, 1, A_INH }, /* 4F */
  { "NEGB", 2, 1, A_INH }, /* 50 */
  { "???", 0, 1, A_ILL }, /* 51 */
  { "???", 0, 1, A_ILL }, /* 52 */
  { "COMB", 2, 1, A_INH }, /* 53 */
  { "LSRB", 2, 1, A_INH }, /* 54 */
  { "???", 0, 1, A_ILL }, /* 55 */
  { "RORB", 2, 1, A_INH }, /* 56 */
  { "ASRB", 2, 1, A_INH }, /* 57 */
  { "ASLB", 2, 1, A_INH }, /* 58 */
  { "ROLB", 2, 1, A_INH }, /* 59 */
  { "DECB", 2, 1, A_INH }, /* 5A */
  { "???", 0, 1, A_ILL }, /* 5B */
  { "INCB", 2, 1, A_INH }, /* 5C */
  { "TSTB", 2, 1, A_INH }, /* 5D */
  { "???", 0, 1, A_ILL }, /* 5E */
  { "CLRB", 2, 1, A_INH }, /* 5F */
  { "NEG", 6, 2, A_IND }, /* 60 */
  { "???", 0, 1, A_ILL }, /* 61 */
  { "???", 0, 1, A_ILL }, /* 62 */
  { "COM", 6, 2, A_IND }, /* 63 */
  { "LSR", 6, 2, A_IND }, /* 64 */
  { "???", 0, 1, A_ILL }, /* 65 */
  { "ROR", 6, 2, A_IND }, /* 66 */
  { "ASR", 6, 2, A_IND }, /* 67 */
  { "ASL", 6, 2, A_IND }, /* 68 */
  { "ROL", 6, 2, A_IND }, /* 69 */
  { "DEC", 6, 2, A_IND }, /* 6A */
  { "???", 0, 1, A_ILL }, /* 6B */
  { "INC", 6, 2, A_IND }, /* 6C */
  { "TST", 6, 2, A_IND }, /* 6D */
  { "JMP", 3, 2, A_IND }, /* 6E */
  { "CLR", 6, 2, A_IND }, /* 6F */
  { "NEG", 7, 3, A_EXT }, /* 70 */
  { "???", 0, 1, A_ILL }, /* 71 */
  { "???", 0, 1, A_ILL }, /* 72 */
  { "COM", 7, 3, A_EXT }, /* 73 */
  { "LSR", 7, 3, A_EXT }, /* 74 */
  { "???", 0, 1, A_ILL }, /* 75 */
  { "ROR", 7, 3, A_EXT }, /* 76 */
  { "ASR", 7, 3, A_EXT }, /* 77 */
  { "ASL", 7, 3, A_EXT }, /* 78 */
  { "ROL", 7, 3, A_EXT }, /* 79 */
  { "DEC", 7, 3, A_EXT }, /* 7A */
  { "???", 0, 1, A_ILL }, /* 7B */
  { "INC", 7, 3, A_EXT }, /* 7C */
  { "TST", 7, 3, A_EXT }, /* 7D */
  { "JMP", 4, 3, A_EXT }, /* 7E */
  { "CLR", 7, 3, A_EXT }, /* 7F */
  { "SUBA", 2, 2, A_IMM }, /* 80 */
  { "CMPA", 2, 2, A_IMM }, /* 81 */
  { "SBCA", 2, 2, A_IMM }, /* 82 */
  { "SUBD", 4, 3, A_IMM }, /* 83 */
  { "ANDA", 2, 2, A_IMM }, /* 84 */
  { "BITA", 2, 2, A_IMM }, /* 85 */
  { "LDA", 2, 2, A_IMM }, /* 86 */
  { "???", 0, 1, A_ILL }, /* 87 */
  { "EORA", 2, 2, A_IMM }, /* 88 */
  { "ADCA", 2, 2, A_IMM }, /* 89 */
  { "ORA", 2, 2, A_IMM }, /* 8A */
  { "ADDA", 2, 2, A_IMM }, /* 8B */
  { "CMPX", 4, 3, A_IMM }, /* 8C */
  { "BSR", 7, 2, A_REL }, /* 8D */
  { "LDX", 3, 3, A_IMM }, /* 8E */
  { "???", 0, 1, A_ILL }, /* 8F */
  { "SUBA", 4, 2, A_DIR }, /* 90 */
  { "CMPA", 4, 2, A_DIR }, /* 91 */
  { "SBCA", 4, 2, A_DIR }, /* 92 */
  { "SUBD", 6, 2, A_DIR }, /* 93 */
  { "ANDA", 4, 2, A_DIR }, /* 94 */
  { "BITA", 4, 2, A_DIR }, /* 95 */
  { "LDA", 4, 2, A_DIR }, /* 96 */
  { "STA", 4, 2, A_DIR }, /* 97 */
  { "EORA", 4, 2, A_DIR }, /* 98 */
  { "ADCA", 4, 2, A_DIR }, /* 99 */
  { "ORA", 4, 2, A_DIR }, /* 9A */
  { "ADDA", 4, 2, A_DIR }, /* 9B */
  { "CMPX", 6, 2, A_DIR }, /* 9C */
  { "JSR", 7, 2, A_DIR }, /* 9D */
  { "LDX", 5, 2, A_DIR }, /* 9E */
  { "STX", 5, 2, A_DIR }, /* 9F */
  { "SUBA", 4, 2, A_IND }, /* A0 */
  { "CMPA", 4, 2, A_IND }, /* A1 */
  { "SBCA", 4, 2, A_IND }, /* A2 */
  { "SUBD", 6, 2, A_IND }, /* A3 */
  { "ANDA", 4, 2, A_IND }, /* A4 */
  { "BITA", 4, 2, A_IND }, /* A5 */
  { "LDA", 4, 2, A_IND }, /* A6 */
  { "STA", 4, 2, A_IND }, /* A7 */
  { "EORA", 4, 2, A_IND }, /* A8 */
  { "ADCA", 4, 2, A_IND }, /* A9 */
  { "ORA", 4, 2, A_IND }, /* AA */
  { "ADDA", 4, 2, A_IND }, /* AB */
  { "CMPX", 6, 2, A_IND }, /* AC */
  { "JSR", 7, 2, A_IND }, /* AD */
  { "LDX", 5, 2, A_IND }, /* AE */
  { "STX", 5, 2, A_IND }, /* AF */
  { "SUBA", 5, 3, A_EXT }, /* B0 */
  { "CMPA", 5, 3, A_EXT }, /* B1 */
  { "SBCA", 5, 3, A_EXT }, /* B2 */
  { "SUBD", 7, 3, A_EXT }, /* B3 */
  { "ANDA", 5, 3, A_EXT }, /* B4 */
  { "BITA", 5, 3, A_EXT }, /* B5 */
  { "LDA", 5, 3, A_EXT }, /* B6 */
  { "STA", 5, 3, A_EXT }, /* B7 */
  { "EORA", 5, 3, A_EXT }, /* B8 */
  { "ADCA", 5, 3, A_EXT }, /* B9 */
  { "ORA", 5, 3, A_EXT }, /* BA */
  { "ADDA", 5, 3, A_EXT }, /* BB */
  { "CMPX", 7, 3, A_EXT }, /* BC */
  { "JSR", 8, 3, A_EXT }, /* BD */
  { "LDX", 6, 3, A_EXT }, /* BE */
  { "STX", 6, 3, A_EXT }, /* BF */
  { "SUBB", 2, 2, A_IMM }, /* C0 */
  { "CMPB", 2, 2, A_IMM }, /* C1 */
  { "SBCB", 2, 2, A_IMM }, /* C2 */
  { "ADDD", 4, 3, A_IMM }, /* C3 */
  { "ANDB", 2, 2, A_IMM }, /* C4 */
  { "BITB", 2, 2, A_IMM }, /* C5 */
  { "LDB", 2, 2, A_IMM }, /* C6 */
  { "???", 0, 1, A_ILL }, /* C7 */
  { "EORB", 2, 2, A_IMM }, /* C8 */
  { "ADCB", 2, 2, A_IMM }, /* C9 */
  { "ORB", 2, 2, A_IMM }, /* CA */
  { "ADDB", 2, 2, A_IMM }, /* CB */
  { "LDD", 3, 3, A_IMM }, /* CC */
  { "???", 0, 1, A_ILL }, /* CD */
  { "LDU", 3, 3, A_IMM }, /* CE */
  { "???", 0, 1, A_ILL }, /* CF */
  { "SUBB", 4, 2, A_DIR }, /* D0 */
  { "CMPB", 4, 2, A_DIR }, /* D1 */
  { "SBCB", 4, 2, A_DIR }, /* D2 */
  { "ADDD", 6, 2, A_DIR }, /* D3 */
  { "ANDB", 4, 2, A_DIR }, /* D4 */
  { "BITB", 4, 2, A_DIR }, /* D5 */
  { "LDB", 4, 2, A_DIR }, /* D6 */
  { "STB", 4, 2, A_DIR }, /* D7 */
  { "EORB", 4, 2, A_DIR }, /* D8 */
  { "ADCB", 4, 2, A_DIR }, /* D9 */
  { "ORB", 4, 2, A_DIR }, /* DA */
  { "ADDB", 4, 2, A_DIR }, /* DB */
  { "LDD", 5, 2, A_DIR }, /* DC */
  { "STD", 5, 2, A_DIR }, /* DD */
  { "LDU", 5, 2, A_DIR }, /* DE */
  { "STU", 5, 2, A_DIR }, /* DF */
  { "SUBB", 4, 2, A_IND }, /* E0 */
  { "CMPB", 4, 2, A_IND }, /* E1 */
  { "SBCB", 4, 2, A_IND }, /* E2 */
  { "ADDD", 6, 2, A_IND }, /* E3 */
  { "ANDB", 4, 2, A_IND }, /* E4 */
  { "BITB", 4, 2, A_IND }, /* E5 */
  { "LDB", 4, 2, A_IND }, /* E6 */
  { "STB", 4, 2, A_IND }, /* E7 */
  { "EORB", 4, 2, A_IND }, /* E8 */
  { "ADCB", 4, 2, A_IND }, /* E9 */
  { "ORB", 4, 2, A_IND }, /* EA */
  { "ADDB", 4, 2, A_IND }, /* EB */
  { "LDD", 5, 2, A_IND }, /* EC */
  { "STD", 5, 2, A_IND }, /* ED */
  { "LDU", 5, 2, A_IND }, /* EE */
  { "STU", 5, 2, A_IND }, /* EF */
  { "SUBB", 5, 3, A_EXT }, /* F0 */
  { "CMPB", 5, 3, A_EXT }, /* F1 */
  { "SBCB", 5, 3, A_EXT }, /* F2 */
  { "ADDD", 7, 3, A_EXT }, /* F3 */
  { "ANDB", 5, 3, A_EXT }, /* F4 */
  { "BITB", 5, 3, A_EXT }, /* F5 */
  { "LDB", 5, 3, A_EXT }, /* F6 */
  { "STB", 5, 3, A_EXT }, /* F7 */
  { "EORB", 5, 3, A_EXT }, /* F8 */
  { "ADCB", 5, 3, A_EXT }, /* F9 */
  { "ORB", 5, 3, A_EXT }, /* FA */
  { "ADDB", 5, 3, A_EXT }, /* FB */
  { "LDD", 6, 3, A_EXT }, /* FC */
  { "STD", 6, 3, A_EXT }, /* FD */
  { "LDU", 6, 3, A_EXT }, /* FE */
  { "STU", 6, 3, A_EXT }, /* FF */
};

static Opcode optable1[256] = {
  { "???", 0, 1, A_ILL }, /* 00 */
  { "???", 0, 1, A_ILL }, /* 01 */
  { "???", 0, 1, A_ILL }, /* 02 */
  { "???", 0, 1, A_ILL }, /* 03 */
  { "???", 0, 1, A_ILL }, /* 04 */
  { "???", 0, 1, A_ILL }, /* 05 */
  { "???", 0, 1, A_ILL }, /* 06 */
  { "???", 0, 1, A_ILL }, /* 07 */
  { "???", 0, 1, A_ILL }, /* 08 */
  { "???", 0, 1, A_ILL }, /* 09 */
  { "???", 0, 1, A_ILL }, /* 0A */
  { "???", 0, 1, A_ILL }, /* 0B */
  { "???", 0, 1, A_ILL }, /* 0C */
  { "???", 0, 1, A_ILL }, /* 0D */
  { "???", 0, 1, A_ILL }, /* 0E */
  { "???", 0, 1, A_ILL }, /* 0F */
  { "???", 0, 1, A_ILL }, /* 10 */
  { "???", 0, 1, A_ILL }, /* 11 */
  { "???", 0, 1, A_ILL }, /* 12 */
  { "???", 0, 1, A_ILL }, /* 13 */
  { "???", 0, 1, A_ILL }, /* 14 */
  { "???", 0, 1, A_ILL }, /* 15 */
  { "???", 0, 1, A_ILL }, /* 16 */
  { "???", 0, 1, A_ILL }, /* 17 */
  { "???", 0, 1, A_ILL }, /* 18 */
  { "???", 0, 1, A_ILL }, /* 19 */
  { "???", 0, 1, A_ILL }, /* 1A */
  { "???", 0, 1, A_ILL }, /* 1B */
  { "???", 0, 1, A_ILL }, /* 1C */
  { "???", 0, 1, A_ILL }, /* 1D */
  { "???", 0, 1, A_ILL }, /* 1E */
  { "???", 0, 1, A_ILL }, /* 1F */
  { "???", 0, 1, A_ILL }, /* 20 */
  { "LBRN", 5, 4, A_LREL }, /* 21 */
  { "LBHI", 5, 4, A_LREL }, /* 22 */
  { "LBLS", 5, 4, A_LREL }, /* 23 */
  { "LBCC", 5, 4, A_LREL }, /* 24 */
  { "LBCS", 5, 4, A_LREL }, /* 25 */
  { "LBNE", 5, 4, A_LREL }, /* 26 */
  { "LBEQ", 5, 4, A_LREL }, /* 27 */
  { "LBVC", 5, 4, A_LREL }, /* 28 */
  { "LBVS", 5, 4, A_LREL }, /* 29 */
  { "LBPL", 5, 4, A_LREL }, /* 2A */
  { "LBMI", 5, 4, A_LREL }, /* 2B */
  { "LBGE", 5, 4, A_LREL }, /* 2C */
  { "LBLT", 5, 4, A_LREL }, /* 2D */
  { "LBGT", 5, 4, A_LREL }, /* 2E */
  { "LBLE", 5, 4, A_LREL }, /* 2F */
  { "???", 0, 1, A_ILL }, /* 30 */
  { "???", 0, 1, A_ILL }, /* 31 */
  { "???", 0, 1, A_ILL }, /* 32 */
  { "???", 0, 1, A_ILL }, /* 33 */
  { "???", 0, 1, A_ILL }, /* 34 */
  { "???", 0, 1, A_ILL }, /* 35 */
  { "???", 0, 1, A_ILL }, /* 36 */
  { "???", 0, 1, A_ILL }, /* 37 */
  { "???", 0, 1, A_ILL }, /* 38 */
  { "???", 0, 1, A_ILL }, /* 39 */
  { "???", 0, 1, A_ILL }, /* 3A */
  { "???", 0, 1, A_ILL }, /* 3B */
  { "???", 0, 1, A_ILL }, /* 3C */
  { "???", 0, 1, A_ILL }, /* 3D */
  { "???", 0, 1, A_ILL }, /* 3E */
  { "SWI2", 20, 2, A_INH }, /* 3F */
  { "???", 0, 1, A_ILL }, /* 40 */
  { "???", 0, 1, A_ILL }, /* 41 */
  { "???", 0, 1, A_ILL }, /* 42 */
  { "???", 0, 1, A_ILL }, /* 43 */
  { "???", 0, 1, A_ILL }, /* 44 */
  { "???", 0, 1, A_ILL }, /* 45 */
  { "???", 0, 1, A_ILL }, /* 46 */
  { "???", 0, 1, A_ILL }, /* 47 */
  { "???", 0, 1, A_ILL }, /* 48 */
  { "???", 0, 1, A_ILL }, /* 49 */
  { "???", 0, 1, A_ILL }, /* 4A */
  { "???", 0, 1, A_ILL }, /* 4B */
  { "???", 0, 1, A_ILL }, /* 4C */
  { "???", 0, 1, A_ILL }, /* 4D */
  { "???", 0, 1, A_ILL }, /* 4E */
  { "???", 0, 1, A_ILL }, /* 4F */
  { "???", 0, 1, A_ILL }, /* 50 */
  { "???", 0, 1, A_ILL }, /* 51 */
  { "???", 0, 1, A_ILL }, /* 52 */
  { "???", 0, 1, A_ILL }, /* 53 */
  { "???", 0, 1, A_ILL }, /* 54 */
  { "???", 0, 1, A_ILL }, /* 55 */
  { "???", 0, 1, A_ILL }, /* 56 */
  { "???", 0, 1, A_ILL }, /* 57 */
  { "???", 0, 1, A_ILL }, /* 58 */
  { "???", 0, 1, A_ILL }, /* 59 */
  { "???", 0, 1, A_ILL }, /* 5A */
  { "???", 0, 1, A_ILL }, /* 5B */
  { "???", 0, 1, A_ILL }, /* 5C */
  { "???", 0, 1, A_ILL }, /* 5D */
  { "???", 0, 1, A_ILL }, /* 5E */
  { "???", 0, 1, A_ILL }, /* 5F */
  { "???", 0, 1, A_ILL }, /* 60 */
  { "???", 0, 1, A_ILL }, /* 61 */
  { "???", 0, 1, A_ILL }, /* 62 */
  { "???", 0, 1, A_ILL }, /* 63 */
  { "???", 0, 1, A_ILL }, /* 64 */
  { "???", 0, 1, A_ILL }, /* 65 */
  { "???", 0, 1, A_ILL }, /* 66 */
  { "???", 0, 1, A_ILL }, /* 67 */
  { "???", 0, 1, A_ILL }, /* 68 */
  { "???", 0, 1, A_ILL }, /* 69 */
  { "???", 0, 1, A_ILL }, /* 6A */
  { "???", 0, 1, A_ILL }, /* 6B */
  { "???", 0, 1, A_ILL }, /* 6C */
  { "???", 0, 1, A_ILL }, /* 6D */
  { "???", 0, 1, A_ILL }, /* 6E */
  { "???", 0, 1, A_ILL }, /* 6F */
  { "???", 0, 1, A_ILL }, /* 70 */
  { "???", 0, 1, A_ILL }, /* 71 */
  { "???", 0, 1, A_ILL }, /* 72 */
  { "???", 0, 1, A_ILL }, /* 73 */
  { "???", 0, 1, A_ILL }, /* 74 */
  { "???", 0, 1, A_ILL }, /* 75 */
  { "???", 0, 1, A_ILL }, /* 76 */
  { "???", 0, 1, A_ILL }, /* 77 */
  { "???", 0, 1, A_ILL }, /* 78 */
  { "???", 0, 1, A_ILL }, /* 79 */
  { "???", 0, 1, A_ILL }, /* 7A */
  { "???", 0, 1, A_ILL }, /* 7B */
  { "???", 0, 1, A_ILL }, /* 7C */
  { "???", 0, 1, A_ILL }, /* 7D */
  { "???", 0, 1, A_ILL }, /* 7E */
  { "???", 0, 1, A_ILL }, /* 7F */
  { "???", 0, 1, A_ILL }, /* 80 */
  { "???", 0, 1, A_ILL }, /* 81 */
  { "???", 0, 1, A_ILL }, /* 82 */
  { "CMPD", 5, 4, A_IMM }, /* 83 */
  { "???", 0, 1, A_ILL }, /* 84 */
  { "???", 0, 1, A_ILL }, /* 85 */
  { "???", 0, 1, A_ILL }, /* 86 */
  { "???", 0, 1, A_ILL }, /* 87 */
  { "???", 0, 1, A_ILL }, /* 88 */
  { "???", 0, 1, A_ILL }, /* 89 */
  { "???", 0, 1, A_ILL }, /* 8A */
  { "???", 0, 1, A_ILL }, /* 8B */
  { "CMPY", 5, 4, A_IMM }, /* 8C */
  { "???", 0, 1, A_ILL }, /* 8D */
  { "LDY", 4, 4, A_IMM }, /* 8E */
  { "???", 0, 1, A_ILL }, /* 8F */
  { "???", 0, 1, A_ILL }, /* 90 */
  { "???", 0, 1, A_ILL }, /* 91 */
  { "???", 0, 1, A_ILL }, /* 92 */
  { "CMPD", 7, 3, A_DIR }, /* 93 */
  { "???", 0, 1, A_ILL }, /* 94 */
  { "???", 0, 1, A_ILL }, /* 95 */
  { "???", 0, 1, A_ILL }, /* 96 */
  { "???", 0, 1, A_ILL }, /* 97 */
  { "???", 0, 1, A_ILL }, /* 98 */
  { "???", 0, 1, A_ILL }, /* 99 */
  { "???", 0, 1, A_ILL }, /* 9A */
  { "???", 0, 1, A_ILL }, /* 9B */
  { "CMPY", 7, 3, A_DIR }, /* 9C */
  { "???", 0, 1, A_ILL }, /* 9D */
  { "LDY", 6, 3, A_DIR }, /* 9E */
  { "STY", 6, 3, A_DIR }, /* 9F */
  { "???", 0, 1, A_ILL }, /* A0 */
  { "???", 0, 1, A_ILL }, /* A1 */
  { "???", 0, 1, A_ILL }, /* A2 */
  { "CMPD", 7, 3, A_IND }, /* A3 */
  { "???", 0, 1, A_ILL }, /* A4 */
  { "???", 0, 1, A_ILL }, /* A5 */
  { "???", 0, 1, A_ILL }, /* A6 */
  { "???", 0, 1, A_ILL }, /* A7 */
  { "???", 0, 1, A_ILL }, /* A8 */
  { "???", 0, 1, A_ILL }, /* A9 */
  { "???", 0, 1, A_ILL }, /* AA */
  { "???", 0, 1, A_ILL }, /* AB */
  { "CMPY", 7, 3, A_IND }, /* AC */
  { "???", 0, 1, A_ILL }, /* AD */
  { "LDY", 6, 3, A_IND }, /* AE */
  { "STY", 6, 3, A_IND }, /* AF */
  { "???", 0, 1, A_ILL }, /* B0 */
  { "???", 0, 1, A_ILL }, /* B1 */
  { "???", 0, 1, A_ILL }, /* B2 */
  { "CMPD", 8, 4, A_EXT }, /* B3 */
  { "???", 0, 1, A_ILL }, /* B4 */
  { "???", 0, 1, A_ILL }, /* B5 */
  { "???", 0, 1, A_ILL }, /* B6 */
  { "???", 0, 1, A_ILL }, /* B7 */
  { "???", 0, 1, A_ILL }, /* B8 */
  { "???", 0, 1, A_ILL }, /* B9 */
  { "???", 0, 1, A_ILL }, /* BA */
  { "???", 0, 1, A_ILL }, /* BB */
  { "CMPY", 8, 4, A_EXT }, /* BC */
  { "???", 0, 1, A_ILL }, /* BD */
  { "LDY", 7, 4, A_EXT }, /* BE */
  { "STY", 7, 4, A_EXT }, /* BF */
  { "???", 0, 1, A_ILL }, /* C0 */
  { "???", 0, 1, A_ILL }, /* C1 */
  { "???", 0, 1, A_ILL }, /* C2 */
  { "???", 0, 1, A_ILL }, /* C3 */
  { "???", 0, 1, A_ILL }, /* C4 */
  { "???", 0, 1, A_ILL }, /* C5 */
  { "???", 0, 1, A_ILL }, /* C6 */
  { "???", 0, 1, A_ILL }, /* C7 */
  { "???", 0, 1, A_ILL }, /* C8 */
  { "???", 0, 1, A_ILL }, /* C9 */
  { "???", 0, 1, A_ILL }, /* CA */
  { "???", 0, 1, A_ILL }, /* CB */
  { "???", 0, 1, A_ILL }, /* CC */
  { "???", 0, 1, A_ILL }, /* CD */
  { "LDS", 4, 4, A_IMM }, /* CE */
  { "???", 0, 1, A_ILL }, /* CF */
  { "???", 0, 1, A_ILL }, /* D0 */
  { "???", 0, 1, A_ILL }, /* D1 */
  { "???", 0, 1, A_ILL }, /* D2 */
  { "???", 0, 1, A_ILL }, /* D3 */
  { "???", 0, 1, A_ILL }, /* D4 */
  { "???", 0, 1, A_ILL }, /* D5 */
  { "???", 0, 1, A_ILL }, /* D6 */
  { "???", 0, 1, A_ILL }, /* D7 */
  { "???", 0, 1, A_ILL }, /* D8 */
  { "???", 0, 1, A_ILL }, /* D9 */
  { "???", 0, 1, A_ILL }, /* DA */
  { "???", 0, 1, A_ILL }, /* DB */
  { "???", 0, 1, A_ILL }, /* DC */
  { "???", 0, 1, A_ILL }, /* DD */
  { "LDS", 6, 3, A_DIR }, /* DE */
  { "STS", 6, 3, A_DIR }, /* DF */
  { "???", 0, 1, A_ILL }, /* E0 */
  { "???", 0, 1, A_ILL }, /* E1 */
  { "???", 0, 1, A_ILL }, /* E2 */
  { "???", 0, 1, A_ILL }, /* E3 */
  { "???", 0, 1, A_ILL }, /* E4 */
  { "???", 0, 1, A_ILL }, /* E5 */
  { "???", 0, 1, A_ILL }, /* E6 */
  { "???", 0, 1, A_ILL }, /* E7 */
  { "???", 0, 1, A_ILL }, /* E8 */
  { "???", 0, 1, A_ILL }, /* E9 */
  { "???", 0, 1, A_ILL }, /* EA */
  { "???", 0, 1, A_ILL }, /* EB */
  { "???", 0, 1, A_ILL }, /* EC */
  { "???", 0, 1, A_ILL }, /* ED */
  { "LDS", 6, 3, A_IND }, /* EE */
  { "STS", 6, 3, A_IND }, /* EF */
  { "???", 0, 1, A_ILL }, /* F0 */
  { "???", 0, 1, A_ILL }, /* F1 */
  { "???", 0, 1, A_ILL }, /* F2 */
  { "???", 0, 1, A_ILL }, /* F3 */
  { "???", 0, 1, A_ILL }, /* F4 */
  { "???", 0, 1, A_ILL }, /* F5 */
  { "???", 0, 1, A_ILL }, /* F6 */
  { "???", 0, 1, A_ILL }, /* F7 */
  { "???", 0, 1, A_ILL }, /* F8 */
  { "???", 0, 1, A_ILL }, /* F9 */
  { "???", 0, 1, A_ILL }, /* FA */
  { "???", 0, 1, A_ILL }, /* FB */
  { "???", 0, 1, A_ILL }, /* FC */
  { "???", 0, 1, A_ILL }, /* FD */
  { "LDS", 7, 4, A_EXT }, /* FE */
  { "STS", 7, 4, A_EXT }, /* FF */
};

static Opcode optable2[256] = {
  { "???", 0, 1, A_ILL }, /* 00 */
  { "???", 0, 1, A_ILL }, /* 01 */
  { "???", 0, 1, A_ILL }, /* 02 */
  { "???", 0, 1, A_ILL }, /* 03 */
  { "???", 0, 1, A_ILL }, /* 04 */
  { "???", 0, 1, A_ILL }, /* 05 */
  { "???", 0, 1, A_ILL }, /* 06 */
  { "???", 0, 1, A_ILL }, /* 07 */
  { "???", 0, 1, A_ILL }, /* 08 */
  { "???", 0, 1, A_ILL }, /* 09 */
  { "???", 0, 1, A_ILL }, /* 0A */
  { "???", 0, 1, A_ILL }, /* 0B */
  { "???", 0, 1, A_ILL }, /* 0C */
  { "???", 0, 1, A_ILL }, /* 0D */
  { "???", 0, 1, A_ILL }, /* 0E */
  { "???", 0, 1, A_ILL }, /* 0F */
  { "???", 0, 1, A_ILL }, /* 10 */
  { "???", 0, 1, A_ILL }, /* 11 */
  { "???", 0, 1, A_ILL }, /* 12 */
  { "???", 0, 1, A_ILL }, /* 13 */
  { "???", 0, 1, A_ILL }, /* 14 */
  { "???", 0, 1, A_ILL }, /* 15 */
  { "???", 0, 1, A_ILL }, /* 16 */
  { "???", 0, 1, A_ILL }, /* 17 */
  { "???", 0, 1, A_ILL }, /* 18 */
  { "???", 0, 1, A_ILL }, /* 19 */
  { "???", 0, 1, A_ILL }, /* 1A */
  { "???", 0, 1, A_ILL }, /* 1B */
  { "???", 0, 1, A_ILL }, /* 1C */
  { "???", 0, 1, A_ILL }, /* 1D */
  { "???", 0, 1, A_ILL }, /* 1E */
  { "???", 0, 1, A_ILL }, /* 1F */
  { "???", 0, 1, A_ILL }, /* 20 */
  { "???", 0, 1, A_ILL }, /* 21 */
  { "???", 0, 1, A_ILL }, /* 22 */
  { "???", 0, 1, A_ILL }, /* 23 */
  { "???", 0, 1, A_ILL }, /* 24 */
  { "???", 0, 1, A_ILL }, /* 25 */
  { "???", 0, 1, A_ILL }, /* 26 */
  { "???", 0, 1, A_ILL }, /* 27 */
  { "???", 0, 1, A_ILL }, /* 28 */
  { "???", 0, 1, A_ILL }, /* 29 */
  { "???", 0, 1, A_ILL }, /* 2A */
  { "???", 0, 1, A_ILL }, /* 2B */
  { "???", 0, 1, A_ILL }, /* 2C */
  { "???", 0, 1, A_ILL }, /* 2D */
  { "???", 0, 1, A_ILL }, /* 2E */
  { "???", 0, 1, A_ILL }, /* 2F */
  { "???", 0, 1, A_ILL }, /* 30 */
  { "???", 0, 1, A_ILL }, /* 31 */
  { "???", 0, 1, A_ILL }, /* 32 */
  { "???", 0, 1, A_ILL }, /* 33 */
  { "???", 0, 1, A_ILL }, /* 34 */
  { "???", 0, 1, A_ILL }, /* 35 */
  { "???", 0, 1, A_ILL }, /* 36 */
  { "???", 0, 1, A_ILL }, /* 37 */
  { "???", 0, 1, A_ILL }, /* 38 */
  { "???", 0, 1, A_ILL }, /* 39 */
  { "???", 0, 1, A_ILL }, /* 3A */
  { "???", 0, 1, A_ILL }, /* 3B */
  { "???", 0, 1, A_ILL }, /* 3C */
  { "???", 0, 1, A_ILL }, /* 3D */
  { "???", 0, 1, A_ILL }, /* 3E */
  { "SWI3", 20, 2, A_INH }, /* 3F */
  { "???", 0, 1, A_ILL }, /* 40 */
  { "???", 0, 1, A_ILL }, /* 41 */
  { "???", 0, 1, A_ILL }, /* 42 */
  { "???", 0, 1, A_ILL }, /* 43 */
  { "???", 0, 1, A_ILL }, /* 44 */
  { "???", 0, 1, A_ILL }, /* 45 */
  { "???", 0, 1, A_ILL }, /* 46 */
  { "???", 0, 1, A_ILL }, /* 47 */
  { "???", 0, 1, A_ILL }, /* 48 */
  { "???", 0, 1, A_ILL }, /* 49 */
  { "???", 0, 1, A_ILL }, /* 4A */
  { "???", 0, 1, A_ILL }, /* 4B */
  { "???", 0, 1, A_ILL }, /* 4C */
  { "???", 0, 1, A_ILL }, /* 4D */
  { "???", 0, 1, A_ILL }, /* 4E */
  { "???", 0, 1, A_ILL }, /* 4F */
  { "???", 0, 1, A_ILL }, /* 50 */
  { "???", 0, 1, A_ILL }, /* 51 */
  { "???", 0, 1, A_ILL }, /* 52 */
  { "???", 0, 1, A_ILL }, /* 53 */
  { "???", 0, 1, A_ILL }, /* 54 */
  { "???", 0, 1, A_ILL }, /* 55 */
  { "???", 0, 1, A_ILL }, /* 56 */
  { "???", 0, 1, A_ILL }, /* 57 */
  { "???", 0, 1, A_ILL }, /* 58 */
  { "???", 0, 1, A_ILL }, /* 59 */
  { "???", 0, 1, A_ILL }, /* 5A */
  { "???", 0, 1, A_ILL }, /* 5B */
  { "???", 0, 1, A_ILL }, /* 5C */
  { "???", 0, 1, A_ILL }, /* 5D */
  { "???", 0, 1, A_ILL }, /* 5E */
  { "???", 0, 1, A_ILL }, /* 5F */
  { "???", 0, 1, A_ILL }, /* 60 */
  { "???", 0, 1, A_ILL }, /* 61 */
  { "???", 0, 1, A_ILL }, /* 62 */
  { "???", 0, 1, A_ILL }, /* 63 */
  { "???", 0, 1, A_ILL }, /* 64 */
  { "???", 0, 1, A_ILL }, /* 65 */
  { "???", 0, 1, A_ILL }, /* 66 */
  { "???", 0, 1, A_ILL }, /* 67 */
  { "???", 0, 1, A_ILL }, /* 68 */
  { "???", 0, 1, A_ILL }, /* 69 */
  { "???", 0, 1, A_ILL }, /* 6A */
  { "???", 0, 1, A_ILL }, /* 6B */
  { "???", 0, 1, A_ILL }, /* 6C */
  { "???", 0, 1, A_ILL }, /* 6D */
  { "???", 0, 1, A_ILL }, /* 6E */
  { "???", 0, 1, A_ILL }, /* 6F */
  { "???", 0, 1, A_ILL }, /* 70 */
  { "???", 0, 1, A_ILL }, /* 71 */
  { "???", 0, 1, A_ILL }, /* 72 */
  { "???", 0, 1, A_ILL }, /* 73 */
  { "???", 0, 1, A_ILL }, /* 74 */
  { "???", 0, 1, A_ILL }, /* 75 */
  { "???", 0, 1, A_ILL }, /* 76 */
  { "???", 0, 1, A_ILL }, /* 77 */
  { "???", 0, 1, A_ILL }, /* 78 */
  { "???", 0, 1, A_ILL }, /* 79 */
  { "???", 0, 1, A_ILL }, /* 7A */
  { "???", 0, 1, A_ILL }, /* 7B */
  { "???", 0, 1, A_ILL }, /* 7C */
  { "???", 0, 1, A_ILL }, /* 7D */
  { "???", 0, 1, A_ILL }, /* 7E */
  { "???", 0, 1, A_ILL }, /* 7F */
  { "???", 0, 1, A_ILL }, /* 80 */
  { "???", 0, 1, A_ILL }, /* 81 */
  { "???", 0, 1, A_ILL }, /* 82 */
  { "CMPU", 5, 4, A_IMM }, /* 83 */
  { "???", 0, 1, A_ILL }, /* 84 */
  { "???", 0, 1, A_ILL }, /* 85 */
  { "???", 0, 1, A_ILL }, /* 86 */
  { "???", 0, 1, A_ILL }, /* 87 */
  { "???", 0, 1, A_ILL }, /* 88 */
  { "???", 0, 1, A_ILL }, /* 89 */
  { "???", 0, 1, A_ILL }, /* 8A */
  { "???", 0, 1, A_ILL }, /* 8B */
  { "CMPS", 5, 4, A_IMM }, /* 8C */
  { "???", 0, 1, A_ILL }, /* 8D */
  { "???", 0, 1, A_ILL }, /* 8E */
  { "???", 0, 1, A_ILL }, /* 8F */
  { "???", 0, 1, A_ILL }, /* 90 */
  { "???", 0, 1, A_ILL }, /* 91 */
  { "???", 0, 1, A_ILL }, /* 92 */
  { "CMPU", 7, 3, A_DIR }, /* 93 */
  { "???", 0, 1, A_ILL }, /* 94 */
  { "???", 0, 1, A_ILL }, /* 95 */
  { "???", 0, 1, A_ILL }, /* 96 */
  { "???", 0, 1, A_ILL }, /* 97 */
  { "???", 0, 1, A_ILL }, /* 98 */
  { "???", 0, 1, A_ILL }, /* 99 */
  { "???", 0, 1, A_ILL }, /* 9A */
  { "???", 0, 1, A_ILL }, /* 9B */
  { "CMPS", 7, 3, A_DIR }, /* 9C */
  { "???", 0, 1, A_ILL }, /* 9D */
  { "???", 0, 1, A_ILL }, /* 9E */
  { "???", 0, 1, A_ILL }, /* 9F */
  { "???", 0, 1, A_ILL }, /* A0 */
  { "???", 0, 1, A_ILL }, /* A1 */
  { "???", 0, 1, A_ILL }, /* A2 */
  { "CMPU", 7, 3, A_IND }, /* A3 */
  { "???", 0, 1, A_ILL }, /* A4 */
  { "???", 0, 1, A_ILL }, /* A5 */
  { "???", 0, 1, A_ILL }, /* A6 */
  { "???", 0, 1, A_ILL }, /* A7 */
  { "???", 0, 1, A_ILL }, /* A8 */
  { "???", 0, 1, A_ILL }, /* A9 */
  { "???", 0, 1, A_ILL }, /* AA */
  { "???", 0, 1, A_ILL }, /* AB */
  { "CMPS", 7, 3, A_IND }, /* AC */
  { "???", 0, 1, A_ILL }, /* AD */
  { "???", 0, 1, A_ILL }, /* AE */
  { "???", 0, 1, A_ILL }, /* AF */
  { "???", 0, 1, A_ILL }, /* B0 */
  { "???", 0, 1, A_ILL }, /* B1 */
  { "???", 0, 1, A_ILL }, /* B2 */
  { "CMPU", 8, 4, A_EXT }, /* B3 */
  { "???", 0, 1, A_ILL }, /* B4 */
  { "???", 0, 1, A_ILL }, /* B5 */
  { "???", 0, 1, A_ILL }, /* B6 */
  { "???", 0, 1, A_ILL }, /* B7 */
  { "???", 0, 1, A_ILL }, /* B8 */
  { "???", 0, 1, A_ILL }, /* B9 */
  { "???", 0, 1, A_ILL }, /* BA */
  { "???", 0, 1, A_ILL }, /* BB */
  { "CMPS", 8, 4, A_EXT }, /* BC */
  { "???", 0, 1, A_ILL }, /* BD */
  { "???", 0, 1, A_ILL }, /* BE */
  { "???", 0, 1, A_ILL }, /* BF */
  { "???", 0, 1, A_ILL }, /* C0 */
  { "???", 0, 1, A_ILL }, /* C1 */
  { "???", 0, 1, A_ILL }, /* C2 */
  { "???", 0, 1, A_ILL }, /* C3 */
  { "???", 0, 1, A_ILL }, /* C4 */
  { "???", 0, 1, A_ILL }, /* C5 */
  { "???", 0, 1, A_ILL }, /* C6 */
  { "???", 0, 1, A_ILL }, /* C7 */
  { "???", 0, 1, A_ILL }, /* C8 */
  { "???", 0, 1, A_ILL }, /* C9 */
  { "???", 0, 1, A_ILL }, /* CA */
  { "???", 0, 1, A_ILL }, /* CB */
  { "???", 0, 1, A_ILL }, /* CC */
  { "???", 0, 1, A_ILL }, /* CD */
  { "???", 0, 1, A_ILL }, /* CE */
  { "???", 0, 1, A_ILL }, /* CF */
  { "???", 0, 1, A_ILL }, /* D0 */
  { "???", 0, 1, A_ILL }, /* D1 */
  { "???", 0, 1, A_ILL }, /* D2 */
  { "???", 0, 1, A_ILL }, /* D3 */
  { "???", 0, 1, A_ILL }, /* D4 */
  { "???", 0, 1, A_ILL }, /* D5 */
  { "???", 0, 1, A_ILL }, /* D6 */
  { "???", 0, 1, A_ILL }, /* D7 */
  { "???", 0, 1, A_ILL }, /* D8 */
  { "???", 0, 1, A_ILL }, /* D9 */
  { "???", 0, 1, A_ILL }, /* DA */
  { "???", 0, 1, A_ILL }, /* DB */
  { "???", 0, 1, A_ILL }, /* DC */
  { "???", 0, 1, A_ILL }, /* DD */
  { "???", 0, 1, A_ILL }, /* DE */
  { "???", 0, 1, A_ILL }, /* DF */
  { "???", 0, 1, A_ILL }, /* E0 */
  { "???", 0, 1, A_ILL }, /* E1 */
  { "???", 0, 1, A_ILL }, /* E2 */
  { "???", 0, 1, A_ILL }, /* E3 */
  { "???", 0, 1, A_ILL }, /* E4 */
  { "???", 0, 1, A_ILL }, /* E5 */
  { "???", 0, 1, A_ILL }, /* E6 */
  { "???", 0, 1, A_ILL }, /* E7 */
  { "???", 0, 1, A_ILL }, /* E8 */
  { "???", 0, 1, A_ILL }, /* E9 */
  { "???", 0, 1, A_ILL }, /* EA */
  { "???", 0, 1, A_ILL }, /* EB */
  { "???", 0, 1, A_ILL }, /* EC */
  { "???", 0, 1, A_ILL }, /* ED */
  { "???", 0, 1, A_ILL }, /* EE */
  { "???", 0, 1, A_ILL }, /* EF */
  { "???", 0, 1, A_ILL }, /* F0 */
  { "???", 0, 1, A_ILL }, /* F1 */
  { "???", 0, 1, A_ILL }, /* F2 */
  { "???", 0, 1, A_ILL }, /* F3 */
  { "???", 0, 1, A_ILL }, /* F4 */
  { "???", 0, 1, A_ILL }, /* F5 */
  { "???", 0, 1, A_ILL }, /* F6 */
  { "???", 0, 1, A_ILL }, /* F7 */
  { "???", 0, 1, A_ILL }, /* F8 */
  { "???", 0, 1, A_ILL }, /* F9 */
  { "???", 0, 1, A_ILL }, /* FA */
  { "???", 0, 1, A_ILL }, /* FB */
  { "???", 0, 1, A_ILL }, /* FC */
  { "???", 0, 1, A_ILL }, /* FD */
  { "???", 0, 1, A_ILL }, /* FE */
  { "???", 0, 1, A_ILL }, /* FF */
};

static Opcode *optables[3] = { optable0, optable1, optable2 };

       Processor  *ProcessorInit();
static int         attach  (Machine *);
static int         detach  (Machine *);
static void        reset   (Machine *);
static void        irq     (Machine *);
static void        nmi     (Machine *);
static void        exec    (Machine *);
static void        assm    (Machine *, uint16_t);
static uint16_t    dasm    (Machine *, uint16_t, uint8_t);
static void        regs    (Machine *);
static uint16_t    getreg  (Machine *, const char *);
static void        setreg  (Machine *, const char *, const uint16_t);
static void        listop  (Machine *);
static void        service (Machine *);

Processor cpu6809 = {
  "6809",
  NULL,
  attach,
  detach,
  reset,
  irq,
  nmi,
  exec,
  assm,
  dasm,
  regs,
  getreg,
  setreg,
  listop,
  service
};

Processor *
ProcessorInit() {
  return &cpu6809;
}

static int
attach(Machine *machine) {
  CPU6809 *cpu;

  machine->cpu = calloc(1, sizeof(CPU6809));
  assert(machine->cpu != NULL);
  cpu = (CPU6809 *) machine->cpu;
  cpu->machine = machine;
  cpu->CC.u8 = P_FIRQ | P_INTERRUPT;
  return 0;
}

static int
detach(Machine *machine) {
  return 0;
}

static uint16_t
getreg(Machine *machine, const char *name) {
  CPU6809 *cpu = machine->cpu;

  if (strcasecmp(name, "PC") == 0)
    return cpu->PC;
  else if (strcasecmp(name, "CC") == 0)
    return cpu->CC.u8;
  else if (strcasecmp(name, "S") == 0 || strcasecmp(name, "SP") == 0)
    return cpu->S;
  else if (strcasecmp(name, "U") == 0)
    return cpu->U;
  else if (strcasecmp(name, "A") == 0)
    return cpu->A;
  else if (strcasecmp(name, "B") == 0)
    return cpu->B;
  else if (strcasecmp(name, "D") == 0)
    return cpu->A * 256 + cpu->B;
  else if (strcasecmp(name, "DP") == 0)
    return cpu->DP;
  else if (strcasecmp(name, "X") == 0)
    return cpu->X;
  else if (strcasecmp(name, "Y") == 0)
    return cpu->Y;
  return 0;
}

static void
setreg(Machine *machine, const char *name, const uint16_t value) {
  CPU6809 *cpu = machine->cpu;

  if (strcasecmp(name, "PC") == 0)
    cpu->PC = value;
  else if (strcasecmp(name, "CC") == 0)
    cpu->CC.u8 = value;
  else if (strcasecmp(name, "S") == 0 || strcasecmp(name, "SP") == 0) {
    cpu->S = value;
    cpu->nmi_armed = 1;
  } else if (strcasecmp(name, "U") == 0)
    cpu->U = value;
  else if (strcasecmp(name, "A") == 0)
    cpu->A = value;
  else if (strcasecmp(name, "B") == 0)
    cpu->B = value;
  else if (strcasecmp(name, "D") == 0) {
    cpu->A = value >> 8;
    cpu->B = value & 0xFF;
  } else if (strcasecmp(name, "DP") == 0)
    cpu->DP = value;
  else if (strcasecmp(name, "X") == 0)
    cpu->X = value;
  else if (strcasecmp(name, "Y") == 0)
    cpu->Y = value;
}

/* ------------------------------------------------------------------ */
/* bus access                                                          */

static inline uint8_t read8(Machine *machine, uint16_t addr) {
  return MMURead(machine, addr);
}

static inline void write8(Machine *machine, uint16_t addr, uint8_t v) {
  MMUWrite(machine, addr, v);
}

static inline uint16_t read16(Machine *machine, uint16_t addr) {
  uint16_t high, low;

  high = read8(machine, addr);              /* two statements : the order matters */
  low  = read8(machine, addr + 1);
  return high * 256 + low;
}

static inline void write16(Machine *machine, uint16_t addr, uint16_t v) {
  write8(machine, addr, v >> 8);
  write8(machine, addr + 1, v & 0xFF);
}

static inline uint8_t fetch8(CPU6809 *cpu) {
  return read8(cpu->machine, cpu->PC++);
}

static inline uint16_t fetch16(CPU6809 *cpu) {
  uint16_t r = read16(cpu->machine, cpu->PC);

  cpu->PC += 2;
  return r;
}

static inline uint16_t get_d(CPU6809 *cpu) {
  return cpu->A * 256 + cpu->B;
}

static inline void set_d(CPU6809 *cpu, uint16_t v) {
  cpu->A = v >> 8;
  cpu->B = v & 0xFF;
}

/* stack: sp points to S or U */

static inline void push8(Machine *machine, uint16_t *sp, uint8_t v) {
  write8(machine, --(*sp), v);
}

static inline void push16(Machine *machine, uint16_t *sp, uint16_t v) {
  push8(machine, sp, v & 0xFF);
  push8(machine, sp, v >> 8);
}

static inline uint8_t pull8(Machine *machine, uint16_t *sp) {
  return read8(machine, (*sp)++);
}

static inline uint16_t pull16(Machine *machine, uint16_t *sp) {
  uint16_t high, low;

  high = pull8(machine, sp);
  low  = pull8(machine, sp);
  return high * 256 + low;
}

/* ------------------------------------------------------------------ */
/* disassembler                                                        */

static const char *idxreg[4] = { "X", "Y", "U", "S" };

/* text of an indexed post byte, returns the number of bytes used after the opcode (post byte included), 0 if illegal */
static int
index_text(Machine *machine, uint16_t addr, char *out) {
  uint8_t  pb = MMURead(machine, addr);
  const char *r = idxreg[(pb >> 5) & 3];
  int      ind = (pb & 0x90) == 0x90;
  int      n = 1;
  char     t[32];
  int      off;

  if (!(pb & 0x80)) {
    off = pb & 0x1F;
    if (off & 0x10) off -= 32;
    sprintf(out, "%d,%s", off, r);
    return 1;
  }
  switch (pb & 0x0F) {
  case 0x0: sprintf(t, ",%s+", r); if (ind) return 0; break;
  case 0x1: sprintf(t, ",%s++", r); break;
  case 0x2: sprintf(t, ",-%s", r); if (ind) return 0; break;
  case 0x3: sprintf(t, ",--%s", r); break;
  case 0x4: sprintf(t, ",%s", r); break;
  case 0x5: sprintf(t, "B,%s", r); break;
  case 0x6: sprintf(t, "A,%s", r); break;
  case 0x8: off = (int8_t) MMURead(machine, addr + 1); sprintf(t, "%d,%s", off, r); n = 2; break;
  case 0x9: off = (int16_t) (MMURead(machine, addr + 1) * 256 + MMURead(machine, addr + 2)); sprintf(t, "%d,%s", off, r); n = 3; break;
  case 0xB: sprintf(t, "D,%s", r); break;
  case 0xC: off = (int8_t) MMURead(machine, addr + 1); sprintf(t, "%d,PC", off); n = 2; break;
  case 0xD: off = (int16_t) (MMURead(machine, addr + 1) * 256 + MMURead(machine, addr + 2)); sprintf(t, "%d,PC", off); n = 3; break;
  case 0xF:
    if (!ind) return 0;
    sprintf(t, "$%04X", MMURead(machine, addr + 1) * 256 + MMURead(machine, addr + 2));
    n = 3;
    break;
  default:
    return 0;
  }
  if (ind)
    snprintf(out, 40, "[%s]", t);
  else
    snprintf(out, 40, "%s", t);
  return n;
}

static const char *regname[16] = {
  "D", "X", "Y", "U", "S", "PC", "?", "?", "A", "B", "CC", "DP", "?", "?", "?", "?"
};

static void
stack_text(uint8_t pb, int use_u, char *out) {
  static const char *names[8] = { "CC", "A", "B", "DP", "X", "Y", "?", "PC" };
  int i;

  out[0] = '\0';
  for (i = 0; i < 8; i++) {
    if (pb & (1 << i)) {
      if (out[0]) strcat(out, ",");
      strcat(out, i == 6 ? (use_u ? "S" : "U") : names[i]);
    }
  }
}

static uint16_t
dasm(Machine *machine, uint16_t addr, uint8_t trace) {
  CPU6809 *cpu = machine->cpu;
  char     bytes[24];
  char     text[48];
  char     opnd[40];
  uint8_t  code, page = 0, pb;
  uint16_t pc = addr;
  Opcode  *o;
  int      len, n, i;
  int      off;

  code = MMURead(machine, pc++);
  if (code == 0x10 || code == 0x11) {
    page = code - 0x0F;
    code = MMURead(machine, pc++);
  }
  o = &optables[page][code];
  opnd[0] = '\0';
  len = pc - addr;
  switch (o->adrmode) {
  case A_ILL:
  case A_INH:
    break;
  case A_IMM:
    if (o->bytes - (page ? 1 : 0) == 3)
      sprintf(opnd, "#$%04X", MMURead(machine, pc) * 256 + MMURead(machine, pc + 1));
    else
      sprintf(opnd, "#$%02X", MMURead(machine, pc));
    len += o->bytes - (page ? 1 : 0) - 1;
    break;
  case A_DIR:
    sprintf(opnd, "<$%02X", MMURead(machine, pc));
    len += 1;
    break;
  case A_EXT:
    sprintf(opnd, "$%04X", MMURead(machine, pc) * 256 + MMURead(machine, pc + 1));
    len += 2;
    break;
  case A_IND:
    n = index_text(machine, pc, opnd);
    if (n == 0) {
      strcpy(opnd, "?");
      n = 1;
    }
    len += n;
    break;
  case A_REL:
    off = (int8_t) MMURead(machine, pc);
    sprintf(opnd, "$%04X", (uint16_t) (pc + 1 + off));
    len += 1;
    break;
  case A_LREL:
    off = (int16_t) (MMURead(machine, pc) * 256 + MMURead(machine, pc + 1));
    sprintf(opnd, "$%04X", (uint16_t) (pc + 2 + off));
    len += 2;
    break;
  case A_REG:
    pb = MMURead(machine, pc);
    sprintf(opnd, "%s,%s", regname[pb >> 4], regname[pb & 15]);
    len += 1;
    break;
  case A_STK:
    pb = MMURead(machine, pc);
    stack_text(pb, (code & 2), opnd);
    len += 1;
    break;
  }
  bytes[0] = '\0';
  for (i = 0; i < len && i < 5; i++)
    sprintf(bytes + strlen(bytes), "%02X ", MMURead(machine, addr + i));
  sprintf(text, "%-4s %s", o->name, opnd);
  printf("%04X:%c %-15s %-22s", addr, machine->breakpoints[addr] ? '*' : ' ', bytes, text);
  if (trace) {
    printf(" PC=%04X%c A=%02X B=%02X X=%04X Y=%04X U=%04X S=%04X DP=%02X CC=%c%c%c%c%c%c%c%c %d %llu",
           cpu->PC,
           machine->breakpoints[cpu->PC] ? '*' : ' ',
           cpu->A, cpu->B, cpu->X, cpu->Y, cpu->U, cpu->S, cpu->DP,
           cpu->CC.f.E ? 'E' : '-', cpu->CC.f.F ? 'F' : '-', cpu->CC.f.H ? 'H' : '-',
           cpu->CC.f.I ? 'I' : '-', cpu->CC.f.N ? 'N' : '-', cpu->CC.f.Z ? 'Z' : '-',
           cpu->CC.f.V ? 'V' : '-', cpu->CC.f.C ? 'C' : '-',
           machine->ticks,
           (unsigned long long) machine->clocks);
  }
  printf("\n");
  return len;
}

static void
regs(Machine *machine) {
  CPU6809 *cpu = machine->cpu;

  printf(" PC   A  B  X    Y    U    S    DP EFHINZVC\n");
  printf("%04X%c %02X %02X %04X %04X %04X %04X %02X %c%c%c%c%c%c%c%c %d %llu\n",
         cpu->PC,
         machine->breakpoints[cpu->PC] ? '*' : ' ',
         cpu->A, cpu->B, cpu->X, cpu->Y, cpu->U, cpu->S, cpu->DP,
         cpu->CC.f.E ? 'E' : '-', cpu->CC.f.F ? 'F' : '-', cpu->CC.f.H ? 'H' : '-',
         cpu->CC.f.I ? 'I' : '-', cpu->CC.f.N ? 'N' : '-', cpu->CC.f.Z ? 'Z' : '-',
         cpu->CC.f.V ? 'V' : '-', cpu->CC.f.C ? 'C' : '-',
         machine->ticks,
         (unsigned long long) machine->clocks);
}

static void
assm(Machine *machine, uint16_t start) {
  printf("6809: the line assembler is not implemented yet\n");
}

/* ------------------------------------------------------------------ */
/* effective addresses                                                 */

static inline uint16_t *index_register(CPU6809 *cpu, uint8_t pb) {
  switch ((pb >> 5) & 3) {
  case 0:  return &cpu->X;
  case 1:  return &cpu->Y;
  case 2:  return &cpu->U;
  default: return &cpu->S;
  }
}

static inline uint16_t lea_direct(CPU6809 *cpu) {
  return cpu->DP * 256 + fetch8(cpu);
}

static inline uint16_t lea_extended(CPU6809 *cpu) {
  return fetch16(cpu);
}

/* indexed addressing, extra cycles are added to cpu->cycles
   an illegal post byte stops the machine */
static uint16_t
lea_indexed(CPU6809 *cpu) {
  Machine  *machine = cpu->machine;
  uint8_t   pb = fetch8(cpu);
  uint16_t *r = index_register(cpu, pb);
  int       ind = pb & 0x10;
  int       extra = 0;
  uint16_t  ea = 0;

  if (!(pb & 0x80)) {                     /* 5 bit signed offset, never indirect */
    int off = pb & 0x1F;
    if (off & 0x10) off -= 32;
    cpu->cycles += 1;
    return *r + off;
  }
  switch (pb & 0x0F) {
  case 0x0: ea = *r; *r += 1; extra = 2; if (ind) goto illegal; break;
  case 0x1: ea = *r; *r += 2; extra = 3; break;
  case 0x2: *r -= 1; ea = *r; extra = 2; if (ind) goto illegal; break;
  case 0x3: *r -= 2; ea = *r; extra = 3; break;
  case 0x4: ea = *r; extra = 0; break;
  case 0x5: ea = *r + (int8_t) cpu->B; extra = 1; break;
  case 0x6: ea = *r + (int8_t) cpu->A; extra = 1; break;
  case 0x8: ea = *r + (int8_t) fetch8(cpu); extra = 1; break;
  case 0x9: ea = *r + fetch16(cpu); extra = 4; break;
  case 0xB: ea = *r + get_d(cpu); extra = 4; break;
  case 0xC: { int8_t o = fetch8(cpu); ea = cpu->PC + o; extra = 1; } break;
  case 0xD: { int16_t o = fetch16(cpu); ea = cpu->PC + o; extra = 5; } break;
  case 0xF:
    if (!ind) goto illegal;
    ea = fetch16(cpu);
    cpu->cycles += 5;
    return read16(machine, ea);
  default:
    goto illegal;
  }
  if (ind) {
    ea = read16(machine, ea);
    extra += 3;
  }
  cpu->cycles += extra;
  return ea;

illegal:
  machine->break_flag = 1;
  return 0;
}

/* ------------------------------------------------------------------ */
/* arithmetic and logic                                                */

static inline void nz8(CPU6809 *cpu, uint8_t r) {
  cpu->CC.f.N = (r & 0x80) != 0;
  cpu->CC.f.Z = (r == 0);
}

static inline void nz16(CPU6809 *cpu, uint16_t r) {
  cpu->CC.f.N = (r & 0x8000) != 0;
  cpu->CC.f.Z = (r == 0);
}

static uint8_t
add8(CPU6809 *cpu, uint8_t a, uint8_t m, uint8_t c) {
  unsigned r = a + m + c;

  cpu->CC.f.H = ((a ^ m ^ r) & 0x10) != 0;
  cpu->CC.f.C = (r & 0x100) != 0;
  cpu->CC.f.V = ((a ^ r) & (m ^ r) & 0x80) != 0;
  nz8(cpu, r);
  return r;
}

/* SUB, SBC, CMP : H is not touched */
static uint8_t
sub8(CPU6809 *cpu, uint8_t a, uint8_t m, uint8_t c) {
  unsigned r = a - m - c;

  cpu->CC.f.C = (r & 0x100) != 0;
  cpu->CC.f.V = ((a ^ m) & (a ^ r) & 0x80) != 0;
  nz8(cpu, r);
  return r;
}

static uint16_t
add16(CPU6809 *cpu, uint16_t a, uint16_t m) {
  uint32_t r = a + m;

  cpu->CC.f.C = (r & 0x10000) != 0;
  cpu->CC.f.V = ((a ^ r) & (m ^ r) & 0x8000) != 0;
  nz16(cpu, r);
  return r;
}

static uint16_t
sub16(CPU6809 *cpu, uint16_t a, uint16_t m) {
  uint32_t r = a - m;

  cpu->CC.f.C = (r & 0x10000) != 0;
  cpu->CC.f.V = ((a ^ m) & (a ^ r) & 0x8000) != 0;
  nz16(cpu, r);
  return r;
}

static uint8_t
logic8(CPU6809 *cpu, uint8_t r) {
  nz8(cpu, r);
  cpu->CC.f.V = 0;
  return r;
}

static uint16_t
logic16(CPU6809 *cpu, uint16_t r) {
  nz16(cpu, r);
  cpu->CC.f.V = 0;
  return r;
}

/* read-modify-write group, sub = low nibble of the opcode (0,3,4,6,7,8,9,A,C,D,F)
   TST does not write back, the caller knows */
static uint8_t
rmw(CPU6809 *cpu, uint8_t sub, uint8_t v) {
  uint8_t r;

  switch (sub) {
  case 0x0:                                     /* NEG */
    r = 0 - v;
    cpu->CC.f.C = (v != 0);
    cpu->CC.f.V = (v == 0x80);
    nz8(cpu, r);
    return r;
  case 0x3:                                     /* COM */
    r = ~v;
    nz8(cpu, r);
    cpu->CC.f.V = 0;
    cpu->CC.f.C = 1;
    return r;
  case 0x4:                                     /* LSR */
    r = v >> 1;
    cpu->CC.f.C = v & 1;
    cpu->CC.f.N = 0;
    cpu->CC.f.Z = (r == 0);
    return r;
  case 0x6:                                     /* ROR */
    r = (v >> 1) | (cpu->CC.f.C << 7);
    cpu->CC.f.C = v & 1;
    nz8(cpu, r);
    return r;
  case 0x7:                                     /* ASR */
    r = (v >> 1) | (v & 0x80);
    cpu->CC.f.C = v & 1;
    nz8(cpu, r);
    return r;
  case 0x8:                                     /* ASL */
    r = v << 1;
    cpu->CC.f.C = (v & 0x80) != 0;
    nz8(cpu, r);
    cpu->CC.f.V = cpu->CC.f.N ^ cpu->CC.f.C;
    return r;
  case 0x9:                                     /* ROL */
    r = (v << 1) | cpu->CC.f.C;
    cpu->CC.f.C = (v & 0x80) != 0;
    nz8(cpu, r);
    cpu->CC.f.V = cpu->CC.f.N ^ cpu->CC.f.C;
    return r;
  case 0xA:                                     /* DEC */
    r = v - 1;
    cpu->CC.f.V = (v == 0x80);
    nz8(cpu, r);
    return r;
  case 0xC:                                     /* INC */
    r = v + 1;
    cpu->CC.f.V = (v == 0x7F);
    nz8(cpu, r);
    return r;
  case 0xD:                                     /* TST */
    logic8(cpu, v);
    return v;
  default:                                      /* CLR */
    cpu->CC.f.N = 0;
    cpu->CC.f.Z = 1;
    cpu->CC.f.V = 0;
    cpu->CC.f.C = 0;
    return 0;
  }
}

static void
op_daa(CPU6809 *cpu) {
  uint8_t  msn = cpu->A & 0xF0;
  uint8_t  lsn = cpu->A & 0x0F;
  uint8_t  cf = 0;
  unsigned r;

  if (lsn > 9 || cpu->CC.f.H)
    cf |= 0x06;
  if (msn > 0x90 || cpu->CC.f.C || (msn > 0x80 && lsn > 9))
    cf |= 0x60;
  r = cpu->A + cf;
  if (r & 0x100)
    cpu->CC.f.C = 1;
  cpu->A = r;
  nz8(cpu, cpu->A);
}

static void
op_mul(CPU6809 *cpu) {
  uint16_t r = cpu->A * cpu->B;

  set_d(cpu, r);
  cpu->CC.f.Z = (r == 0);
  cpu->CC.f.C = (cpu->B & 0x80) != 0;
}

/* condition of the branches 20-2F (cond = low nibble) */
static int
condition(CPU6809 *cpu, uint8_t cond) {
  int c = cpu->CC.f.C, z = cpu->CC.f.Z, n = cpu->CC.f.N, v = cpu->CC.f.V;

  switch (cond) {
  case 0x0: return 1;                 /* BRA */
  case 0x1: return 0;                 /* BRN */
  case 0x2: return !(c | z);          /* BHI */
  case 0x3: return c | z;             /* BLS */
  case 0x4: return !c;                /* BCC */
  case 0x5: return c;                 /* BCS */
  case 0x6: return !z;                /* BNE */
  case 0x7: return z;                 /* BEQ */
  case 0x8: return !v;                /* BVC */
  case 0x9: return v;                 /* BVS */
  case 0xA: return !n;                /* BPL */
  case 0xB: return n;                 /* BMI */
  case 0xC: return n == v;            /* BGE */
  case 0xD: return n != v;            /* BLT */
  case 0xE: return !z && n == v;      /* BGT */
  default:  return z || n != v;       /* BLE */
  }
}

/* ------------------------------------------------------------------ */
/* TFR / EXG                                                           */

static uint16_t
reg_get(CPU6809 *cpu, uint8_t code) {
  switch (code) {
  case 0x0: return get_d(cpu);
  case 0x1: return cpu->X;
  case 0x2: return cpu->Y;
  case 0x3: return cpu->U;
  case 0x4: return cpu->S;
  case 0x5: return cpu->PC;
  case 0x8: return 0xFF00 | cpu->A;
  case 0x9: return 0xFF00 | cpu->B;
  case 0xA: return 0xFF00 | cpu->CC.u8;
  case 0xB: return 0xFF00 | cpu->DP;
  default:  return 0xFFFF;
  }
}

static void
reg_set(CPU6809 *cpu, uint8_t code, uint16_t v) {
  switch (code) {
  case 0x0: set_d(cpu, v); break;
  case 0x1: cpu->X = v; break;
  case 0x2: cpu->Y = v; break;
  case 0x3: cpu->U = v; break;
  case 0x4: cpu->S = v; cpu->nmi_armed = 1; break;
  case 0x5: cpu->PC = v; break;
  case 0x8: cpu->A = v; break;
  case 0x9: cpu->B = v; break;
  case 0xA: cpu->CC.u8 = v; break;
  case 0xB: cpu->DP = v; break;
  default:  break;
  }
}

static void
op_tfr(CPU6809 *cpu, uint8_t pb) {
  reg_set(cpu, pb & 15, reg_get(cpu, pb >> 4));
}

static void
op_exg(CPU6809 *cpu, uint8_t pb) {
  uint16_t a = reg_get(cpu, pb >> 4);
  uint16_t b = reg_get(cpu, pb & 15);

  reg_set(cpu, pb >> 4, b);
  reg_set(cpu, pb & 15, a);
}

/* ------------------------------------------------------------------ */
/* stacks and interrupts                                               */

/* push the registers selected by mask on the stack sp
   (the other one is the stack pointer pushed with bit 6) */
static void
push_regs(CPU6809 *cpu, uint16_t *sp, uint16_t other, uint8_t mask) {
  Machine *machine = cpu->machine;

  if (mask & 0x80) { push16(machine, sp, cpu->PC); cpu->cycles += 2; }
  if (mask & 0x40) { push16(machine, sp, other);   cpu->cycles += 2; }
  if (mask & 0x20) { push16(machine, sp, cpu->Y);  cpu->cycles += 2; }
  if (mask & 0x10) { push16(machine, sp, cpu->X);  cpu->cycles += 2; }
  if (mask & 0x08) { push8(machine, sp, cpu->DP);  cpu->cycles += 1; }
  if (mask & 0x04) { push8(machine, sp, cpu->B);   cpu->cycles += 1; }
  if (mask & 0x02) { push8(machine, sp, cpu->A);   cpu->cycles += 1; }
  if (mask & 0x01) { push8(machine, sp, cpu->CC.u8); cpu->cycles += 1; }
}

static void
pull_regs(CPU6809 *cpu, uint16_t *sp, uint16_t *other, uint8_t mask) {
  Machine *machine = cpu->machine;

  if (mask & 0x01) { cpu->CC.u8 = pull8(machine, sp);  cpu->cycles += 1; }
  if (mask & 0x02) { cpu->A = pull8(machine, sp);      cpu->cycles += 1; }
  if (mask & 0x04) { cpu->B = pull8(machine, sp);      cpu->cycles += 1; }
  if (mask & 0x08) { cpu->DP = pull8(machine, sp);     cpu->cycles += 1; }
  if (mask & 0x10) { cpu->X = pull16(machine, sp);     cpu->cycles += 2; }
  if (mask & 0x20) { cpu->Y = pull16(machine, sp);     cpu->cycles += 2; }
  if (mask & 0x40) { *other = pull16(machine, sp);     cpu->cycles += 2; }
  if (mask & 0x80) { cpu->PC = pull16(machine, sp);    cpu->cycles += 2; }
}

#define V_SWI3   0xFFF2
#define V_SWI2   0xFFF4
#define V_FIRQ   0xFFF6
#define V_IRQ    0xFFF8
#define V_SWI    0xFFFA
#define V_NMI    0xFFFC
#define V_RESET  0xFFFE

/* common entry of NMI, IRQ, FIRQ, SWI, SWI2, SWI3.
   entire : push every register (E = 1), otherwise only PC and CC
   mask   : set I and F after the push (F only for NMI, FIRQ, SWI) */
static void
enter_interrupt(CPU6809 *cpu, uint16_t vector, int entire, int set_i, int set_f) {
  Machine *machine = cpu->machine;
  int      cycles = cpu->cycles;

  if (cpu->wait != W_CWAI) {                /* CWAI has already pushed everything */
    cpu->CC.f.E = entire;
    push_regs(cpu, &cpu->S, cpu->U, entire ? 0xFF : 0x81);
  }
  cpu->cycles = cycles;                     /* the official count already includes the pushes */
  if (set_i) cpu->CC.f.I = 1;
  if (set_f) cpu->CC.f.F = 1;
  cpu->wait = W_NONE;
  machine->pending &= ~I_WAI;
  cpu->PC = read16(machine, vector);
}

/* returns 1 if an interrupt was taken */
static int
check_interrupts(CPU6809 *cpu) {
  Machine *machine = cpu->machine;

  if ((machine->pending & I_NMI) && cpu->nmi_armed) {
    machine->pending &= ~I_NMI;
    cpu->cycles = 19;
    enter_interrupt(cpu, V_NMI, 1, 1, 1);
    return 1;
  }
  if ((machine->pending & I_FIRQ) && !cpu->CC.f.F) {
    machine->pending &= ~I_FIRQ;
    cpu->cycles = 10;
    enter_interrupt(cpu, V_FIRQ, 0, 1, 1);
    return 1;
  }
  if ((machine->pending & I_IRQ) && !cpu->CC.f.I) {
    machine->pending &= ~I_IRQ;
    cpu->cycles = 19;
    enter_interrupt(cpu, V_IRQ, 1, 1, 0);
    return 1;
  }
  return 0;
}

static void
do_reset(Machine *machine) {
  CPU6809 *cpu = (CPU6809 *) machine->cpu;

  cpu->A = cpu->B = 0;
  cpu->X = cpu->Y = cpu->U = cpu->S = 0;
  cpu->DP = 0;
  cpu->CC.u8 = P_FIRQ | P_INTERRUPT;
  cpu->wait = W_NONE;
  cpu->nmi_armed = 0;
  machine->pending = 0;
  machine->clocks += machine->ticks;
  machine->ticks = 0;
  cpu->PC = read16(machine, V_RESET);
}

/* ------------------------------------------------------------------ */
/* ALU instructions 80-FF                                              */

/* returns 1 when the opcode could not be executed */
static void
exec_alu(CPU6809 *cpu, uint8_t page, uint8_t op) {
  Machine  *machine = cpu->machine;
  uint8_t   col = op & 0x0F;
  uint8_t   mode = (op >> 4) & 3;           /* 0 imm, 1 direct, 2 indexed, 3 extended */
  int       sideB = (op & 0x40) != 0;
  int       word;
  uint16_t  ea;
  uint16_t  m16 = 0;
  uint8_t   m8 = 0;
  uint16_t *r16;
  uint8_t  *r8 = sideB ? &cpu->B : &cpu->A;

  word = (col == 0x3 || col == 0xC || col == 0xE || col == 0xF || (col == 0xD && sideB));

  switch (mode) {
  case 0:
    ea = cpu->PC;
    cpu->PC += word ? 2 : 1;
    break;
  case 1:  ea = lea_direct(cpu); break;
  case 2:  ea = lea_indexed(cpu); break;
  default: ea = lea_extended(cpu); break;
  }
  if (machine->break_flag)
    return;

  /* store instructions do not read */
  if (word) {
    if (!(col == 0xF || (col == 0xD && sideB)))
      m16 = read16(machine, ea);
  } else if (col != 0x7) {
    m8 = read8(machine, ea);
  }

  if (!word) {
    switch (col) {
    case 0x0: *r8 = sub8(cpu, *r8, m8, 0); break;               /* SUB */
    case 0x1: sub8(cpu, *r8, m8, 0); break;                     /* CMP */
    case 0x2: *r8 = sub8(cpu, *r8, m8, cpu->CC.f.C); break;     /* SBC */
    case 0x4: *r8 = logic8(cpu, *r8 & m8); break;               /* AND */
    case 0x5: logic8(cpu, *r8 & m8); break;                     /* BIT */
    case 0x6: *r8 = logic8(cpu, m8); break;                     /* LD  */
    case 0x7: logic8(cpu, *r8); write8(machine, ea, *r8); break; /* ST */
    case 0x8: *r8 = logic8(cpu, *r8 ^ m8); break;               /* EOR */
    case 0x9: *r8 = add8(cpu, *r8, m8, cpu->CC.f.C); break;     /* ADC */
    case 0xA: *r8 = logic8(cpu, *r8 | m8); break;               /* ORA */
    case 0xB: *r8 = add8(cpu, *r8, m8, 0); break;               /* ADD */
    }
    return;
  }

  switch (col) {
  case 0x3:
    if (page == 0 && !sideB)
      set_d(cpu, sub16(cpu, get_d(cpu), m16));                  /* SUBD */
    else if (page == 0)
      set_d(cpu, add16(cpu, get_d(cpu), m16));                  /* ADDD */
    else if (page == 1)
      sub16(cpu, get_d(cpu), m16);                              /* CMPD */
    else
      sub16(cpu, cpu->U, m16);                                  /* CMPU */
    break;
  case 0xC:
    if (sideB)
      set_d(cpu, logic16(cpu, m16));                            /* LDD */
    else {
      r16 = page == 0 ? &cpu->X : (page == 1 ? &cpu->Y : &cpu->S);
      sub16(cpu, *r16, m16);                                    /* CMPX CMPY CMPS */
    }
    break;
  case 0xD:                                                     /* STD */
    logic16(cpu, get_d(cpu));
    write16(machine, ea, get_d(cpu));
    break;
  case 0xE:                                                     /* LDX LDY LDU LDS */
    r16 = sideB ? (page == 0 ? &cpu->U : &cpu->S) : (page == 0 ? &cpu->X : &cpu->Y);
    *r16 = logic16(cpu, m16);
    if (r16 == &cpu->S) cpu->nmi_armed = 1;
    break;
  case 0xF:                                                     /* STX STY STU STS */
    r16 = sideB ? (page == 0 ? &cpu->U : &cpu->S) : (page == 0 ? &cpu->X : &cpu->Y);
    logic16(cpu, *r16);
    write16(machine, ea, *r16);
    break;
  }
}

/* ------------------------------------------------------------------ */
/* main loop                                                           */

static void
exec(Machine *machine) {
  CPU6809 *cpu = (CPU6809 *) machine->cpu;
  Opcode  *o;
  uint16_t start;
  uint16_t ea;
  uint8_t  op, page = 0, pb;
  int      off;

  machine->clocks += machine->ticks;
  machine->ticks = 0;
  if (machine->pending & I_SERVICE) {
    machine->console->Service();
    machine->pending &= ~I_SERVICE;
  }
  cpu->cycles = 0;
  if (check_interrupts(cpu)) {
    machine->ticks = cpu->cycles;
    return;
  }
  if (cpu->wait != W_NONE) {
    /* SYNC leaves its state when any interrupt line is raised, even masked */
    if (cpu->wait == W_SYNC && (machine->pending & (I_NMI | I_IRQ | I_FIRQ))) {
      cpu->wait = W_NONE;
      machine->pending &= ~I_WAI;
    }
    machine->ticks = 1;
    return;
  }

  start = cpu->PC;
  op = fetch8(cpu);
  machine->opcode_stats[op]++;
  machine->opcode_count++;
  if (op == 0x10 || op == 0x11) {
    page = op - 0x0F;
    op = fetch8(cpu);
  }
  o = &optables[page][op];
  if (o->adrmode == A_ILL) {
    cpu->PC = start;
    machine->break_flag = 1;
    return;
  }
  cpu->cycles = o->clock;

  if (page == 0) {
    switch (op >> 4) {
    case 0x0:                                       /* direct read-modify-write */
    case 0x6:                                       /* indexed */
    case 0x7:                                       /* extended */
      ea = (op >> 4) == 0 ? lea_direct(cpu) : ((op >> 4) == 6 ? lea_indexed(cpu) : lea_extended(cpu));
      if (machine->break_flag) break;
      if ((op & 0x0F) == 0x0E) {                    /* JMP */
        cpu->PC = ea;
      } else {
        pb = rmw(cpu, op & 0x0F, read8(machine, ea));
        if ((op & 0x0F) != 0x0D)                    /* TST */
          write8(machine, ea, pb);
      }
      break;
    case 0x4:                                       /* register A */
      cpu->A = rmw(cpu, op & 0x0F, cpu->A);
      break;
    case 0x5:                                       /* register B */
      cpu->B = rmw(cpu, op & 0x0F, cpu->B);
      break;
    case 0x1:
      switch (op) {
      case 0x12: break;                             /* NOP */
      case 0x13:                                    /* SYNC */
        cpu->wait = W_SYNC;
        machine->pending |= I_WAI;
        break;
      case 0x16:                                    /* LBRA */
        off = (int16_t) fetch16(cpu);
        cpu->PC += off;
        break;
      case 0x17:                                    /* LBSR */
        off = (int16_t) fetch16(cpu);
        push16(machine, &cpu->S, cpu->PC);
        cpu->PC += off;
        break;
      case 0x19: op_daa(cpu); break;
      case 0x1A: cpu->CC.u8 |= fetch8(cpu); break;  /* ORCC */
      case 0x1C: cpu->CC.u8 &= fetch8(cpu); break;  /* ANDCC */
      case 0x1D:                                    /* SEX */
        cpu->A = (cpu->B & 0x80) ? 0xFF : 0x00;
        nz16(cpu, get_d(cpu));
        break;
      case 0x1E: op_exg(cpu, fetch8(cpu)); break;
      case 0x1F: op_tfr(cpu, fetch8(cpu)); break;
      }
      break;
    case 0x2:                                       /* short branches */
      off = (int8_t) fetch8(cpu);
      if (condition(cpu, op & 0x0F))
        cpu->PC += off;
      break;
    case 0x3:
      switch (op) {
      case 0x30: cpu->X = lea_indexed(cpu); cpu->CC.f.Z = (cpu->X == 0); break;
      case 0x31: cpu->Y = lea_indexed(cpu); cpu->CC.f.Z = (cpu->Y == 0); break;
      case 0x32: cpu->S = lea_indexed(cpu); cpu->nmi_armed = 1; break;
      case 0x33: cpu->U = lea_indexed(cpu); break;
      case 0x34: pb = fetch8(cpu); push_regs(cpu, &cpu->S, cpu->U, pb); break;
      case 0x35: pb = fetch8(cpu); pull_regs(cpu, &cpu->S, &cpu->U, pb); break;
      case 0x36: pb = fetch8(cpu); push_regs(cpu, &cpu->U, cpu->S, pb); break;
      case 0x37:
        pb = fetch8(cpu);
        pull_regs(cpu, &cpu->U, &cpu->S, pb);
        if (pb & 0x40) cpu->nmi_armed = 1;
        break;
      case 0x39: cpu->PC = pull16(machine, &cpu->S); break;       /* RTS */
      case 0x3A: cpu->X += cpu->B; break;                         /* ABX */
      case 0x3B:                                                  /* RTI */
        cpu->CC.u8 = pull8(machine, &cpu->S);
        if (cpu->CC.f.E) {
          pull_regs(cpu, &cpu->S, &cpu->U, 0xFE);
          cpu->cycles = 15;
        } else
          cpu->PC = pull16(machine, &cpu->S);
        break;
      case 0x3C:                                                  /* CWAI */
        cpu->CC.u8 &= fetch8(cpu);
        cpu->CC.f.E = 1;
        push_regs(cpu, &cpu->S, cpu->U, 0xFF);
        cpu->cycles = o->clock;                                   /* the push is part of the 20 cycles */
        cpu->wait = W_CWAI;
        machine->pending |= I_WAI;
        break;
      case 0x3D: op_mul(cpu); break;
      case 0x3F:                                                  /* SWI */
        enter_interrupt(cpu, V_SWI, 1, 1, 1);
        break;
      }
      break;
    default:
      if (op == 0x8D) {                             /* BSR */
        off = (int8_t) fetch8(cpu);
        push16(machine, &cpu->S, cpu->PC);
        cpu->PC += off;
      } else if ((op & 0x0F) == 0x0D && (op & 0x40) == 0 ) {      /* JSR */
        ea = (op >> 4) == 9 ? lea_direct(cpu) : ((op >> 4) == 0xA ? lea_indexed(cpu) : lea_extended(cpu));
        if (machine->break_flag) break;
        push16(machine, &cpu->S, cpu->PC);
        cpu->PC = ea;
      } else
        exec_alu(cpu, 0, op);
      break;
    }
  } else {
    if (op >= 0x21 && op <= 0x2F) {                 /* long branches */
      off = (int16_t) fetch16(cpu);
      if (condition(cpu, op & 0x0F)) {
        cpu->PC += off;
        cpu->cycles++;
      }
    } else if (op == 0x3F) {                        /* SWI2, SWI3 */
      enter_interrupt(cpu, page == 1 ? V_SWI2 : V_SWI3, 1, 0, 0);
    } else
      exec_alu(cpu, page, op);
  }
  machine->ticks = cpu->cycles;
}

/* ------------------------------------------------------------------ */

static void
listop(Machine *machine) {
  int i;
  double total = (double) machine->opcode_count;

  printf("OP NAME   COUNT\n");
  for (i = 0; i < 256; i++) {
    if (machine->opcode_stats[i] > 0) {
      printf("%02X  %-5s %10lld %5.2f\n",
             i,
             i == 0x10 ? "PAGE2" : (i == 0x11 ? "PAGE3" : optable0[i].name),
             machine->opcode_stats[i],
             (double) machine->opcode_stats[i] * 100.0 / total);
    }
  }
}

static void
service(Machine *machine) {
  machine->pending |= I_SERVICE;
}

static void
irq(Machine *machine) {
  machine->pending |= I_IRQ;
}

static void
nmi(Machine *machine) {
  machine->pending |= I_NMI;
}

static void
reset(Machine *machine) {
  do_reset(machine);
}
