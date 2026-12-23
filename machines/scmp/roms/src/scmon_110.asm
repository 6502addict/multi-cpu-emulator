;*****************************************************************
;*  SCMON : a serial monitor for the INS8060 (SC/MP II)          *
;*                                                               *
;*  Commands (hexadecimal numbers, one command per line):        *
;*     D [start [end]]     dump memory, 8 bytes per line         *
;*     E [addr]            examine / change, see below           *
;*     F start end byte    fill memory                           *
;*     G [addr]            run a program, C goes on after a stop *
;*     B [addr]            set a breakpoint (list them), K clears *
;*     R [reg value]       show / change PC AC E SR P1 P2        *
;*     U [start [end]]     disassemble                           *
;*     M                   back to the boot menu                 *
;*     P start end         punch: dump as Intel HEX records      *
;*     :llaaaatt..cc       Intel HEX record (data and end)       *
;*                                                               *
;*  Memory map: ROM 0000-0FFF, the monitor's RAM in page 1F.     *
;*  P2 always points at the monitor's RAM (MONRAM).              *
;*  The serial routines GECO and PUTC are the ones of NIBL, so   *
;*  make_fast_nibl can retime them for another clock or baud.    *
;*****************************************************************

        CPU     SC/MP
L       FUNCTION VAL16, (VAL16 & 0xFF)
H       FUNCTION VAL16, ((VAL16 >> 8) & 0xFF)

P1      =       1
P2      =       2
P3      =       3
EREG    =       -128            ; displacement that selects the E register

CR      =       0x0D
LF      =       0x0A
BANKPORT =      0xFFFF          ; FPGA register: write 0 = ROM bank 0 (the menu) + reset
BS      =       0x08
KILL    =       0x15            ; Ctrl-U

MONRAM  =       0xFE00          ; the RAM page of the monitor
PBASE   =       MONRAM + 0x80   ; P2 points here: displacements -127..+127
                                ; reach the whole page (not the byte 1F00)
LBUF    =       MONRAM + 0x70   ; the input line (64 bytes, 1F70-1FAF)
LMAX    =       62              ; longest line
BLKPG   =       0xB0            ; the register block (see the end), 1FB0-1FFE
BLKRAM  =       MONRAM + BLKPG

; ---- variables, displacements from P2 ------------------------------
VAR     =       -0x7F           ; the first variable is at 1F01
; used by GECO and PUTC (same names as in NIBL)
NUM     =       VAR + 0x00
TEMP    =       VAR + 0x01
TEMP2   =       VAR + 0x02
TEMP3   =       VAR + 0x03
; temporaries
T1      =       VAR + 0x04
T2      =       VAR + 0x05
T3      =       VAR + 0x06
T4      =       VAR + 0x07
; return addresses of the routines that call other routines
R1L     =       VAR + 0x08      ; PUTNIB
R1H     =       VAR + 0x09
R2L     =       VAR + 0x0A      ; PUTHEX2
R2H     =       VAR + 0x0B
R3L     =       VAR + 0x0C      ; PUTCUR
R3H     =       VAR + 0x0D
R4L     =       VAR + 0x0E      ; PUTSTR
R4H     =       VAR + 0x0F
R5L     =       VAR + 0x10      ; GETLINE
R5H     =       VAR + 0x11
R6L     =       VAR + 0x12      ; RDBYTE
R6H     =       VAR + 0x13
; HEXDIG scratch
TH1     =       VAR + 0x14
TH2     =       VAR + 0x15
TH3     =       VAR + 0x16
; parser
IDX     =       VAR + 0x18      ; number of characters in the line
CMD     =       VAR + 0x19      ; command letter
NARGS   =       VAR + 0x1A      ; number of arguments (0 to 3)
PERR    =       VAR + 0x1B      ; 1 = syntax error in the line
NDIG    =       VAR + 0x1C      ; digits of the number being read
DIG     =       VAR + 0x1D
VALL    =       VAR + 0x1E      ; the number being read
VALH    =       VAR + 0x1F
CURL    =       VAR + 0x20      ; current address (dump, examine, fill)
CURH    =       VAR + 0x21
ENDL    =       VAR + 0x22
ENDH    =       VAR + 0x23
A1L     =       VAR + 0x28      ; arguments of the command
A1H     =       VAR + 0x29
A2L     =       VAR + 0x2A
A2H     =       VAR + 0x2B
A3L     =       VAR + 0x2C
A3H     =       VAR + 0x2D
LCURL   =       VAR + 0x30      ; line cursor, saved for the HEX loader
LCURH   =       VAR + 0x31
SUM     =       VAR + 0x32      ; HEX record checksum
HERR    =       VAR + 0x33      ; HEX record error
HLEN    =       VAR + 0x34
HTYP    =       VAR + 0x35
HDAT    =       VAR + 0x36
R7L     =       VAR + 0x38      ; PARSE
R7H     =       VAR + 0x39
LSL     =       VAR + 0x3A      ; start of the dump line being printed
LSH     =       VAR + 0x3B
PHCNT   =       VAR + 0x24      ; punch: the four header bytes of a record,
PHAH    =       VAR + 0x25      ; in the order they are sent
PHAL    =       VAR + 0x26
PHTYP   =       VAR + 0x27
R8L     =       VAR + 0x3C      ; PUTREGS
R8H     =       VAR + 0x3D
; breakpoints : 4 entries of 4 bytes: address low, high, the byte that was
; there, state (0 free, 1 set, 2 inserted in the program)
BPT     =       VAR + 0x40
BPTAB   =       MONRAM + 0x80 + BPT
RAL     =       VAR + 0x50      ; address where the program goes on
RAH     =       VAR + 0x51
STOPK   =       VAR + 0x52      ; 1 = stopped by a breakpoint
BPI     =       VAR + 0x53      ; offset of the entry being looked at
RN0     =       VAR + 0x54      ; register name typed after R
RN1     =       VAR + 0x55
R9L     =       VAR + 0x56      ; INSERT and REMOVE
R9H     =       VAR + 0x57
; disassembler
UOP     =       VAR + 0x58      ; opcode
ULEN    =       VAR + 0x59      ; 1 or 2 bytes
UKIND   =       VAR + 0x5A
UREG    =       VAR + 0x5B
UARG    =       VAR + 0x5C      ; second byte
UNL     =       VAR + 0x5D      ; the four letters of the name
UNH     =       VAR + 0x5E
VL      =       VAR + 0x5F      ; target address
VH      =       VAR + 0x60
R10L    =       VAR + 0x61      ; PUTC
R10H    =       VAR + 0x62
PCH     =       VAR + 0x63      ; the character PUTC is sending

; the registers of the program being debugged (in the register block)
SV_PCL  =       BLKPG + 0 - 0x80        ; P3 value for the jump: address - 1
SV_PCH  =       BLKPG + 1 - 0x80
SV_AC   =       BLKPG + 2 - 0x80
SV_E    =       BLKPG + 3 - 0x80
SV_SR   =       BLKPG + 4 - 0x80
SV_P1L  =       BLKPG + 5 - 0x80
SV_P1H  =       BLKPG + 6 - 0x80
SV_P2L  =       BLKPG + 7 - 0x80
SV_P2H  =       BLKPG + 8 - 0x80
SV_P3L  =       BLKPG + 9 - 0x80        ; where the program stopped
SV_P3H  =       BLKPG + 10 - 0x80

;-----------------------------------------------------------------
;  macros
;-----------------------------------------------------------------
LDPI    MACRO   P,VAL           ; load a 16 bit pointer
        LDI     H(VAL)
        XPAH    P
        LDI     L(VAL)
        XPAL    P
        ENDM

CALL    MACRO   NAME            ; call a routine (AC is lost)
        LDPI    P3,NAME-1
        XPPC    P3
        ENDM

CALLA   MACRO   NAME            ; call a routine, AC is passed (E is lost)
        XAE
        LDPI    P3,NAME-1
        XAE
        XPPC    P3
        ENDM

CALLE   MACRO   NAME            ; call a routine that takes the byte in E
        XAE                     ; (PUTHEX2, PUTSUM): one byte shorter
        LDPI    P3,NAME-1       ; than CALLA, the routine starts with LDE
        XPPC    P3
        ENDM

GOTO    MACRO   NAME            ; jump anywhere
        LDPI    P3,NAME-1
        XPPC    P3
        ENDM

PRINT   MACRO   CH              ; print one character
        LDPI    P3,PUTC-1
        LDI     CH
        XPPC    P3
        ENDM

SAVE    MACRO   LO,HI           ; routine entry: keep the return address
        XPAL    P3
        ST      LO(P2)
        XPAH    P3
        ST      HI(P2)
        ENDM

REST    MACRO   LO,HI           ; routine exit: get it back, then XPPC P3
        LD      LO(P2)
        XPAL    P3
        LD      HI(P2)
        XPAH    P3
        ENDM

DISPATCH MACRO  CH,TARGET        ; if CMD is CH, go to TARGET
        LD      CMD(P2)
        XRI     CH
        JNZ     .+9             ; over the GOTO (7 bytes)
        JMP     TARGET
        ENDM

RMATCH  MACRO   C0,C1,NEXT      ; the register name typed is C0 C1, else NEXT
        LD      RN0(P2)
        XRI     C0
        JNZ     NEXT
        LD      RN1(P2)
        XRI     C1
        JNZ     NEXT
        ENDM

COPY16  MACRO   DST,SRC
        LD      SRC(P2)
        ST      DST(P2)
        LD      SRC+1(P2)
        ST      DST+1(P2)
        ENDM

;-----------------------------------------------------------------
;  Note: the program is tight (4 KB ROM).  A GOTO is 7 bytes, a JMP 2:
;  where the target is near, a JMP is used, and the exits GOTO MAIN and
;  GOTO SYNTAX labelled PAD_x are shared by the JMPs around them.
;
;  start (the first instruction after a reset is at address 1)
;-----------------------------------------------------------------
        ORG     0
        NOP
        DINT
        LDPI    P2,PBASE
        LDI     0
        ST      CURL(P2)
        ST      CURH(P2)
        ST      RAL(P2)
        ST      RAH(P2)
        LDPI    P1,BLKROM       ; the register block goes to RAM
        LDPI    P3,BLKRAM
        LDI     BLKEND - BLKROM
        XAE
INI_CP: LD      @1(P1)
        ST      @1(P3)
        LDE
        CCL
        ADI     0xFF
        XAE
        LDE
        JNZ     INI_CP
        LDPI    P3,BPTAB        ; and the breakpoints are all free
        LDI     16
        XAE
INI_BP: LDI     0
        ST      @1(P3)
        LDE
        CCL
        ADI     0xFF
        XAE
        LDE
        JNZ     INI_BP
        LDPI    P1,TXT_BANNER
        CALL    PUTSTR

MAIN:   LDPI    P2,PBASE        ; also the way back from a user program
        CALL    GETLINE
        CALL    PARSE
        LD      PERR(P2)
        JZ      M_OK
        JMP     SYNTAX
M_OK:   LD      CMD(P2)
        JNZ     M_1
        JMP     MAIN            ; empty line
M_1:    LDPI    P1,CMDTAB       ; the commands : letter, address - 1
M_L:    LD      (P1)
        JNZ     M_C
        JMP     SYNTAX          ; end of the table
M_C:    XOR     CMD(P2)
        JZ      M_GO
        LD      @3(P1)
        JMP     M_L
M_GO:   LD      1(P1)
        XPAH    P3
        LD      2(P1)
        XPAL    P3
        XPPC    P3

SYNTAX: LDPI    P1,TXT_SYNTAX
        CALL    PUTSTR
        JMP     MAIN

;-----------------------------------------------------------------
;  CMD_D : D [start [end]]
;-----------------------------------------------------------------
CMD_D:  LD      NARGS(P2)
        JZ      D_DEF           ; no argument: go on from the last address
        COPY16  CURL,A1L
        LD      NARGS(P2)
        XRI     1
        JZ      D_DEF
        COPY16  ENDL,A2L        ; start and end
        JMP     D_LINE
D_DEF:  CCL                     ; end = current + 3F (8 lines)
        LD      CURL(P2)
        ADI     0x3F
        ST      ENDL(P2)
        LD      CURH(P2)
        ADI     0
        ST      ENDH(P2)
        CSA                     ; a carry out means the end is past FFFF
        ANI     0x80
        JZ      D_LINE
        LDI     0xFF
        ST      ENDL(P2)
        ST      ENDH(P2)
D_LINE: SCL                     ; stop when current > end
        LD      ENDL(P2)
        CAD     CURL(P2)
        LD      ENDH(P2)
        CAD     CURH(P2)
        CSA
        ANI     0x80
        JNZ     D_MORE
PAD_M_0: GOTO    MAIN
D_MORE: CALL    PUTCUR
        PRINT   ':'
        COPY16  LSL,CURL        ; the start of this line
        LDI     8               ; hexadecimal part, 8 bytes
        ST      T4(P2)
D_HEX:  CALL    PSPACE
        CALL    RDCUR
        CALLE   PUTHEX2
        DLD     T4(P2)
        JNZ     D_HEX
        CALL    PSPACE
        COPY16  CURL,LSL        ; characters: the same 8 bytes again
        LDI     8
        ST      T4(P2)
D_CHR:  CALL    RDCUR
        ST      T1(P2)
        CCL
        ADI     0xE0            ; carry if >= 20
        CSA
        ANI     0x80
        JZ      D_DOT
        LD      T1(P2)
        CCL
        ADI     0x81            ; carry if >= 7F
        CSA
        ANI     0x80
        JNZ     D_DOT
        LD      T1(P2)
        JMP     D_PUT
D_DOT:  LDI     '.'
D_PUT:  CALLA   PUTC
        DLD     T4(P2)
        JNZ     D_CHR
        CALL    PCR
        SCL                     ; the address went round past FFFF: stop
        LD      CURL(P2)
        CAD     LSL(P2)
        LD      CURH(P2)
        CAD     LSH(P2)
        CSA
        ANI     0x80
        JNZ     D_AGAIN
PAD_M_1: GOTO    MAIN
D_AGAIN: GOTO   D_LINE

;-----------------------------------------------------------------
;  CMD_E : E [addr]    space = next, - = previous, CR = end,
;                      two hex digits = store, then next
;-----------------------------------------------------------------
CMD_E:  LD      NARGS(P2)
        JZ      E_LOOP
        COPY16  CURL,A1L
E_LOOP: CALL    PUTCUR
        PRINT   ':'
        CALL    PSPACE
        LD      CURL(P2)
        XPAL    P1
        LD      CURH(P2)
        XPAH    P1
        LD      (P1)
        CALLE   PUTHEX2
        CALL    PSPACE
E_KEY:  CALL    GECO
        ST      T1(P2)
        XRI     CR
        JNZ     E_K1
        PRINT   LF
        JMP     PAD_M_1
E_K1:   LD      T1(P2)
        XRI     ' '
        JZ      E_NEXT
        LD      T1(P2)
        XRI     '-'
        JZ      E_PREV
        LD      T1(P2)
        CALLA   HEXDIG
        ST      T2(P2)
        ANI     0xF0
        JNZ     E_KEY           ; not a digit: ignore it
        LD      T2(P2)          ; high digit * 16
        ST      T3(P2)
        LDI     4
        ST      T4(P2)
E_SHL:  CCL
        LD      T3(P2)
        ADD     T3(P2)
        ST      T3(P2)
        DLD     T4(P2)
        JNZ     E_SHL
E_D2:   CALL    GECO
        CALLA   HEXDIG
        ST      T2(P2)
        ANI     0xF0
        JNZ     E_D2            ; wait for the second digit
        LD      T3(P2)
        OR      T2(P2)
        ST      T3(P2)
        LD      CURL(P2)
        XPAL    P1
        LD      CURH(P2)
        XPAH    P1
        LD      T3(P2)
        ST      (P1)
        LD      (P1)            ; read it back
        XOR     T3(P2)
        JZ      E_NEXT
        PRINT   '?'             ; it did not stay (ROM, no memory)
E_NEXT: ILD     CURL(P2)
        JNZ     E_N1
        ILD     CURH(P2)
E_N1:   CALL    PCR
        GOTO    E_LOOP
E_PREV: LD      CURL(P2)
        JNZ     E_P1
        DLD     CURH(P2)
E_P1:   DLD     CURL(P2)
        CALL    PCR
        GOTO    E_LOOP

;-----------------------------------------------------------------
;  CMD_F : F start end byte
;-----------------------------------------------------------------
CMD_F:  LD      NARGS(P2)
        XRI     3
        JZ      F_OK
PAD_S_0: GOTO    SYNTAX
F_OK:   COPY16  CURL,A1L
F_LOOP: LD      CURL(P2)
        XPAL    P1
        LD      CURH(P2)
        XPAH    P1
        LD      A3L(P2)
        ST      (P1)
        LD      CURL(P2)
        XOR     A2L(P2)
        JNZ     F_NEXT
        LD      CURH(P2)
        XOR     A2H(P2)
        JNZ     F_NEXT
PAD_M_3: GOTO    MAIN
F_NEXT: ILD     CURL(P2)
        JNZ     F_LOOP
        ILD     CURH(P2)
        JMP     F_LOOP

BPSTART MACRO                   ; P1 = first breakpoint entry, 4 entries
        LDPI    P1,BPTAB
        LDI     4
        ST      BPI(P2)
        ENDM

BPNEXT  MACRO   LABEL           ; next entry, loop while there is one
        LD      @4(P1)
        DLD     BPI(P2)
        JNZ     LABEL
        ENDM

;-----------------------------------------------------------------
;  CMD_G : G [addr]  run the program   (C = go on from the PC)
;  The registers of the program are in the register block (RAM);
;  breakpoints are XPPC P3 bytes (3F) put in the program, and the
;  program stops when it executes one, or any XPPC P3 of its own.
;  P3 is therefore not available to the program.
;-----------------------------------------------------------------
CMD_RUN: LDI    0
        ST      NARGS(P2)
CMD_G:  LD      NARGS(P2)
        JZ      G_GO
        COPY16  RAL,A1L
G_GO:   CALL    CALCRA
        CALL    INSERT
        GOTO    BLKRAM + (B_RESUME - BLKROM)

;-----------------------------------------------------------------
;  CMD_B : B [addr]   no address: list the breakpoints
;-----------------------------------------------------------------
CMD_B:  LD      NARGS(P2)
        JNZ     B_SET
        BPSTART
BL_LP:  LD      3(P1)
        JZ      BL_NX
        LD      1(P1)
        CALLE   PUTHEX2
        LD      (P1)
        CALLE   PUTHEX2
        CALL    PCR
BL_NX:  BPNEXT  BL_LP
        JMP     PAD_M_3
B_SET:  LD      A1L(P2)         ; can the byte be written ? (not ROM)
        XPAL    P1
        LD      A1H(P2)
        XPAH    P1
        LD      (P1)
        ST      T1(P2)
        LDI     0x3F
        ST      (P1)
        LD      (P1)
        ST      T2(P2)
        LD      T1(P2)
        ST      (P1)
        LD      T2(P2)
        XRI     0x3F
        JZ      BS_OK
PAD_S_1: GOTO    SYNTAX
BS_OK:  BPSTART
BS_D:   LD      3(P1)           ; already there ?
        JZ      BS_DN
        LD      (P1)
        XOR     A1L(P2)
        JNZ     BS_DN
        LD      1(P1)
        XOR     A1H(P2)
        JNZ     BS_DN
PAD_M_5: GOTO    MAIN
BS_DN:  BPNEXT  BS_D
        BPSTART
BS_F:   LD      3(P1)           ; a free entry
        JNZ     BS_FN
        LD      A1L(P2)
        ST      (P1)
        LD      A1H(P2)
        ST      1(P1)
        LDI     1
        ST      3(P1)
        JMP     PAD_M_5
BS_FN:  BPNEXT  BS_F
        JMP     PAD_S_1          ; the table is full

;-----------------------------------------------------------------
;  CMD_K : K [addr]   no address: clear all the breakpoints
;-----------------------------------------------------------------
CMD_K:  LDI     0
        ST      T1(P2)
        BPSTART
        LD      NARGS(P2)
        JNZ     KO_LP
KA_LP:  LDI     0
        ST      3(P1)
        BPNEXT  KA_LP
        JMP     PAD_M_5
KO_LP:  LD      3(P1)
        JZ      KO_NX
        LD      (P1)
        XOR     A1L(P2)
        JNZ     KO_NX
        LD      1(P1)
        XOR     A1H(P2)
        JNZ     KO_NX
        LDI     0
        ST      3(P1)
        LDI     1
        ST      T1(P2)
KO_NX:  BPNEXT  KO_LP
        LD      T1(P2)
        JNZ     KO_OK
PAD_S_3: GOTO    SYNTAX          ; there was none
PAD_M_8:
KO_OK:  GOTO    MAIN

;-----------------------------------------------------------------
;  CMD_R : R              show the registers
;          R reg value    change one (PC AC E SR P1 P2)
;-----------------------------------------------------------------
CMD_R:  LD      RN0(P2)
        JNZ     R_NAME
        GOTO    R_SHOW
R_NAME:         LD      NARGS(P2)
        XRI     1
        JZ      R_SET
        JMP     PAD_S_3
R_SET:  RMATCH  'P','C',R_N1
        COPY16  RAL,A1L
        CALL    CALCRA
        JMP     R_SHOW
R_N1:   RMATCH  'A','C',R_N2
        LD      A1L(P2)
        ST      SV_AC(P2)
        JMP     R_SHOW
R_N2:   RMATCH  'E',0,R_N3
        LD      A1L(P2)
        ST      SV_E(P2)
        JMP     R_SHOW
R_N3:   RMATCH  'S','R',R_N4
        LD      A1L(P2)
        ST      SV_SR(P2)
        JMP     R_SHOW
R_N4:   RMATCH  'P','1',R_N5
        COPY16  SV_P1L,A1L
        JMP     R_SHOW
R_N5:   RMATCH  'P','2',R_ERR
        COPY16  SV_P2L,A1L
R_SHOW: CALL    PUTREGS
PAD_M_9: GOTO    MAIN
PAD_S_5:
R_ERR:  GOTO    SYNTAX

;-----------------------------------------------------------------
;  the program has stopped (from B_ENTRY, in the register block)
;-----------------------------------------------------------------
STOPPED: LDI    0
        ST      STOPK(P2)
        BPSTART
SP_LP:  LD      3(P1)           ; is it one of our breakpoints ?
        XRI     2
        JNZ     SP_NX
        LD      (P1)
        XOR     SV_P3L(P2)
        JNZ     SP_NX
        LD      1(P1)
        XOR     SV_P3H(P2)
        JNZ     SP_NX
        LDI     1
        ST      STOPK(P2)
SP_NX:  BPNEXT  SP_LP
        COPY16  RAL,SV_P3L      ; the address of the 3F byte
        LD      STOPK(P2)
        JNZ     SP_BRK          ; breakpoint: the program goes on from there
        ILD     RAL(P2)         ; its own XPPC P3: from the next byte
        JNZ     SP_BRK
        ILD     RAH(P2)
SP_BRK: CALL    REMOVE
        CALL    CALCRA
        LD      STOPK(P2)
        JZ      SP_RET
        LDPI    P1,TXT_BREAK
        JMP     SP_PRT
SP_RET: LDPI    P1,TXT_RETURN
SP_PRT: CALL    PUTSTR
        LD      RAH(P2)
        CALLE   PUTHEX2
        LD      RAL(P2)
        CALLE   PUTHEX2
        CALL    PCR
        CALL    PUTREGS
PAD_M_10: GOTO    MAIN

;-----------------------------------------------------------------
;  CALCRA : the P3 value that makes the program go on at RA is RA - 1
;           (computed by the hardware, so with the same wrap)
;-----------------------------------------------------------------
CALCRA: LD      RAL(P2)
        XPAL    P1
        LD      RAH(P2)
        XPAH    P1
        LD      @-1(P1)
        XPAL    P1
        ST      SV_PCL(P2)
        XPAH    P1
        ST      SV_PCH(P2)
        XPPC    P3

;-----------------------------------------------------------------
;  INSERT : put 3F in the program at each breakpoint (not at RA)
;-----------------------------------------------------------------
INSERT: SAVE    R9L,R9H         ; P3 is the pointer into the program
        BPSTART
IN_LP:  LD      3(P1)
        XRI     1
        JNZ     IN_NX
        LD      (P1)
        XOR     RAL(P2)
        JNZ     IN_DO
        LD      1(P1)
        XOR     RAH(P2)
        JZ      IN_NX           ; the first instruction: no break there
IN_DO:  LD      (P1)
        XPAL    P3
        LD      1(P1)
        XPAH    P3
        LD      (P3)
        ST      2(P1)
        LDI     0x3F
        ST      (P3)
        LDI     2
        ST      3(P1)
IN_NX:  BPNEXT  IN_LP
        REST    R9L,R9H
        XPPC    P3

;-----------------------------------------------------------------
;  REMOVE : put the program back as it was
;-----------------------------------------------------------------
REMOVE: SAVE    R9L,R9H
        BPSTART
RM_LP:  LD      3(P1)
        XRI     2
        JNZ     RM_NX
        LD      (P1)
        XPAL    P3
        LD      1(P1)
        XPAH    P3
        LD      2(P1)
        ST      (P3)
        LDI     1
        ST      3(P1)
RM_NX:  BPNEXT  RM_LP
        REST    R9L,R9H
        XPPC    P3

;-----------------------------------------------------------------
;  PUTREGS : PC=hhhh AC=hh E=hh SR=hh / P1=hhhh P2=hhhh
;-----------------------------------------------------------------
PUTREGS: SAVE   R8L,R8H
        LDPI    P1,TXT_PC
        CALL    PUTSTR
        LD      RAH(P2)
        CALLE   PUTHEX2
        LD      RAL(P2)
        CALLE   PUTHEX2
        LDPI    P1,TXT_AC
        CALL    PUTSTR
        LD      SV_AC(P2)
        CALLE   PUTHEX2
        LDPI    P1,TXT_E
        CALL    PUTSTR
        LD      SV_E(P2)
        CALLE   PUTHEX2
        LDPI    P1,TXT_SR
        CALL    PUTSTR
        LD      SV_SR(P2)
        CALLE   PUTHEX2
        LDPI    P1,TXT_P1
        CALL    PUTSTR
        LD      SV_P1H(P2)
        CALLE   PUTHEX2
        LD      SV_P1L(P2)
        CALLE   PUTHEX2
        LDPI    P1,TXT_P2
        CALL    PUTSTR
        LD      SV_P2H(P2)
        CALLE   PUTHEX2
        LD      SV_P2L(P2)
        CALLE   PUTHEX2
        CALL    PCR
        REST    R8L,R8H
        XPPC    P3

;-----------------------------------------------------------------
;  CMD_U : U [start [end]]   disassemble
;-----------------------------------------------------------------
CMD_U:  LD      NARGS(P2)
        JZ      U_DEF
        COPY16  CURL,A1L
        LD      NARGS(P2)
        XRI     1
        JZ      U_DEF
        COPY16  ENDL,A2L
        JMP     U_LINE
U_DEF:  CCL                     ; end = current + 1F
        LD      CURL(P2)
        ADI     0x1F
        ST      ENDL(P2)
        LD      CURH(P2)
        ADI     0
        ST      ENDH(P2)
        CSA
        ANI     0x80
        JZ      U_LINE
        LDI     0xFF
        ST      ENDL(P2)
        ST      ENDH(P2)
U_LINE: SCL                     ; stop when current > end
        LD      ENDL(P2)
        CAD     CURL(P2)
        LD      ENDH(P2)
        CAD     CURH(P2)
        CSA
        ANI     0x80
        JNZ     U_MORE
PAD_M_11: GOTO    MAIN
U_MORE: COPY16  LSL,CURL
        CALL    PUTCUR
        PRINT   ':'
        CALL    PSPACE
        CALL    RDCUR
        ST      UOP(P2)
        CALLE   PUTHEX2
        CALL    UCLASS
        CALL    PSPACE
        LD      ULEN(P2)
        XRI     2
        JNZ     U_PAD
        CALL    RDCUR
        ST      UARG(P2)
        CALLE   PUTHEX2
        JMP     U_NAME
U_PAD:  CALL    PSPACE
        CALL    PSPACE
U_NAME: CALL    PSPACE
        CALL    PSPACE
        LD      UNL(P2)
        XPAL    P1
        LD      UNH(P2)
        XPAH    P1
        LDI     4
        ST      T4(P2)
U_NC:   LD      @1(P1)
        ST      T1(P2)
        XRI     ' '
        JZ      U_NE
        LD      T1(P2)
        CALLA   PUTC
        DLD     T4(P2)
        JNZ     U_NC
U_NE:   LD      UKIND(P2)
        JNZ     U_OP
        GOTO    U_END
U_OP:   CALL    PSPACE
        LD      UKIND(P2)
        XRI     1
        JNZ     U_K2
        LD      UARG(P2)        ; immediate
        CALLE   PUTHEX2
        GOTO    U_END
U_K2:   LD      UKIND(P2)
        XRI     2
        JNZ     U_K3
        PRINT   'P'             ; XPAL P1
        LD      UREG(P2)
        CCL
        ADI     '0'
        CALLA   PUTC
        GOTO    U_END
U_K3:   LD      UKIND(P2)
        XRI     5
        JZ      U_K5
        LD      UKIND(P2)       ; 3 : d(Pn)   4 : @d(Pn)
        XRI     4
        JNZ     U_K3B
        PRINT   '@'
U_K3B:  LD      UARG(P2)
        XRI     0x80
        JNZ     U_K3C
        PRINT   'E'
        JMP     U_K3D
U_K3C:  LD      UARG(P2)
        CALLE   PUTHEX2
U_K3D:  PRINT   '('
        PRINT   'P'
        LD      UREG(P2)
        CCL
        ADI     '0'
        CALLA   PUTC
        PRINT   ')'
        JMP     U_END
U_K5:   LD      UARG(P2)        ; relative to the PC : print the target
        XRI     0x80
        JNZ     U_K5B
        PRINT   'E'
        JMP     U_END
U_K5B:  CCL                     ; from = address + 1 (a jump : + 2)
        LD      LSL(P2)
        ADI     1
        ST      VL(P2)
        LD      LSH(P2)
        ADI     0
        ST      VH(P2)
        LD      UOP(P2)
        ANI     0xF0
        XRI     0x90
        JNZ     U_K5C
        CCL
        LD      VL(P2)
        ADI     1
        ST      VL(P2)
        LD      VH(P2)
        ADI     0
        ST      VH(P2)
U_K5C:  CCL                     ; + the displacement, sign extended
        LD      VL(P2)
        ADD     UARG(P2)
        ST      VL(P2)
        LD      VH(P2)
        ADI     0
        ST      VH(P2)
        LD      UARG(P2)
        ANI     0x80
        JZ      U_K5D
        CCL
        LD      VH(P2)
        ADI     0xFF
        ST      VH(P2)
U_K5D:  LD      LSH(P2)         ; the page of the instruction stays
        ANI     0xF0
        ST      T1(P2)
        LD      VH(P2)
        ANI     0x0F
        OR      T1(P2)
        CALLE   PUTHEX2
        LD      VL(P2)
        CALLE   PUTHEX2
U_END:  CALL    PCR
        SCL                     ; the address went round past FFFF: stop
        LD      CURL(P2)
        CAD     LSL(P2)
        LD      CURH(P2)
        CAD     LSH(P2)
        CSA
        ANI     0x80
        JNZ     U_AGN
PAD_M_12: GOTO    MAIN
U_AGN:  GOTO    U_LINE

;-----------------------------------------------------------------
;  UCLASS : the opcode UOP -> ULEN (1 or 2), UKIND (what follows the
;  name), UREG, UNL/UNH (address of the 4 letters of the name)
;  UKIND : 0 nothing  1 byte  2 Pn  3 d(Pn)  4 @d(Pn)  5 address
;-----------------------------------------------------------------
UCLASS: SAVE    R9L,R9H         ; (GOTO uses P3)
        LDI     1
        ST      ULEN(P2)
        LDI     0
        ST      UKIND(P2)
        ST      UREG(P2)
        LD      UOP(P2)
        ANI     0x80
        JNZ     UC_HI
        LDPI    P1,UIMPL        ; no operand : the table of 5 byte records
UC_S:   LD      (P1)
        XRI     0xFF
        JZ      UC_PTR
        LD      (P1)
        XOR     UOP(P2)
        JZ      UC_FND
        LD      @5(P1)
        JMP     UC_S
UC_FND: LD      @1(P1)          ; the name follows the opcode
        XPAL    P1
        ST      UNL(P2)
        XPAL    P1
        XPAH    P1
        ST      UNH(P2)
        REST    R9L,R9H
        XPPC    P3
UC_PTR: LD      UOP(P2)         ; XPAL XPAH XPPC
        ANI     0xFC
        ST      T1(P2)
        XRI     0x30
        JNZ     UC_P2
        LDI     23
        JMP     UC_P9
UC_P2:  LD      T1(P2)
        XRI     0x34
        JNZ     UC_P3
        LDI     24
        JMP     UC_P9
UC_P3:  LD      T1(P2)
        XRI     0x3C
        JZ      UC_P4
        GOTO    UC_BAD
UC_P4:  LDI     25
UC_P9:  ST      T2(P2)
        LD      UOP(P2)
        ANI     3
        ST      UREG(P2)
        LDI     2
        ST      UKIND(P2)
        GOTO    UC_IDX
UC_HI:  LDI     2
        ST      ULEN(P2)
        LD      UOP(P2)
        XRI     0x8F
        JNZ     UC_H1
        LDI     22              ; DLY
        ST      T2(P2)
        LDI     1
        ST      UKIND(P2)
        GOTO    UC_IDX
UC_H1:  LD      UOP(P2)         ; 90..9F : JMP JP JZ JNZ
        ANI     0xF0
        XRI     0x90
        JNZ     UC_H2
        LD      UOP(P2)
        SR
        SR
        ANI     3
        CCL
        ADI     16
        ST      T2(P2)
        JMP     UC_REG
UC_H2:  LD      UOP(P2)
        ANI     0xFC
        XRI     0xA8
        JNZ     UC_H3
        LDI     20              ; ILD
        ST      T2(P2)
        JMP     UC_REG
UC_H3:  LD      UOP(P2)
        ANI     0xFC
        XRI     0xB8
        JNZ     UC_H4
        LDI     21              ; DLD
        ST      T2(P2)
        JMP     UC_REG
UC_H4:  LD      UOP(P2)
        ANI     0xC0
        XRI     0xC0
        JZ      UC_H4B
        JMP     UC_BAD
UC_H4B: LD      UOP(P2)         ; C0..FF : family = bits 5..3
        SR
        SR
        SR
        ANI     7
        ST      T3(P2)
        LD      UOP(P2)
        ANI     4
        JNZ     UC_H5
        LD      T3(P2)
        ST      T2(P2)
        JMP     UC_REG
UC_H5:  LD      UOP(P2)
        ANI     3
        JNZ     UC_AI
        LD      T3(P2)          ; immediate (there is no ST immediate)
        XRI     1
        JZ      UC_BAD
        LD      T3(P2)
        CCL
        ADI     8
        ST      T2(P2)
        LDI     1
        ST      UKIND(P2)
        JMP     UC_IDX
UC_AI:  LD      T3(P2)          ; auto indexed
        ST      T2(P2)
        LD      UOP(P2)
        ANI     3
        ST      UREG(P2)
        LDI     4
        ST      UKIND(P2)
        JMP     UC_IDX
UC_REG: LD      UOP(P2)         ; P0 : address, P1..P3 : displacement
        ANI     3
        ST      UREG(P2)
        JZ      UC_PC
        LDI     3
        ST      UKIND(P2)
        JMP     UC_IDX
UC_PC:  LDI     5
        ST      UKIND(P2)
        JMP     UC_IDX
UC_BAD: LDI     1
        ST      ULEN(P2)
        LDI     0
        ST      UKIND(P2)
        LDI     26
        ST      T2(P2)
UC_IDX: LD      T2(P2)          ; name = UNAMES + 4 * index
        CCL
        ADD     T2(P2)
        ST      T2(P2)
        CCL
        ADD     T2(P2)
        ST      T2(P2)
        CCL
        LDI     L(UNAMES)
        ADD     T2(P2)
        ST      UNL(P2)
        LDI     H(UNAMES)
        ADI     0
        ST      UNH(P2)
        REST    R9L,R9H
        XPPC    P3

UIMPL:  DB      0x00,"HALT"
        DB      0x01,"XAE "
        DB      0x02,"CCL "
        DB      0x03,"SCL "
        DB      0x04,"DINT"
        DB      0x05,"IEN "
        DB      0x06,"CSA "
        DB      0x07,"CAS "
        DB      0x08,"NOP "
        DB      0x19,"SIO "
        DB      0x1C,"SR  "
        DB      0x1D,"SRL "
        DB      0x1E,"RR  "
        DB      0x1F,"RRL "
        DB      0x40,"LDE "
        DB      0x50,"ANE "
        DB      0x58,"ORE "
        DB      0x60,"XRE "
        DB      0x68,"DAE "
        DB      0x70,"ADE "
        DB      0x78,"CAE "
        DB      0xFF
UNAMES: DB      "LD  ","ST  ","AND ","OR  ","XOR ","DAD ","ADD ","CAD "
        DB      "LDI ","??? ","ANI ","ORI ","XRI ","DAI ","ADI ","CAI "
        DB      "JMP ","JP  ","JZ  ","JNZ ","ILD ","DLD ","DLY "
        DB      "XPAL","XPAH","XPPC","??? "

;-----------------------------------------------------------------
;  CMD_HEX : Intel HEX record  :LLAAAATT dd.. CC
;  the line cursor (LCUR) is just after the colon
;-----------------------------------------------------------------
CMD_HEX:
        LDI     0
        ST      SUM(P2)
        ST      HERR(P2)
        CALL    RDBYTE
        ST      HLEN(P2)
        CALL    RDBYTE
        ST      A1H(P2)
        CALL    RDBYTE
        ST      A1L(P2)
        CALL    RDBYTE
        ST      HTYP(P2)
H_LOOP: LD      HLEN(P2)
        JZ      H_SUM
        CALL    RDBYTE
        ST      HDAT(P2)
        LD      HERR(P2)
        JNZ     H_SUM
        LD      A1L(P2)
        XPAL    P1
        LD      A1H(P2)
        XPAH    P1
        LD      HDAT(P2)
        ST      (P1)
        ILD     A1L(P2)
        JNZ     H_N1
        ILD     A1H(P2)
H_N1:   DLD     HLEN(P2)
        JMP     H_LOOP
H_SUM:  CALL    RDBYTE          ; the checksum byte: the total must be 0
        LD      HERR(P2)
        JNZ     H_BAD
        LD      SUM(P2)
        JNZ     H_BAD
        LD      HTYP(P2)
        JZ      H_DONE          ; data record, nothing to say
        XRI     1
        JNZ     H_BAD
        LDPI    P1,TXT_OK       ; end of file record
        CALL    PUTSTR
PAD_M_14:
H_DONE: GOTO    MAIN
PAD_S_6:
H_BAD:  GOTO    SYNTAX

;-----------------------------------------------------------------
;  CMD_P : P start end    punch: the bytes of D as Intel HEX records of
;          16 bytes, then the end record (count 0, type 01).  A HEX
;          file can be loaded, patched with E and saved again.
;-----------------------------------------------------------------
CMD_P:  LD      NARGS(P2)
        XRI     2
        JZ      P_GO
        GOTO    SYNTAX
P_GO:   COPY16  CURL,A1L
        LDI     0
        ST      PHTYP(P2)       ; type 00 = data
P_REC:  SCL                     ; end - current, 16 bits
        LD      A2L(P2)
        CAD     CURL(P2)
        ST      T3(P2)
        LD      A2H(P2)
        CAD     CURH(P2)
        ST      T4(P2)
        CSA                     ; carry: current <= end, there is data
        ANI     0x80
        JNZ     P_DATA
P_EOF:  LDI     0               ; end record: no data, address 0000
        ST      PHCNT(P2)
        ST      CURL(P2)
        ST      CURH(P2)
        ILD     PHTYP(P2)       ; type 01
        JMP     P_HEAD
P_DATA: LDI     16              ; bytes in this record: 16 or fewer
        ST      PHCNT(P2)
        LD      T4(P2)
        JNZ     P_HEAD          ; 256 or more left
        SCL
        LD      T3(P2)
        CAI     15
        CSA
        ANI     0x80
        JNZ     P_HEAD          ; 16 or more left
        ILD     T3(P2)          ; the last record: end - current + 1
        ST      PHCNT(P2)
P_HEAD: LD      CURH(P2)
        ST      PHAH(P2)
        LD      CURL(P2)
        ST      PHAL(P2)
        PRINT   ':'
        LDPI    P1,PBASE+PHCNT
        LDI     4
        ST      T4(P2)
P_HLP:  LD      @1(P1)
        CALLE   PUTSUM
        DLD     T4(P2)
        JNZ     P_HLP
P_BYTE: LD      PHCNT(P2)
        JZ      P_CKS
        CALL    RDCUR
        CALLE   PUTSUM
        DLD     PHCNT(P2)
        JMP     P_BYTE
P_CKS:  LDI     0              ; checksum = two's complement of the sum
        SCL
        CAD     SUM(P2)
        CALLE   PUTSUM          ; it brings SUM back to 0
        CALL    PCR
        LD      PHTYP(P2)
        JNZ     P_MAIN          ; that was the end record (in CMD_M)
        LD      CURL(P2)        ; the address wrapped to 0000 when the
        OR      CURH(P2)        ; end was FFFF: there is no more data
        JNZ     P_AGAIN
        GOTO    P_EOF
P_AGAIN: GOTO   P_REC

;-----------------------------------------------------------------
;  CMD_M : M   back to the boot menu (ROM bank 0).  The write to the
;  bank register resets the CPU; without the register nothing happens.
;-----------------------------------------------------------------
CMD_M:  LDPI    P1,BANKPORT
        LDI     0
        ST      (P1)
P_MAIN: GOTO    MAIN



;=================================================================
;  subroutines
;=================================================================

;-----------------------------------------------------------------
;  RDBYTE : two hex digits of the line -> AC, added to SUM
;  (the line cursor is LCUR; HERR = 1 if a digit is wrong)
;-----------------------------------------------------------------
RDBYTE: SAVE    R6L,R6H
        LD      LCURL(P2)
        XPAL    P1
        LD      LCURH(P2)
        XPAH    P1
        LD      @1(P1)
        CALLA   HEXDIG
        ST      T1(P2)
        ANI     0xF0
        JNZ     RB_BAD
        LDI     4
        ST      T4(P2)
RB_SHL: CCL
        LD      T1(P2)
        ADD     T1(P2)
        ST      T1(P2)
        DLD     T4(P2)
        JNZ     RB_SHL
        LD      @1(P1)
        CALLA   HEXDIG
        ST      T2(P2)
        ANI     0xF0
        JNZ     RB_BAD
        LD      T1(P2)
        OR      T2(P2)
        ST      T1(P2)
        CCL
        ADD     SUM(P2)
        ST      SUM(P2)
        XPAL    P1              ; save the cursor
        ST      LCURL(P2)
        XPAL    P1
        XPAH    P1
        ST      LCURH(P2)
        XPAH    P1
        REST    R6L,R6H
        LD      T1(P2)
        XPPC    P3
RB_BAD: LDI     1
        ST      HERR(P2)
        REST    R6L,R6H
        LDI     0
        XPPC    P3

;-----------------------------------------------------------------
;  RDCUR : AC = the byte at the current address, which then goes up by
;  one.  The address is 16 bits here; a pointer register alone would
;  wrap at the end of its 4 KB page (0FFF -> 0000).
;-----------------------------------------------------------------
RDCUR:  LD      CURL(P2)
        XPAL    P1
        LD      CURH(P2)
        XPAH    P1
        LD      (P1)
        XAE
        ILD     CURL(P2)
        JNZ     RC_END
        ILD     CURH(P2)
RC_END: LDE
        XPPC    P3

;-----------------------------------------------------------------
;  HEXDIG : AC = character -> AC = 0..F, or FF if not a hex digit
;-----------------------------------------------------------------
HEXDIG: ST      TH1(P2)
        CCL
        ADI     0xD0            ; c - '0', carry if c >= '0'
        ST      TH2(P2)
        CSA
        ANI     0x80
        JZ      HD_BAD
        LD      TH2(P2)
        CCL
        ADI     0xF6            ; carry if c - '0' >= 10
        CSA
        ANI     0x80
        JZ      HD_DEC
        LD      TH2(P2)
        CCL
        ADI     0xEF            ; c - 'A'
        ST      TH3(P2)
        CSA
        ANI     0x80
        JZ      HD_BAD          ; between '9' and 'A'
        LD      TH3(P2)
        CCL
        ADI     0xFA            ; carry if c - 'A' >= 6
        CSA
        ANI     0x80
        JNZ     HD_BAD
        LD      TH3(P2)
        CCL
        ADI     10
        XPPC    P3
HD_DEC: LD      TH2(P2)
        XPPC    P3
HD_BAD: LDI     0xFF
        XPPC    P3

;-----------------------------------------------------------------
;  PUTNIB : AC (low nibble) -> one hex digit on the terminal
;-----------------------------------------------------------------
PUTNIB: ST      T1(P2)
        SAVE    R1L,R1H
        LD      T1(P2)
        ANI     0x0F
        ST      T1(P2)
        CCL
        ADI     0xF6            ; carry if >= 10
        CSA
        ANI     0x80
        JZ      PN_DIG
        LD      T1(P2)
        CCL
        ADI     'A'-10
        JMP     PN_OUT
PN_DIG: LD      T1(P2)
        CCL
        ADI     '0'
PN_OUT: CALLA   PUTC
        REST    R1L,R1H
        XPPC    P3

;-----------------------------------------------------------------
;  PUTHEX2 : the byte in E -> two hex digits (call it with CALLE)
;-----------------------------------------------------------------
;  PUTSUM : the byte in E is added to the HEX checksum, then printed
PUTSUM: LDE
        CCL
        ADD     SUM(P2)
        ST      SUM(P2)         ; and on into PUTHEX2 (E is still the byte)
PUTHEX2: LDE                    ; the byte comes in E
        ST      T2(P2)
        SAVE    R2L,R2H
        LD      T2(P2)
        SR
        SR
        SR
        SR
        CALLA   PUTNIB
        LD      T2(P2)
        CALLA   PUTNIB
        REST    R2L,R2H
        XPPC    P3

;-----------------------------------------------------------------
;  PUTCUR : the current address, four hex digits
;-----------------------------------------------------------------
PUTCUR: SAVE    R3L,R3H
        LD      CURH(P2)
        CALLE   PUTHEX2
        LD      CURL(P2)
        CALLE   PUTHEX2
        REST    R3L,R3H
        XPPC    P3

;-----------------------------------------------------------------
;  PUTSTR : P1 points at a string that ends with 0
;-----------------------------------------------------------------
PUTSTR: SAVE    R4L,R4H
PS_LOP: LD      @1(P1)
        JZ      PS_END
        CALLA   PUTC
        JMP     PS_LOP
PS_END: REST    R4L,R4H
        XPPC    P3

;-----------------------------------------------------------------
;  GETLINE : prompt, then a line into LBUF (upper case, ends with 0)
;            BS erases one character, Ctrl-U starts again
;-----------------------------------------------------------------
GETLINE: SAVE   R5L,R5H
GL_NEW: LDI     0
        ST      IDX(P2)
        PRINT   '>'
        CALL    PSPACE
GL_KEY: CALL    GECO            ; (the terminal gets the echo from GECO)
        ST      T1(P2)
        XRI     CR
        JNZ     GL_T1
        LDPI    P1,LBUF         ; end of the line
        LD      IDX(P2)
        XAE
        LDI     0
        ST      EREG(P1)
        PRINT   LF              ; the echo of CR does not move down
        REST    R5L,R5H
        XPPC    P3
GL_T1:  LD      T1(P2)
        XRI     BS
        JNZ     GL_T2
        CALL    PSPACE             ; the echo of BS moved the cursor left
        LD      IDX(P2)
        JZ      GL_KEY          ; at the start: the blank just fills the gap
        DLD     IDX(P2)
        PRINT   BS
        JMP     GL_KEY
GL_T2:  LD      T1(P2)
        XRI     KILL
        JNZ     GL_T3
        CALL    PCR
        JMP     GL_NEW
GL_T3:  LD      T1(P2)
        ANI     0x60
        JZ      GL_KEY          ; other control characters: ignore
        LD      T1(P2)          ; a..z -> A..Z
        CCL
        ADI     0x9F            ; carry if >= 61
        CSA
        ANI     0x80
        JZ      GL_STO
        LD      T1(P2)
        CCL
        ADI     0x85            ; carry if >= 7B
        CSA
        ANI     0x80
        JNZ     GL_STO
        LD      T1(P2)
        CCL
        ADI     0xE0            ; minus 20
        ST      T1(P2)
GL_STO: LD      IDX(P2)
        XRI     LMAX
        JNZ     GL_ADD
        PRINT   BS              ; line full: erase the echo
        CALL    PSPACE
        PRINT   BS
        GOTO    GL_KEY
GL_ADD: LDPI    P1,LBUF
        LD      IDX(P2)
        XAE
        LD      T1(P2)
        ST      EREG(P1)
        ILD     IDX(P2)
        GOTO    GL_KEY

;-----------------------------------------------------------------
;  PARSE : LBUF -> CMD (first non blank character), A1..A3, NARGS
;          PERR = 1 if there is something wrong.
;          For a ':' line only CMD is read and LCUR is left after it.
;-----------------------------------------------------------------
PARSE:  SAVE    R7L,R7H
        LDI     0
        ST      NARGS(P2)
        ST      PERR(P2)
        ST      CMD(P2)
        ST      RN0(P2)
        ST      RN1(P2)
        LDPI    P1,LBUF
PA_SK:  LD      (P1)
        XRI     ' '
        JNZ     PA_CMD
        LD      @1(P1)
        JMP     PA_SK
PA_CMD: LD      @1(P1)
        ST      CMD(P2)
        JNZ     PA_C1
        GOTO    PA_RET              ; empty line
PA_C1:  XRI     ':'
        JNZ     PA_C2
        XPAL    P1              ; HEX record: keep the cursor, no arguments
        ST      LCURL(P2)
        XPAL    P1
        XPAH    P1
        ST      LCURH(P2)
        XPAH    P1
        GOTO    PA_RET
PA_C2:  LD      CMD(P2)         ; R is followed by a register name
        XRI     'R'
        JNZ     PA_SP
PA_RS:  LD      (P1)
        XRI     ' '
        JNZ     PA_RN
        LD      @1(P1)
        JMP     PA_RS
PA_RN:  LD      (P1)
        ST      RN0(P2)
        JZ      PA_SP
        LD      @1(P1)
        LD      (P1)
        JZ      PA_SP
        XRI     ' '
        JZ      PA_SP
        LD      (P1)
        ST      RN1(P2)
        LD      @1(P1)
PA_SP:  LD      (P1)            ; skip blanks before an argument
        XRI     ' '
        JNZ     PA_ARG
        LD      @1(P1)
        JMP     PA_SP
PA_ARG: LD      (P1)
        JNZ     PA_NUM
        JMP     PA_RET              ; end of the line
PA_NUM: LD      NARGS(P2)
        XRI     3
        JNZ     PA_N1
        JMP     PA_ERR          ; more than three arguments
PA_N1:  LDI     0
        ST      VALL(P2)
        ST      VALH(P2)
        ST      NDIG(P2)
PA_DIG: LD      (P1)
        CALLA   HEXDIG
        ST      DIG(P2)
        ANI     0xF0
        JNZ     PA_END
        LDI     4               ; value = value * 16 + digit
        ST      T4(P2)
PA_SHL: CCL
        LD      VALL(P2)
        ADD     VALL(P2)
        ST      VALL(P2)
        LD      VALH(P2)
        ADD     VALH(P2)
        ST      VALH(P2)
        DLD     T4(P2)
        JNZ     PA_SHL
        LD      VALL(P2)
        OR      DIG(P2)
        ST      VALL(P2)
        ILD     NDIG(P2)
        LD      @1(P1)
        JMP     PA_DIG
PA_END: LD      NDIG(P2)        ; the number must have a digit
        JZ      PA_ERR
        LD      (P1)            ; and end with a blank or the end of the line
        JZ      PA_STO
        XRI     ' '
        JNZ     PA_ERR
PA_STO: LD      NARGS(P2)       ; A1L + 2 * NARGS
        CCL
        ADD     NARGS(P2)
        CCL
        ADI     A1L
        XAE
        LD      VALL(P2)
        ST      EREG(P2)
        LDE
        CCL
        ADI     1
        XAE
        LD      VALH(P2)
        ST      EREG(P2)
        ILD     NARGS(P2)
        JMP     PA_SP
PA_ERR: LDI     1
        ST      PERR(P2)
        JMP     PA_RET
PA_RET: REST    R7L,R7H
        XPPC    P3

;-----------------------------------------------------------------
;  texts
;-----------------------------------------------------------------
CMDTAB: DB      'D',H(CMD_D-1),L(CMD_D-1)
        DB      'E',H(CMD_E-1),L(CMD_E-1)
        DB      'F',H(CMD_F-1),L(CMD_F-1)
        DB      'G',H(CMD_G-1),L(CMD_G-1)
        DB      'C',H(CMD_RUN-1),L(CMD_RUN-1)
        DB      'B',H(CMD_B-1),L(CMD_B-1)
        DB      'K',H(CMD_K-1),L(CMD_K-1)
        DB      'R',H(CMD_R-1),L(CMD_R-1)
        DB      'U',H(CMD_U-1),L(CMD_U-1)
        DB      'M',H(CMD_M-1),L(CMD_M-1)
        DB      ':',H(CMD_HEX-1),L(CMD_HEX-1)
        DB      'P',H(CMD_P-1),L(CMD_P-1)
        DB      0

TXT_BANNER:
        DB      "SCMON 2",CR,0
TXT_SYNTAX:
        DB      "?",CR,0
TXT_OK: DB      "OK",CR,0
TXT_BREAK:  DB  "BREAK ",0
TXT_RETURN: DB  "RETURN ",0
TXT_PC:     DB  "PC=",0
TXT_AC:     DB  " AC=",0
TXT_E:      DB  " E=",0
TXT_SR:     DB  " SR=",0
TXT_P1:     DB  CR,"P1=",0
TXT_P2:     DB  " P2=",0

;-----------------------------------------------------------------
;  the register block: copied to RAM (BLKRAM) at reset, because it is
;  code that stores into itself.  Everything is PC relative.
;-----------------------------------------------------------------
BLKROM:
B_PCL:  DB      0               ; +0  P3 value for the jump = address - 1
B_PCH:  DB      0
B_AC:   DB      0               ; +2
B_E:    DB      0
B_SR:   DB      0
B_P1L:  DB      0               ; +5
B_P1H:  DB      0
B_P2L:  DB      0
B_P2H:  DB      0
B_P3L:  DB      0               ; +9  where it stopped
B_P3H:  DB      0
B_RESUME:                       ; put the registers back, then jump
        LD      B_PCL
        XPAL    P3
        LD      B_PCH
        XPAH    P3
        LD      B_P2L
        XPAL    P2
        LD      B_P2H
        XPAH    P2
        LD      B_P1L
        XPAL    P1
        LD      B_P1H
        XPAH    P1
        LD      B_E
        XAE
        LD      B_SR
        CAS
        LD      B_AC
B_VECT: XPPC    P3              ; P3 now holds this address: a 3F in the
                                ; program comes back to the next byte
B_ENTRY:                        ; P3 = address of the 3F, PC = here
        ST      B_AC
        CSA
        ST      B_SR
        LDE
        ST      B_E
        XPAL    P1
        ST      B_P1L
        XPAH    P1
        ST      B_P1H
        XPAL    P2
        ST      B_P2L
        XPAH    P2
        ST      B_P2H
        XPAL    P3
        ST      B_P3L
        XPAH    P3
        ST      B_P3H
        LDPI    P2,PBASE
        LDPI    P3,STOPPED-1
        XPPC    P3
BLKEND:


;-----------------------------------------------------------------
;  PUTC : AC = character -> terminal.  A CR is followed by a LF, so
;  that a terminal that does not add the LF itself (ZOC, minicom ...)
;  starts a new line.  The video terminal drops the LF.
;-----------------------------------------------------------------
PCR:    LDI     CR              ; print CR (and LF), 2 bytes shorter
        JMP     PUTC            ; to call than the PRINT macro
PSPACE: LDI     ' '             ; print a space, falls into PUTC
PUTC:   ST      PCH(P2)
        SAVE    R10L,R10H
        LD      PCH(P2)
        CALLA   PUTRAW
        LD      PCH(P2)
        XRI     CR
        JNZ     PC_END
        LDI     LF
        CALLA   PUTRAW
PC_END: REST    R10L,R10H
        XPPC    P3

;*************************************
;*     GET CHARACTER AND ECHO IT     *
;*     (as in NIBL)                  *
;*************************************

GECO:   LDI     8               ;SET COUNT = 8
        ST      NUM(P2)
        CSA                     ;SET READER RELAY
        ORI     2
        CAS
GETCO1: CSA                     ;WAIT FOR START BIT
        ANI     0x20
        JNZ     GETCO1          ;NOT FOUND
        LDI     87              ; DELAY 1/2 BIT TIME
        DLY     4
        CSA                     ; IS START BIT STILL THERE?
        ANI     0x20
        JNZ     GETCO1          ; NO
        CSA                     ;SEND START BIT
        ANI     0xFD            ; RESET READER RELAY
        ORI     1
        CAS
GETCO2: LDI     133             ; DELAY 1 BIT TIME
        DLY     8
        CSA                     ;GET BIT (SENSED)
        ANI     0x20
        JZ      GETCO3
        LDI     1
        JMP     GETCO4
GETCO3: LDI     0
        JNZ     GETCO4
GETCO4: ST      TEMP(P2)        ;SAVE BIT VALUE (0 OR 1)
        RRL                     ;ROTATE INTO LINK
        XAE
        SRL                     ; SHIFT INTO CHARACTER
        XAE                     ; RETURN CHAR TO E
        CSA                     ;ECHO BIT TO OUTPUT
        ORI     1
        XOR     TEMP(P2)
        CAS
        DLD     NUM(P2)         ;DECREMENT BIT COUNT
        JNZ     GETCO2          ;LOOP UNTIL 0
        CSA                     ;SET STOP BIT
        ANI     0xFE
        CAS
        DLY     8               ; DELAY APPROX. 1 BIT TIME
        LDE                     ; AC HAS INPUT CHARACTER
        ANI     0x7F
        XAE
        LDE
        XPPC    P3              ;RETURN
        JMP     GECO

;*************************************
;*     PRINT CHARACTER  AT  TTY      *
;*     (as in NIBL)                  *
;*************************************

PUTRAW: XAE
        LDI     255              ; DELAY ALMOST
        DLY     23               ; 3  BIT  TIMES
        CSA                      ;SET OUTPUT  BIT  TO  LOGIC  0
        ORI     1                ; FOR START  BIT
        CAS
        LDI     9                ; INITIALIZE BIT COUNT
        ST      TEMP3(P2)
PUTC1:  LDI     138              ; DELAY 1 BIT TIME
        DLY     8
        DLD     TEMP3(P2)        ; DECREMENT BIT COUNT
        JZ      PUTC2
        LDE                      ; PREPARE NEXT BIT
        ANI     1
        ST      TEMP2(P2)
        XAE
        SR
        XAE
        CSA                      ; SET UP OUTPUT BIT
        ORI     1
        XOR     TEMP2(P2)
        CAS                      ; PUT BIT INTO TTY
        JMP     PUTC1
PUTC2:  CSA                      ; SET STOP BIT
        ANI     0xFE
        CAS
        XPPC    P3
        JMP     PUTRAW

        END
