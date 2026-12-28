| Copyright (C) 2026 exxos (www.exxosforum.co.uk)
| Licence: LICENSE.TXT. Private, non-commercial use only; credit must be kept; changed or reused code must be published
| in full under the same licence; nothing may be sold. There is NO WARRANTY of any kind.
| core.S - RDYTEST's test loops. Both leave the bus alone for a moment, so that its lines go up, read the 1772's status straight after it and compare it,
|   over and over with interrupts off. A wrong read takes as long as a right one, so the time they need shows if the reads themselves were cut short.
|   The time is TOS's own 200Hz timer (MFP timer C counts down from 192 every 26.04us), which is only read. One call has to stay under 5ms.
| long lq(void *st, int n, int ref): 68030, from fast RAM with its instruction cache on. A word of ST RAM with all bits set, about 1.2us nothing, the read.
| long lq0(void *st, int n, int ref): 68000. A shift by 10 leaves the bus alone for 24 clocks (3us at 8MHz), then the read.
|   Both make n + 1 reads and return how many of them were not ref (low byte). They add the ticks they took to _tick.
| int rd1(void *st): one read for certain: the last thing on the bus before it is 0000 (an ST-RAM word; for a 68000 the first word of ORI.B #0,D0), and the
|   fault does not show up then, except with a C398739-001A and FF in its buffer. Called by rdytest.c.
	.comm	_tick,4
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
	move.b	0xfffffa23:w,d3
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
	bra.w	9f
	.balign	16
	.globl	_lq0
_lq0:	movem.l	d2-d7/a2-a6,-(sp)
	move.w	52(sp),d4
	move.w	54(sp),d2
	lea	0xffff8604:w,a2
	moveq	#0,d5
	moveq	#0,d6
	moveq	#10,d1
	move.w	sr,d7
	move.w	#0x2700,sr
	move.b	0xfffffa23:w,d3
1:	lsl.l	d1,d0
	move.w	(a2),d0
	eor.b	d2,d0
	neg.b	d0
	addx.l	d6,d5
	dbra	d4,1b
9:	move.b	0xfffffa23:w,d0
	move.w	d7,sr
	sub.b	d0,d3
	bcc.s	1f
	add.b	#192,d3
1:	moveq	#0,d0
	move.b	d3,d0
	add.l	d0,_tick
	move.l	d5,d0
	movem.l	(sp)+,d2-d7/a2-a6
	rts
	.balign	16
	.globl	_rd1
_rd1:	move.l	4(sp),a0
	lea	0xffff8604:w,a1
	tst.w	(a0)
	move.w	(a1),d0
	ori.b	#0,d0
	rts
