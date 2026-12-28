/* Copyright (C) 2026 exxos (www.exxosforum.co.uk)
 * Licence: LICENSE.TXT. Private, non-commercial use only; credit must be kept; changed or reused code must be published
 * in full under the same licence; nothing may be sold. There is NO WARRANTY of any kind. */
/* rdytest.c - RDYTEST.TOS 1.4 (28 Dec 2026): counts bad reads of the floppy chip in an ST or STE, right after the data bus has been quiet with all its
 *   lines high. Runs on a stock machine with its 68000 and with a 68030 accelerator.
 * What it does: reads the 1772's status over and over. PASS on green when none of 80,000 reads was wrong or cut short, FAIL on red when some were, and
 *   one sign for each go. Keys 1 to 4 count 40 goes (3.2 million reads) for one row of a table each, so one photo shows them together.
 * New in 1.4: the right answer is now taken only from reads with bit 0 clear. That bit is "busy", which is always 0 here, and a bad read gives FF. 1.3 took
 *   the value it saw most, and with a C398739-001A DMA chip that was a bad read, so its percentages were wrong. The right answer is shown behind the TOS version.
 *   One more test: FF in the buffer and all lines low just before the read, so that the top half goes up at once. Any bad read there is a FAIL as well.
 * 1.3: works with a 68000 as well. Shows the CPU, the TOS version and how long one read takes with 00 and with FF in the DMA chip's buffer.
 *   With the fault the reads with 00 are cut short, even if the right byte happens to come through (68000 at 8MHz: 8.0 instead of 8.5us each).
 * 1.2: the top half of such a read comes out of the DMA chip's own 32 byte buffer, so it holds what the last disk access left there. The first go is
 *   made with that ("as loaded"). After that the program fills the buffer itself, with 00 for the test and with FF to compare.
 * Triggered by: run by hand, any key but 1 to 4 ends it. Reads: the 1772's status, TOS's 200Hz timer (MFP timer C), its own RAM. Writes: one "force
 *   interrupt" command to the 1772 before each go, the DMA chip's address, mode and sector count (it takes 32 bytes from this program's RAM and sends
 *   them nowhere), the screen, colour 0 (put back at the end). The drives are deselected and no disk is touched. While it tests, interrupts are off
 *   and TOS's own floppy routine is locked out ($43E, put back).
 * Needs: a 68000 or 68010, or a 68030 with fast RAM and TOS 2.06 or later or EmuTOS. An accelerator which copes with the fault always gets PASS. Every
 *   line on the screen fits in 39 characters. Built by build.sh with crt0.s and core.S. */
#include <osbind.h>
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned long u32;
#define B(a) (*(volatile u8 *)(long)(a))
#define W(a) (*(volatile u16 *)(long)(a))
#define L(a) (*(volatile u32 *)(long)(a))
extern long lq(void *, int, int), lq0(void *, int, int), getcacr(void); extern int rd1(void *); extern void setcacr(long); extern u32 tick;
#define GO 8                        /* times 10,000 reads for one sign */
#define COLS 38
#define ROWS 1
#define RUN 40                      /* goes in one counted row */
static u8 *st; static u16 oldlock; static long oldcacr; static int ref, top, cpu, t00, tff, good = -1, lowbad;
static void at(int r, int c) { Cconout(27); Cconout('Y'); Cconout(32 + r); Cconout(32 + c); }
static void num(u32 v, int w) { char b[14]; int i = 13; b[i] = 0; do { b[--i] = '0' + (char)(v % 10); v /= 10; } while (v); while (13 - i < w) b[--i] = ' '; Cconws(b + i); }
static void dly(int n) { u8 v; while (n--) { v = B(0xfffffa23); while (B(0xfffffa23) == v) ; } }
static void lock(void) { oldlock = W(0x43e); W(0x43e) = 1; if (cpu == 30) { oldcacr = getcacr(); setcacr(0); } }
static void unlock(void) { if (cpu == 30) setcacr(oldcacr); W(0x43e) = oldlock; }
/* fills the DMA chip's buffer with v: address set, write direction, sector count 1, so it fetches 32 bytes. Then count 0 and back to reading */
static void fill(int v) { int i; u32 a = (u32)st + 64; for (i = 0; i < 64; i++) st[64 + i] = (u8)v;
    W(0xffff8606) = 0x90; dly(1); W(0xffff8606) = 0x190; dly(1); B(0xffff860d) = (u8)a; B(0xffff860b) = (u8)(a >> 8); B(0xffff8609) = (u8)(a >> 16);
    W(0xffff8604) = 1; dly(4); W(0xffff8604) = 0; dly(1); W(0xffff8606) = 0x90; dly(1); W(0xffff8606) = 0x80; dly(1); }
/* drives off, a "force interrupt", the buffer filled if v is not -1, then the status (ref) and the top half (top) as they are when read straight
 * behind an ST-RAM word of 0. That goes wrong with a C398739-001A and FF in the buffer, so only values with bit 0 (busy) clear count as an answer; ref = 256
 * if there was none, then every read counts as wrong. After the first FF go the 00 goes are compared with what FF gave, to be certain */
static void prep(int v) { int i, h[256], g[256], b = 0, t = 0; u16 sr, w; __asm__ volatile ("move.w %%sr,%0\n\tori.w #0x700,%%sr" : "=d"(sr)); B(0xffff8800) = 14; i = B(0xffff8800); B(0xffff8802) = (i & 0xf8) | 7; __asm__ volatile ("move.w %0,%%sr" : : "d"(sr));
    W(0xffff8606) = 0x80; dly(4); W(0xffff8604) = 0xd0; dly(8); if (v != -1) fill(v); for (i = 0; i < 256; i++) h[i] = g[i] = 0; W(st) = 0; for (i = 0; i < 200; i++) { dly(1); w = (u16)rd1(st); h[w & 255]++; g[w >> 8]++; }
    for (i = 0; i < 256; i++) { if (!(i & 1) && h[i] > h[b]) b = i; if (g[i] > g[t]) t = i; } ref = h[b] ? b : 256; top = t; lowbad = 200 - h[b]; }
/* the whole supervisor part in functions of their own: Super() must not come between a call and gcc's late clean-up of its arguments */
static void __attribute__((noinline)) sprep(int v) { lock(); prep(v); unlock(); }
/* 10,000 reads in pieces that take less than 5ms, so that timer C can be used as a clock */
static u32 __attribute__((noinline)) sgo(void) { u32 e = 0; int i; lock(); W(st) = 0xffff; if (cpu == 30) { setcacr(0x11); for (i = 0; i < 16; i++) e += lq(st, 624, ref); setcacr(0); } else for (i = 0; i < 25; i++) e += lq0(st, 399, ref); unlock(); return e; }
static long __attribute__((noinline)) cook(void) { u32 *p = (u32 *)L(0x5a0); if (p) for (; p[0]; p += 2) if (p[0] == 0x5f435055UL) return p[1]; return 0; }
static const char *let(char c) { switch (c) { case 'P': return "####." "#...#" "####." "#...." "#...."; case 'A': return ".###." "#...#" "#####" "#...#" "#...#"; case 'S': return ".####" "#...." ".###." "....#" "####.";
    case 'F': return "#####" "#...." "####." "#...." "#...."; case 'I': return "#####" "..#.." "..#.." "..#.." "#####"; default: return "#...." "#...." "#...." "#...." "#####"; } }
static void word(const char *w) { int r, l, x; for (r = 0; r < 5; r++) { at(7 + r, 6); for (l = 0; l < 4; l++) { const char *p = let(w[l]) + 5 * r; for (x = 0; x < 5; x++) Cconws(p[x] == '#' ? "\033p \033q" : " "); Cconws("  "); } } }
typedef struct { u32 bad; int n, lo, hi; } row;
static row T[4]; static const char *const what[4] = { "nothing", "probe at 10X", "probe at 1X", "something else" };
static void pct(int e, int w) { num((u32)(e / 10), w); Cconout('.'); Cconout('0' + e % 10); Cconout('%'); }
/* one line of the table: the share of wrong reads of the whole row, and of its best and its worst go */
static void line(int i, int now) { row *t = &T[i]; at(21 + i, 0); Cconws("\033K"); Cconout(now ? '>' : ' '); Cconout('1' + i); at(21 + i, 3); Cconws(what[i]);
    if (t->n) { at(21 + i, 17); pct((int)(t->bad * 10 / ((u32)t->n * GO * 100)), 4); at(21 + i, 25); num((u32)(t->lo / 10), 3); Cconws(" to "); num((u32)(t->hi / 10), 3); Cconout('%'); if (now) { at(21 + i, 37); num((u32)(RUN - t->n), 2); } } }
/* one line for each content of the buffer: as it was after loading, 00, FF. top = what the top half of the reads shows */
typedef struct { u32 bad, n; int top; } buf; static buf F[4]; static const char *const fw[4] = { "DMA buffer as loaded", "DMA buffer all 00", "DMA buffer all FF", "FF after a low bus" };
static void hex(int v) { Cconout("0123456789ABCDEF"[v >> 4 & 15]); Cconout("0123456789ABCDEF"[v & 15]); }
static void bline(int i) { buf *f = &F[i]; at(16 + i, 0); Cconws(fw[i]); if (f->n) { at(16 + i, 21); Cconws("top "); hex(f->top); at(16 + i, 28); Cconws("wrong"); pct((int)(f->bad * 10 / (f->n / 100)), 3); } }
static u32 goes(int i, int v, int m) { long sp; u32 e = 0; int k; sp = Super(0L); sprep(v); Super(sp); if (i == 2) { F[3].bad += lowbad; F[3].n += 200; F[3].top = top; bline(3); } tick = 0; if (i == 2 && ref < 256) good = ref; else if (good >= 0) ref = good; else if (ref < 256) good = ref; for (k = 0; k < m; k++) { sp = Super(0L); e += sgo(); Super(sp); } F[i].bad += e; F[i].n += m * 10000L; F[i].top = top; k = (int)(tick * 2604 / (m * 10000L)); if (i == 2) tff = k; else t00 = k; bline(i); return e; }
/* 850 as 8.50 */
static void us(int t) { num((u32)(t / 100), 1); Cconout('.'); Cconout('0' + t / 10 % 10); Cconout('0' + t % 10); }
void run(void) { long r, sp; u32 e, all = 0; int tos, cut; int i, n = 0, was = -1, col = Getrez() != 2, old = 0, pass, cur = -1, k, go = 1, p;
    sp = Super(0L); cpu = (int)cook(); r = L(0x4f2); tos = W(L(r + 8) + 2); Super(sp); if (cpu == 10) cpu = 0;
    Cconws("\033E\033f"); Cconws("RDYTEST 1.4 by EXXOS, exxosforum.co.uk\r\n\nReads the floppy chip over and over. No\r\ndisk is used. 1 to 4 count one row of\r\nthe table, any other key ends it.\r\n\n680"); Cconout('0' + cpu / 10); Cconout('0' + cpu % 10);
    Cconws(", TOS "); Cconout('0' + (tos >> 8 & 15)); Cconout('.'); Cconout('0' + (tos >> 4 & 15)); Cconout('0' + (tos & 15)); if (cpu && cpu != 30) { Cconws("\r\n\nMade for a 68000 or a 68030\r\n"); Crawcin(); return; }
    r = (long)trap_1_wlw(0x44, 256L, 0); if (r <= 0) r = (long)Malloc(256L); if (r <= 0) { Cconws("\r\n\nNot enough memory\r\n"); Crawcin(); return; }
    st = (u8 *)((r + 15) & ~15L); if (col) old = Setcolor(0, -1);
    if (cpu == 30 && (u32)run < 0x1000000UL) { at(1, 0); Cconws("NOT in fast RAM: PASS proves nothing."); }
    at(15, 0); Cconws(". good, S short, L low bus, 6 = 60% bad"); at(20, 0); Cconws("Key  on RDY       wrong  lowest/highest"); for (i = 0; i < 4; i++) line(i, 0);
    for (i = 1; i < 4; i++) bline(i); goes(0, -1, GO); goes(2, 255, 1);
    do {
        u32 lb = F[3].bad; e = goes(1, 0, GO); goes(2, 255, 2); lb = F[3].bad - lb; all += GO * 10000L; cut = tff - t00 >= 3; pass = e == 0 && !cut && !lb; p = (int)(e * 10 / (GO * 100L)); if (e && !p) p = 1;
        if (pass != was) { was = pass; if (col) Setcolor(0, pass ? 0x070 : 0x700); word(pass ? "PASS" : "FAIL"); }
        at(6, 16); if (good < 0) Cconws("NO GOOD ANSWER"); else { Cconws("status "); hex(good); Cconws("\033K"); }
        at(12, 0); Cconws("us a read  00 "); us(t00); Cconws("  FF "); us(tff); Cconws(cut ? " CUT SHORT\033K" : " same\033K");
        at(13, 0); Cconws("Wrong now"); pct(p, 4); Cconws("   reads"); num(all, 10);
        if (n == COLS * ROWS) { n = 0; for (i = 0; i < ROWS; i++) { at(14 + i, 0); Cconws("\033K"); } }
        at(14 + n / COLS, n % COLS); Cconout(pass ? '.' : !e ? (cut ? 'S' : 'L') : '0' + (p >= 1000 ? 9 : p / 100)); n++;
        if (cur >= 0) { row *t = &T[cur]; if (!t->n || p < t->lo) t->lo = p; if (!t->n || p > t->hi) t->hi = p; t->bad += e; t->n++; line(cur, t->n < RUN); if (t->n == RUN) cur = -1; }
        while (go && Cconis()) { k = (int)(Crawcin() & 255) - '1'; if (k < 0 || k > 3) go = 0; else { if (cur >= 0) line(cur, 0); cur = k; T[k].n = 0; T[k].bad = 0; line(k, 1); at(21 + k, 18); Cconws("counting..."); } }
    } while (go);
    while (Cconis()) Crawcin();
    if (col) Setcolor(0, old);
    Cconws("\033e"); }
