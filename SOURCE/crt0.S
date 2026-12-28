| Copyright (C) 2026 exxos (www.exxosforum.co.uk)
| Licence: LICENSE.TXT. Private, non-commercial use only; credit must be kept; changed or reused code must be published
| in full under the same licence; nothing may be sold. There is NO WARRANTY of any kind.
| crt0.S - start-up for STEDMA.PRG: shrinks memory, sets the stack, calls cmain. Also tcall(), the one TOS trap entry,
| the cache routine, and mchange() (1.5). Built by build.sh. Depended on by: stedma.c, floppy.c.
	.text
	.globl	_start, tcall, supcall, dcache_clr, mchange
_start:
	move.l	4(%sp),%a5
	move.l	12(%a5),%d0
	add.l	20(%a5),%d0
	add.l	28(%a5),%d0
	add.l	#0x100,%d0
	lea	stack_top,%sp
	move.l	%d0,-(%sp)
	move.l	%a5,-(%sp)
	clr.w	-(%sp)
	move.w	#0x4a,-(%sp)
	trap	#1
	lea	12(%sp),%sp
	jsr	cmain
	clr.w	-(%sp)
	trap	#1
| long tcall(long trap, const short *args, long nwords)
tcall:
	movem.l	%d2-%d7/%a2-%a6,-(%sp)
	move.l	%sp,%a5
	move.l	48(%sp),%d0
	move.l	52(%sp),%a0
	move.l	56(%sp),%d1
	add.l	%d1,%d1
	add.l	%d1,%a0
	bra.s	2f
1:	move.w	-(%a0),-(%sp)
	subq.l	#2,%d1
2:	tst.l	%d1
	bne.s	1b
	cmp.l	#1,%d0
	beq.s	3f
	cmp.l	#13,%d0
	beq.s	4f
	trap	#14
	bra.s	5f
3:	trap	#1
	bra.s	5f
4:	trap	#13
5:	move.l	%a5,%sp
	movem.l	(%sp)+,%d2-%d7/%a2-%a6
	rts
| void supcall(void (*f)(void)): runs f in supervisor mode on its own stack. GEMDOS Super(old) writes below the user
| stack pointer it was entered with; code that ran on the user stack in between has live data there (found 22 Dec 2026).
supcall:
	move.l	4(%sp),%a0
	movem.l	%d2-%d7/%a2-%a6,-(%sp)
	move.l	%a0,%a4
	move.l	%sp,%a5
	clr.l	-(%sp)
	move.w	#0x20,-(%sp)
	trap	#1
	move.l	%d0,%d7
	lea	sstack_top,%sp
	movem.l	%d7/%a4-%a5,-(%sp)
	jsr	(%a4)
	movem.l	(%sp)+,%d7/%a4-%a5
	move.l	%d7,-(%sp)
	move.w	#0x20,-(%sp)
	trap	#1
	move.l	%a5,%sp
	movem.l	(%sp)+,%d2-%d7/%a2-%a6
	rts
| void dcache_clr(long cpu): supervisor. 68020/30: clear both caches. 68040/60: push and clear.
dcache_clr:
	move.l	4(%sp),%d0
	cmp.l	#20,%d0
	blt.s	9f
	cmp.l	#40,%d0
	bge.s	8f
	.short	0x4e7a,0x0002
	or.w	#0x0808,%d0
	.short	0x4e7b,0x0002
9:	rts
8:	.short	0xf4f8
	rts
| void mchange(long dev): makes TOS forget what it holds in memory of drive dev (0 = A), so that the next calls read the disk. User mode.
| Atari's documented way: hdv_mediach says "changed" and hdv_rw gives E_CHNG for that drive only, until TOS asks for the drive's data again with
| hdv_bpb. That puts all three vectors back; if it was never asked, they are put back here. Takes them only for one Fopen of a file which is not there.
mchange:
	move.l	4(%sp),%d0
	movem.l	%d2-%d7/%a2-%a6,-(%sp)
	move.w	%d0,mcdev
	add.b	#'A',%d0
	move.b	%d0,mcname
	pea	mcset
	jsr	supcall
	addq.l	#4,%sp
	clr.w	-(%sp)
	pea	mcname
	move.w	#0x3d,-(%sp)
	trap	#1
	addq.l	#8,%sp
	tst.l	%d0
	bmi.s	1f
	move.w	%d0,-(%sp)
	move.w	#0x3e,-(%sp)
	trap	#1
	addq.l	#4,%sp
1:	pea	mcback
	jsr	supcall
	addq.l	#4,%sp
	movem.l	(%sp)+,%d2-%d7/%a2-%a6
	rts
mcset:	move.l	0x472.w,mcobpb
	move.l	0x476.w,mcorw
	move.l	0x47e.w,mcomed
	move.w	#1,mcon
	move.l	#mcbpb,0x472.w
	move.l	#mcrw,0x476.w
	move.l	#mcmed,0x47e.w
	rts
mcback:	tst.w	mcon
	beq.s	1f
	clr.w	mcon
	move.l	mcobpb,0x472.w
	move.l	mcorw,0x476.w
	move.l	mcomed,0x47e.w
1:	rts
mcbpb:	move.w	4(%sp),%d0
	cmp.w	mcdev,%d0
	bne.s	1f
	bsr.s	mcback
1:	move.l	mcobpb,%a0
	jmp	(%a0)
mcmed:	move.w	4(%sp),%d0
	cmp.w	mcdev,%d0
	bne.s	1f
	moveq	#2,%d0
	rts
1:	move.l	mcomed,%a0
	jmp	(%a0)
mcrw:	move.w	14(%sp),%d0
	cmp.w	mcdev,%d0
	bne.s	1f
	moveq	#-14,%d0
	rts
1:	move.l	mcorw,%a0
	jmp	(%a0)
	.balign	4
mcname:	.asciz	"X:\\STEDMA.NIX"
	.balign	4
	.bss
	.balign	4
mcobpb:	.space	4
mcorw:	.space	4
mcomed:	.space	4
mcdev:	.space	2
mcon:	.space	2
	.space	8192
stack_top:
	.space	12292
sstack_top:
	.space	4
