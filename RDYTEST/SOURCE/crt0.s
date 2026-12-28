| Copyright (C) 2026 exxos (www.exxosforum.co.uk)
| Licence: LICENSE.TXT. Private, non-commercial use only; credit must be kept; changed or reused code must be published
| in full under the same licence; nothing may be sold. There is NO WARRANTY of any kind.
| crt0.s - start of RDYTEST: keeps the memory it needs with a stack of 16K and gives the rest back (Mshrink), calls run() in rdytest.c, then ends
|   the program. Also has the two routines which read and set the 68030's cache register.
	.text
	.globl	_start
_start:	move.l	4(sp),a5
	move.l	12(a5),d0
	add.l	20(a5),d0
	add.l	28(a5),d0
	add.l	#0x100,d0
	lea	stackend,sp
	move.l	d0,-(sp)
	move.l	a5,-(sp)
	clr.w	-(sp)
	move.w	#74,-(sp)
	trap	#1
	lea	12(sp),sp
	jsr	_run
	clr.w	-(sp)
	trap	#1
| long getcacr(void), void setcacr(long): 68020-68060 only. setcacr clears both caches of a 68030 first
	.globl	_getcacr,_setcacr
_getcacr: .word	0x4e7a,0x0002
	rts
_setcacr: move.l	4(sp),d0
	or.l	#0x0808,d0
	.word	0x4e7b,0x0002
	rts
	.bss
	.balign	4
	.lcomm	stack,16384
stackend = stack + 16384
