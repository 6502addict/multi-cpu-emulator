* TAVBUG09 V1.0, converted from the DASMx listing of tavbug09.bin
* 4096 bytes, CRC-32 77945CAE
*
PIA1AD  EQU    $EB00
PIA1AC  EQU    $EB01
PIA1BD  EQU    $EB02
PIA1BC  EQU    $EB03
PIA2AD  EQU    $2000
CRTR01  EQU    $2080
CRTR02  EQU    $2081
WDSTR   EQU    $E000
WDSCR   EQU    $E002
WDDR    EQU    $E003
FLOSEL  EQU    $E080

        ORG    $F000
*
*	Disassembled by:
*		DASMx object code disassembler
*		(c) Copyright 1996-1999   Conquest Consultants
*		Version 1.30 (Oct  6 1999)
*
*	File:		tavbug09.bin
*
*	Size:		4096 bytes
*	Checksum:	65C2
*	CRC-32:		77945CAE
*
*	Date:		Thu Dec 20 13:45:27 2012
*
*	CPU:		Motorola 6809 (6809 family)
*
*
*
*
LF000
        LEAX   <$EFC2,PCR               ;($EFC2)
        TFR    X,D
        TFR    A,DP
        STA    <$9D
        LEAU   ,X
        LEAY   <JMPTBL,PCR              ;(JMPTBL)
        STU    ,X++
        LDB    #$15
        PSHS   B
LF014
        TFR    Y,D
        ADDD   ,Y++
        STD    ,X++
        DEC    ,S
        BNE    LF014
        LDB    #$0F
LF020
        LDA    ,Y+
        STA    ,X+
        DECB
        BNE    LF020
        LEAY   >$E000,PCR               ;(WDSTR)
        LDX    #$20FE
        CMPX   ,Y++
        BNE    LF034
        JSR    ,Y                       ;INFO: index jump
LF034
        PULS   B,PC
VRESET
SP008
        LEAS   >$EF52,PCR               ;($EF52)
        BSR    LF000
LF03C
        CLRA
        TFR    A,DP
        SWI
*
CODE01
        FCB    $08
*
        BRA    LF03C
*
JMPTBL
        FDB    $01D8
        FDB    $033A
        FDB    $0338
        FDB    $0336
        FDB    $0312
        FDB    $0332
        FDB    $0045
        FDB    $02CD
        FDB    $FFE3
        FDB    $035D
        FDB    $032C
        FDB    $03C3
        FDB    $0357
        FDB    $03C0
        FDB    $03BD
        FDB    $05E8
        FDB    $FF99
        FDB    $06D1
        FDB    $091B
        FDB    $095E
        FDB    $01AF
JMPTB2
        FCB    $EB
        FCB    $04
        FCB    $00
        FCB    $00
        FCB    $00
        FCB    $00
        FCB    $EB
        FCB    $08
        FCB    $EB
        FCB    $00
        FCB    $00
        FCB    $00
        FCB    $00
        FCB    $00
        FCB    $39
        FCB    $02
        FCB    $2C
        FCB    $02
        FCB    $49
        FCB    $02
        FCB    $63
        FCB    $02
        FCB    $5B
        FCB    $02
        FCB    $0D
        FCB    $02
        FCB    $0B
        FCB    $02
        FCB    $58
        FCB    $02
        FCB    $11
        FCB    $00
        FCB    $5A
        FCB    $02
        FCB    $15
        FCB    $02
        FCB    $FE
        FCB    $02
        FCB    $69
*
SPSWI
        DEC    >$EF90,PCR               ;($EF90)
        LBSR   LF366
        LDU    10,S
        LEAU   -1,U
        TST    <$FB
        BNE    LF0B4
        LBSR   LF95C
        NEGB
LF0A7
        DECB
        BMI    LF0B4
        CMPU   ,Y++
        BNE    LF0A7
        STU    10,S
        LBRA   LF37A
LF0B4
        CLR    <$FB
        PULU   B,A
        CMPB   #$0B
        LBHI   LF375
        STU    10,S
        ASLB
        LEAU   <$F07C,PCR               ;($F07C)
        LDD    B,U
        JMP    D,U                      ;INFO: index jump
*
PROMPT
        FCB    "TAVBUG09 V1.0",$04
*
        STS    <$97
        TST    1,S
        BNE    LF10A
        LDX    <$F6
        LDD    #$3AFF
        STA    3,X
        STB    2,X
        LDD    #$3E3A
        STA    3,X
        STB    1,X
        LDD    #$9F06
        STA    ,X
        STB    1,X
        LDY    #$FDBA
        STY    <$70
        LDY    #$077F
        STY    <$6E
        LDA    #$01
        STA    ,X
        JSR    [>$EFDC,PCR]             ;(RPTR12)	;INFO: index jump
LF10A
        LDX    <$F4
        CLR    4,X
        CLR    5,X
        LDD    #$01A6
        STA    1,X
        LDA    #$82
        STA    ,X
        STB    1,X
        LDB    #$12
        STB    ,X
        CLR    <$7A
        LDA    >PIA1AD
        ANDA   #$60
        LDY    #$FE07
LF12A
        CMPA   ,Y++
        BEQ    LF132
        CMPA   ,Y+
        BRA    LF12A
*
LF132
        LDD    -1,Y
        BNE    LF13A
        DEC    <$7A
        LDD    -7,Y
LF13A
        STD    2,X
        LDA    >$FDE8,PCR               ;($FDE8)
        STA    >$EB02,PCR               ;(PIA1BD)
        LDX    #$EB00
        LDB    >$F30D,PCR               ;($F30D)
        ABX
        LDA    ,X
        CMPA   >$FDE8,PCR               ;($FDE8)
        LBNE   LF305
        LDX    #$EB00
        LDB    >$F30E,PCR               ;($F30E)
        ABX
        LDA    ,X
        CMPA   >$FDE8,PCR               ;($FDE8)
        LBNE   LF305
        CLR    >$EB02,PCR               ;(PIA1BD)
        TST    1,S
        BNE    LF176
        LEAX   >PROMPT,PCR              ;(PROMPT)
        SWI
*
CODE02
        FCB    $03
*
LF176
        SWI
*
CODE44
        FCB    $06
*
LF178
        LBSR   LF95C
        BPL    LF189
        NEGB
        STB    <$FA
LF180
        DECB
        BMI    LF189
        LDA    -16,Y
        STA    [,Y++]
        BRA    LF180
*
LF189
        LDX    10,S
        STX    <$93
        LDA    #$3E
        SWI
*
CODE03
        FCB    $01
*
        LEAU   ,S
        STU    <$95
        CLRA
        CLRB
        STD    <$9B
        STD    <$8F
        STD    <$91
        LDB    #$02
        PSHS   B,A,CC
        LBSR   LF7C6
        LEAX   >LF8C4,PCR               ;(LF8C4)
        CMPA   #$2E
        BEQ    LF206
        LEAX   >$F867,PCR               ;($F867)
        CMPA   #$2F
        BEQ    LF206
LF1B4
        CMPA   #$20
        BLS    LF1CC
        PSHS   A
        INC    -1,U
        CMPA   #$2F
        BEQ    LF20F
        LBSR   LF79C
        BEQ    LF1C7
        DEC    -2,U
LF1C7
        LBSR   LF7C6
        BRA    LF1B4
*
LF1CC
        SUBA   #$0D
        STA    -3,U
        LDX    <$C4
LF1D2
        LDB    ,X+
        BPL    LF1E6
        LDX    <$EC
        INCB
        BEQ    LF1D2
LF1DB
        LDS    <$95
        LEAX   >ERRMSG,PCR              ;(ERRMSG)
        SWI
*
CODE04
        FCB    $02
*
        BRA    LF176
*
LF1E6
        DECB
        CMPB   -1,U
        BCC    LF1EE
LF1EB
        ABX
        BRA    LF1D2
*
LF1EE
        LEAY   -3,U
        LDA    -1,U
        SUBA   #$02
        STA    -2,U
LF1F6
        DECB
        LDA    ,X+
        CMPA   ,-Y
        BNE    LF1EB
        DEC    -2,U
        BNE    LF1F6
        ABX
        LDD    -2,X
        LEAX   D,X
LF206
        TST    -3,U
        LEAS   ,U
        JSR    -2,X                     ;INFO: index jump
        LBRA   LF189
LF20F
        TST    -2,U
        BMI    LF1DB
        LEAX   -82,X
        LDD    <$9B
        BRA    LF206
*
SP020
        FCB    $FE
        FCB    $04,"B",$06,$E8
        FCB    $04,"C",$05,$E5
        FCB    $04,"D",$06,"k"
        FCB    $04,"G",$05,$A4
        FCB    $04,"L",$09,$92
        FCB    $04,"M",$05,$DF
        FCB    $04,"N",$06,$9C
        FCB    $04,"O",$06,$A9
        FCB    $04,"P",$08,$B6
        FCB    $04,"R"
        FCB    $04,"V"
        FCB    $04,"S",$06,$91
        FCB    $04,"T",$06,"u"
        FCB    $04,"V",$09,"l"
        FCB    $04,"W",$06,":"
        FCB    $04,"I",$07,$0E
        FCB    $04,"A",$07,"L"
        FCB    $04,"Q",$09,$C4
        FCB    $04,"U",$09,$CE
        FCB    $04,"X",$0A,"9"
        FCB    $04,"Y",$0B,$1C
        FCB    $04,"Z",$0B,$1E
        FCB    $FF
*
LF270
        LDA    ,X+
        PSHS   B,A
        LDB    #$10
        MUL
        BSR    LF27D
        PULS   A,B
        ANDA   #$0F
LF27D
        ADDA   #$90
        DAA
        ADCA   #$40
        DAA
LF283
        JMP    [>$EFDE,PCR]             ;(RPTR13)	;INFO: index jump
*
        BSR    LF270
        BSR    LF270
        STX    4,S
        LDA    #$20
        BRA    LF2CE
*
        LDA    1,S
        CMPA   #$34
        BHI    LF2D0
        LDY    <$C2
        LDU    A,Y
        STU    4,S
        STX    -2,S
        BEQ    LF2D0
        STX    A,Y
        BRA    LF2D0
*
LF2A6
        BSR    LF30F
LF2A8
        BSR    LF313
        BCC    LF2A6
        TSTA
        BEQ    LF2A8
        CMPA   #$7F
        BEQ    LF2A8
        STA    1,S
        TST    <$8F
        BNE    LF2D0
        CMPA   #$0D
        BNE    LF2C1
        LDA    #$0A
        BSR    LF283
LF2C1
        TST    <$F2
        BNE    LF2D0
        LDA    1,S
        LEAX   <$F2D3,PCR               ;($F2D3)
        CMPA   #$0A
        BEQ    LF2DD
LF2CE
        BSR    LF283
LF2D0
        INC    <$90
        RTI
*
        LSR    <$30
        CMPX   #$FC86
        TST    <$8D
        EORA   A,X
*
        FCB    $0A
LF2DD
        FCB    $8D
*
        ANDA   A,Y
        SUBA   #$81
        LSR    <$26
        EORB   >$8D28
        BSR    LF2EF
        TFR    CC,B
        STB    ,S
        BRA    LF2D0
*
LF2EF
        BSR    LF313
        BCC    LF2F8
        CMPA   #$18
        BNE    LF2F9
LF2F7
        COMB
LF2F8
        RTS
*
LF2F9
        BSR    LF30F
        BSR    LF313
        BCC    LF2F9
        CMPA   #$18
        BEQ    LF2F7
        CLRA
        RTS
*
LF305
        LEAX   >ESP04,PCR               ;(ESP04)
        SWI
*
CODE05
        FCB    $03
*
        BRA    LF305
*
        FCB    $02
        FCB    $02
*
LF30F
        JMP    [>$EFE4,PCR]             ;(RPTR16)	;INFO: index jump
*
LF313
        JSR    [>$EFD8,PCR]             ;(RPTR10)	;INFO: index jump
        ANDA   #$7F
        RTS
*
TXTOP
        FCB    "OP-",$04
*
SPNMI
        BSR    LF366
        TST    <$8F
        BNE    LF358
        TST    <$90
        BMI    LF351
        LEAX   12,S
        CMPX   <$F8
        BCS    LF351
        LEAX   <TXTOP,PCR               ;(TXTOP)
        SWI
*
CODE06
        FCB    $02
*
        ROL    <$8E
        LEAX   >$EF99,PCR               ;($EF99)
        SWI
*
CODE07
        FCB    $05
*
        BSR    LF354
        BCS    LF37C
        ROR    <$8E
        BCS    LF37C
        LDX    <$91
        BEQ    LF37C
        LEAX   -1,X
        STX    <$91
        BEQ    LF37C
        BSR    LF2EF
        BCS    LF37C
LF351
        LBRA   LF8C4
LF354
        LBSR   $F6BC
        RTS
*
LF358
        CLR    <$8F
        LBSR   LF7F4
SPFIRQ
        RTI
*
ERRMSG
        FCB    "ERREUR ",$04
*
LF366
        LDB    >$EF9D,PCR               ;($EF9D)
        TFR    B,DP
        CMPA   3,S
        LBEQ   SP011
        LDS    <$97
LF375
        LEAX   <ERRMSG,PCR              ;(ERRMSG)
        SWI
*
CODE08
        FCB    $03
*
LF37A
        BSR    LF354
LF37C
        LBRA   LF178
SPIRQ
        BSR    LF366
        BRA    LF37A
*
SP010
        TST    <$7A
        BEQ    LF389
        BRA    LF393
*
LF389
        LDU    <$EE
        LDA    ,U
        LSRA
        BCC    LF392
        LDA    1,U
LF392
        RTS
*
LF393
        STS    <$67
        LDS    #$EF67
        LBSR   LFC70
        PSHS   X,B
        LDX    #$2000
        LDA    3,X
        ASLA
        BCC    LF3A9
        LDA    2,X
LF3A9
        PULS   B,X
        LBSR   LFC7F
        LDS    <$67
        RTS
*
SP009
        LDA    #$03
        LDX    <$EE
        STA    ,X
        LDA    #$11
        STA    ,X
        CLR    <$7D
LF3BE
        STS    <$67
        LDS    #$EF67
        LBSR   LFC70
LF3C8
        PSHS   X,B,A,CC
        LDX    #$2000
        LDD    #$00FF
        STA    1,X
        STA    3,X
        STA    2,X
        STB    ,X
        LDD    #$0434
        STA    1,X
        STB    3,X
        LDA    3,X
        LDA    #$01
        STA    ,X
        LDX    <$70
        CLRB
LF3E8
        STB    >CRTR01
        LDA    ,X+
        STA    >CRTR02
        INCB
        CMPB   #$10
        BNE    LF3E8
        LDA    #$20
        LDX    #$1000
LF3FA
        STA    ,X+
        CMPX   #$2000
        BNE    LF3FA
        LDX    #$1000
        STX    <$72
        LDD    #$0050
        STD    <$76
        CLRA
        CLRB
        STD    <$74
        STD    <$6B
        STA    <$6D
        PULS   CC,A,B,X
        LBSR   LFC7F
        LDS    <$67
        RTS
SP011
        RTS
*
SP013
        PSHS   U,B,A,CC
        LDU    <$EE
        BSR    LF444
        TST    <$7D
        BEQ    LF429
        BSR    LF453
LF429
        CMPA   #$10
        BEQ    LF43F
        LDB    <$F0
        CMPA   #$0D
        BNE    LF435
        LDB    <$F1
LF435
        CLRA
        STB    ,S
*
        FCB    $8C
*
LF439
        BSR    LF444
        DEC    ,S
        BPL    LF439
LF43F
        PULS   CC,A,B,U,PC
LF441
        LBSR   LF30F
LF444
        TST    <$7A
        BEQ    LF44A
        BRA    LF477
*
LF44A
        LDB    ,U
        BITB   #$02
        BEQ    LF441
        STA    1,U
        RTS
*
LF453
        TST    <$7C
LF455
        BMI    LF45C
        TST    >PIA1BC
        BMI    LF46F
LF45C
        BPL    LF453
        CLR    <$7C
        STA    >PIA1BD
        LDB    #$36
        STB    >PIA1BC
        LDB    #$3E
        STB    >PIA1BC
        BRA    LF476
*
LF46F
        TST    >PIA1BD
        COM    <$7C
        BRA    LF455
LF476
        RTS
*
LF477
        STS    <$67
        LDS    #$EF67
        LBSR   LFC70
        PSHS   Y,X,B,A,CC
        TST    <$6D
        LBNE   LF5CD
LF489
        CMPA   #$1F
        LBLS   LF51B
        LDX    <$74
        CMPX   <$6E
        BMI    LF497
        BSR    LF4B6
LF497
        PSHS   A
        LDD    <$72
        ADDD   <$74
        ANDA   #$1F
        ORA    #$10
        TFR    D,Y
        PULS   A
        STA    ,Y
        LEAX   1,X
        STX    <$74
LF4AB
        BSR    LF4FF
        PULS   CC,A,B,X,Y
        LBSR   LFC7F
        LDS    <$67
        RTS
*
LF4B6
        PSHS   A
        LDD    <$76
        ADDD   <$72
        ANDA   #$1F
        ORA    #$10
        STD    <$72
        TFR    D,Y
        LDA    #$20
        LDB    <$77
LF4C8
        CMPY   #$1000
        BEQ    LF4D5
LF4CE
        STA    ,-Y
        DECB
        BNE    LF4C8
        BRA    LF4DB
*
LF4D5
        LDY    #$2000
        BRA    LF4CE
*
LF4DB
        LDD    <$74
        SUBD   <$76
        STD    <$74
        TFR    D,X
        LDD    <$72
        ANDA   #$0F
        STD    <$78
        LDA    #$0C
        STA    >CRTR01
        LDB    <$78
        STB    >CRTR02
        INCA
        STA    >CRTR01
        LDB    <$79
        STB    >CRTR02
        PULS   A
        RTS
*
LF4FF
        LDD    <$72
        ANDA   #$0F
        ADDD   <$74
        STD    <$78
        LDA    #$0E
        STA    >CRTR01
        LDB    <$78
        STB    >CRTR02
        INCA
        STA    >CRTR01
        LDB    <$79
        STB    >CRTR02
        RTS
*
LF51B
        LDY    #$FDCA
LF51F
        CMPA   ,Y++
        BEQ    LF52E
        LEAY   1,Y
        CMPY   #$FDE8
        BNE    LF51F
        LBRA   LF4AB
LF52E
        JMP    [-1,Y]                   ;INFO: index jump
*
        LDD    <$74
        ADDD   <$76
        STD    <$74
        CMPD   <$6E
        BMI    LF53F
        LBSR   LF4B6
LF53F
        LBRA   LF4AB
        LDX    <$74
        BEQ    LF54A
        LEAX   -1,X
        STX    <$74
LF54A
        BRA    LF53F
*
        CLRA
        CLRB
LF54E
        ADDD   <$76
        CMPD   <$74
        BMI    LF54E
        BEQ    LF559
        SUBD   <$76
LF559
        STD    <$74
        BRA    LF53F
*
        CLRA
        CLRB
LF55F
        ADDD   <$76
        CMPD   <$74
        BMI    LF55F
        BEQ    LF56A
        SUBD   <$76
LF56A
        TFR    D,X
        STD    <$74
        LDD    <$72
        ADDD   <$74
        ANDA   #$1F
        ORA    #$10
        TFR    D,Y
        LDA    #$20
        LDB    <$77
LF57C
        STA    ,Y+
        CMPY   #$2000
        BNE    LF588
        LDY    #$1000
LF588
        DECB
        BNE    LF57C
        BRA    LF53F
*
        LDD    <$74
        CMPD   <$76
        BMI    LF596
        SUBD   <$76
LF596
        STD    <$74
        BRA    LF53F
*
        LDX    <$74
        CMPX   <$6E
        BMI    LF5A3
        LBSR   LF4B6
LF5A3
        LEAX   1,X
        STX    <$74
        BRA    LF53F
*
        PULS   CC,A,B,X,Y
        LBRA   LF3C8
        CLRA
        CLRB
        STD    <$74
LF5B2
        BRA    LF53F
*
        LDA    #$3C
        LDY    #$2000
        STA    3,Y
        LDX    #$FFFF
LF5BF
        LEAX   -1,X
        BNE    LF5BF
        LDA    #$34
        STA    3,Y
        BRA    LF5B2
*
        COM    <$6D
        BRA    LF5B2
*
LF5CD
        TST    <$6C
        BEQ    LF5D3
        BRA    LF5F5
*
LF5D3
        LDX    #$FDF3
LF5D6
        CMPX   #$FE05
        BEQ    LF5EC
        CMPA   ,X++
        BNE    LF5D6
        LDA    -1,X
        CMPA   #$3D
        BEQ    LF5F1
        STA    >PIA2AD
        CLR    <$6D
        BRA    LF5B2
*
LF5EC
        CLR    <$6D
        LBRA   LF489
LF5F1
        COM    <$6C
        BRA    LF5B2
*
LF5F5
        CMPA   #$1F
        BLS    LF623
        SUBA   #$1F
        TST    <$6B
        BNE    LF60D
        CMPA   #$18
        BHI    LF623
        STA    <$6B
        DECA
        LDB    #$50
        MUL
        STD    <$69
        BRA    LF5B2
*
LF60D
        CMPA   #$50
        BHI    LF623
        DECA
        STA    <$6C
        CLR    <$6B
        LDD    <$69
        ADDD   <$6B
        STD    <$74
        CLR    <$6C
        CLR    <$6D
        LBRA   LF4AB
LF623
        CLR    <$6C
        CLR    <$6D
        CLR    <$6B
        LBRA   LF489
        BSR    LF640
        LDB    #$10
        MUL
        BSR    LF640
        PSHS   B
        ADDA   ,S+
        TFR    A,B
        ADDA   2,S
        STA    2,S
        DEC    3,S
LF63F
        RTS
*
LF640
        SWI
*
CODE09
        FCB    $00
*
        LBSR   LF7AF
        BEQ    LF63F
        PULS   A,X,Y,U,PC
SP015
        SWI
*
CODE10
        FCB    $06
*
        LDB    #$06
LF64D
        SWI
*
CODE11
        FCB    $07
*
        DECB
        BNE    LF64D
        CLRB
LF653
        TFR    B,A
        LBSR   LF27D
        SWI
*
CODE12
        FCB    $07
*
        SWI
        ASR    <$5C
        CMPB   #$10
        BCS    LF653
LF661
        SWI
*
CODE13
        FCB    $06
*
        BCS    LF694
        LEAX   4,S
        SWI
*
        FCB    $05
*
        LDX    4,S
        LDB    #$10
LF66D
        SWI
*
CODE14
        FCB    $04
*
        DECB
        BNE    LF66D
        SWI
*
CODE15
        FCB    $07
*
        LDX    4,S
        LDB    #$10
LF678
        LDA    ,X+
        BMI    LF680
        CMPA   #$20
        BCC    LF682
LF680
        LDA    #$2E
LF682
        SWI
*
CODE16
        FCB    $01
*
        DECB
        BNE    LF678
        CMPX   2,S
        BCC    LF694
        STX    4,S
        LDA    5,S
        ASLA
        BNE    LF661
        BRA    SP015
*
LF694
        SWI
*
CODE17
        FCB    $06
*
        RTS
*
        BSR    $F6BC
        INCA
        BSR    LF6BD
        RTS
*
REGIST
        FCB    "PC",$FF,$13,"A",$00,$0A,"B",$00,$0B,"X",$FF,$0D
        FCB    "Y",$FF,$0F,"U",$FF,$11,"S",$FF,$01,"CC",$00,$09
        FCB    "DP",$00,$0C,$00,"O"
*
LF6BD
        LEAX   16,S
        PSHS   Y,X,A
        LEAY   <REGIST,PCR              ;(REGIST)
LF6C5
        LDD    ,Y+
        TSTA
        BLE    LF6CE
        SWI
*
CODE18
        FCB    $01
*
        BRA    LF6C5
*
LF6CE
        LDA    #$2D
        SWI
*
CODE19
        FCB    $01
*
        LEAX   B,S
        TST    ,S
        BNE    LF6EA
        TST    -1,Y
        BEQ    LF6DF
        SWI
*
CODE20
        FCB    $05
        FCB    $8C
LF6DF
        FCB    $3F
        FCB    $04
*
LF6E1
        LDD    ,Y+
        TSTB
        BNE    LF6C5
        SWI
*
CODE21
        FCB    $06
*
LF6E8
        PULS   A,X,Y,PC
LF6EA
        BSR    LF72C
        BEQ    LF6FE
        CMPA   #$0D
        BEQ    LF710
        LDB    -1,Y
        DECB
        NEGB
        ASLB
LF6F7
        SWI
*
CODE22
        FCB    $07
*
        DECB
        BNE    LF6F7
        BRA    LF6E1
*
LF6FE
        STA    ,S
        LDD    <$9B
        TST    -1,Y
        BNE    LF708
        LDA    ,-X
LF708
        STD    ,X
        LDA    ,S
        CMPA   #$0D
        BNE    LF6E1
LF710
        LEAX   >$EF52,PCR               ;($EF52)
        LDB    #$15
LF716
        PULS   A
        STA    ,X+
        DECB
        BNE    LF716
        LDS    -20,X
        LDB    #$15
LF723
        LDA    ,-X
        PSHS   A
        DECB
        BNE    LF723
        BRA    LF6E8
*
LF72C
        CLRA
*
        FCB    $8C
*
LF72E
        LDA    #$20
        STA    <$8E
        JMP    [>$EFE6,PCR]             ;(RPTR17)	;INFO: index jump
*
SP017
        PSHS   X,B
LF738
        BSR    LF796
        BEQ    LF754
        CMPA   <$8E
        BEQ    LF738
        LDX    <$9E
        CMPA   #$4D
        BEQ    LF75C
        LDX    <$93
        CMPA   #$50
        BEQ    LF75C
        LDX    <$A0
        CMPA   #$57
        BEQ    LF75C
LF752
        PULS   B,X,PC
LF754
        BSR    LF79A
        BEQ    LF754
        BRA    LF764
*
LF75A
        LDX    ,X
LF75C
        STX    <$9B
        TST    <$8E
        BEQ    LF752
        BSR    LF7C6
LF764
        LDX    <$9B
        CMPA   #$2B
        BNE    LF778
        BSR    LF78F
        PSHS   A
        LDD    <$9B
LF770
        LEAX   D,X
        STX    <$9B
        PULS   A
        BRA    LF764
*
LF778
        CMPA   #$2D
        BEQ    LF783
        CMPA   #$40
        BEQ    LF75A
        CLRB
        BRA    LF752
*
LF783
        BSR    LF78F
        PSHS   A
        LDD    <$9B
        NEGA
        NEGB
        SBCA   #$00
        BRA    LF770
*
LF78F
        BSR    LF72E
        BEQ    LF7C5
LF793
        LBRA   LF1DB
LF796
        CLR    <$9B
        CLR    <$9C
LF79A
        BSR    LF7C6
LF79C
        BSR    LF7AF
        BNE    LF7C5
        LDB    #$10
        MUL
        LDA    #$04
LF7A5
        ASLB
        ROL    <$9C
        ROL    <$9B
        DECA
        BNE    LF7A5
        BRA    LF7C3
*
LF7AF
        CMPA   #$30
        BCS    LF7C5
        CMPA   #$39
        BLE    LF7C1
        CMPA   #$41
        BCS    LF7C5
        CMPA   #$46
        BHI    LF7C5
        SUBA   #$07
LF7C1
        ANDA   #$0F
LF7C3
        ORCC   #$04
LF7C5
        RTS
*
LF7C6
        SWI
*
CODE23
        FCB    $00
*
        CMPA   #$18
        BEQ    LF793
        RTS
*
        BSR    LF7D0
        RTI
*
LF7D0
        PULS   X,Y
        PSHS   X
        BNE    LF7EF
        LBSR   LF95C
        LDX    12,S
LF7DB
        DECB
        BMI    LF7F4
        LDA    -16,Y
        CMPX   ,Y++
        BNE    LF7DB
        CMPA   #$3F
        BNE    LF7EA
        STA    <$FB
LF7EA
        INC    <$8F
        LBRA   LF8C2
LF7EF
        LBSR   LF8AD
        STD    12,S
LF7F4
        LBSR   LF95C
        NEG    <$FA
LF7F9
        DECB
        BMI    LF7C5
        LDA    [,Y]
        STA    -16,Y
        LDA    #$3F
        STA    [,Y++]
        BRA    LF7F9
*
        BSR    LF7D0
        PULS   CC,A,B,DP,X,Y,U
        JSR    [,S++]                   ;INFO: index jump
LF80C
        SWI
*
CODE24
        FCB    $0A
*
        BRA    LF80C
*
        LBSR   LF8AD
        STD    <$9E
LF815
        LDX    <$9E
        LBSR   LF270
        LDA    #$2D
        SWI
*
        FCB    $01
*
LF81E
        LBSR   LF72C
        BEQ    LF82D
        CMPA   #$2C
        BNE    LF835
        STX    <$9E
        LEAX   1,X
        BRA    LF81E
*
LF82D
        LDB    <$9C
        BSR    LF878
        CMPA   #$2C
        BEQ    LF81E
LF835
        CMPA   #$27
        BNE    LF845
LF839
        BSR    LF7C6
        CMPA   #$27
        BEQ    LF84B
        TFR    A,B
        BSR    LF878
        BRA    LF839
*
LF845
        CMPA   #$20
        BNE    LF84F
        STX    <$9E
LF84B
        SWI
*
CODE25
        FCB    $07
*
        BRA    LF815
*
LF84F
        CMPA   #$0A
        BNE    LF85B
        LDA    #$0D
        SWI
*
        FCB    $01
*
        STX    <$9E
        BRA    LF865
*
LF85B
        CMPA   #$5E
        BNE    LF869
        LEAX   -2,X
        STX    <$9E
LF863
        SWI
*
CODE26
        FCB    $06
*
LF865
        BSR    LF86E
        BRA    LF815
*
LF869
        CMPA   #$2F
        BEQ    LF863
        RTS
*
LF86E
        LDX    <$9E
        PSHS   X
        LEAX   ,S
        SWI
*
CODE27
        FCB    $05
*
        PULS   X,PC
LF878
        LDX    <$9E
        STB    ,X+
        CMPB   -1,X
        BNE    LF883
        STX    <$9E
        RTS
*
LF883
        PSHS   A
        LDA    #$3F
        SWI
*
CODE28
        FCB    $01
*
        PULS   A,PC
        BSR    LF8AD
        STD    <$A0
        RTS
*
        BSR    LF8AD
        ANDB   #$F0
        TFR    D,Y
        LEAX   15,Y
        BCS    LF89E
        BSR    LF8AD
        LEAX   D,Y
LF89E
        PSHS   Y,X
        CMPD   2,S
        BLS    LF8A7
        STD    ,S
LF8A7
        JSR    [>$EFE2,PCR]             ;(RPTR15)	;INFO: index jump
        PULS   Y,U,PC
LF8AD
        LBSR   LF72E
        BNE    LF8BB
        CMPA   #$2F
        BHI    LF8BB
        CMPA   #$0E
        LDD    <$9B
        RTS
*
LF8BB
        LBRA   LF1DB
        BSR    LF8AD
        STD    <$91
LF8C2
        LEAS   2,S
LF8C4
        LDU    [10,S]
        STU    <$99
        LDU    <$F4
        LDD    #$000D
        STD    4,U
        RTI
*
        BSR    LF8AD
        STD    <$F0
        RTS
*
        BEQ    LF8DD
        BSR    LF8AD
        STD    <$F8
        RTS
*
LF8DD
        LEAX   14,S
        STX    <$F8
        RTS
*
        BSR    LF8AD
        TFR    D,X
        BSR    LF8AD
        LEAX   1,X
        PSHS   Y,X
        SUBD   ,S
        STD    ,S
        LEAX   1,S
        SEX
        CMPA   ,S
        BNE    LF8F9
        SWI
*
CODE29
        FCB    $04
*
LF8F9
        LDU    ,S
        LEAU   -1,U
        STU    ,X
        SWI
*
CODE30
        FCB    $05
*
        SWI
*
CODE31
        FCB    $06
*
        PULS   A,B,X,PC
        BEQ    LF92A
        LBSR   LF72E
        BEQ    LF938
        CMPA   #$2D
        BNE    LF94F
*
CODE32
        FCB    $17
*
        LDU    >$1B27
        COM    <$0F
*
        FCB    $FA
*
LF917
        RTS
*
        BSR    LF95A
LF91A
        DECB
        BMI    LF94F
        CMPX   ,Y++
        BNE    LF91A
LF921
        LDX    ,Y++
        STX    -4,Y
        DECB
        BPL    LF921
        DEC    <$FA
LF92A
        BSR    LF95A
        BEQ    LF917
LF92E
        LEAX   ,Y++
        SWI
*
CODE33
        FCB    $05
*
        DECB
        BNE    LF92E
        SWI
*
CODE34
        FCB    $06
*
        RTS
*
LF938
        BSR    LF95A
        CMPB   #$08
        BEQ    LF94F
        LDA    ,X
        STB    ,X
        CMPB   ,X
        BNE    LF94F
        STA    ,X
LF948
        DECB
        BMI    LF952
        CMPX   ,Y++
        BNE    LF948
LF94F
        LBRA   LF1DB
LF952
        STX    ,Y
        CLR    -15,Y
        INC    <$FA
        BRA    LF92A
*
LF95A
        LDX    <$9B
LF95C
        LEAY   >$EFB2,PCR               ;($EFB2)
        LDB    <$FA
        RTS
*
        LBSR   LF8AD
        TFR    D,Y
        LEAX   15,Y
        BCS    LF971
        LBSR   LF8AD
        LEAX   D,Y
LF971
        PSHS   Y,X
        CMPD   2,S
        BLS    LF97A
        STD    ,S
LF97A
        BSR    LF98F
        JSR    [>$EFE8,PCR]             ;(RPTR18)	;INFO: index jump
        PULS   Y,U,PC
SP018
        SWI
*
CODE35
        FCB    $06
*
        LDX    4,S
LF986
        CMPX   2,S
        BHI    LF98E
        STA    ,X+
        BRA    LF986
LF98E
        RTS
*
LF98F
        BSR    LF99B
        LDB    #$10
        MUL
        BSR    LF99B
        PSHS   B
        ADDA   ,S+
LF99A
        RTS
*
LF99B
        SWI
*
CODE36
        FCB    $00
*
        LBSR   LF7AF
        BEQ    LF99A
        LBRA   LF1DB
        LBSR   LF8AD
        TFR    D,Y
        LEAX   15,Y
        BCS    LF9B3
        LBSR   LF8AD
        LEAX   D,Y
LF9B3
        PSHS   Y,X
        CMPD   2,S
        BLS    LF9BC
        STD    ,S
LF9BC
        LBSR   LF8AD
        PSHS   B,A
        JSR    [>$EFEA,PCR]             ;(RPTR19)	;INFO: index jump
        PULS   A,B,Y,U,PC
SP019
        SWI
*
CODE37
        FCB    $06
*
        LDY    2,S
        LDX    6,S
LF9CE
        CMPX   4,S
        BHI    LF9D8
        LDA    ,X+
        STA    ,Y+
        BRA    LF9CE
LF9D8
        RTS
*
LF9D9
        LDA    #$05
        LDB    >PIA1AD
        NOP
LF9DF
        INCA
        LDB    >PIA1AC
        BPL    LF9DF
        EORB   #$02
        STB    >PIA1AC
        RTS
*
LF9EB
        PSHS   B
        LDA    #$FF
        STA    >$EF8D
        LDD    #$0000
        STD    >$EF8A
        CLR    >$EF89
        BRN    LF9FD
LF9FD
        BSR    LF9D9
        TST    <$00
XFA01
        TST    >XFA01
        STA    >$EF88
        BSR    LF9D9
        CMPA   #$1F
        BGE    XFA01
LFA0D
        STA    >$EF88
        BSR    LF9D9
        TFR    A,B
        ADDB   >$EF88
        CMPB   #$2F
        BLE    LFA0D
        BRA    LFA1D
*
LFA1D
        LDB    >PIA1AD
        ADDA   #$05
        BRA    LFA37
*
LFA24
        LDA    #$00
        JMP    >LFA29
*
LFA29
        STA    >$EF8A
        LDB    #$00
        STB    >$EF8B
        STB    >$EF89
LFA34
        LDA    #$0A
LFA36
        INCA
LFA37
        LDB    >PIA1AC
        BPL    LFA36
        LDB    >PIA1AD
        TST    <$00
        NOP
        CMPA   #$39
        BLT    LFA4B
        INC    >$EF8B
        BRA    LFA50
*
LFA4B
        DEC    >$EF8B
        BRA    LFA50
*
LFA50
        LDB    >$EF89
        ADDA   >$EF8A
        STA    >$EF8A
        ADCB   #$00
        STB    >$EF89
        BNE    LFA63
        NOP
        BRA    LFA67
*
LFA63
        CMPA   #$17
        BGE    LFA71
LFA67
        LDB    #$06
LFA69
        DECB
        BPL    LFA69
        JMP    >LFA6F
LFA6F
        BRA    LFA34
*
LFA71
        ASL    >$EF8B
        ROR    >$EF8D
        BCC    LFA82
        CMPA   #$67
        BLT    LFA24
        LDA    #$24
        JMP    >LFA29
*
LFA82
        LDA    >$EF8D
        ADDA   >$EF87
        STA    >$EF87
        LDA    >$EF8D
        PULS   B
        RTS
*
LFA91
        LDB    #$0F
LFA93
        JSR    >LFAC0
        LDA    #$1D
LFA98
        DECA
        BPL    LFA98
        JMP    >LFA9E
*
LFA9E
        DECB
        BNE    LFA93
        JSR    >LFAC0
        RTS
*
LFAA5
        LDB    #$07
LFAA7
        JSR    >LFAC0
        LDA    #$43
LFAAC
        DECA
        BPL    LFAAC
        BRA    LFAB1
*
LFAB1
        DECB
        BNE    LFAA7
        JSR    >LFAC0
        LDA    #$23
LFAB9
        DECA
        BPL    LFAB9
        JMP    >LFABF
LFABF
        RTS
*
LFAC0
        LDA    #$80
        EORA   >PIA1AD
        STA    >PIA1AD
        RTS
*
LFAC9
        STA    >$EF8D
        BSR    LFAA5
        LDA    #$09
        STA    >$EF8C
XFAD3
        TST    >XFAD3
LFAD6
        LDA    #$16
LFAD8
        DECA
        BPL    LFAD8
        NOP
        ORCC   #$01
        ROR    >$EF8D
        BCS    LFAE8
        JSR    >LFAA5
        BRA    LFAED
*
LFAE8
        JSR    >LFA91
        BRA    LFAED
*
LFAED
        DEC    >$EF8C
        BPL    LFAD6
        RTS
*
        LBSR   LF8AD
        TFR    D,Y
        LEAX   15,Y
        BCS    LFB01
        LBSR   LF8AD
        LEAX   D,Y
LFB01
        PSHS   Y,X
        CMPD   2,S
        BLS    LFB0A
        STD    ,S
LFB0A
        LDX    ,S
        STX    >$EF80,PCR               ;(XEF80)
        LDX    2,S
        STX    >$EF7E,PCR               ;(XEF7E)
        PULS   X,Y
        LDX    #$0348
LFB1B
        LDA    #$FF
        LDB    #$13
LFB1F
        DECB
        BPL    LFB1F
        NOP
        NOP
        JSR    >LFAC9
        LEAX   -1,X
        BNE    LFB1B
        PSHS   PC,U,Y,X,DP,B,A
        LEAS   11,S
LFB2F
        LDD    >$EF80
        SUBD   >$EF7E
        TSTA
        BEQ    LFB3C
        LDB    #$FF
        BRA    LFB3F
*
LFB3C
        LBRA   LFB3F
LFB3F
        LDA    #$42
        PSHS   B
        LDB    #$09
LFB45
        DECB
        BPL    LFB45
        NOP
        NOP
        JSR    >LFAC9
        TFR    S,X
        LDA    ,X+
        BRA    LFB53
*
LFB53
        LDB    #$13
LFB55
        DECB
        BPL    LFB55
        JSR    >LFAC9
        LDB    #$11
LFB5D
        DECB
        BPL    LFB5D
        PULS   A
        INCA
        STA    >$EF83
        LDX    #$EF7E
LFB69
        LDA    ,X+
        NOP
        NOP
        JSR    >LFAC9
        LDB    #$12
LFB72
        DECB
        BPL    LFB72
        NOP
        CMPX   #$EF80
        BNE    LFB69
        BRA    LFB7D
*
LFB7D
        LDX    >$EF7E
LFB80
        LDA    ,X+
        BRA    LFB84
*
LFB84
        JSR    >LFAC9
        LDB    #$12
LFB89
        DECB
        BPL    LFB89
        NOP
        DEC    >$EF83
        BEQ    LFB94
        BRA    LFB80
*
LFB94
        LDY    #$0019
LFB98
        LDA    #$FF
        NOP
        JSR    >LFAC9
        LDB    #$13
LFBA0
        DECB
        BPL    LFBA0
        NOP
        LEAY   -1,Y
        BNE    LFB98
        STX    >$EF7E
        LEAX   -1,X
        CMPX   >$EF80
        LBNE   LFB2F
        LDA    #$47
        JMP    >LFAC9
*
        CLR    <$84
        DEC    <$84
        BRA    LFBC1
*
        CLR    <$84
LFBC1
        LBSR   LF8AD
        STD    <$85
LFBC6
        JSR    >LF9EB
        CMPA   #$42
        BEQ    LFBD2
        CMPA   #$47
        BNE    LFBC6
        RTS
*
LFBD2
        JSR    >LF9EB
        TFR    A,B
        INCB
        JSR    >LF9EB
        STA    <$7E
        JSR    >LF9EB
        STA    <$7F
        PSHS   B
        LDD    <$85
        ADDD   <$7E
        STD    <$7E
        PULS   B
        LDX    <$7E
LFBEE
        JSR    >LF9EB
        TST    >$EF84
        BNE    LFBFD
        STA    ,X+
LFBF8
        DECB
        BNE    LFBEE
        BRA    LFBC6
*
LFBFD
        CMPA   ,X+
        BEQ    LFBF8
        STA    <$82
        LEAY   -1,X
        LEAX   >ADRMEM,PCR              ;(ADRMEM)
        SWI
*
CODE38
        FCB    $03
*
        STY    <$83
        LEAX   >$EF83,PCR               ;(XEF83)
        SWI
*
CODE39
        FCB    $05
*
        LEAX   ,Y
        SWI
*
CODE40
        FCB    $04
*
        LEAX   >$EF82,PCR               ;($EF82)
        SWI
        LSR    <$3F
        ROR    <$39
        TST    <$7D
        BNE    LFC2C
        DEC    <$7D
        LDA    #$FF
        STA    <$7C
        RTS
*
LFC2C
        CLR    <$7D
        RTS
*
LFC2F
        SWI
*
CODE41
        FCB    $00
*
        CMPA   #$2F
        BLS    LFC2F
        CMPA   #$33
        BGT    LFC2F
        SWI
*
CODE42
        FCB    $06
*
        SUBA   #$30
        ANDA   #$03
        LDB    >PIA1AD
        ANDB   #$FC
        PSHS   B
        ADDA   ,S+
        STA    >PIA1AD
        RTS
*
        BSR    LFC70
        LDA    ,Y
        BRA    LFC7F
*
        BSR    LFC70
        STA    ,Y
        BRA    LFC7F
*
        BSR    LFC70
        LDB    ,Y
        BRA    LFC7F
*
        BSR    LFC70
        STB    ,Y
        BRA    LFC7F
*
        BSR    LFC70
        LDD    ,Y
        BRA    LFC7F
*
        BSR    LFC70
        STD    ,Y
        BRA    LFC7F
*
LFC70
        PSHS   B,CC
        LDB    >PIA1AD
        STB    <$7B
        ANDB   #$FC
        STB    >PIA1AD
        PULS   CC,B
        RTS
*
LFC7F
        PSHS   B,CC
        LDB    <$7B
        STB    >PIA1AD
        PULS   CC,B
        RTS
*
        BSR    LFC70
        JSR    ,Y                       ;INFO: index jump
        BRA    LFC7F
*
        BSR    LFC70
LFC91
        LDA    >$8008
        ASRA
        BCC    LFC91
        LDA    >$8009
        ANDA   #$7F
        BRA    LFC7F
*
        NOP
        NOP
*****************************************
* Chargement Boot sect
*****************************************
        LDB    #$FE
        STB    >FLOSEL
        LDX    #$0000
LFCA8
        LEAX   -1,X
        BNE    LFCA8
        LDB    #$0C
        STB    >WDSTR
        BSR    LFD01
        LDX    #$FFFF
LFCB6
        LEAX   -1,X
        LBEQ   LFD64
        BSR    LFD01
        LDB    >WDSTR
        BITB   #$01
        BNE    LFCB6
        LDA    #$01
        STA    >WDSCR
        BSR    LFD01
        LDB    #$8C
        STB    >WDSTR
        BSR    LFD01
        LDX    #$C100
LFCD6
        BITB   #$02
        BEQ    LFCDF
        LDA    >WDDR
        STA    ,X+
LFCDF
        LDB    >WDSTR
        BITB   #$01
        BNE    LFCD6
        ANDB   #$1C
        BNE    LFD64
        CLRA
        TFR    A,DP
        LDD    >$C1F5
        CMPD   >XFDEF
        BEQ    LFCFE
        LDX    #$0000
        CLRA
LFCFA
        STA    ,X+
        BRA    LFCFA
LFCFE
        JMP    >$C100
*
LFD01
        BSR    LFD03
LFD03
        RTS
*
        NOP
        NOP
        NOP
        PSHS   U,DP
        LDA    #$EF
        TFR    A,DP
LFD0D
        LBSR   SP010
        BCC    LFD0D
        ANDA   #$7F
        TST    <$F2
        PULS   DP,U
        BEQ    LFD1B
        RTS
*
LFD1B
        PSHS   DP,B
        LDB    #$EF
        TFR    B,DP
        LBSR   SP013
        PULS   B,DP
        RTS
*
        PSHS   U,DP,A
        LDA    #$EF
        TFR    A,DP
        LBSR   SP010
        TFR    CC,A
        ANDA   #$01
        PULS   A,DP,U
        RTS
*
        PSHS   X,B
        LDX    #$0040
LFD3C
        LEAX   -1,X
        BNE    LFD3C
        LBSR   LFAC9
        PULS   B,X
        RTS
*
        LBSR   LF9EB
        ANDA   #$7F
        RTS
*
        PSHS   X,B,A
        LDX    #$03FF
LFD51
        LDA    #$00
        LDB    #$13
LFD55
        DECB
        BPL    LFD55
        NOP
        NOP
        JSR    >LFAC9
        LEAX   -1,X
        BNE    LFD51
        PULS   A,B,X
        RTS
*
LFD64
        LDX    #$FD6A
        SWI
*
CODE43
        FCB    $03
*
        RTS
*
ERRDOS
        FCB    "ERREUR DE CHARGEMENT DOS",$0A,$0D,$04
*
        CLRA
        TFR    A,DP
        JMP    >$CD03
*
        PSHS   X
        LDX    #$FDBA
        CMPX   <$70
        BEQ    LFD9B
        STX    <$70
        LDX    #$077F
        BRA    LFDA3
*
LFD9B
        LDX    #$FDAA
        STX    <$70
        LDX    #$063F
LFDA3
        STX    <$6E
        LBSR   LF3BE
        PULS   X,PC
        CLR    >$5064
        ASL    <$17
        BRA    LFDC5
*
        FCB    $15
*
        NEG    <$0C
        NEGA
        INC    <$00
        NEG    <$00
        NEG    <$7F
        NEGB
        LSR    8,X
*
        FCB    $1B
        FCB    $05
        FCB    $18
*
        DAA
        NEG    <$0A
*
        FCB    $60
LFDC5
        FCB    $08
*
        NEG    <$00
        NEG    <$00
        TST    <$F5
        INCA
        DEC    <$F5
        LEAY   8,X
        BITB   >$4218
        BITB   >$5D09
        BITB   >$9A0B
        BITB   >$8D0C
        BITB   >$A91C
        BITB   >$AE07
        BITB   >$B41B
        BITB   >$C955
        LBHS   $6545
        BLS    LFE67
XFDEF
        NEGB
        RORB
*
ESP04
        FCB    " ",$04
NOMBRE
        FCB    "0",$01,"1",$03,"2",$05,"3",$07,"4",$09,"5",$0B
        FCB    "6",$0D,"7",$0F,"==",$05,"e",$00,$01,$1B," ",$00
*
        FCB     $67,$40         ; ASR 0,U, 5 bit offset form of the original ROM
        NEG    <$19
        FCB     $60,$00         ; NEG 0,X, 5 bit offset form of the original ROM
*
        FCB    $00
ADRMEM
        FCB    "ADR  ME K7",$0A,$0D,$04
*
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF
*
        FCB    $FF
        FCB    $FF
LFE67
        FCB    $FF
*
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        LDX    #$3000
        LDA    >PIA1AD
        NOP
        STA    >PIA1AD
        BITA   #$01
        BEQ    LFE94
        STX    >$EB0E
        JMP    >$C700
*
LFE94
        LDX    #$1000
        STX    >$EB0E
        RTI
XFE9B
        JMP    [>$EFC6,PCR]             ;(RPTR1)	;INFO: index jump
        JMP    [>$EFC8,PCR]             ;(RPTSW3)	;INFO: index jump
VSWI3
        JMP    [>$EFCA,PCR]             ;(RPTSW2)	;INFO: index jump
VSWI2
        JMP    [>$EFCC,PCR]             ;(RPTFIR)	;INFO: index jump
VIRQ
        JMP    [>$EFCE,PCR]             ;(RPTIRQ)	;INFO: index jump
VSWI
        JMP    [>$EFD0,PCR]             ;(RPTSWI)	;INFO: index jump
VNMI
        JMP    [>$EFD2,PCR]             ;(RPTNMI)	;INFO: index jump
*
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FF,$FF,$FF,$FF,$FF,$FF,$FF
        FCB    $FF,$FE,$9B
*
swi3
        FDB    $FE9F
SWI2
        FDB    VSWI3
FIRQ
        FDB    VSWI2
IRQ
        FDB    VIRQ
SWI
        FDB    VSWI
NMI
        FDB    VNMI
RESET
        FDB    VRESET


        END    VRESET
