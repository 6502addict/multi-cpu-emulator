* Woz Monitor for the Motorola 6809
*
* Converted from the 6800 version of Eric Smith <eric@brouhaha.com>
* (itself a rewrite of the Apple 1 monitor written by Steve Wozniak in 1976).
* This program is free software; you can redistribute and/or modify it
* under the terms of the GNU General Public License version 3 as
* published by the Free Software Foundation.
*
* Registers: X is the text / memory pointer, Y points at the PIA.
* The program must fit between $FF00 and $FFF1: the vectors start at $FFF2.

* page 0 variables (DP = 0 after a reset)
XAM         EQU     $24         * "opened" location, two bytes
ST          EQU     $26         * store address, two bytes
H           EQU     $28         * hex value being parsed, high
L           EQU     $29         * hex value being parsed, low
MODE        EQU     $2B         * $00 = XAM, $BA = STOR, $5C = BLOCK XAM
YSAV        EQU     $2C         * text index at the start of a hex value, two bytes
INPTR       EQU     $2E         * pointer in the input line, two bytes

IN          EQU     $0200       * input buffer
STACK       EQU     $01FF

* the PIA registers, as offsets from Y
PIA         EQU     $D010
KBD         EQU     0           * PIA.A keyboard input
KBDCR       EQU     1           * PIA.A keyboard control register
DSP         EQU     2           * PIA.B display output register
DSPCR       EQU     3           * PIA.B display control register

            ORG     $FF00

RESET       LDS     #STACK      * the 6809 does not set S at reset
            LDY     #PIA
            LDB     #$7F        * mask for the DSP data direction register
            STB     DSP,Y       * set it up
            LDB     #$A7        * KBD and DSP control register mask
            STB     KBDCR,Y     * enable interrupts, set CA1, CB1 for
            STB     DSPCR,Y     * positive edge sense / output mode

* Get a line from the keyboard, echoing it. B counts the characters.
* B is $A7 after the reset, INCB makes it negative: the first pass falls into ESCAPE.

NOTCR       CMPA    #$DF        * "_" (back arrow)?
            BEQ     BACKSPACE   * yes
            CMPA    #$9B        * ESC?
            BEQ     ESCAPE      * yes
            LEAX    1,X         * advance the text index
            INCB
            BPL     NEXTCHAR    * automatic ESC after 127 characters

ESCAPE      LDA     #$DC        * "\"
            JSR     ECHO

GETLINE     LDA     #$8D        * CR
            JSR     ECHO
            LDX     #IN+1       * initialize the text index
            LDB     #1

BACKSPACE   LEAX    -1,X        * back up the text index
            DECB
            BMI     GETLINE     * beyond the start of the line, start again

NEXTCHAR    LDA     KBDCR,Y     * key ready?
            BPL     NEXTCHAR    * wait for it
            LDA     KBD,Y       * the character, bit 7 is 1
            STA     ,X          * add it to the line
            BSR     ECHO        * and show it
            CMPA    #$8D        * CR?
            BNE     NOTCR       * no

* Process the line

            LDX     #IN+255     * INPTR = IN-1 (+256, INC below only touches the low byte)
            STX     INPTR
            CLRA                * XAM mode

SETBLOK     ASLA                * $AE becomes $5C: BLOCK XAM mode
SETMODE     STA     MODE        * $00 = XAM, $BA = STOR, $5C = BLOCK XAM
BLSKIP      INC     INPTR+1     * next character
NEXTITEM    LDX     INPTR
            LDA     ,X
            CMPA    #$8D        * CR?
            BEQ     GETLINE     * yes, the line is done
            CMPA    #$AE        * "."?
            BEQ     SETBLOK     * BLOCK XAM mode
            BLS     BLSKIP      * lower than ".": a delimiter, skip it
            CMPA    #$BA        * ":"?
            BEQ     SETMODE     * STOR mode
            CMPA    #$D2        * "R"?
            BEQ     RUN         * run the user program
            CLR     L           * clear the hex value
            CLR     H
            STX     YSAV        * to know later if a digit was read

NEXTHEX     LDX     INPTR
            LDA     ,X
            EORA    #$B0        * digits 0-9 become 0-9
            CMPA    #$09
            BLS     DIG         * a digit
            ADDA    #$89        * letters A-F become $FA-$FF
            CMPA    #$F9
            BLS     NOTHEX      * not a hex character

DIG         ASLA                * the digit goes to the 4 high bits
            ASLA
            ASLA
            ASLA
            LDB     #4          * 4 shifts
HEXSHIFT    ASLA                * the high bit goes to the carry
            ROL     L           * and into the value
            ROL     H
            DECB
            BNE     HEXSHIFT
            INC     INPTR+1     * next character
            BRA     NEXTHEX

NOTHEX      CMPX    YSAV        * no digit at all?
            BEQ     ESCAPE      * yes: ESC
            TST     MODE
            BPL     NOTSTOR     * not STOR mode

* STOR mode: store the low byte of the value

            LDX     ST
            LDA     L
            STA     ,X+
            STX     ST
TONEXTITEM  BRA     NEXTITEM

* print A in hexadecimal, PRHEX prints the low digit only

PRBYTE      PSHS    A
            LSRA
            LSRA
            LSRA
            LSRA
            BSR     PRHEX       * high digit
            PULS    A
PRHEX       ANDA    #$0F
            ORA     #$B0        * "0"
            CMPA    #$B9        * a digit?
            BLS     ECHO
            ADDA    #$07        * a letter
ECHO        TST     DSP,Y       * display ready (bit 7 = 0)?
            BMI     ECHO        * no, wait
            STA     DSP,Y       * send the character
            RTS

RUN         LDX     XAM
            JMP     ,X          * run the user program

NOTSTOR     BNE     XAMNEXT     * MODE = $5C: BLOCK XAM, MODE = $00: XAM
            LDX     H           * the value becomes
            STX     ST          * the store address
            STX     XAM         * and the examine address
            CLRA                * Z = 1: print the address

NXTPRNT     BNE     PRDATA      * Z = 0: no address to print
            LDA     #$8D        * CR
            BSR     ECHO
            LDA     XAM         * the address, high
            BSR     PRBYTE
            LDA     XAM+1       * low
            BSR     PRBYTE
            LDA     #$BA        * ":"
            BSR     ECHO

PRDATA      LDA     #$A0        * a blank
            BSR     ECHO
            LDX     XAM
            LDA     ,X          * the byte
            BSR     PRBYTE

XAMNEXT     CLR     MODE        * XAM mode
            LDX     XAM
            CMPX    H           * the end is reached?
            BHS     TONEXTITEM  * yes (as the 6502 original: BCS on the carry)
            LEAX    1,X
            STX     XAM
            LDA     XAM+1
            ANDA    #$07        * 8 bytes per line: Z = 1 at the start of a line
            BRA     NXTPRNT

* The 6809 vectors: $FFF0 is reserved, then SWI3 SWI2 FIRQ IRQ SWI NMI RESET
            ORG     $FFF2
            FDB     $0000       * SWI3
            FDB     $0000       * SWI2
            FDB     $0000       * FIRQ
            FDB     $0000       * IRQ
            FDB     $0000       * SWI
            FDB     $F000       * NMI
            FDB     RESET       * RESET
	
	
