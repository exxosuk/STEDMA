| Copyright (C) 2026 exxos (www.exxosforum.co.uk)
| SPDX-License-Identifier: GPL-3.0-or-later
| Free software under the GNU GPL, version 3 or later, with added terms: credit must be kept and changed versions marked.
| See LICENSE and ADDITIONAL-TERMS.txt. There is NO WARRANTY of any kind.
| crt0.S - start-up for STEDMA.PRG: shrinks memory, sets the stack, calls cmain. Also tcall(), the one TOS trap entry,
| and the cache routine. Built by build.sh. Depended on by: stedma.c, floppy.c.
	.text
	.globl	_start, tcall, supcall, dcache_clr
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
	.bss
	.balign	4
	.space	8192
stack_top:
	.space	12292
sstack_top:
	.space	4
