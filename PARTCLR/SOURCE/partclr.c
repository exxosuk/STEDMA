/* Copyright (C) 2026 exxos (www.exxosforum.co.uk)
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Free software under the GNU GPL, version 3 or later, with added terms: credit must be kept and changed versions marked.
 * See LICENSE and ADDITIONAL-TERMS.txt. There is NO WARRANTY of any kind. */
/* partclr.c - PARTCLR.PRG 1.0 (22 Dec 2026): puts ONE hard disk partition back to "just formatted" (quick format).
 * What it does: asks the hard disk driver for the partition's layout, checks it makes sense, shows what is on it, asks twice,
 *   then clears both FATs and the root folder of that one partition and reads everything back to check it. It can do several
 *   partitions in a row and then stops, asking for a RESET, because TOS still remembers the old folders until then.
 * What it never writes: the partition table, the partition's own boot sector, and anything on any other drive letter. All
 *   reads and writes are Rwabs on the chosen drive letter, so the driver itself keeps them inside that partition.
 * It refuses: to run under MiNT or MagiC, A and B, the drive the ST booted from, the drive it was started from, FAT12 and FAT32, and any partition whose
 *   layout figures do not add up. Files are not wiped, only forgotten (as with any quick format). The volume name goes too.
 * Triggered by: run by hand. Reads: bootdev $446, the chosen drive. Writes: the chosen drive, PARTCLR.LOG in its own folder.
 * No direct hardware access, nothing stays resident. Built by build.sh with crt0.S. Made for use after STEDMA.PRG. */
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned long u32;
extern long tcall(long trap, const short *args, long n);
extern void supcall(void (*f)(void));
/* no libgcc (it holds 68020 code): own multiply and divide */
u32 __mulsi3(u32 a, u32 b) { u32 r = 0; while (b) { if (b & 1) r += a; a <<= 1; b >>= 1; } return r; }
static u32 dm(u32 n, u32 d, u32 *rem) { u32 q = 0, r = 0; int i; for (i = 31; i >= 0; i--) { r = (r << 1) | ((n >> i) & 1); if (r >= d) { r -= d; q |= 1UL << i; } } *rem = r; return q; }
u32 __udivsi3(u32 a, u32 b) { u32 r; return dm(a, b, &r); }
u32 __umodsi3(u32 a, u32 b) { u32 r; dm(a, b, &r); return r; }
long __divsi3(long a, long b) { return (long)__udivsi3((u32)a, (u32)b); }   /* only used on positive numbers here */
long __modsi3(long a, long b) { return (long)__umodsi3((u32)a, (u32)b); }

#define HI(x) ((short)((u32)(x) >> 16))
#define LO(x) ((short)(u32)(x))
static long g1(int f, long a) { short s[3]; s[0] = f; s[1] = HI(a); s[2] = LO(a); return tcall(1, s, 3); }
static void cconws(const char *s) { g1(9, (long)s); }
static int key(void) { short s = 7; return (int)(tcall(1, &s, 1) & 0xff); }
static void drain(void) { short s = 0x0b; while (tcall(1, &s, 1)) key(); }   /* throw away keys typed earlier */
static long Malloc(long n) { short s = 0x30, m[4]; u16 v = (u16)tcall(1, &s, 1); v = (v >> 8) | (v << 8);
    if (v >= 0x19) { m[0] = 0x44; m[1] = HI(n); m[2] = LO(n); m[3] = 0; { long r = tcall(1, m, 4); if (r > 0) return r; } }
    return g1(0x48, n); }
static long Fcreate(const char *n) { short s[4]; s[0] = 0x3c; s[1] = HI(n); s[2] = LO(n); s[3] = 0; return tcall(1, s, 4); }
static long Fopen(const char *n, int m) { short s[4]; s[0] = 0x3d; s[1] = HI(n); s[2] = LO(n); s[3] = m; return tcall(1, s, 4); }
static long Fclose(int h) { short s[2]; s[0] = 0x3e; s[1] = h; return tcall(1, s, 2); }
static long Frw(int f, int h, long n, void *b) { short s[6]; s[0] = f; s[1] = h; s[2] = HI(n); s[3] = LO(n); s[4] = HI(b); s[5] = LO(b); return tcall(1, s, 6); }
static long Fseek(long o, int h, int m) { short s[5]; s[0] = 0x42; s[1] = HI(o); s[2] = LO(o); s[3] = h; s[4] = m; return tcall(1, s, 5); }
static char logb[12000]; static int logn; static char logname[] = "PARTCLR.LOG";
static void lg(const char *s) { while (*s && logn < (int)sizeof logb) logb[logn++] = *s++; }
static void pr(const char *s) { cconws(s); lg(s); }
static void flushlog(void) { long h; if (!logn) return; h = Fopen(logname, 2); if (h < 0) h = Fcreate(logname); if (h < 0) return;   /* 1.1: always added to the end */
    Fseek(0, (int)h, 2); Frw(0x40, (int)h, logn, logb); Fclose((int)h); logn = 0; }
static void num(u32 v) { char b[12]; int i = 11; b[11] = 0; do { b[--i] = '0' + (char)(v % 10); v /= 10; } while (v); pr(b + i); }
#define NL "\r\n"

static int bootdev; static int multi;
static void j_boot(void) { u32 *j = *(u32 *volatile *)0x5a0; bootdev = *(volatile u16 *)0x446; if (j) while (j[0]) { if (j[0] == 0x4d694e54UL || j[0] == 0x4d616758UL) multi = 1; j += 2; } }   /* MiNT, MagX cookies */
static int dn; static u8 *wb, *rb;
static long rwabs(int wr, void *b, int n, u32 rec) { short s[7]; int i; long r = -1; s[0] = 4; s[1] = wr; s[2] = HI(b); s[3] = LO(b); s[4] = n; s[5] = (short)rec; s[6] = dn;
    for (i = 0; i < 3 && r; i++) r = tcall(13, s, 7);
    return r; }
/* volatile: gcc joins two byte reads into one word read, an address error on a 68000 when p is odd */
static u16 le2(const u8 *q) { const volatile u8 *p = q; u16 a = p[0], b = p[1]; return a | (b << 8); }
static void err(long e) { pr("driver error -"); num((u32)-e); pr(NL); }

/* one partition: 1 = cleared and checked, 0 = nothing written, -1 = something went wrong while writing */
static int clr(char d) { u16 *b, rs, cs, rd, fs, f2, dr, nc; u32 f1, r, mb; int nf, i, k, n, shown = 0, pass; long e; short s[2]; char t[2]; u8 media = 0xf8;
    s[0] = 10; if (!((tcall(13, s, 1) >> dn) & 1)) { pr("There is no drive with that letter." NL); return 0; }
    s[0] = 7; s[1] = dn; b = (u16 *)tcall(13, s, 2);
    if (!b) { pr("The driver can't read its layout." NL "Nothing written." NL); return 0; }
    rs = b[0]; cs = b[1]; rd = b[3]; fs = b[4]; f2 = b[5]; dr = b[6]; nc = b[7];
    nf = (b[8] & 2) ? 1 : 2; f1 = nf == 2 ? (u32)f2 - fs : f2;
    pr("Sectors of "); num(rs); pr(", "); num(cs); pr(" per cluster" NL "FAT "); num(fs); pr(" sectors, root "); num(rd); pr(", clusters "); num(nc); pr(NL);
    if (!(b[8] & 1)) { pr("Not a FAT16 partition. Nothing written." NL); return 0; }
    /* the figures must agree with each other: this is what stops a damaged boot sector sending writes to the wrong place */
    if (rs < 512 || rs > 16384 || (rs & (rs - 1)) || !cs || (cs & (cs - 1)) || cs > 128 || b[2] != (u16)(rs * cs) || !rd || !fs || !nc
        || (nf == 2 && f2 <= fs) || f1 < 1 || f1 > 64 || (u32)f2 + fs + rd != dr || (u32)fs * rs < ((u32)nc + 2) * 2 || (u32)fs * rs > 140000UL + rs || (u32)rd * rs > 262144UL) {
        pr("Those figures don't add up: its boot" NL "sector may be damaged. Nothing written." NL); return 0; }
    if ((e = rwabs(0, rb, 1, 0)) != 0) { pr("Can't read it: "); err(e); return 0; }
    if (le2(rb + 11) != rs || rb[13] != cs || le2(rb + 22) != fs || (u32)le2(rb + 17) * 32 != (u32)rd * rs)
        pr("(boot sector and driver use different" NL " sector sizes, going by the driver)" NL);
    if (rb[21] >= 0xf0) media = rb[21];
    mb = ((u32)nc * (cs * (rs / 512))) / 2048; pr("Size: about "); num(mb); pr("MB" NL "In the root folder now:" NL);
    for (r = 0, k = 0; r < rd; r++) { if (rwabs(0, rb, 1, f1 + (u32)nf * fs + r)) { pr("  (can't be read)" NL); break; }
        for (i = 0; i < (int)rs; i += 32) { if (!rb[i]) goto listed; if (rb[i] == 0xe5) continue; k++;
            if (shown < 8) { char nm[16]; int j; shown++; for (j = 0; j < 11; j++) nm[j] = rb[i + j] >= 32 && rb[i + j] < 127 ? rb[i + j] : '?'; nm[11] = 0; pr("  "); pr(nm); if (rb[i + 11] & 8) pr("  (disk name)"); else if (rb[i + 11] & 16) pr("  (folder)"); pr(NL); } } }
listed:
    if (!k) pr("  nothing" NL); else if (k > shown) { pr("  and "); num(k - shown); pr(" more" NL); }
    t[0] = d; t[1] = 0;
    pr(NL "EVERYTHING ON "); pr(t); pr(": WILL BE LOST." NL "Other drives are not touched." NL "Clear it? (Y/N) ");
    drain(); do { k = key(); if (k == 27) k = 'N'; k &= 0xdf; } while (k != 'Y' && k != 'N');   /* Y, not the drive letter: a held key repeats */
    if (k == 'N') { pr("N - left alone" NL); return 0; }
    pr("Y" NL "Clearing..." NL);
    n = 16384 / rs;
    for (pass = 0; pass < 2; pass++) {   /* 0 writes, 1 reads back and compares */
        u32 end = f1 + (u32)nf * fs + rd;
        if (pass) pr("Checking..." NL);
        for (r = f1; r < end; r += k) { int c, q;
            k = n; if (r + k > end) k = (int)(end - r);
            for (i = 0; i < 16384; i++) wb[i] = 0;
            for (c = 0; c < nf; c++) { u32 h = f1 + (u32)c * fs; if (h >= r && h < r + k) { q = (int)(h - r) * rs; wb[q] = media; wb[q + 1] = wb[q + 2] = wb[q + 3] = 0xff; } }
            if (!pass) e = rwabs(1, wb, k, r);
            else { for (i = 0; i < 16384; i++) rb[i] = 0xee; e = rwabs(0, rb, k, r); }
            if (e) { pr("FAILED at sector "); num(r); pr(": "); err(e); return -1; }
            if (pass) for (i = 0; i < k * (int)rs; i++) if (rb[i] != wb[i]) { pr("FAILED: sector "); num(r + i / rs); pr(" reads back wrong" NL "at byte "); num(i % rs); pr("." NL "The drive or its DMA is losing data: fix" NL "that first, then run this again." NL); return -1; } } }
    pr("DONE: "); pr(t); pr(": is empty, and checked." NL); return 1; }

void cmain(void) { int k, wrote = 0, home; short s = 0x19; char t[2]; t[1] = 0;
    supcall(j_boot); home = (int)tcall(1, &s, 1);
    cconws("\033E\033v"); lg(NL "----------------------------------------" NL); pr("PARTCLR 1.0 - empty one partition" NL NL "Clears the FATs and root folder of the" NL "drive you pick. The partition table and" NL "all other drives are left alone." NL);
    if (multi) { pr(NL "MiNT or MagiC is running. Start this from" NL "plain TOS. Nothing written." NL NL "Press a key." NL); drain(); key(); return; }
    wb = (u8 *)((Malloc(33000L) + 15) & ~15L); if ((long)wb < 1000) { pr("Not enough memory" NL); key(); return; } rb = wb + 16384;
    for (;;) {
        pr(NL "Drive letter (C-P), Esc quits: "); drain();
        do { k = key(); if (k == 27) goto out; k &= 0xdf; } while (k < 'C' || k > 'P');
        t[0] = k; pr(t); pr(NL); dn = k - 'A';
        if (dn == bootdev) pr("The ST booted from that drive. Boot from" NL "floppy to clear it. Nothing written." NL);
        else if (dn == home) pr("PARTCLR was started from that drive." NL "Run it from another. Nothing written." NL);
        else if (clr(k)) wrote = 1;
        if (wrote) flushlog(); }
out:
    pr(NL); flushlog();
    if (wrote) { cconws("Saved in PARTCLR.LOG." NL NL "NOW PRESS RESET. TOS still remembers the" NL "old folders and could write them back." NL); for (;;) ; }
}
