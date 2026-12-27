/* Copyright (C) 2026 exxos (www.exxosforum.co.uk)
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Free software under the GNU GPL, version 3 or later, with added terms: credit must be kept and changed versions marked.
 * See LICENSE and ADDITIONAL-TERMS.txt. There is NO WARRANTY of any kind. */
/* floppy.c - the floppy tests of STEDMA (A in its menu): looks for floppy faults that TOS hides, on drive A:, with the machine quiet and busy.
 * This was a program of its own, FLOPTEST 1.2 (25 Dec 2026). Merged into STEDMA 1.4 (27 Dec 2026): the tests are the same. Changed: the name, the log
 *   file, how it is started, and a side that could not be read and came back when the head had been to track 0 is now counted (see j_track). The version numbers below are FLOPTEST's.
 * Why: TOS tries a bad sector 3 times and says nothing when a later try works. This drives the floppy controller itself, one try at a time, and
 *   writes down every failure. Runs on any ST / STE.
 * What it does, over and over until SPACE or Esc:
 *   For each load (quiet, CPU copying, blitter sharing the bus, blitter holding the bus in short bursts, CPU + blitter): 3 tracks, both sides,
 *   write (W mode only) and read back. After every sector: controller status, DMA status, where the DMA address ended; after every track: the
 *   data, the memory in front of and behind the buffer, and the data the CPU / blitter copied. Then 20 seeks with the track number checked.
 *   A sector that fails is read again up to 6 times, the last 3 after sending the head to track 0 and back.
 * 1.1: when nothing can be read on a side any more, it finds out what still works (index pulses, track 0, the other side, the next track, track 0),
 *   waits for the track to come back and says how long that took, and the whole thing counts as ONE error (1.0 counted it up to 4 times). Errors carry the time.
 * 1.2: B mode and, in every pass of W and R: (1) the 1772's track, sector and data registers written once and read 4 times, over and over: this is the
 *   data bus between the DMA chip and the 1772, where a wrong bit gives a false "write protected" (exxosforum.co.uk, topic 1410, 2018); (2) the DMA address
 *   counter written and read, which does not use that bus; (3) the 1772's status with the drive selected and not: write protect and track 0 must
 *   stand still, index must come once a turn. W mode also (4) formats sides with the 1772's write track command and checks them, and at the start looks for
 *   sides with no sector marks and formats those: marks that were wiped come back, a damaged spot stays dead. A false write protect no longer stops the test.
 * W mode only writes a disk with no files on it: tracks 1 to 78, and one record on track 79 (side 1, sector 9) saying how far it is. The boot sector,
 *   FATs and folder on track 0 are not touched, so the disk is still a good empty disk after. The record tells the next start if the last run
 *   was cut off by a reset. A disk that is not formatted can be formatted (asked first, Y/N).
 * R mode never writes to the disk: the first good read of a sector is what the later ones are compared with.
 * Triggered by: floppytest(), called by stedma.c. Reads: drive A:. Writes: drive A: (W mode), STEDMA.LOG in the folder it was started from; started from A:, it asks
 *   for that disk back at the end and checks that it is the same one.
 * Hardware used: $FFFF8604/06/09/0B/0D (DMA), $FFFF8800/02 (port A bits 0-2), $FFFFFA01 (MFP GPIP), $FFFFFA23 (Timer C, read only), blitter
 *   $FFFF8A20-3D, flock $43E, seekrate $440, hz_200 $4BA. Nothing stays resident. Built by build.sh with crt0.S. ST-RAM buffers only.
 *   Use at your own risk. */
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned long u32;
extern long tcall(long trap, const short *args, long n);
extern void dcache_clr(long cpu);
extern void supcall(void (*f)(void));   /* all hardware access goes through this; no GEMDOS calls inside */
#define BARRIER __asm__ volatile("" : : : "memory")
#define B(a) (*(volatile u8 *)(a))
#define W(a) (*(volatile u16 *)(a))
#define DMAD W(0xffff8604)
#define DMAC W(0xffff8606)
#define GPIP B(0xfffffa01)
#define HZ (*(volatile u32 *)0x4ba)
#define FLOCK W(0x43e)

/* multiply and divide without libgcc: see stedma.c */

void *memcpy(void *d, const void *s, u32 n) { u8 *a = d; const u8 *b = s; while (n--) *a++ = *b++; return d; }

#define HI(x) ((short)((u32)(x) >> 16))
#define LO(x) ((short)(u32)(x))
static long g1(int f, long a) { short s[3]; s[0] = f; s[1] = HI(a); s[2] = LO(a); return tcall(1, s, 3); }
static void cconws(const char *s) { g1(9, (long)s); }
static int key(void) { short s = 7; return (int)(tcall(1, &s, 1) & 0xff); }
static int haskey(void) { short s = 0x0b; return tcall(1, &s, 1) != 0; }
static void nokeys(void) { while (haskey()) key(); }   /* throw away keys typed earlier */
static long Malloc(long n) { short s = 0x30, m[4]; u16 v = (u16)tcall(1, &s, 1); v = (v >> 8) | (v << 8);
    if (v >= 0x19) { m[0] = 0x44; m[1] = HI(n); m[2] = LO(n); m[3] = 0; { long r = tcall(1, m, 4); if (r > 0) return r; } }
    return g1(0x48, n); }
static long Fcreate(const char *n) { short s[4]; s[0] = 0x3c; s[1] = HI(n); s[2] = LO(n); s[3] = 0; return tcall(1, s, 4); }
static long Fopen(const char *n, int m) { short s[4]; s[0] = 0x3d; s[1] = HI(n); s[2] = LO(n); s[3] = m; return tcall(1, s, 4); }
static long Fclose(int h) { short s[2]; s[0] = 0x3e; s[1] = h; return tcall(1, s, 2); }
static long Fwrite(int h, long n, void *b) { short s[6]; s[0] = 0x40; s[1] = h; s[2] = HI(n); s[3] = LO(n); s[4] = HI(b); s[5] = LO(b); return tcall(1, s, 6); }
static long Fseek(long o, int h, int m) { short s[5]; s[0] = 0x42; s[1] = HI(o); s[2] = LO(o); s[3] = h; s[4] = m; return tcall(1, s, 5); }
/* XBIOS Floprd (8) / Flopwr (9), drive A: */
static long cpu;
static void j_cc(void) { dcache_clr(cpu); }
static long flop(int f, void *b, int sec, int trk, int side, int n) { short s[10]; s[0] = f; s[1] = HI(b); s[2] = LO(b); s[3] = s[4] = 0; s[5] = 0; s[6] = sec; s[7] = trk; s[8] = side; s[9] = n; { long q; supcall(j_cc); q = tcall(14, s, 10); supcall(j_cc); return q; } }   /* TOS 2.06 may not clear the 68030 caches: then the old sector would be seen */

static char logb[40000]; static long logn; static int lost_log, onflop, quiet_scr; static char logname[] = "STEDMA.LOG";
static void lg(const char *s) { while (*s) { if (logn < (long)sizeof logb) logb[logn++] = *s; else lost_log = 1; s++; } }
static void pr(const char *s) { if (!quiet_scr) cconws(s); lg(s); }
static int savelog(void) { long h, r; if (!logn) return 1; h = Fopen(logname, 2); if (h < 0) h = Fcreate(logname); if (h < 0) return 0;
    Fseek(0, (int)h, 2); r = Fwrite((int)h, logn, logb); if (Fclose((int)h) < 0 || r != logn) return 0; logn = 0; return 1; }
static void num(u32 v) { char b[12]; int i = 11; b[11] = 0; do { b[--i] = '0' + (char)(v % 10); v /= 10; } while (v); pr(b + i); }
static void numw(u32 v, int w) { u32 t = v; int n = 1; while (t >= 10) { t /= 10; n++; } while (n++ < w) pr(" "); num(v); }
static void snum(long v) { if (v < 0) { pr("-"); v = -v; } else pr("+"); num(v); }
static void hex(u32 v, int d) { char b[9]; int i; b[d] = 0; for (i = d - 1; i >= 0; i--) { b[i] = "0123456789ABCDEF"[v & 15]; v >>= 4; } pr(b); }
#define NL "\r\n"

/* ---------------- state ---------------- */
#define MSEC 11
#define G 512               /* guard in front of and behind the sector buffer */
enum { L_QUIET, L_CPU, L_BLT, L_HOG, L_ALL, NL_ };
static const char *const ln[NL_] = { "quiet       ", "CPU copying ", "blit, shared", "blit, bursts", "CPU + blit  " };
static long mch; static u16 tosv; static int multi, hasblt; static u32 cookies[24][2]; static int nck;
static u8 *wb, *rb, *cs, *cd, *bs, *bd, *sb;      /* write buffer; read buffer; CPU copy from / to; blitter from / to; one spare sector */
static int wmode, bmode, spt = 9, sides = 2, rate; static u16 dir; static u32 runid, rnd; static int savetrk, curtrk;
static u32 ref[80 * 2 * MSEC]; static u8 refok[80 * 2 * MSEC], bad[80 * 2 * MSEC];
#define IX(t, s, n) (((t) * 2 + (s)) * MSEC + (n) - 1)
/* totals per load */
static u32 nr[NL_], nw[NL_], er[NL_], ew[NL_], ec[NL_], nrec[NL_], nbadw[NL_]; static u32 nsk, esk, ert0;
enum { K_TMO = 1, K_DMA = 2, K_RNF = 4, K_CRC = 8, K_LOST = 16, K_ADDR = 32, K_DATA = 64, K_GUARD = 128, K_WP = 256, K_COPY = 512, K_SEEK = 1024, K_T0 = 2048, K_DEAD = 4096, K_BUS = 8192, K_LINE = 16384, K_FMT = 32768 };
#define NK 16
static u32 kinds[NK], edead[NL_], t_go, t_now;   /* t_now: hz_200 at the last command. newev() is also called in user mode, where $4BA can't be read */
static u8 seen[80 * 2];   /* how often a side was tested without trouble */
struct ev { u16 k; u8 load, op, trk, side, sec, fst, dst, tries, good, where; short adr; u16 off, nb, want, got; short shift; u32 at; u16 idx, back, r[4]; u8 t0, was, fix; };
#define NEV 40
static struct ev evs[NEV]; static int nev; static u32 evlost;
static struct { short d; u32 n; } wadr[6];         /* where the DMA address ended after writes (for the log, not judged) */

/* 1772 registers, DMA address counter, drive lines, formats: how many looks, how many wrong, and which bits */
static u32 nreg, breg, nda, bda, nln, bln, nst, bst, nfm, bfm, wbit[8], lbit[8], rdw, wrw; static u8 skip[80 * 2]; static int g_side; static u8 *fb;
static u32 lerr[NL_];      /* bus and line errors per load */
static u8 dsl[3][2];       /* status byte: at track 0, at track 40, no drive selected; [1] = seen */
static u16 rand16(void) { rnd = rnd * 1664525UL + 1013904223UL; return (u16)(rnd >> 16); }
static struct ev *newev(int k, int load, int op, int t, int s, int n) { struct ev *e; int i; for (i = 0; i < NK; i++) if (k & (1 << i)) kinds[i]++;
    if (nev >= NEV) { evlost++; return &evs[NEV - 1]; } e = &evs[nev++]; for (i = 0; i < (int)sizeof *e; i++) ((u8 *)e)[i] = 0;
    e->at = t_now - t_go; e->k = k; e->load = load; e->op = op; e->trk = t; e->side = s; e->sec = n; return e; }

/* ---------------- the loads: a little work between two looks at the controller ---------------- */
#define CN 2048L            /* bytes the CPU copies over and over */
#define BN 8192L            /* bytes the blitter copies over and over */
static int load, bpos, cpos, cfull, bfull, bend;
static void blit(int hog) {   /* one more piece for the blitter. Shared: 4KB at a time. Bursts: 48 words with the bus held (96 bus cycles) */
    int words = hog ? 48 : 128, lines = hog ? 1 : 16; long n = (long)words * lines * 2;
    if (bpos + n > BN) { bend = bpos; bpos = 0; bfull = 1; }
    W(0xffff8a20) = 2; W(0xffff8a22) = 2; *(volatile u32 *)0xffff8a24 = (u32)(bs + bpos);
    W(0xffff8a28) = 0xffff; W(0xffff8a2a) = 0xffff; W(0xffff8a2c) = 0xffff; W(0xffff8a2e) = 2; W(0xffff8a30) = 2; *(volatile u32 *)0xffff8a32 = (u32)(bd + bpos);
    W(0xffff8a36) = words; W(0xffff8a38) = lines; B(0xffff8a3a) = 2; B(0xffff8a3b) = 3; B(0xffff8a3d) = 0; B(0xffff8a3c) = hog ? 0xc0 : 0x80; bpos += n; }
static void work(void) {
    if (load == L_CPU || load == L_ALL) { u32 *s = (u32 *)(cs + cpos), *d = (u32 *)(cd + cpos); int i; for (i = 0; i < 16; i++) *d++ = *s++; cpos += 64; if (cpos >= CN) { cpos = 0; cfull = 1; } }
    if (load == L_BLT || load == L_ALL) { if (!(B(0xffff8a3c) & 0x80)) blit(0); }
    else if (load == L_HOG) blit(1);
}
static void startload(int l) { long i; load = l; bpos = cpos = cfull = bfull = 0; if (l == L_CPU || l == L_ALL) for (i = 0; i < CN / 4; i++) ((u32 *)cd)[i] = 0; if (l >= L_BLT) for (i = 0; i < BN / 4; i++) ((u32 *)bd)[i] = 0; }
static void endload(int t, int s, int op) { long i, n; struct ev *e; u32 z = HZ + 200;
    if (load >= L_BLT) { while ((B(0xffff8a3c) & 0x80) && (long)(HZ - z) < 0) ; BARRIER; dcache_clr(cpu);
        n = bfull ? bend : bpos; for (i = 0; i < n / 2; i++) if (((u16 *)bs)[i] != ((u16 *)bd)[i]) { ec[load]++; e = newev(K_COPY, load, op, t, s, 0); e->where = 1; e->off = i * 2; e->want = ((u16 *)bs)[i]; e->got = ((u16 *)bd)[i]; break; } }
    if (load == L_CPU || load == L_ALL) { BARRIER; dcache_clr(cpu); n = cfull ? CN : cpos; for (i = 0; i < n / 2; i++) if (((u16 *)cs)[i] != ((u16 *)cd)[i]) { ec[load]++; e = newev(K_COPY, load, op, t, s, 0); e->off = i * 2; e->want = ((u16 *)cs)[i]; e->got = ((u16 *)cd)[i]; break; } }
    load = L_QUIET; }

/* ---------------- the floppy controller, as TOS 2.06 talks to it ---------------- */
static void dly(void) { int i, n; for (i = 0; i < 3; i++) { u8 a = B(0xfffffa23); n = 20000; while (B(0xfffffa23) == a && --n) ; } }
static void us1(void) { (void)GPIP; (void)GPIP; (void)GPIP; (void)GPIP; }
static void fwr(int r, int v) { DMAC = dir | r; dly(); DMAD = v; }
static int frd(int r) { DMAC = dir | r; dly(); return DMAD & 0xff; }
static void porta(int v) { u16 sr; __asm__ volatile("move.w %%sr,%0\n\tor.w #0x0700,%%sr" : "=d"(sr) : : "cc"); B(0xffff8800) = 14; { u8 o = B(0xffff8800); B(0xffff8802) = (o & 0xf8) | v; } __asm__ volatile("move.w %0,%%sr" : : "d"(sr) : "cc"); }
static void sel(int side) { g_side = side; porta(side ? 4 : 5); }
/* the status after a command, read twice: it stands still then, so a difference is a misread on the bus. The motor, busy and unused bits are left out */
static int status(void) { int a = frd(0x80), b = frd(0x80), c, i; struct ev *e; nst++; if (!((a ^ b) & 0x5c)) return a;
    c = frd(0x80); bst++; lerr[load]++; i = ((a ^ c) & 0x5c) ? b : a; e = newev(K_BUS, load, 3, curtrk, g_side, 0); e->want = i; e->got = i == a ? b : a; e->tries = 1; for (c = 0; c < 8; c++) if ((e->want ^ e->got) & (1 << c)) wbit[c]++; rdw++; return i; }
static int cmd(int c, long ticks) { u32 e; t_now = HZ; fwr(0x80, c); e = HZ + ticks; while (GPIP & 0x20) { work(); if ((long)(HZ - e) > 0) { fwr(0x80, 0xd0); dly(); dly(); return -1; } } return 0; }
static int type1(int c) { (void)frd(0x80); if (cmd(c | rate, 800)) return -1; return frd(0x80); }
static int home(void) { int st = type1(0x00); if (st >= 0 && !(st & 4)) st = type1(0x00); if (st < 0 || !(st & 4)) return -1; curtrk = 0; return 0; }
static int seekto(int t, int verify) { int st; fwr(0x82, curtrk); fwr(0x86, t); st = type1(0x10 | (verify ? 4 : 0)); curtrk = t; return st; }

static int f_dst, f_fst, f_adr;
static int xfer(int wr, int sec, u8 *b) {   /* one try; returns what went wrong */
    u32 a = (u32)b, z; int k = 0;
    fwr(0x84, sec); B(0xffff860d) = (u8)a; B(0xffff860b) = (u8)(a >> 8); B(0xffff8609) = (u8)(a >> 16);
    BARRIER; dcache_clr(cpu);
    if (wr) { DMAC = 0x90; us1(); dir = 0x100; DMAC = 0x190; us1(); } else { DMAC = 0x190; us1(); dir = 0; DMAC = 0x90; us1(); }
    dly(); DMAD = 1;
    if (cmd(wr ? 0xa0 : 0x80, 600)) k |= K_TMO;
    DMAC = dir | 0x90; f_dst = DMAC & 7; f_fst = k ? frd(0x80) : status();
    z = ((u32)B(0xffff8609) << 16) | ((u32)B(0xffff860b) << 8) | B(0xffff860d); f_adr = (int)(short)(z - (a & 0xffffffUL));
    dcache_clr(cpu); BARRIER;
    if (k) return k;
    if (!(f_dst & 1)) k |= K_DMA;
    if (f_fst & 0x10) k |= K_RNF;
    if (f_fst & 8) k |= K_CRC;
    if (f_fst & 4) k |= K_LOST;
    if (wr) { int i; if (f_fst & 0x40) k |= K_WP; for (i = 0; i < 6; i++) if (!wadr[i].n || wadr[i].d == f_adr) { wadr[i].d = f_adr; wadr[i].n++; break; } }
    else if (f_adr != 512 && !(k & K_RNF)) k |= K_ADDR;   /* not found: nothing was sent, so nothing to say about the address */
    return k; }

/* ---------------- test data ---------------- */
static u32 mk(u8 *b, int t, int s, int n, u32 seed) { u16 *w = (u16 *)b; int i; u32 x = seed + t * 0x10003UL + s * 0x5bd1UL + n * 0x1f35bUL;
    w[0] = 0x4654; w[1] = 0x5354; w[2] = (t << 8) | (s << 4) | n; w[3] = (u16)seed; for (i = 4; i < 256; i++) { x = x * 1664525UL + 1013904223UL; w[i] = (u16)(x >> 16); } return x; }
static u32 sum(const u8 *b) { const u16 *w = (const u16 *)b; u32 c = 0x1234567; int i; for (i = 0; i < 256; i++) { c = (c << 5) | (c >> 27); c ^= w[i]; c += 0x9e3779b9UL; } return c; }
static int differ(const u8 *want, const u8 *got, struct ev *e) { const u16 *w = (const u16 *)want, *g = (const u16 *)got; int i, k, n = 0, f = -1;
    for (i = 0; i < 256; i++) if (w[i] != g[i]) { n++; if (f < 0) f = i; }
    if (!n) return 0; if (!e) return 1;
    e->off = f * 2; e->nb = n; e->want = w[f]; e->got = g[f]; e->shift = 0;
    /* shifted data: words lost (what follows came too early) or put in twice / skipped over (it came too late) */
    for (k = 1; k <= 16 && !e->shift; k++) { if (f + k + 3 < 256 && g[f] == w[f + k] && g[f + 1] == w[f + k + 1] && g[f + 2] == w[f + k + 2]) e->shift = -2 * k;
        else if (f + k + 3 < 256 && g[f + k] == w[f] && g[f + k + 1] == w[f + 1] && g[f + k + 2] == w[f + 2]) e->shift = 2 * k; }
    return 1; }

/* ---------------- jobs (supervisor), arguments and results in statics ---------------- */
static int a_idx, r_gone, r_dead, a_load, a_trk, a_side, a_op, r_wp, r_st; static u32 a_seed;
static void j_init(void) { u32 *j = *(u32 **)0x5a0; if (j) while (j[0]) { if (j[0] == 0x5f435055UL) cpu = j[1]; if (j[0] == 0x5f4d4348UL) mch = j[1]; if (j[0] == 0x4d694e54UL || j[0] == 0x4d616758UL) multi = 1;
        if (nck < 24) { cookies[nck][0] = j[0]; cookies[nck][1] = j[1]; nck++; } j += 2; }
    tosv = W(*(u32 *)0x4f2 + 2); rate = W(0x440) & 3; runid = HZ * 0x10dcdUL + 0x3039; rnd = runid; }
static void j_go(void) { t_go = t_now = HZ; }
static void open_(void) { FLOCK = 0xffff; dir = 0; DMAC = 0x80; sel(0); }
static void close_(void) { dir = 0; sel(0); DMAC = 0x80; FLOCK = 0; }
static void j_start(void) { open_(); savetrk = frd(0x82); r_st = home(); close_(); }
static void j_end(void) { open_(); seekto(savetrk, 0); close_(); }
static u32 r_rev; static int r_revs;
static void j_speed(void) { u32 e, t0 = 0; int i, o = 1, n; open_(); r_rev = 0; r_revs = 0; seekto(2, 0);
    e = HZ + 500; for (n = 0; n < 7 && (long)(HZ - e) < 0; ) { i = frd(0x80) & 2; if (i && !o) { if (!n) t0 = HZ; n++; r_rev = HZ - t0; } o = i; } r_revs = n - 1; close_(); }

static int rereads(int t, int s, int n, u8 *want, struct ev *e) {   /* the same sector again: 3 times, then to track 0 and back, 3 more. Returns 1 when one was right */
    int i, k; for (i = 1; i <= 6; i++) { if (i == 4) { home(); seekto(t, 0); }
        k = xfer(0, n, sb); if (!k && (want ? !differ(want, sb, 0) : !refok[IX(t, s, n)] || sum(sb) == ref[IX(t, s, n)])) { e->tries = i; e->good = 1; return 1; } }
    e->tries = 6; return 0; }
static void guards(int fill, int l, int op, int t, int s) { u16 *a = (u16 *)(rb - G), *b = (u16 *)(rb + spt * 512L); int i; struct ev *e;
    if (fill) { for (i = 0; i < G / 2; i++) a[i] = b[i] = 0xa55a; return; }
    for (i = 0; i < G / 2; i++) if (a[i] != 0xa55a || b[i] != 0xa55a) { int f = a[i] != 0xa55a; er[l]++; e = newev(K_GUARD, l, op, t, s, 0); e->where = f; e->off = i * 2; e->want = 0xa55a; e->got = f ? a[i] : b[i]; return; } }

/* one side of one track, written or read, under one load. The data is looked at after the whole side, so that sectors follow each other closely */
/* where is the head? Read Address puts the track number it finds in the sector register. 0xffff = could not be read */
static int where(void) { u32 a = (u32)sb; int i, at = 0xffff;
    for (i = 0; i < 2 && at == 0xffff; i++) { DMAC = 0x190; us1(); dir = 0; DMAC = 0x90; us1(); B(0xffff860d) = (u8)a; B(0xffff860b) = (u8)(a >> 8); B(0xffff8609) = (u8)(a >> 16); dly(); DMAD = 1;
        if (!cmd(0xc0, 600) && !(frd(0x80) & 0x18)) at = frd(0x84); }
    return at; }
/* nothing can be read on track t side s: what does still work, and when does it come back? The load is off all through this. */
static u32 nfwp;
/* the 1772 said write protected: 2 = it is (20 looks in a row never clear within 2 s), 1 = the line was wrong for a moment, 0 = the line is clear */
static int realwp(void) { u32 z; int q = 0, w = 0; seekto(curtrk, 0); for (z = HZ + 400; q < 20; ) { if (frd(0x80) & 0x40) { w = 1; q = 0; if ((long)(HZ - z) > 0) return 2; } else q++; } return w; }
static u32 t_bad;   /* first failed try */
static void probe(int t, int s, struct ev *e) { u32 z, t0 = t_bad; int i, o = 1, k;
    load = L_QUIET; e->idx = 0; (void)frd(0x80); seekto(t, 0); for (z = HZ + 210; (long)(HZ - z) < 0; ) { i = frd(0x80) & 2; if (i && !o) e->idx++; o = i; }   /* a little over 5 turns */
    e->back = 0xffff; if (!e->idx) { e->r[0] = e->r[1] = e->r[2] = e->r[3] = 0xfffe; e->t0 = !home(); seekto(t, 0); if (where() == t) e->back = (u16)((HZ - t0) / 200); return; }   /* not turning: no use trying the rest */
    e->r[0] = 0xfffe; if (sides == 2) { sel(!s); e->r[0] = where(); sel(s); }
    k = t > 1 ? t - 1 : t + 1; seekto(k, 0); e->r[1] = where() == k ? 1 : 0;
    e->t0 = !home(); e->r[2] = where(); if (sides == 2) { sel(!s); e->r[3] = where(); sel(s); } else e->r[3] = 0xfffe;
    seekto(t, 0);
    for (i = 0, z = HZ + 3000; (long)(HZ - z) < 0; i++) {   /* 15 s at the most */
         if (where() == t) { e->back = (u16)((HZ - t0) / 200); break; } if (i % 4 == 3) { home(); seekto(t, 0); } } }
/* one side with the write track command, laid out as TOS does it (bios/floppy.S fmtrack). 0 = the 1772 is content */
static int wtrack(int t, int s) { u8 *p = fb; int n, i, k = 0; u32 a = (u32)fb;
    for (i = 0; i < 60; i++) *p++ = 0x4e;
    for (n = 1; n <= spt; n++) { for (i = 0; i < 12; i++) *p++ = 0; for (i = 0; i < 3; i++) *p++ = 0xf5; *p++ = 0xfe; *p++ = t; *p++ = s; *p++ = n; *p++ = 2; *p++ = 0xf7; for (i = 0; i < 22; i++) *p++ = 0x4e;
        for (i = 0; i < 12; i++) *p++ = 0; for (i = 0; i < 3; i++) *p++ = 0xf5; *p++ = 0xfb; for (i = 0; i < 512; i++) *p++ = 0xe5; *p++ = 0xf7; for (i = 0; i < 40; i++) *p++ = 0x4e; }
    for (i = 0; i < 1401; i++) *p++ = 0x4e;
    BARRIER; dcache_clr(cpu); B(0xffff860d) = (u8)a; B(0xffff860b) = (u8)(a >> 8); B(0xffff8609) = (u8)(a >> 16);
    DMAC = 0x90; us1(); dir = 0x100; DMAC = 0x190; us1(); dly(); DMAD = 96;
    if (cmd(0xf0, 600)) k |= K_TMO; DMAC = 0x190; f_dst = DMAC & 7; f_fst = k ? frd(0x80) : status(); f_adr = 0; if (k) return k;
    if (!(f_dst & 1)) k |= K_DMA; if (f_fst & 4) k |= K_LOST; if (f_fst & 0x40) k |= K_WP; return k; }
/* every sector of it there, with what was put in? Returns the first bad sector, 0 = all right */
static int fcheck(int *kk) { int n, i, k; *kk = 0; for (n = 1; n <= spt; n++) { k = xfer(0, n, sb); if (!k) { const u16 *q = (const u16 *)sb; for (i = 0; i < 256; i++) if (q[i] != 0xe5e5) { k = K_DATA; break; } } if (k) { *kk = k; return n; } } return 0; }
/* a side with no marks: 1 = reads after formatting (they were gone), 2 = still nothing (damage), 3 = formatting did not work */
static int revive(int t, int s) { int k, q; load = L_QUIET; sel(s); seekto(t, 0); if (spt > 10) return 0; for (q = 0; q < 2; q++) { if (wtrack(t, s)) continue; if (!fcheck(&k)) return 1; if (q) return 2; } return 3; }
static int a_lt, ndead;
static void j_look(void) { int s, k; r_st = 0; open_(); for (s = 0; s < sides; s++) { sel(s); seekto(a_lt, 0); if (where() == 0xffff) { home(); seekto(a_lt, 0); if (where() == 0xffff) { k = revive(a_lt, s); r_st |= (k | 4) << (s * 4); if (k != 1) skip[a_lt * 2 + s] = 1; } } } close_(); }
static void j_fmt(void) { int t = a_trk, s = a_side, k, n, x, q; struct ev *e; open_(); sel(s); if (curtrk != t) seekto(t, 0); nfm++; startload(a_load);
    k = wtrack(t, s); n = k ? 0 : fcheck(&k); endload(t, s, 3);
    if (k) { bfm++; lerr[a_load]++; e = newev(K_FMT | k, a_load, 4, t, s, n); e->fst = f_fst; e->dst = f_dst; x = seekto(t, 0); e->where = (k & K_WP) && x >= 0 && !(x & 0x40);
        for (q = 1; q <= 3; q++) { if (!n || q > 1) { if (wtrack(t, s)) continue; } if (!fcheck(&x)) { e->good = 1; break; } } e->tries = q; if (!e->good) skip[t * 2 + s] = 1; }
    close_(); }

/* ---- the 1772's registers, the DMA address counter, the drive's lines ---- */
static u16 a_len;
static void dly2(void) { int i, n; for (i = 0; i < 2; i++) { u8 a = B(0xfffffa23); n = 20000; while (B(0xfffffa23) == a && --n) ; } }   /* 26 us at least; a register may be read 16 us after it was written */
static void j_regs(void) { static const u8 rg[3] = { 0x82, 0x84, 0x86 }; static const u8 pt[8] = { 0x00, 0xff, 0x55, 0xaa, 0xbf, 0x40, 0x0f, 0xf0 }; u32 z; int i, r, v, g[4], w, c = 0, q, p = 0; struct ev *e;
    open_(); (void)frd(0x80); startload(a_load); z = HZ + a_len; t_now = HZ;
    while ((long)(HZ - z) < 0) for (r = 0; r < 3; r++) { v = (p & 1) ? pt[(p >> 1) & 7] : rand16() & 0xff; p++;
        DMAC = rg[r]; dly2(); DMAD = v; work(); for (i = 0; i < 4; i++) { DMAC = rg[r]; dly2(); g[i] = DMAD & 0xff; work(); } nreg += 4;
        for (w = 0, q = -1, i = 0; i < 4; i++) if (g[i] != v) { w++; if (q < 0) q = g[i]; for (e = 0, c = 0; c < 8; c++) if ((g[i] ^ v) & (1 << c)) wbit[c]++; }
        if (w) { breg += w; lerr[a_load]++; if (w == 4 && g[0] == g[1] && g[1] == g[2] && g[2] == g[3]) wrw++; else rdw += w; if (nev < 30) { e = newev(K_BUS, a_load, 3, 0, 0, r + 1); e->want = v; e->got = q; e->tries = w; } else { kinds[13]++; evlost++; } } }
    for (i = 0; i < 400; i++) { u32 a = (((u32)rand16() << 16) | rand16()) & 0x3ffffeUL, b; B(0xffff860d) = (u8)a; B(0xffff860b) = (u8)(a >> 8); B(0xffff8609) = (u8)(a >> 16);
        b = ((u32)(B(0xffff8609) & 0x3f) << 16) | ((u32)B(0xffff860b) << 8) | (B(0xffff860d) & 0xfe); nda++; work(); if (a != b) { bda++; lerr[a_load]++; if (nev < 30) { e = newev(K_BUS, a_load, 3, 0, 0, 4); e->want = (u16)a; e->got = (u16)b; e->off = (u16)(a >> 16); e->nb = (u16)(b >> 16); } } }
    endload(0, 0, 3); fwr(0x82, curtrk); fwr(0x84, 1); close_(); }
/* where = 0 at track 0, 1 at track 40, 2 with no drive selected. Everything but index has to stand still */
static void look(int where_, long ticks) { u32 z, last = 0; int v, i, o = 0, rf, c[8], b, m, np = 0; struct ev *e;
    if (where_ == 2) porta(7); dly();
    for (i = 0; i < 8; i++) c[i] = 0; for (i = 0; i < 15; i++) { v = frd(0x80); for (b = 0; b < 8; b++) if (v & (1 << b)) c[b]++; } for (rf = 0, b = 0; b < 8; b++) if (c[b] > 7) rf |= 1 << b;
    if (where_ != 2) rf &= ~2; if (dsl[where_][1] && ((dsl[where_][0] ^ rf) & 0x5d) && where_ != 2) { bln++; lerr[a_load]++; for (b = 0; b < 8; b++) if ((dsl[where_][0] ^ rf) & 0x5d & (1 << b)) lbit[b]++; e = newev(K_LINE, a_load, 3, 0, 0, where_ + 1); e->want = dsl[where_][0]; e->got = rf; e->tries = 99; }
    if (!dsl[where_][1]) { dsl[where_][0] = rf; dsl[where_][1] = 1; }
    startload(a_load); m = where_ == 2 ? 0x5f : 0x5d;      /* the motor may stop by itself, bit 5 only says that it has spun up */
    for (z = HZ + ticks; (long)(HZ - z) < 0; ) { v = frd(0x80); nln++; work();
        if ((v ^ rf) & m) { int r1 = frd(0x80), r2 = frd(0x80), w = 1 + (((r1 ^ rf) & m) != 0) + (((r2 ^ rf) & m) != 0); bln++; lerr[a_load]++; for (b = 0; b < 8; b++) if ((v ^ rf) & m & (1 << b)) lbit[b]++;
            if (nev < 30) { e = newev(K_LINE, a_load, 3, 0, 0, where_ + 1); e->want = rf; e->got = (v & m) | (rf & ~m); e->tries = w; } else { kinds[14]++; evlost++; } if (w == 3) { for (i = 0; i < 200 && ((frd(0x80) ^ rf) & m); i++) ; if (i == 200) break; } }
        if (where_ != 2) { i = v & 2; if (i && !o) { u32 h = HZ; np++; if (np > 1 && (h - last < 36 || h - last > 44)) { bln++; lerr[a_load]++; lbit[1]++; e = newev(K_LINE, a_load, 3, 0, 0, 5); e->nb = (u16)(h - last); } last = h; } o = i; } }
    endload(0, 0, 3); if (where_ != 2 && a_idx && !np && ticks >= 50) { bln++; lerr[a_load]++; lbit[1]++; e = newev(K_LINE, a_load, 3, 0, 0, 5); e->nb = 0; }
    if (where_ == 2) sel(g_side); }
static void j_lines(void) { open_(); if (home() < 0) curtrk = 0; look(0, a_len); seekto(40, 0); look(1, a_len); look(2, 10); close_(); }

static void j_track(void) { int gone = 0, again = 0, drop = 0, last = spt; int n, t = a_trk, s = a_side, l = a_load, op = a_op, k, st, x; struct ev *e; static u16 res[MSEC + 1]; static u8 fs[MSEC + 1], ds[MSEC + 1]; static short ad[MSEC + 1];
    r_wp = 0; r_gone = 0; open_(); sel(s);
    if (curtrk != t) { st = seekto(t, 0); if (st < 0) { nsk++; esk++; newev(K_SEEK | K_TMO, l, op, t, s, 0)->got = 0xffff; home(); seekto(t, 0); } }
    for (n = 1; n <= spt; n++) mk(wb + (n - 1) * 512, t, s, n, a_seed);
    guards(1, 0, 0, 0, 0); if (!op) for (n = 0; n < spt * 256; n++) ((u16 *)rb)[n] = 0xeeee;
redo: startload(l);
    for (n = 1; n <= spt; n++) { res[n] = xfer(op, n, op ? wb + (n - 1) * 512 : rb + (n - 1) * 512); fs[n] = f_fst; ds[n] = f_dst; ad[n] = f_adr; if (res[n] & K_WP) { int q; load = L_QUIET; q = realwp(); load = l;
            if (q == 2) { r_wp = 1; break; } nfwp++; ds[n] |= 0x80 | (q ? 0x40 : 0); }   /* the 1772 refused the write, but the disk is not protected: bit 7. Bit 6: the line itself was still wrong for a moment */
        /* not found, and the head is not on this track: that is one error of the head, not one for every sector. Track 0 and back, side again */
        if ((res[n] & (K_RNF | K_TMO)) && again) { load = L_QUIET; k = where(); load = l; if (k == 0xffff) { last = n - 1; gone = 1; break; } }   /* nothing can be read here: no use going on with this side */
        if ((res[n] & (K_RNF | K_TMO)) && !again) { again = 1; t_bad = HZ; load = L_QUIET; k = where(); load = l; if (k == 0xffff) { drop = n; endload(t, s, op); home(); seekto(t, 0); goto redo; } if (k != t) { endload(t, s, op); nsk++; esk++; e = newev(K_SEEK, l, op, t, s, 0); e->got = k; home(); seekto(t, 0); goto redo; } } }
    endload(t, s, op);
    if (r_wp) { close_(); return; }
    if (drop && !gone) { edead[l]++; e = newev(K_DEAD, l, op, t, s, drop); e->fix = 4; }   /* 1.4: nothing could be read, and it came back with the head's trip to track 0. FLOPTEST 1.2 did not write that down */
    if (gone) { edead[l]++; e = newev(K_DEAD, l, op, t, s, last + 1); e->was = seen[t * 2 + s]; probe(t, s, e); if (e->back == 0xffff && e->idx && wmode) { e->fix = revive(t, s); if (e->fix != 1) skip[t * 2 + s] = 1; } else e->fix = 0; if (e->back == 0xffff && !e->idx) r_dead++; else r_dead = 0; r_gone = 1; if (last < 1) { close_(); return; } }
    else r_dead = 0;
    if (op) { nw[l] += last; for (n = 1; n <= last; n++) if (res[n]) { ew[l]++; e = newev(res[n], l, 1, t, s, n); e->fst = fs[n]; e->dst = ds[n]; e->adr = ad[n];
            for (x = 1; x <= 3 && (k = xfer(1, n, wb + (n - 1) * 512)); x++) ; e->tries = x > 3 ? 3 : x; e->good = !k; } close_(); return; }
    nr[l] += last; guards(0, l, op, t, s);
    for (n = 1; n <= last; n++) { u8 *g = rb + (n - 1) * 512, *w = wmode ? wb + (n - 1) * 512 : 0; k = res[n]; x = IX(t, s, n);
        if (w) { if (!(k & (K_TMO | K_RNF)) && differ(w, g, 0)) k |= K_DATA; }
        else if (!k) { if (!refok[x]) { ref[x] = sum(g); refok[x] = 1; } else if (sum(g) != ref[x]) k |= K_DATA; }
        if (!k) continue;
        er[l]++; if (bad[x] < 255) bad[x]++;
        e = newev(k, l, 0, t, s, n); e->fst = fs[n]; e->dst = ds[n]; e->adr = ad[n]; if (w && (k & K_DATA)) { const u16 *q = (const u16 *)g; differ(w, g, e);
            if (q[0] == 0x4654 && q[1] == 0x5354 && (q[2] != ((u16 *)w)[2] || q[3] != ((u16 *)w)[3])) { e->where = 2; e->want = ((u16 *)w)[2]; e->got = q[2]; } }
        if (rereads(t, s, n, w, e)) nrec[l]++; else nbadw[l]++; }
    if (!gone && seen[t * 2 + s] < 255) seen[t * 2 + s]++;
    close_(); }

static void j_seeks(void) { int i, t, st; struct ev *e; open_();
    for (i = 0; i < 20; i++) { do t = 1 + rand16() % 78; while (skip[t * 2]); nsk++; st = seekto(t, 1); if (st >= 0 && !(st & 0x18)) continue;
        esk++; e = newev(K_SEEK | (st < 0 ? K_TMO : 0) | ((st >= 0 && (st & 8)) ? K_CRC : 0), L_QUIET, 2, t, 0, 0); e->fst = st < 0 ? 0 : st;
        e->got = where();
        home(); }
    nsk++; if (home()) { ert0++; newev(K_T0, L_QUIET, 2, 0, 0, 0); }
    close_(); }

/* the record on the test disk: tells the next start where the last run stopped */
struct box { u32 magic, run; u32 pass; u16 load, trk, done, errs; };
#define BOXM 0x46544258UL
static struct box a_box, r_box; static int a_boxok;
static void j_box(void) { int i, x; open_(); sel(1); seekto(79, 0); for (i = 0; i < 256; i++) ((u16 *)sb)[i] = 0; *(struct box *)sb = a_box; r_wp = 0; for (x = 0; x < 3 && (i = xfer(1, 9, sb)) != 0; x++) if (i & K_WP) { if (realwp() == 2) { r_wp = 1; break; } nfwp++; } a_boxok = x < 3 && !r_wp; close_(); }
static void j_rbox(void) { int x; open_(); sel(1); r_box.magic = 0; seekto(79, 0); for (x = 0; x < 3; x++) if (!xfer(0, 9, sb)) { r_box = *(struct box *)sb; break; } close_(); }

/* ---------------- user side ---------------- */
static int vb(const u8 *p) { return *(volatile const u8 *)p; }
static int le16(const u8 *p) { int l = vb(p); BARRIER; return l | (vb(p + 1) << 8); }
/* 0 = empty disk, 1 = has files, 2 = not a normal disk, 3 = can't be read */
static int lookdisk(void) { int resv, nf, fs, root, i, n, sec, spc; u8 *b = sb;
    if (flop(8, b, 1, 0, 0, 1)) return 3;
    spc = vb(b + 13); resv = le16(b + 14); nf = vb(b + 16); root = le16(b + 17); n = le16(b + 19); fs = le16(b + 22); i = le16(b + 24);
    if (le16(b + 11) != 512 || i < 9 || i > MSEC || (vb(b + 26) != 1 && vb(b + 26) != 2) || nf < 1 || nf > 2 || !fs || fs > 9 || !root || root > 240 || !spc || n < 79 * i * vb(b + 26) || n > 86 * i * 2) return 2;
    spt = i; sides = vb(b + 26); sec = resv + nf * fs;
    for (; root > 0; root -= 16, sec++) { if (flop(8, b, sec % spt + 1, sec / spt / sides, sides == 2 ? sec / spt % 2 : 0, 1)) return 3;
        for (i = 0; i < 512; i += 32) { if (!vb(b + i)) return 0; if (vb(b + i) != 0xe5 && !(vb(b + i + 11) & 8)) return 1; } }
    return 0; }
static int format(void) { int t, s, i; long r; short a[13]; u8 *b = wb;   /* 80 tracks, 2 sides, 9 sectors, through TOS */
    for (t = 0; t < 80; t++) for (s = 0; s < 2; s++) { quiet_scr = 0; cconws("\rFormatting track "); { long k = logn; num(t); logn = k; } cconws(" ");
        a[0] = 10; a[1] = HI(cs); a[2] = LO(cs); a[3] = a[4] = 0; a[5] = 0; a[6] = 9; a[7] = t; a[8] = s; a[9] = 1; a[10] = (short)0x8765; a[11] = 0x4321; a[12] = (short)0xe5e5;
        r = tcall(14, a, 13); if (r) { pr(NL "Track "); num(t); pr(" side "); num(s); pr(" can't be formatted." NL); return 0; } }
    for (i = 0; i < 512; i++) b[i] = 0;
    a[0] = 18; a[1] = HI(b); a[2] = LO(b); a[3] = HI(runid & 0xffffff); a[4] = LO(runid); a[5] = 3; a[6] = 0; tcall(14, a, 7);
    if (flop(9, b, 1, 0, 0, 1)) return 0;
    for (i = 0; i < 512; i++) b[i] = 0;
    for (i = 1; i < 18; i++) { b[0] = (i == 1 || i == 6) ? 0xf9 : 0; b[1] = b[2] = b[0] ? 0xff : 0; if (flop(9, b, i % 9 + 1, 0, i / 9, 1)) return 0; }
    cconws(NL); return 1; }

static void kindtxt(int k) { static const char *const t[NK] = { "no answer", "DMA error", "sector not found", "CRC error", "lost data", "DMA address wrong", "data wrong", "memory outside buffer hit", "said write protected", "copy wrong", "head on the wrong track", "no track 0", "nothing readable on this side", "wrong value on the chip bus", "drive line wrong", "format" };
    int i, f = 0; for (i = 0; i < NK; i++) if (k & (1 << i)) { if (f++) pr(" + "); pr(t[i]); } }
static void bits(int v) { static const char *const n[8] = { "busy", "index", "track 0", "CRC", "RNF", "bit 5", "WRITE PROT", "motor" }; int b, f = 0; for (b = 7; b >= 0; b--) if (v & (1 << b)) { if (f++) pr(", "); pr(n[b]); } }
static void buslog(struct ev *e) { static const char *const rn[5] = { "status", "track", "sector", "data", "" }; static const char *const wn[3] = { "at track 0", "at track 40", "no drive selected" }; int b, f = 0;
    if (e->k & K_BUS) { if (e->sec == 4) { pr(NL "  DMA address counter: $"); hex(((u32)e->nb << 16) | e->got, 6); pr("," NL "  not $"); hex(((u32)e->off << 16) | e->want, 6); pr(NL); return; }
        pr(NL "  1772 "); pr(rn[e->sec]); pr(" register: $"); hex(e->got, 2); pr(", not $"); hex(e->want, 2); pr(NL "  wrong data line: "); for (b = 7; b >= 0; b--) if ((e->want ^ e->got) & (1 << b)) { if (f++) pr(","); pr("D"); num(b); }
        if (e->sec) { pr(NL "  "); if (e->tries == 4) pr("all 4 reads: written wrong"); else { num(e->tries); pr(" of 4 reads: read wrong"); } } else pr(" (read again: right)"); pr(NL); return; }
    if (e->sec == 5) { pr(NL "  index pulse: "); if (e->nb) { num(e->nb * 5); pr(" ms apart, not 200"); } else pr("none"); pr(NL); return; }
    pr(NL "  drive lines, "); pr(wn[e->sec - 1]); pr(NL "  $"); hex(e->got, 2); pr(", not $"); hex(e->want, 2); pr(": "); bits((e->want ^ e->got) & 0x5f); pr(NL "  "); pr(e->tries == 99 ? "not as in the first pass" : e->tries == 1 ? "for one look only" : "for longer than one look"); pr(NL); }
static void report(u32 pass) { int i; struct ev *e; u32 shown = 0; static u32 total;
    for (i = 0; i < nev; i++) { e = &evs[i]; total++; quiet_scr = shown++ >= 4;   /* all in the log, a few on the screen */
        if (total > 400) { if (total == 401) pr("(over 400 errors: now only counted)" NL); continue; }
        pr("\r"); pr("Pass "); num(pass); pr(" "); pr(ln[e->load]); if (e->op == 3 && (e->k & (K_BUS | K_LINE))) { buslog(e); continue; } pr(e->op == 4 ? " format" : e->op == 2 ? " seek" : e->op ? " write" : " read"); pr(" T"); num(e->trk); pr("/"); num(e->side); if (e->sec) { pr("/"); num(e->sec); } if (e->trk == 79 && e->op == 1) ; else pr(NL "  "); if (e->trk == 79 && e->op == 1) ; else if ((e->k & K_SEEK) && e->got == 0xffff) pr("no track number could be read"); else kindtxt(e->k);
        if (e->trk == 79 && e->op == 1) { pr(NL "  (its progress note can't be written)" NL); continue; }
        lg("  ("); quiet_scr++; num(e->at / 200); quiet_scr--; lg(" s after the start)");
        if ((e->k & K_DEAD) && e->fix == 4) { pr(NL "  came back after the head went to" NL "  track 0 and back" NL); continue; }
        if (e->k & K_DEAD) { static const char *const w[4] = { "other side of it: ", "next track, same side: ", "track 0, same side: ", "track 0, other side: " }; int j;
            pr(NL "  tested all right before: "); num(e->was); pr("x"); pr(NL "  disk turning: "); pr(e->idx >= 4 ? "yes" : "NO"); pr(" ("); num(e->idx); pr(" index pulses)"); pr(NL "  track 0 sensor: "); pr(e->t0 ? "found" : "NOT FOUND");
            for (j = 0; j < 4; j++) if (e->r[j] != 0xfffe) { pr(NL "  "); pr(w[j]); pr((j == 1 ? e->r[1] == 1 : e->r[j] == (j ? 0 : e->trk)) ? "reads" : "NOTHING"); }
            if (e->back == 0xffff) { static const char *const fx[4] = { "", "FORMATTED: READS AGAIN (marks wiped)", "formatted: STILL DEAD (bad spot)", "formatting it did not work" }; pr(NL "  did not come back"); if (e->fix) { pr(NL "  "); pr(fx[e->fix]); } } else { pr(NL "  came back after "); num(e->back); pr(" s"); } pr(NL); continue; }
        if ((e->k & K_WP) && e->op == 1) { pr(NL "  but it is NOT write protected"); if (e->dst & 0x40) pr("," NL "  the line stayed wrong for a moment"); e->dst &= 7; }
        if ((e->k & K_FMT) && e->where) pr(NL "  but it is NOT write protected");
        if ((e->sec || (e->k & K_FMT)) && !(e->k & K_TMO)) { pr(NL "  FDC $"); hex(e->fst, 2); pr(", DMA "); num(e->dst); }
        if (e->k & K_ADDR) { pr(NL "  address "); snum(e->adr - 512L); pr(" bytes off"); }
        if ((e->k & (K_DATA | K_COPY | K_GUARD)) && e->op != 4) { if (e->op == 0 && !wmode && (e->k & K_DATA)) pr(NL "  not the same as the first read");
            else if (e->where == 2 && (e->k & K_DATA)) { pr(NL "  holds the sector "); num(e->got >> 8); pr("/"); num((e->got >> 4) & 15); pr("/"); num(e->got & 15); pr(e->got == e->want ? " of an earlier write" : ""); }
            else { pr(NL "  "); if (e->k & K_GUARD) pr(e->where ? "in front, " : "behind, "); if (e->k & K_COPY) pr(e->where ? "blitter's, " : "CPU's, "); pr("byte "); num(e->off); pr(": $"); hex(e->got, 4); pr(", not $"); hex(e->want, 4);
                if (e->k & K_DATA) { pr(NL "  "); num(e->nb); pr(" words wrong"); if (e->shift < 0) { pr(", "); num(-e->shift); pr(" bytes lost there"); } if (e->shift > 0) { pr(", "); num(e->shift); pr(" bytes extra there"); } } } }
        if (e->k & K_SEEK) { if (e->got != 0xffff) { pr(NL "  the head is on track "); num(e->got); } }
        if (e->sec && !(e->k & K_FMT)) { pr(NL "  "); if (e->good) { pr("right on try "); num(e->tries + 1); if (e->op == 0 && e->tries > 3) pr(", after going to track 0"); } else { if (!e->tries) pr("no track could be read, not retried"); else { pr("still wrong after "); num(e->tries + 1); pr(" tries"); } } }
        if (e->k & K_FMT) { pr(NL "  "); pr(e->good ? "all right the next time" : "wrong again, side left out now"); }
        pr(NL); }
    quiet_scr = 0; if (shown > 4) { cconws("("); { long k = logn; num(shown - 4); logn = k; } cconws(" more in the log)" NL); }
    if (evlost) { pr("("); num(evlost); pr(" more errors not listed)" NL); evlost = 0; } nev = 0; }
static u32 errs(int l) { return er[l] + ew[l] + ec[l] + edead[l]; }
static u32 lerrs(void) { u32 n = 0; int i; for (i = 0; i < NL_; i++) n += lerr[i]; return n; }

void floppytest(void) {
    int i, l, t, s, k, q, loads, stop = 0, wp = 0, cut = 0, dead = 0, blton = 0; long c; u32 pass = 0, bootsum = 0, tot, a, b, n1, n2; short x[2];
    supcall(j_init); x[0] = 0x19; onflop = tcall(1, x, 1) < 2;
    x[0] = 64; x[1] = -1; { long r = tcall(14, x, 2); if (tosv >= 0x102) { hasblt = (r & 2) != 0; blton = r & 1; } }
    cconws("\033E\033v"); lg(NL "=======================================" NL); pr("STEDMA 1.4 - floppy and 1772 tests" NL NL);
    pr("CPU 680"); hex(((cpu / 10) << 4) | (cpu % 10), 2); pr("  machine "); hex(mch, 8); pr("  TOS "); hex(tosv, 4); pr(NL "Blitter "); pr(!hasblt ? "none" : blton ? "there, on in TOS" : "there, off in TOS"); pr(", step rate "); num(rate); pr(NL);
    lg("Cookies:"); quiet_scr = 1; for (i = 0; i < nck; i++) { char z[6]; int j; z[0] = ' '; for (j = 0; j < 4; j++) { char h = (char)(cookies[i][0] >> (24 - 8 * j)); z[j + 1] = h < 32 || h > 126 ? '.' : h; } z[5] = 0; pr(z); pr("="); hex(cookies[i][1], 8); } pr(NL); quiet_scr = 0;
    if ((mch >> 16) == 3) { pr(NL "Not for the Falcon: other hardware." NL "Press a key." NL); nokeys(); key(); return; }
    if (multi) { pr(NL "MiNT or MagiC is running. Start this" NL "from plain TOS. Press a key." NL); nokeys(); key(); return; }
    c = 2 * MSEC * 512L + 2 * G + 512 + 2 * CN + 2 * BN + 9000; wb = (u8 *)Malloc(c + 16); if ((long)wb < 1000 || (u32)wb + c > 0xe00000UL) { pr("Not enough ST-RAM. Press a key." NL); nokeys(); key(); return; }
    wb = (u8 *)(((u32)wb + 15) & ~15UL); rb = wb + MSEC * 512L + G; sb = rb + MSEC * 512L + G; cs = sb + 512; cd = cs + CN; bs = cd + CN; bd = bs + BN; fb = bd + BN;
    if (onflop) { if (flop(8, sb, 1, 0, 0, 1)) { pr("Can't read the disk in A:. Press a key." NL); nokeys(); key(); return; } bootsum = sum(sb); }

    pr(NL "W  write and read. Needs a disk with NO" NL "   FILES on it. Finds the most." NL "R  read only. Any disk, no writing." NL "B  only the 1772 chip bus and the drive" NL "   lines. Writes nothing." NL "Esc  quit" NL NL "W, R, B or Esc: ");
    nokeys(); do { k = key(); if (k == 27) return; k &= 0xdf; } while (k != 'W' && k != 'R' && k != 'B'); wmode = k == 'W'; bmode = k == 'B'; pr(wmode ? "W" NL : bmode ? "B" NL : "R" NL);
    if (bmode) { pr(NL "Leave a disk in A: if you can (any one)" NL); goto ready; }
again:
    pr(NL "Put the test disk in drive A: and press" NL "SPACE (Esc quits)" NL); nokeys(); do { k = key(); if (k == 27) return; } while (k != ' ');
    k = lookdisk();
    if (onflop && k < 3 && !flop(8, sb, 1, 0, 0, 1) && sum(sb) == bootsum && wmode) { pr("That is still the STEDMA disk." NL); goto again; }
    if (wmode && k == 1) { pr("There are FILES on that disk. Left" NL "alone. Use an empty one, or R mode." NL); goto again; }
    if (wmode && k >= 2) { pr(k == 2 ? "Not a normal ST disk." NL : "That disk can't be read." NL); pr("Format it? ALL ON IT IS LOST (Y/N) "); nokeys(); do { k = key() & 0xdf; } while (k != 'Y' && k != 'N'); pr(k == 'Y' ? "Y" NL : "N" NL); if (k == 'N') goto again;
        k = format() ? lookdisk() : 4; if (k) { pr(NL "Reads back as "); num(k); pr(" (1 files, 2 not a normal" NL "disk, 3 unreadable, 4 format error)" NL); pr("Formatting failed. Try another disk. If" NL "that fails too, that is a result: note" NL "it." NL); goto again; } }
    if (!wmode && k >= 2) { spt = 9; sides = 2; pr("Not a normal ST disk. Taken as 2 sides," NL "9 sectors." NL); }
    pr("Disk: "); num(sides); pr(sides == 2 ? " sides, " : " side, "); num(spt); pr(" sectors" NL);
ready:
    for (c = 0; c < CN / 2; c++) ((u16 *)cs)[c] = rand16();   /* here, as formatting uses that memory */
    for (c = 0; c < BN / 2; c++) ((u16 *)bs)[c] = rand16();
    supcall(j_start); if (r_st) pr("THE HEAD DOES NOT FIND TRACK 0" NL);
    supcall(j_speed); if (r_revs == 6 && r_rev) { u32 v = (6UL * 60 * 200 * 10 + r_rev / 2) / r_rev; pr("Drive speed "); num(v / 10); pr("."); num(v % 10); pr(" rpm (within 1.5)" NL); } else { pr("Drive speed not known, index pulses: "); num(r_revs + 1); pr(NL); }
    a_idx = r_revs == 6; if (bmode) goto go;
    supcall(j_rbox);
    if (r_box.magic == BOXM && !r_box.done) { cut = 1; pr(NL "THE LAST RUN ON THIS DISK WAS CUT OFF" NL "(reset, crash or power off): pass "); num(r_box.pass); pr("," NL "load '"); pr(ln[r_box.load < NL_ ? r_box.load : 0]); pr("', "); num(r_box.errs); pr(" errors before it" NL); }
    if (wmode) { a_box = r_box; if (r_box.magic != BOXM) { a_box.magic = 0; a_box.done = 1; } supcall(j_box); if (r_wp) { pr(NL "That disk is WRITE PROTECTED." NL); cut = 0; goto again; } }   /* writes back what was there */
    if (wmode && spt <= 10) { pr("Looking at every track, please wait"); ndead = 0; for (t = 1; t < 79 && ndead <= 20; t++) { a_lt = t; supcall(j_look); for (s = 0; s < 2; s++) if ((k = (r_st >> (s * 4)) & 15) != 0) { static const char *const fx[4] = { "", "FORMATTED: READS AGAIN (marks wiped)", "formatted: STILL DEAD (bad spot)", "formatting it did not work" };
            if ((k & 3) != 1) ndead++; pr(NL "T"); num(t); pr("/"); num(s); pr(": no sectors to be found" NL "  "); pr(fx[k & 3]); } } if (ndead > 20) { stop = dead = 1; pr(NL "More than 20 dead sides: stopped" NL); } else pr(NL "Done." NL); }
go: loads = hasblt ? NL_ : 2; if (!hasblt) pr("No blitter: only the first two loads" NL);
    pr(NL "Running. SPACE or Esc stops, after the" NL "track it is on. Errors, pass by pass:" NL); if (bmode) pr("chip bus and drive lines" NL); else { pr("quiet, CPU"); if (hasblt) pr(" / blitter shared, bursts," NL "with CPU"); pr(" / head / chip bus, lines" NL); } if (!onflop && !savelog()) pr("(STEDMA.LOG can't be written)" NL);
    nokeys(); a_seed = runid & 0xffff; supcall(j_go);

    while (!stop && bmode) { pass++;
        for (l = 0; l < loads && !stop; l++) { a_load = l; a_len = 300; supcall(j_regs); a_len = 90; supcall(j_lines); if (nev) report(pass); if (haskey()) { q = key(); if (q == ' ' || q == 27) stop = 1; } }
        { long keep = logn; cconws("\r"); num(pass); pr(": "); num(nreg); pr(" bus, "); num(nln); pr(" line: "); num(lerrs()); pr(" "); if (onflop || pass % 10) logn = keep; else { lg(NL); savelog(); } } }
    while (!stop) { pass++;
        for (l = 0; l < loads && !stop; l++) {
            if (wmode) { a_box.magic = BOXM; a_box.run = runid; a_box.pass = pass; a_box.load = l; a_box.trk = 0; a_box.done = 0; for (tot = 0, i = 0; i < NL_; i++) tot += errs(i); a_box.errs = tot + esk + ert0; supcall(j_box); if (r_wp) { wp = stop = 1; break; } if (!a_boxok) { newev(K_TMO, l, 1, 79, 1, 9); ew[l]++; } }
            for (i = 0; i < 3 && !stop; i++) { t = 1 + rand16() % 78; a_seed++;
                for (s = 0; s < sides && !stop; s++) { a_load = l; a_trk = t; a_side = s; if (skip[t * 2 + s]) continue;
                    if (wmode) { a_op = 1; supcall(j_track); if (r_wp) { wp = stop = 1; break; } if (r_gone) { for (ndead = 0, q = 0; q < 160; q++) ndead += skip[q]; if (r_dead >= 3 || ndead > 20) { stop = dead = 1; break; } if (haskey()) { q = key(); if (q == ' ' || q == 27) stop = 1; } continue; } }
                    a_op = 0; supcall(j_track); if (haskey()) { q = key(); if (q == ' ' || q == 27) stop = 1; }
                    if (r_dead >= 3) { stop = dead = 1; } } }
            if (!stop) { a_load = l; a_len = 100; supcall(j_regs); a_len = 60; supcall(j_lines); }
            if (!stop && wmode && spt <= 10) { do { a_trk = 1 + rand16() % 78; a_side = sides == 2 ? (rand16() >> 5) & 1 : 0; } while (skip[a_trk * 2 + a_side]); supcall(j_fmt); }
            if (nev) report(pass); }
        if (!stop) { supcall(j_seeks); if (nev) report(pass); }
        { long keep = logn; cconws("\r"); num(pass); pr(":"); for (l = 0; l < loads; l++) { pr(l == 2 ? " / " : " "); num(errs(l)); } pr(" / "); num(esk + ert0); pr(" / "); num(lerrs()); pr(" "); if (onflop && pass % 20) logn = keep; else lg(NL); if (!onflop) savelog(); } }

    if (wp) pr(NL "THE DISK IS WRITE PROTECTED." NL);
    if (dead) pr(NL "STOPPED: too much can't be read." NL "Is the disk still in?" NL);
    pr(NL NL "Totals, "); num(pass); pr(pass == 1 ? " pass" : " passes"); tot = a = b = n1 = n2 = 0; if (bmode) { pr(NL); goto chips; } pr(NL "              sectors      errors" NL "             wrote  read   wr  rd copy" NL);
    for (tot = 0, a = b = n1 = n2 = 0, l = 0; l < loads; l++) { pr(ln[l]); numw(nw[l], 6); numw(nr[l], 6); numw(ew[l], 5); numw(er[l], 4); numw(ec[l], 5); pr(NL); tot += errs(l); if (l < 2) { a += errs(l); n1 += nw[l] + nr[l]; } else { b += errs(l); n2 += nw[l] + nr[l]; } }
    for (l = 0; l < loads; l++) if (edead[l]) { pr(ln[l]); pr(": "); num(edead[l]); pr(" x a side went dead" NL); }
    pr("Head moves checked "); num(nsk); pr(", wrong "); num(esk); if (ert0) { pr(", no track 0: "); num(ert0); } pr(NL); tot += esk + ert0;
chips:
    pr("1772 registers: "); num(nreg); pr(" reads, "); num(breg); pr(" wrong" NL); if (breg) { pr("  ("); num(wrw); pr(" x written wrong, "); num(rdw); pr(" read wrong)" NL); }
    pr("1772 status:    "); num(nst); pr(" x, misread "); num(bst); pr(NL "DMA address:    "); num(nda); pr(" x, wrong "); num(bda); pr(NL "Drive lines:    "); num(nln); pr(" looks, wrong "); num(bln); pr(NL);
    if (nfm) { pr("Formatted:      "); num(nfm); pr(" sides, wrong "); num(bfm); pr(NL); } if (nfwp) { pr("False write protect: "); num(nfwp); pr(" x" NL); }
    for (k = 0, i = 7; i >= 0; i--) if (wbit[i]) { if (!k++) pr("Wrong bits:"); pr(" D"); num(i); pr("="); num(wbit[i]); } if (k) pr(NL);
    for (k = 0, i = 7; i >= 0; i--) if (lbit[i]) { if (!k++) pr("Wrong lines:"); pr(NL "  "); bits(1 << i); pr(": "); num(lbit[i]); } if (k) pr(NL);
    quiet_scr = 1; pr("Status byte at track 0 $"); hex(dsl[0][0], 2); pr(", track 40 $"); hex(dsl[1][0], 2); pr(", no drive selected $"); hex(dsl[2][0], 2); pr(NL); quiet_scr = 0;
    if (lerrs()) { pr("Bus and line errors per load:" NL); for (l = 0; l < loads; l++) { pr("  "); pr(ln[l]); pr(" "); num(lerr[l]); pr(NL); if (l < 2) a += lerr[l]; else b += lerr[l]; } } tot += lerrs();
    for (k = 0, t = 0; t < 160; t++) if (skip[t]) { if (!k++) pr("Left out as dead:"); pr(" "); num(t / 2); pr("/"); num(t & 1); } if (k) pr(NL);
    if (bmode) goto result;
    for (a_side = 0, l = 0; l < loads; l++) { a_side += nrec[l]; r_st = nbadw[l]; if (nrec[l] || nbadw[l]) { pr(ln[l]); pr(": "); num(nrec[l]); pr(" right on a later try, "); num(nbadw[l]); pr(" never" NL); } }
    quiet_scr = 1; for (i = 0; i < NK; i++) if (kinds[i]) { pr("  "); kindtxt(1 << i); pr(": "); num(kinds[i]); pr(NL); }
    if (wmode) { pr("DMA address after a write:"); for (i = 0; i < 6 && wadr[i].n; i++) { pr(" "); snum(wadr[i].d); pr(" x"); num(wadr[i].n); } pr(NL); }
    for (k = 0, t = 0; t < 80; t++) for (s = 0; s < 2; s++) for (i = 1; i <= spt; i++) if (bad[IX(t, s, i)] >= 2) { if (!k++) pr("Failed more than once, may be the disk:"); if (k < 60) { pr(" "); num(t); pr("/"); num(s); pr("/"); num(i); } } if (k) pr(NL);
    quiet_scr = 0;
result:
    pr(NL "RESULT: "); if (tot) { num(tot); pr(tot == 1 ? " ERROR" NL : " ERRORS" NL); if (hasblt && bmode) { pr("Blitter not used: "); num(a); pr(", busy: "); num(b); pr(NL); } else if (hasblt) { pr("Blitter not used: "); num(a); pr(" in "); num(n1); pr(" sectors" NL "Blitter busy:     "); num(b); pr(" in "); num(n2); pr(" sectors" NL); } }
    else if (bmode) pr("PASS. No errors." NL); else { s = 0; for (l = 0; l < loads; l++) if (!nr[l]) s = 1; pr(wp ? "nothing tested" NL : s ? "no errors, but stopped before" NL "every load had its turn" NL : "PASS. No errors." NL); }
    if (cut) pr("(and the run before was cut off)" NL);
    if (wmode && !wp) { a_box.done = 1; supcall(j_box); }
    supcall(j_end);
    if (lost_log) pr("(log was full: the end is missing)" NL);
    if (!onflop) { pr(savelog() ? NL "Saved in STEDMA.LOG. Press a key." NL : NL "Can't write STEDMA.LOG. Take a" NL "photo of this. Press a key." NL); nokeys(); key(); return; }
    if (bmode && !flop(8, sb, 1, 0, 0, 1) && sum(sb) == bootsum && savelog()) { cconws(NL "Saved in STEDMA.LOG. Press a key." NL); nokeys(); key(); return; }
    pr(NL "Put the STEDMA disk back in A: and" NL "press SPACE to save the log (Esc: no)" NL);
    for (;;) { nokeys(); do k = key(); while (k != ' ' && k != 27); if (k == 27) return;
        if (flop(8, sb, 1, 0, 0, 1)) { cconws("That disk can't be read. Again: SPACE" NL); continue; } if (sum(sb) != bootsum) { cconws("That is another disk. Swap, then SPACE" NL); continue; }
        if (savelog()) { cconws("Saved. Press a key." NL); nokeys(); key(); return; } cconws("Can't write STEDMA.LOG (disk full or" NL "write protected?). SPACE tries again." NL); }
}
