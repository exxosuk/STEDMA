/* Copyright (C) 2026 exxos (www.exxosforum.co.uk)
 * Licence: LICENSE.TXT. Private, non-commercial use only; credit must be kept; changed or reused code must be published
 * in full under the same licence; nothing may be sold. There is NO WARRANTY of any kind. */
/* stedma.c - STEDMA.PRG 1.5 (28 Dec 2026): looks for the classic STE "bad DMA" fault on an ACSI hard drive.
 * What it does, on the drive letter you choose:
 *   1. Makes one 16KB file, X:\STEDMA.TST, through the installed hard disk driver, then reads it straight off the disk.
 *   2. Makes 24 folders, 24 files and a small file in the root folder through the driver, as the desktop does when folders are made and the desktop is
 *      saved. Makes TOS forget what it has in memory (as closing and opening a window with Esc does), checks every name, folder and file off the disk, deletes
 *      them all, and checks that the FAT and the root folder are as they were before.
 *   3. Overwrites STEDMA.TST's own sectors with its own ACSI writes, sending the command bytes four ways: 16-bit with a
 *      pause, 16-bit, and 32-bit (move.l, the way Atari told driver writers to do it, and the one that triggers the
 *      fault: Christian Zietz, chzsoft.de). Every write is read back and compared; lost bytes are counted.
 *   Q, quick test: 5 rounds of 2, then 250 of each write in 3. L, long test: one round of 2 and 10 of each write (and of the driver's own, with Rwabs) take
 *   turns until a key is pressed. If a folder round goes wrong, no more are made (the partition is damaged) and the other writes carry on.
 * 1.5: Q and L in place of F and the old heat loop, which made no folders. New in the folder test: TOS has to read the disk again before the check (it could
 *   answer from its own buffers before), the FAT and root folder check, the root folder file, and a second look at anything wrong, to tell a bad read from
 *   a bad write. The long test shows the time, logs it for every failure and every 10 minutes, and counts how many bytes were lost each time.
 * 1.4: the floppy and 1772 tests (A), which were a program of their own (FLOPTEST), are in floppy.c.
 * 1.3: chip check (C). The idea of watching the address counter comes from BADDMA by Atarinside (github.com/Atarinside/BADDMA); the code here is
 *   STEDMA's own. Watches the DMA address counter ($FF8609/0B/0D) instead of a disk. The counter must stand still while the DMA chip's
 *   sector count register is written; on a machine with the fault it steps on by itself. Only that register is used, so no command and no data
 *   goes to any drive, and always in the memory to drive direction, so no memory is changed. The same check also takes turns in the loop and
 *   runs in the full test, to compare it with real writes. The disk write code is unchanged since 1.1.
 * 1.2, for release: refuses a Falcon (no ACSI, other hardware at these addresses) and MiNT / MagiC, warns on the boot drive. The DMA code is as 1.1.
 *   Use at your own risk.
 * Safety: a sector is only written if it was read first and holds this run's signature, so only STEDMA.TST is written
 *   directly. Step 2 uses the normal file system: on a faulty machine that can damage the partition. Use a spare one.
 * Triggered by: run by hand. Reads: partition tables, the chosen drive. Writes: STEDMA.TST, STEDMA.INF and STEDMA.DIR on the chosen
 *   drive (deleted at the end unless something failed), STEDMA.LOG in the folder it was started from
 *   (C: only when that is a floppy).
 * Hardware used: $FFFF8604/06/09/0B/0D (DMA, the last three also read back), $FFFFFA01 (MFP GPIP), flock $43E, hz_200 $4BA. hdv_bpb $472, hdv_rw $476 and
 *   hdv_mediach $47E are taken for a moment by mchange() in crt0.S and put back. Nothing stays resident.
 * Built by build.sh with crt0.S. ST-RAM buffers only. */
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned long u32;
extern long tcall(long trap, const short *args, long n);
extern void dcache_clr(long cpu);
extern void mchange(long dev);   /* crt0.S: TOS forgets what it has in memory of this drive */
extern void floppytest(void);   /* floppy.c: has its own menu, log and memory. Nothing else runs after it */
#define NS 16
#define BARRIER __asm__ volatile("" : : : "memory")
#define HDR 32
#define DMAD (*(volatile u16 *)0xffff8604)
#define DMAC (*(volatile u16 *)0xffff8606)
#define DMAL (*(volatile u32 *)0xffff8604)
#define GPIP (*(volatile u8 *)0xfffffa01)
#define HZ (*(volatile u32 *)0x4ba)
#define FLOCK (*(volatile u16 *)0x43e)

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
static void anykey(void) { short s = 0x0b; while (tcall(1, &s, 1)) key(); key(); }   /* throw away keys typed earlier */
extern void supcall(void (*f)(void));   /* all hardware access goes through this; no GEMDOS calls inside */
static long Malloc(long n) { short s = 0x30, m[4]; u16 v = (u16)tcall(1, &s, 1); v = (v >> 8) | (v << 8);
    if (v >= 0x19) { m[0] = 0x44; m[1] = HI(n); m[2] = LO(n); m[3] = 0; { long r = tcall(1, m, 4); if (r > 0) return r; } }
    return g1(0x48, n); }
static long Fcreate(const char *n) { short s[4]; s[0] = 0x3c; s[1] = HI(n); s[2] = LO(n); s[3] = 0; return tcall(1, s, 4); }
static long Fopen(const char *n, int m) { short s[4]; s[0] = 0x3d; s[1] = HI(n); s[2] = LO(n); s[3] = m; return tcall(1, s, 4); }
static long Fclose(int h) { short s[2]; s[0] = 0x3e; s[1] = h; return tcall(1, s, 2); }
static long Frw(int f, int h, long n, void *b) { short s[6]; s[0] = f; s[1] = h; s[2] = HI(n); s[3] = LO(n); s[4] = HI(b); s[5] = LO(b); return tcall(1, s, 6); }
static long Fdelete(const char *n) { return g1(0x41, (long)n); }
static long Dcreate(const char *n) { return g1(0x39, (long)n); }
static long Ddelete(const char *n) { return g1(0x3a, (long)n); }
static long Fseek(long o, int h, int m) { short s[5]; s[0] = 0x42; s[1] = HI(o); s[2] = LO(o); s[3] = h; s[4] = m; return tcall(1, s, 5); }
static long Fsfirst(const char *n, int a) { short s[4]; s[0] = 0x4e; s[1] = HI(n); s[2] = LO(n); s[3] = a; return tcall(1, s, 4); }
static long Fsnext(void) { short s = 0x4f; return tcall(1, &s, 1); }

static char logb[12000]; static int logn; static char logname[] = "STEDMA.LOG";
static void lg(const char *s) { while (*s && logn < (int)sizeof logb) logb[logn++] = *s++; }
static int quiet;   /* 1: to the log only */
static void pr(const char *s) { if (!quiet) cconws(s); lg(s); }
static void flushlog(void) { long h; if (!logn) return; h = Fopen(logname, 2); if (h < 0) h = Fcreate(logname); if (h < 0) return;   /* 1.1: always added to the end */
    Fseek(0, (int)h, 2); Frw(0x40, (int)h, logn, logb); Fclose((int)h); logn = 0; }
static void num(u32 v) { char b[12]; int i = 11; b[11] = 0; do { b[--i] = '0' + (char)(v % 10); v /= 10; } while (v); pr(b + i); }
static void hex(u32 v, int d) { char b[9]; int i; b[d] = 0; for (i = d - 1; i >= 0; i--) { b[i] = "0123456789ABCDEF"[v & 15]; v >>= 4; } pr(b); }
#define NL "\r\n"
/* time since the test started, from hz_200 */
static u32 t0, tn; static void j_time(void) { tn = HZ; }
static u32 secs(void) { supcall(j_time); return (tn - t0) / 200; }
static void d2(u32 v) { char b[3]; b[0] = '0' + (char)(v / 10); b[1] = '0' + (char)(v % 10); b[2] = 0; pr(b); }
static void hms(u32 s) { num(s / 3600); pr(":"); d2(s / 60 % 60); pr(":"); d2(s % 60); }
static void at(int row, int col) { char b[5]; b[0] = 27; b[1] = 'Y'; b[2] = (char)(32 + row); b[3] = (char)(32 + col); b[4] = 0; cconws(b); }
static int anykeys(void) { short s = 0x0b; int n = 0; while (tcall(1, &s, 1)) { key(); n = 1; } return n; }   /* takes them away */

static int multi, bootdev; static long cpu, mch; static u32 runid, nextio; static u8 *buf, *rb; static int adev = -1; static u32 asec; static int nsec;

static void rdcookies(void) { u32 *j = *(u32 **)0x5a0; cpu = 0; mch = 0; if (j) while (j[0]) { if (j[0] == 0x5f435055UL) cpu = j[1]; if (j[0] == 0x5f4d4348UL) mch = j[1]; if (j[0] == 0x4d694e54UL || j[0] == 0x4d616758UL) multi = 1; j += 2; } bootdev = *(volatile u16 *)0x446; }

/* ---------------- ACSI, supervisor mode ---------------- */
enum { M_PAUSE, M_WORD, M_LONG, M_LALL };   /* M_LALL: 32-bit for the sector count as well, nothing in between */
static void us10(void) { int i; for (i = 0; i < 16; i++) (void)GPIP; }
static void put(u8 d, u16 c, int mode) {
    if (mode >= M_LONG) DMAL = ((u32)d << 16) | c;
    else if (mode == M_WORD) { DMAD = d; __asm__ volatile("nop"); DMAC = c; }
    else { DMAD = d; us10(); DMAC = c; }
}
static int waitint(u32 t) { u32 e = HZ + t; while (GPIP & 0x20) if ((long)(HZ - e) > 0) return -1; return 0; }
static int __attribute__((noinline, noipa)) acsi(int dev, const u8 *cdb, int len, void *b, int n, int wr, int mode) {
    u16 c = wr ? 0x180 : 0x80; u32 a = (u32)b; int j, st = -1; u8 k[12];
    while ((long)(HZ - nextio) < 0) ;
    for (j = 0; j < len; j++) k[j] = cdb[j];
    k[0] |= dev << 5;
    /* the DMA chip reads and writes b behind the compiler's back: BARRIER stops it keeping or reordering buffer data */
    BARRIER; dcache_clr(cpu); FLOCK = 0xffff;
    *(volatile u8 *)0xffff860d = (u8)a; *(volatile u8 *)0xffff860b = (u8)(a >> 8); *(volatile u8 *)0xffff8609 = (u8)(a >> 16);
    DMAC = (c | 0x10) ^ 0x100; us10(); us10(); DMAC = c | 0x10; us10(); us10();
    if (mode == M_LALL) { DMAL = ((u32)n << 16) | (c | 8); c |= 10; }
    else { DMAD = n; us10(); c |= 8; DMAC = c; c |= 2; us10(); }
    for (j = 0; j < len - 1; j++) { put(k[j], c, mode); if (waitint(20)) goto out; }
    put(k[j], c & 0xff00, mode); if (waitint(600)) goto out;
    DMAC = c & ~0x100; us10(); st = DMAD & 0xff;
out:
    us10(); DMAC = 0x80; FLOCK = 0; nextio = HZ + 2; dcache_clr(cpu); BARRIER; return st;
}
static int rw1(int dev, u32 s, int n, void *b, int wr, int mode) { u8 c[11];
    if (s < 0x200000UL && s + n <= 0x200000UL) { c[0] = wr ? 0x0a : 0x08; c[1] = (u8)(s >> 16); c[2] = (u8)(s >> 8); c[3] = (u8)s; c[4] = n; c[5] = 0; return acsi(dev, c, 6, b, n, wr, mode); }
    c[0] = 0x1f; c[1] = wr ? 0x2a : 0x28; c[2] = 0; c[3] = (u8)(s >> 24); c[4] = (u8)(s >> 16); c[5] = (u8)(s >> 8); c[6] = (u8)s; c[7] = 0; c[8] = 0; c[9] = n; c[10] = 0; return acsi(dev, c, 11, b, n, wr, mode); }
/* a check condition (disk just changed, say) is cleared with REQUEST SENSE, then the command is tried again */
static int rw(int dev, u32 s, int n, void *b, int wr, int mode) { int i, st = -1; static const u8 rs[6] = { 3, 0, 0, 0, 16, 0 };
    for (i = 0; i < 3; i++) { st = rw1(dev, s, n, b, wr, mode); if (st <= 0) return st; acsi(dev, rs, 6, rb + NS * 512, 1, 0, M_PAUSE); } return st; }

/* ---------------- chip check, supervisor mode: does the DMA address counter move by itself? ----------------
 * One series: counter set, sector count n (0, or 1: then the chip first fills up with 32 bytes from memory, which shows that the counter can be
 * read here), 100 writes to the sector count register, counter read again. sl = false steps (2 bytes each), sn = writes. Interrupts are off for one series. */
enum { K_L0, K_L1, K_W0, K_W1 };   /* 32-bit or 16-bit writes, sector count 0 or 1 */
static u32 sl[2], sn[2], fills, fillbad; static long fillwas;
static u32 dmacnt(void) { u32 h = *(volatile u8 *)0xffff8609, m = *(volatile u8 *)0xffff860b, l = *(volatile u8 *)0xffff860d; return (h << 16) | (m << 8) | l; }
static void __attribute__((noinline, noipa)) series(int kind) {
    u32 a = (u32)buf, b, d, v; u16 n = kind & 1, sr; int i;
    v = ((u32)n << 16) | 0x190;
    FLOCK = 0xffff; __asm__ volatile("move.w %%sr,%0\n\tor.w #0x700,%%sr" : "=d"(sr) : : "cc", "memory");
    DMAC = 0x90; us10(); DMAC = 0x190; us10();
    *(volatile u8 *)0xffff860d = (u8)a; *(volatile u8 *)0xffff860b = (u8)(a >> 8); *(volatile u8 *)0xffff8609 = (u8)(a >> 16);
    a = dmacnt(); DMAD = n; us10(); b = dmacnt();
    if (kind & 2) for (i = 0; i < 100; i++) { DMAD = n; __asm__ volatile("nop"); DMAC = 0x190; (void)GPIP; (void)GPIP; }
    else for (i = 0; i < 100; i++) { DMAL = v; (void)GPIP; (void)GPIP; }
    us10(); d = (dmacnt() - b) & 0xffffff;
    DMAD = 0; us10(); DMAC = 0x90; us10(); DMAC = 0x80; __asm__ volatile("move.w %0,%%sr" : : "d"(sr) : "cc", "memory"); FLOCK = 0;
    if (n) { fills++; if (((b - a) & 0xffffff) != 32) { fillbad++; fillwas = (b - a) & 0xffffff; } }
    sl[kind >> 1] += d >> 1; sn[kind >> 1] += 100;
}

/* ---------------- test data: a 32 byte signature, then words that each occur once in the 16 sectors ---------------- */
static void mk(u8 *b, int i, u16 x) { u16 *w = (u16 *)b; int k; w[0] = 0x5354; w[1] = 0x4544; w[2] = 0x4d41; w[3] = 0x2131; w[4] = (u16)(runid >> 16); w[5] = (u16)runid; w[6] = i; w[7] = ~i;
    for (k = 8; k < 256; k++) w[k] = (u16)(((i << 8) + k) ^ x); }
static int sig(const u8 *b, int i) { const u16 *w = (const u16 *)b; return w[0] == 0x5354 && w[1] == 0x4544 && w[2] == 0x4d41 && w[3] == 0x2131 && w[4] == (u16)(runid >> 16) && w[5] == (u16)runid && w[6] == i && w[7] == (u16)~i; }

static int try_at(int dev, u32 s) { int i; if (rw(dev, s, 1, rb, 0, M_PAUSE)) return 0; if (!sig(rb, 0)) return 0;
    adev = dev; asec = s; for (nsec = 1; nsec < NS; nsec++) if (rw(dev, s + nsec, 1, rb, 0, M_PAUSE) || !sig(rb, nsec)) break; i = nsec; return i; }
static u32 le(const u8 *p) { return p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24); }
static u32 be(const u8 *p) { return p[3] | ((u32)p[2] << 8) | ((u32)p[1] << 16) | ((u32)p[0] << 24); }
static u32 cand[64]; static int nc;
static void add(u32 s) { int i; for (i = 0; i < nc; i++) if (cand[i] == s) return; if (nc < 64) cand[nc++] = s; }
static void parts(int dev, u32 root, u32 ext, int depth) { u8 t[512]; int i; const u8 *p;
    if (depth > 16 || rw(dev, root, 1, rb, 0, M_PAUSE)) return;
    for (i = 0; i < 512; i++) t[i] = rb[i];
    for (i = 0, p = t + 0x1c6; i < 4; i++, p += 12) if (p[0] & 1) {
        if (p[1] == 'X' && p[2] == 'G' && p[3] == 'M') { u32 e = depth ? ext + be(p + 4) : be(p + 4); parts(dev, e, depth ? ext : e, depth + 1); }
        else if (p[1] > 32 && p[1] < 127) add(root + be(p + 4)); }
    if (t[510] == 0x55 && t[511] == 0xaa) for (i = 0, p = t + 0x1be; i < 4; i++, p += 16) if (p[4]) {
        if (p[4] == 5 || p[4] == 15) { u32 e = depth ? ext + le(p + 8) : le(p + 8); parts(dev, e, depth ? ext : e, depth + 1); }
        else add(root + le(p + 8)); } }
static int devs;   /* bit per ACSI device that answered */
static int find(u32 off) { int d, i, k; long o; devs = 0;
    for (d = 0; d < 8; d++) { if (rw(d, 0, 1, rb, 0, M_PAUSE) < 0) continue; devs |= 1 << d;
        nc = 0; add(0); parts(d, 0, 0, 0);
        for (o = 0; o < 33; o++) for (i = 0; i < nc; i++) if ((k = try_at(d, cand[i] + o + off)) != 0) return k; }
    return 0; }

/* ---------------- compare: what was lost, and where ---------------- */
static int lost, lostat, rdbad;
static int cmp(int n, const u8 *want, const u8 *got) { const u16 *w = (const u16 *)want, *g = (const u16 *)got; int i, k, t = n * 256;
    for (i = 0; i < t; i++) if (w[i] != g[i]) { lostat = i * 2; lost = 0; for (k = i + 1; k < t && k < i + 64; k++) if (w[k] == g[i] && (i + 1 >= t || k + 1 >= t || w[k + 1] == g[i + 1])) { lost = (k - i) * 2; break; } return 1; }
    return 0; }
static u32 tal[5][13];   /* how many bytes were lost, for each kind of write: [1] = 2 bytes ... [11] = 22, [12] = more, [0] = wrong in another way */
static void tally(int m) { tal[m][lost > 22 ? 12 : lost >> 1]++; }
static long wtest(int mode, int n, int count, long *err) { long bad = 0; int c, i, st;
    for (c = 0; c < count; c++) { u16 x = (u16)(c * 0x1357 + mode * 0x2000);
        /* safety: the sectors must still be ours */
        if (rw(adev, asec, n, rb, 0, M_PAUSE)) { (*err)++; continue; }
        for (i = 0; i < n; i++) if (n == 1 || i == 0) if (!sig(rb + i * 512, i)) return -1;
        for (i = 0; i < n; i++) mk(buf + i * 512, i, x);
        st = rw(adev, asec, n, buf, 1, mode); if (st) { (*err)++; continue; }
        for (i = 0; i < n * 256; i++) ((u16 *)rb)[i] = 0xeeee;
        if (rw(adev, asec, n, rb, 0, M_PAUSE)) { (*err)++; continue; }
        if (cmp(n, buf, rb)) { int a = lost, b = lostat;
            rw(adev, asec, n, rb, 0, M_PAUSE); if (!cmp(n, buf, rb)) { rdbad++; continue; }
            lost = a; lostat = b; bad++; tally(mode); } }
    return bad; }
static void lostmsg(void) { if (lost) { num(lost); pr(" bytes lost after byte "); num(lostat); } else { pr("wrong data from byte "); num(lostat); } pr(NL); }

/* ---------------- supervisor jobs, arguments and results in statics ---------------- */
static u16 tosv; static u32 a_off; static int a_mode, a_n, a_cnt, r_k; static long r_bad, r_err;
static void j_init(void) { rdcookies(); runid = HZ * 0x10dcdUL + 0x3039; tosv = *(u16 *)(*(u32 *)0x4f2 + 2); }
static void j_find(void) { r_k = find(a_off); }
static void j_file(void) { int i; r_bad = 0; for (i = 0; i < nsec; i++) { mk(buf, i, 0); if (rw(adev, asec + i, 1, rb, 0, M_PAUSE) || cmp(1, buf, rb)) { if (!r_bad++) { a_n = lost; a_cnt = lostat; } } } lost = a_n; lostat = a_cnt; }
static void j_wtest(void) { r_err = 0; lost = lostat = 0; r_bad = wtest(a_mode, a_n, a_cnt, &r_err); }
static int a_q; static u16 a_x;   /* driver writes: a_q sectors (one logical record), pattern a_x */
static void j_drvprep(void) { int i; r_k = 1; for (i = 0; i < a_q; i++) if (rw(adev, asec + i, 1, rb, 0, M_PAUSE) || !sig(rb, i)) { r_k = 0; if (i) { mk(rb, i, 0); rw(adev, asec + i, 1, rb, 1, M_PAUSE); r_k = !rw(adev, asec + i, 1, rb, 0, M_PAUSE) && sig(rb, i); } if (!r_k) return; }
    for (i = 0; i < a_q; i++) mk(buf + i * 512, i, a_x); }
static void j_drvcheck(void) { r_bad = 0; if (rw(adev, asec, a_q, rb, 0, M_PAUSE)) { r_err++; return; } if (cmp(a_q, buf, rb)) { int a = lost, b = lostat; rw(adev, asec, a_q, rb, 0, M_PAUSE); if (!cmp(a_q, buf, rb)) { rdbad++; return; } lost = a; lostat = b; r_bad = 1; tally(4); } }
static int a_ser; static void j_check(void) { int i, k; while ((long)(HZ - nextio) < 0) ; for (i = 0; i < a_ser; i++) for (k = K_L0; k <= K_W1; k++) series(k); }
static void j_restore(void) { int i; for (i = 0; i < nsec; i++) mk(buf + i * 512, i, 0); rw(adev, asec, nsec, buf, 1, M_PAUSE); }

/* ---------------- C: chip check on its own, until SPACE ---------------- */
static void steps(int w) { pr(w ? "16-bit: " : "32-bit: "); num(sl[w]); pr(" of "); num(sn[w]); }
static void fillmsg(void) { pr("Counter moved "); num(fillwas); pr(" bytes, not 32, in" NL "  "); num(fillbad); pr(" of "); num(fills); pr(" fills." NL); }
static void chipcheck(void) { u32 pass = 0, was; int on = 0, said = 0;
    pr("C" NL NL "Any key stops it." NL "Steps the DMA counter took by itself," NL "20000 writes of each kind a pass:" NL NL); anykeys(); secs(); t0 = tn;
    for (;;) { if (anykeys()) break; pass++; was = sl[0]; a_ser = 100; supcall(j_check);
        if ((sl[0] != was) != on && said < 12) { on = !on; said++; pr("\r"); hms(secs()); pr(on ? " false steps begin              " : " no false steps                 "); pr(NL); }
        { int save = logn; pr("\r"); hms(secs()); pr(" 32-bit "); num(sl[0]); pr(" 16-bit "); num(sl[1]); pr(" "); logn = save; } }
    pr(NL NL "After "); hms(secs()); pr(", "); num(pass); pr(" passes," NL "false steps:" NL); steps(0); pr(NL); steps(1); pr(NL NL "RESULT: ");
    if (fillbad) { pr("CAN'T TELL ON THIS MACHINE." NL); fillmsg(); pr("Emulators may not show the counter." NL); }
    else if (sl[0] && !sl[1]) pr("CLASSIC BAD DMA FAULT." NL "32-bit writes made the DMA address" NL "counter step by itself, 16-bit writes" NL "did not. A driver using 32-bit writes" NL "can lose data." NL);
    else if (sl[0] || sl[1]) pr("THE COUNTER STEPS BY ITSELF," NL "with 16-bit writes as well. Not the" NL "classic fault alone." NL);
    else pr("NO FAULT SEEN THIS TIME." NL "It can come and go with heat, so check" NL "it warm. Q or L is the real proof." NL); }

/* ---------------- folder and file test, through the driver ---------------- */
static char path[40]; static char drv; static int dn;
static char *mkp(const char *a, int n, const char *b) { char *p = path; *p++ = drv; *p++ = ':'; *p++ = '\\'; while (*a) *p++ = *a++; if (n >= 0) { *p++ = '0' + n / 10; *p++ = '0' + n % 10; } while (*b) *p++ = *b++; *p = 0; return path; }
#define NF 24
#define NINF 512   /* STEDMA.INF, in the root folder */
static long flen(int i) { return i == NF ? NINF : 513 + i * 700L > 16384 ? 16384 : 513 + i * 700L; }
static char *fname(int i) { return i == NF ? mkp("STEDMA.INF", -1, "") : mkp("STEDMA.DIR\\FILE", i, ".DAT"); }
static void fill(int i, int round) { u16 *w = (u16 *)buf, v = (u16)(i * 977 + round * 131); int k; for (k = 0; k < 8192; k++) *w++ = v++; }

/* the FAT (all copies) and the root folder, straight off the disk. One round must leave them as they were */
static u16 bp[9]; static long pbase = -1; static u32 a_s;   /* bp: the drive's BPB. pbase: the partition's first sector on the ACSI device, once it is known */
static void j_rd(void) { r_k = rw(adev, a_s, a_n, rb, 0, M_PAUSE); }
static int rdrec(u32 rec, int n) { short s[7]; if (pbase >= 0) { a_s = pbase + rec * (bp[0] / 512); a_n = n * (bp[0] / 512); supcall(j_rd); return r_k; }
    s[0] = 4; s[1] = 0; s[2] = HI(rb); s[3] = LO(rb); s[4] = n; s[5] = (short)rec; s[6] = dn; return tcall(13, s, 7) != 0; }
static int snap(u32 *f, u32 *r) { u32 rec = bp[8] & 2 ? bp[5] : bp[5] - bp[4], end = bp[5] + bp[4]; int c = bp[0] < 8192 ? 8192 / bp[0] : 1, n, k, m; u32 a = 0, *l; u8 *p;
    for (; rec < end; rec += n) { n = end - rec > (u32)c ? c : (int)(end - rec); if (rdrec(rec, n)) return 1; for (l = (u32 *)rb, k = n * (bp[0] / 4); k; k--) a = (a << 1) + (a >> 31) + *l++; }
    *f = a; a = 0; end += bp[3];
    for (; rec < end; rec += n) { n = end - rec > (u32)c ? c : (int)(end - rec); if (rdrec(rec, n)) return 1;
        for (p = rb, k = n * (bp[0] / 32); k; k--, p += 32) { static const char me[] = "STEDMA  "; if (!p[0] || p[0] == 0xe5) continue; for (m = 0; m < 8 && p[m] == me[m]; m++) ; if (m == 8) continue;   /* our own and deleted names */
            for (m = 0; m < 8; m++) a = (a << 1) + (a >> 31) + ((u32 *)p)[m]; } }
    *r = a; return 0; }

static int pn; static int tell(void) { return ++pn <= 8; }   /* only the first 8 problems are written out */
static void item(const char *w, int i, const char *e) { if (!tell()) return; pr("  "); pr(w); if (i >= 0) { pr(" "); num(i); } pr(e); pr(NL); }
static long verify(int round) { long bad = 0, h, k, g, n; int i, cnt = 0; u8 dta[44]; u8 *a = rb;
    g1(0x1a, (long)dta);
    if (!Fsfirst(mkp("STEDMA.DIR\\*.*", -1, ""), 0x17)) do { if (dta[30] != '.') cnt++; } while (!Fsnext() && cnt < 999);
    if (cnt != 2 * NF) { if (tell()) { pr("  "); num(cnt); pr(" names found, should be "); num(2 * NF); pr(NL); } bad++; }
    for (i = 0; i <= NF; i++) { n = flen(i);
        if (i < NF) { if (Fsfirst(mkp("STEDMA.DIR\\FOLD", i, ""), 0x10) || !(dta[21] & 0x10)) { item("folder", i, " missing"); bad++; }
            else if (Fsfirst(mkp("STEDMA.DIR\\FOLD", i, "\\*.*"), 0x17) || dta[30] != '.') { item("folder", i, " can't be opened"); bad++; } }
        h = Fopen(fname(i), 0); if (h < 0) { item(i == NF ? "STEDMA.INF" : "file", i == NF ? -1 : i, " missing"); bad++; continue; }
        g = Frw(0x3f, (int)h, 16384, a); Fclose((int)h); fill(i, round);
        if (g != n) { item(i == NF ? "STEDMA.INF" : "file", i == NF ? -1 : i, " wrong length"); bad++; }
        else { for (k = 0; k < n; k++) if (a[k] != buf[k]) break; if (k < n) { bad++; if (tell()) { if (i == NF) pr("  STEDMA.INF: "); else { pr("  file "); num(i); pr(": "); } if (cmp(NS * 2, buf, a) && lostat < n) lostmsg(); else { pr("wrong from byte "); num(k); pr(NL); } } } } }
    return bad; }
static long frd;   /* wrong at the first look, right at the second: a bad read */
static long folders(int round) { long bad = 0, h; int i; u32 f0 = 0, f1 = 0, r0 = 0, r1 = 0; int s;
    pn = 0; mchange(dn); s = snap(&f0, &r0);
    if (Dcreate(mkp("STEDMA.DIR", -1, "")) < 0) { pr("  can't make STEDMA.DIR" NL); return 1; }
    for (i = 0; i <= NF; i++) {
        if (i < NF && Dcreate(mkp("STEDMA.DIR\\FOLD", i, "")) < 0) bad++;
        fill(i, round); h = Fcreate(fname(i)); if (h < 0) { bad++; continue; }
        if (Frw(0x40, (int)h, flen(i), buf) != flen(i)) bad++;
        if (Fclose((int)h) < 0) bad++; }
    if (bad) { pr("  "); num(bad); pr(" could not be created" NL); }
    mchange(dn); h = verify(round);
    if (h) { int w = pn, q = quiet, l = logn; mchange(dn); quiet = 1; h = verify(round); quiet = q; logn = l; pn = w; if (h) { bad += h; if (pn > 8) { pr("  and "); num(pn - 8); pr(" more" NL); } } else { frd++; pr("  right when read again: a bad read" NL); } }
    if (bad) return bad;   /* damaged: nothing is deleted, that could make it worse */
    for (i = 0; i <= NF; i++) { if (Fdelete(fname(i)) < 0) bad++; if (i < NF && Ddelete(mkp("STEDMA.DIR\\FOLD", i, "")) < 0) bad++; }
    if (Ddelete(mkp("STEDMA.DIR", -1, "")) < 0) bad++;
    if (bad) { pr("  deleting failed" NL); return bad; }
    mchange(dn); if (!s && !snap(&f1, &r1) && (f1 != f0 || r1 != r0)) {
        if (!snap(&f1, &r1) && f1 == f0 && r1 == r0) { frd++; pr("  FAT or root folder right when read" NL "  again: a bad read" NL); }
        else { if (f1 != f0) { bad++; pr("  the FAT has changed" NL); } if (r1 != r0) { bad++; pr("  other names in the root folder have" NL "  changed" NL); } } }
    return bad; }
/* free space for a round, in clusters */
static int space(void) { u32 d[4]; short s[4]; u32 need = 4; int i; s[0] = 0x36; s[1] = HI(d); s[2] = LO(d); s[3] = dn + 1; tcall(1, s, 4);
    for (i = 0; i <= NF; i++) need += (flen(i) + bp[2] - 1) / bp[2] + 1; need += (2 * NF + 2) * 32 / bp[2]; return d[0] >= need; }

static const char *mn[5] = { "16-bit + pause", "16-bit        ", "32-bit        ", "32-bit all    ", "your driver   " };
static void tallies(void) { int m, k; for (m = 0; m < 5; m++) { int any = 0; for (k = 0; k < 13; k++) if (tal[m][k]) any = 1; if (!any) continue; pr(mn[m]); pr(", bytes lost:" NL);
    for (k = 1; k < 13; k++) if (tal[m][k]) { pr("  "); if (k == 12) pr("over 22"); else num(k * 2); pr(": "); num(tal[m][k]); pr(" times" NL); } if (tal[m][0]) { pr("  wrong in another way: "); num(tal[m][0]); pr(NL); } } }

/* ---------------- L: long test, until a key is pressed ---------------- */
static long bt[5], wt[5], er, lpdrv, dbad, frnd; static u32 lsecs; static int nofold;
static void row(int r, u32 a, u32 b) { int s = logn; at(r, 16); num(a); at(r, 25); num(b); logn = s; }
static void now(const char *s) { at(13, 0); cconws("\033KNow: "); cconws(s); }
static void show(u32 pass) { int s = logn, q = quiet; quiet = 0; /* on the screen, not in the log */ at(3, 6); hms(secs()); at(3, 22); num(pass); logn = s; row(6, dbad != 0, frnd); row(7, bt[4], wt[4]); row(8, bt[2] + bt[3], wt[2] + wt[3]); row(9, bt[0] + bt[1], wt[0] + wt[1]); if (fillbad) { at(10, 16); cconws("can't be read here"); } else row(10, sl[0] + sl[1], sn[0] + sn[1]); quiet = q; }
static int firsts;
static void first(void) { if (!firsts++) { int s = logn; quiet = 0; at(11, 0); pr("First failure at "); hms(secs()); quiet = 1; logn = s; } }
static void event(const char *w, u32 pass) { first(); hms(secs()); pr(" pass "); num(pass); pr(", "); pr(w); pr(":" NL "  "); }
/* returns 0, or 1 if the test file's own signature had gone */
static int longtest(u16 cl) { static int ls[5], la[5], seen[5]; u32 pass = 0, mark = 600; long z, pd = 0, pc = 0, pb = 0, lw; u32 cw; int m, i, q = bp[0] / 512, direct = adev >= 0, res = 0; short s[8];
    pr(NL "Long test. In this log: F folder" NL "rounds, D your driver, L 32-bit, W" NL "16-bit: bad so far. C counter steps." NL); flushlog();
    cconws("\033E\033fLong test. Press any key to stop it." NL "It finishes the round first." NL NL "Time" NL NL "                bad      of" NL "Folder rounds" NL "Your driver" NL "32-bit writes" NL "16-bit writes" NL "Counter steps"); at(3, 17); cconws("Pass");
    quiet = 1; anykeys(); secs(); t0 = tn;
    for (;;) { show(pass); if (anykeys()) break; pass++;
        if (!dbad && !nofold) { now("folders and files"); frnd++; i = logn; z = frd; hms(secs()); pr(" pass "); num(pass); pr(", folder round:" NL);
            dbad = folders((int)(pass & 0x7fff)); if (dbad) pr("  Damaged, so no more folder rounds." NL);
            if (dbad || frd != z) { first(); quiet = 0; flushlog(); quiet = 1; } else logn = i;   /* nothing wrong: that log line goes again */
            show(pass); if (anykeys()) break; }
        if (!direct) { if (dbad) break; goto tick; }
        now("direct writes    "); lw = bt[2] + bt[3] + bt[4]; cw = sl[0]; a_ser = 5; supcall(j_check);
        for (m = 0; m < 5; m++) { r_err = 0;
            if (m < 4) { a_mode = m; a_n = 1; a_cnt = 10; supcall(j_wtest); wt[m] += 10; }
            else { if (q > nsec) continue;
                /* the driver writes one logical record of STEDMA.TST with Rwabs; checked straight off the disk each time */
                for (z = 0, i = 0; i < 10; i++) { a_q = q; a_x = (u16)(pass * 0x1357 + i * 0x0101); supcall(j_drvprep); if (!r_k) { r_bad = -1; break; }
                    s[0] = 4; s[1] = 1; s[2] = HI(buf); s[3] = LO(buf); s[4] = 1; s[5] = (short)((u32)(cl - 2) * bp[1] + bp[6]); s[6] = dn;
                    wt[4]++; if (tcall(13, s, 7)) { er++; continue; } supcall(j_drvcheck); z += r_bad; }
                if (r_bad >= 0) r_bad = z; }
            if (r_bad < 0) { event(mn[m], pass); pr("stopped, signature gone" NL); res = 1; goto out; }
            bt[m] += r_bad; er += r_err;
            if (r_bad && (!seen[m] || lost != ls[m] || lostat != la[m]) && seen[m] < 8) { seen[m]++; ls[m] = lost; la[m] = lostat; event(mn[m], pass); lostmsg(); flushlog(); } }
        supcall(j_check); { int x = bt[2] + bt[3] + bt[4] != lw, y = sl[0] != cw; pd += x; pc += y; pb += x && y; }
tick:   if (secs() >= mark) { hms(secs()); pr(" pass "); num(pass); pr(NL "  F"); num(dbad != 0); pr(" D"); num(bt[4]); pr(" L"); num(bt[2] + bt[3]); pr(" W"); num(bt[0] + bt[1]); pr(" C"); num(sl[0] + sl[1]); pr(NL); flushlog(); mark = (secs() / 600 + 1) * 600; } }
out: show(pass); quiet = 0; lsecs = secs(); cconws("\033E\033e"); pr("Long test, "); hms(lsecs); pr(", "); num(pass); pr(" passes" NL "Bad folder rounds: "); num(dbad != 0); pr(" of "); num(frnd); pr(NL);
    if (direct) { for (m = 4; m >= 0; m--) if (wt[m]) { pr(mn[m]); pr(": "); num(bt[m]); pr(" of "); num(wt[m]); pr(NL); }
        if (fillbad) { pr("The chip check can't be used here:" NL); fillmsg(); }
        else { pr("Counter steps by itself:" NL "  "); steps(0); pr(NL "  "); steps(1); pr(NL); quiet = 1; pr("Passes with lost data "); num(pd); pr("," NL "  with counter steps "); num(pc); pr(", both "); num(pb); pr(NL); quiet = 0; }
        quiet = 1; tallies(); quiet = 0; }
    if (er) { pr("Drive errors: "); num(er); pr(NL); } flushlog(); return res; }

void cmain(void) {
    long h, err, bad, lbad = 0, wbad = 0, pbad = 0, drvbad = -1, hwerr = 0; int i, k, m; short s[8]; short *bpb; u32 rec, off; u16 cl = 0; u8 *dir; int shift = 0, loop;
    supcall(j_init);
    cconws("\033E\033v"); lg(NL "----------------------------------------" NL); pr("STEDMA 1.5 - STE DMA and floppy test" NL NL "CPU 680"); hex(((cpu / 10) << 4) | (cpu % 10), 2); pr("  machine "); hex(mch, 8); pr("  TOS "); hex(tosv, 4); pr(NL);
    if ((mch >> 16) == 3) { pr(NL "This is a Falcon: it has no ACSI port." NL "Nothing written. Press a key." NL); anykey(); return; }
    if (multi) { pr(NL "MiNT or MagiC is running. Start this" NL "from plain TOS. Nothing written." NL "Press a key." NL); anykey(); return; }
    buf = (u8 *)((Malloc(70000L) + 15) & ~15L); if ((long)buf < 1000 || (u32)buf + 70000UL > 0xe00000UL) { pr("Not enough ST-RAM" NL); key(); return; }
    rb = buf + NS * 512 * 2 + 1024; dir = rb + NS * 512 * 2 + 1024;
    pr(NL "Q = quick test, WRITES to a hard drive" NL "L = long test, WRITES as well. Runs" NL "    until you press a key" NL "C = check the DMA chip, writes nothing" NL "A = floppy drive and 1772 tests" NL "Q, L, C or A, Esc quits: ");
    do { k = key(); if (k == 27) return; k &= 0xdf; } while (k != 'C' && k != 'Q' && k != 'L' && k != 'A'); if (k == 'A') { floppytest(); return; } loop = k == 'L';
    if (k == 'C') { short gd = 0x19; chipcheck(); if (tcall(1, &gd, 1) < 2) { flushlog(); pr(NL "Saved in STEDMA.LOG. Press a key." NL); } else pr(NL "Log not saved: not run from a floppy." NL "Press a key." NL); anykey(); return; }
    pr(loop ? "Long" NL : "Quick" NL);
    pr(NL "This writes to a hard drive. On a" NL "machine with the fault it can wreck" NL "the partition." NL "USE A SPARE ONE." NL NL "Drive letter (C-P), Esc quits: "); anykeys();   /* a held Q or L key must not pick the drive */
    do { k = key(); if (k == 27) return; k &= 0xdf; } while (k < 'C' || k > 'P'); drv = k; dn = k - 'A'; { char t[4]; t[0] = k; t[1] = 0; pr(t); }
    if (dn == bootdev) pr(NL NL "THE ST BOOTED FROM THAT DRIVE. If the" NL "fault is there it may not boot again."); pr(NL "Sure? (Y/N) "); do { k = key(); if (k == 27) return; k &= 0xdf; } while (k != 'Y' && k != 'N'); if (k != 'Y') return; pr("Y" NL NL);

    s[0] = 7; s[1] = dn; bpb = (short *)tcall(13, s, 2); if (!bpb || (u16)bpb[0] < 512 || (u16)bpb[0] > 16384 || !bpb[2]) { pr("No usable drive data (BPB)" NL); goto end; }
    for (i = 0; i < 9; i++) bp[i] = bpb[i];
    { u8 dta[44]; g1(0x1a, (long)dta); if (!Fsfirst(mkp("STEDMA.DIR", -1, ""), 0x17)) { pr("STEDMA.DIR is still there from an" NL "earlier test, so that partition may be" NL "damaged. Reformat it, or clear it with" NL "PARTCLR, then try again." NL "Nothing written." NL); goto end; } }
    if (!space()) { pr("Not enough free space on that drive for" NL "the folder test. Nothing written." NL); goto end; }
    pr("1. Driver writes one file" NL);
    for (i = 0; i < NS; i++) mk(buf + i * 512, i, 0);
    h = Fcreate(mkp("STEDMA.TST", -1, "")); if (h < 0) { pr("Can't create the test file" NL); goto end; }
    for (i = 0; i < NS; i++) if (Frw(0x40, (int)h, 512, buf + i * 512) != 512) { pr("Write failed (disk full?)" NL); Fclose((int)h); goto end; }
    Fclose((int)h);
    rec = (u16)(bp[5] + bp[4]);
    for (i = 0; i < bp[3] && !cl; i++) { s[0] = 4; s[1] = 0; s[2] = HI(dir); s[3] = LO(dir); s[4] = 1; s[5] = (short)(rec + i); s[6] = dn; if (tcall(13, s, 7)) break;
        for (k = 0; k + 32 <= bp[0]; k += 2) {   /* every 2 bytes: a damaged folder has its entries moved */
            static const char nm[] = "STEDMA  TST"; for (m = 0; m < 11; m++) if (dir[k + m] != nm[m]) break; if (m == 11) { cl = dir[k + 26] | (dir[k + 27] << 8); shift = (32 - (k & 31)) & 31; break; } } }
    /* name gone (it can be in the lost bytes): look for the entry's length field, 8192, and take the cluster before it */
    for (i = 0; i < bp[3] && !cl; i++) { s[0] = 4; s[1] = 0; s[2] = HI(dir); s[3] = LO(dir); s[4] = 1; s[5] = (short)(rec + i); s[6] = dn; if (tcall(13, s, 7)) break;
        for (k = 2; k + 4 <= bp[0]; k += 2) if (!dir[k] && dir[k + 1] == 0x20 && !dir[k + 2] && !dir[k + 3]) { u16 c = dir[k - 2] | (dir[k - 1] << 8);
            if (c >= 2 && c < bp[7] + 2) { off = ((u32)(c - 2) * bp[1] + bp[6]) * (bp[0] / 512); a_off = off; supcall(j_find); if (r_k) { cl = c; shift = -1; break; } } } }
    if (!cl) { pr("STEDMA.TST not found in the root folder" NL "just after writing it. Is the directory" NL "damaged?" NL); drvbad = 1; goto verdict; }
    if (shift) { drvbad = 1; pr("DRIVER'S OWN WRITES DAMAGED:" NL "  folder entry "); if (shift < 0) pr("has lost its name" NL); else { pr("is "); num(shift); pr(" bytes out of place" NL); } }
    off = ((u32)(cl - 2) * bp[1] + bp[6]) * (bp[0] / 512);
    a_off = off; supcall(j_find); k = r_k;
    for (i = 0; i < 8; i++) if (devs & (1 << i)) { pr("ACSI device "); num(i); pr(" answers" NL); }
    if (!k) { pr("The file's sectors were not found on" NL "any ACSI device. Is this an ACSI drive?" NL "Only the folder test can be done." NL); goto fold; }
    pbase = asec - off;
    pr("Found: device "); num(adev); pr("," NL "  sector "); num(asec); pr(", "); num(nsec); pr(" sectors" NL);
    { long e; supcall(j_file); e = r_bad;
    if (drvbad < 0) drvbad = 0; drvbad += e;
    if (nsec < NS && !e) pr("(file in pieces, using the first part)" NL);
    if (e) { pr("DRIVER'S OWN WRITES DAMAGED:" NL "  "); lostmsg(); } else pr("Driver's own file is correct" NL); }
    { int cb = asec < 0x200000UL ? 6 : 11; pr("Command is "); num(cb); pr(" bytes: the classic fault" NL "loses up to "); num(cb * 2); pr(" bytes after byte 32" NL); }
    flushlog();

fold:
    if (loop) { if (drvbad > 0) { if (adev < 0) goto verdict; pr(NL "The driver already damages data, so" NL "no folder rounds." NL); nofold = 1; }
        hwerr += longtest(cl); pbad = bt[0]; wbad = bt[1]; lbad = bt[2] + bt[3]; lpdrv = bt[4]; hwerr += er; goto verdict; }
    if (drvbad > 0) pr(NL "2. Folder test skipped: the driver" NL "already damages data on this machine" NL);
    else { pr(NL "2. Folders and files, made by your" NL "   driver and checked off the disk" NL);
        for (i = 1; i <= 5; i++) { pr("Round "); num(i); pr(NL); bad = folders(i); flushlog(); if (bad) { dbad = bad; break; } }
        if (!dbad) pr("5 rounds, all correct" NL); }
    if (adev < 0) goto verdict;
    pr(NL "3. Direct writes, each one read back" NL);
    for (m = 0; m < 4; m++) { err = 0; bad = 0; pr(mn[m]); pr(": "); a_mode = m; a_n = 1; a_cnt = 200; supcall(j_wtest); bad = r_bad; err = r_err; k = lost; i = lostat;
        if (bad >= 0 && nsec > 1) { a_n = nsec; a_cnt = 50; supcall(j_wtest); err += r_err; if (r_bad < 0) bad = -1; else { if (!bad) { k = lost; i = lostat; } bad += r_bad; } }
        if (bad < 0) { pr("stopped, signature gone" NL); hwerr++; break; }
        num(bad); pr(" of "); num(nsec > 1 ? 250 : 200); pr(" writes bad"); if (err) { pr("," NL "  "); num(err); pr(" errors"); hwerr += err; } pr(NL);
        if (bad) { lost = k; lostat = i; pr("  "); lostmsg(); }
        if (m >= M_LONG) lbad += bad; else if (m == M_WORD) wbad = bad; else pbad = bad;
        supcall(j_restore); flushlog(); }
    a_ser = 50; supcall(j_check); if (fillbad) { pr("The chip check can't be used here:" NL); fillmsg(); } else { pr("Counter steps by itself:" NL "  "); steps(0); pr(NL "  "); steps(1); pr(NL); }
    quiet = 1; tallies(); quiet = 0;
verdict:
    rdbad += frd; if (rdbad) { pr("Reads that were right the second time: "); num(rdbad); pr(NL); }
    pr(NL "RESULT: ");
    if (lbad > 0 && !pbad) { pr("CLASSIC BAD DMA FAULT." NL "32-bit register writes lost data," NL "16-bit writes with a pause did not." NL);
        if (wbad > 0) pr("16-bit writes without a pause lose" NL "data as well." NL);
        pr(drvbad > 0 || dbad || lpdrv ? "YOUR HARD DISK DRIVER LOSES DATA." NL : "Your hard disk driver lost nothing." NL); }
    else if (pbad > 0) pr("WRITES FAIL IN EVERY MODE TRIED." NL "Not the classic fault alone." NL);
    else if (wbad > 0) pr("16-BIT WRITES LOSE DATA." NL);
    else if (drvbad > 0 || dbad) { pr("FILES OR FOLDERS WERE DAMAGED." NL); if (adev >= 0) pr("STEDMA's own writes were not." NL); }
    else if (lpdrv) pr("YOUR DRIVER'S WRITES LOSE DATA," NL "STEDMA's own writes do not." NL);
    else if (hwerr || rdbad) pr("NO LOST DATA, BUT THERE WERE ERRORS." NL);
    else if (!fillbad && sl[0] + sl[1]) pr("NO DATA LOST THIS TIME, BUT" NL "THE CHIP CHECK SAW THE FAULT." NL "The address counter steps by itself." NL);
    else { pr(adev < 0 ? "FOLDERS AND FILES OK." NL "Direct writes were not tested." NL : "PASS. No lost data." NL); if (!loop) pr("The fault can take an hour or more to" NL "show, so run the long test as well." NL); else if (lsecs < 3600) pr("The fault can take an hour or more to" NL "show, so leave it running longer." NL); }
    if (dbad || drvbad > 0) pr("Test files left on the drive. Reformat" NL "the partition before using it again." NL);
    else { if (lbad + wbad + pbad + lpdrv) { flushlog(); pr(NL "LET THE CHIP COOL, then press a key" NL "to delete the test file." NL); anykey(); } if (adev >= 0) supcall(j_restore); Fdelete(mkp("STEDMA.TST", -1, "")); }
end:
    pr(NL "Saved in STEDMA.LOG. Press a key." NL); flushlog(); anykey();
}
