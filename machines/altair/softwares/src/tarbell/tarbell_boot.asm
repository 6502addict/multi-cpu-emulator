;***********************************************************************
; Bootstrap for the Tarbell single density disk interface, to run from
; a ROM (or RAM) at 0FF00h.  It is the loop of the Tarbell PROM
; (Tarbell Floppy Disk Interface manual, page 6-1-1), written for an
; address where it does not overwrite itself : it reads track 0
; sector 1 into 0000h and jumps to the loader at 007Dh.
; ALTMON starts it with its B command.
;***********************************************************************

WAIT	EQU	0FCH		;WAIT port (DRQ or INTRQ of the controller)
SECT	EQU	0FAH		;sector register
DCOM	EQU	0F8H		;command port
DSTAT	EQU	0F8H		;status port
DDATA	EQU	0FBH		;data port

	ORG	0FF00H

BOOT:	IN	WAIT		;WAIT FOR THE RESTORE OF THE RESET
	LXI	H,0		;MEMORY POINTER = 0
	MVI	A,1
	OUT	SECT		;SECTOR 1
	MVI	A,8CH
	OUT	DCOM		;READ SECTOR, WITH HEAD LOAD
RLOOP:	IN	WAIT		;WAIT FOR DRQ OR INTRQ
	ORA	A		;BIT 7 = 1 : A BYTE IS READY
	JP	RDONE		;BIT 7 = 0 : THE COMMAND IS OVER
	IN	DDATA
	MOV	M,A
	INX	H
	JMP	RLOOP
RDONE:	IN	DSTAT		;STATUS OF THE COMMAND
	ORA	A
	JZ	007DH		;NO ERROR : THE LOADER JUMPS TO BOOT
	HLT			;ERROR : STOP, RESET TO TRY AGAIN
	END
