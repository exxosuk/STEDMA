| Copyright (C) 2026 exxos (www.exxosforum.co.uk)
| Licence: LICENSE.TXT. Private, non-commercial use only; credit must be kept; changed or reused code must be published
| in full under the same licence; nothing may be sold. There is NO WARRANTY of any kind.
| core.S - RDYTEST's test loop: read a word of ST RAM which has all its bits set, leave the bus alone for about 1.2us, read the 1772's status
|   and compare it, over and over with interrupts off. Both ways through the loop take the same time.
| long lq(void *st, int n, int ref): n + 1 reads, returns how many of them were not ref (low byte). Called by rdytest.c.
	.text
	.balign	16
	.globl	_lq
_lq:	movem.l	d2-d7/a2-a6,-(sp)
	move.l	48(sp),a3
	move.w	52(sp),d4
	move.w	54(sp),d2
	lea	0xffff8604:w,a2
	moveq	#0,d5
	move.w	sr,d7
	move.w	#0x2700,sr
	bra.s	1f
	.balign	16
1:	tst.w	(a3)
	.rept	30
	moveq	#0,d1
	.endr
	move.w	(a2),d0
	cmp.b	d2,d0
	beq.s	2f
	addq.l	#1,d5
	bra.w	3f
2:	tst.l	d5
	bra.w	3f
3:	dbra	d4,1b
	move.w	d7,sr
	move.l	d5,d0
	movem.l	(sp)+,d2-d7/a2-a6
	rts
