STEDMA 1.5 (28 Dec 2026) - STE bad DMA and floppy tester
by exxos - www.exxosforum.co.uk

Tests an STE for the classic "bad DMA" fault, the one which wrecks a
hard drive partition when you make a few folders. Also tests the floppy
drive, the 1772 floppy chip and the bus between that and the DMA chip.

USE AT YOUR OWN RISK. It works for me, but it may not work for
others. There is no warranty of any kind, and no promises it won't go
rogue and start a family.

Q AND L WRITE TO YOUR HARD DRIVE. If your machine has the fault, they
can wreck the partition you pick. Use a spare one with nothing on it
that you want, and back up your other partitions first. C writes to no
hard drive at all. A only ever uses floppy drive A:.

To use it:
 1. Start the ST in plain TOS (not MiNT or MagiC), with your hard disk
    driver loaded for Q and L.
 2. Run STEDMA.PRG from floppy, so the log is saved there.
 3. Pick Q, L, C or A. For Q and L, pick the drive letter and press Y.

Q = quick test. Makes 24 folders and 24 files through your own hard
    disk driver, plus one in the root folder, just as the desktop does
    when you make folders and save the desktop. It makes TOS read the
    disk again, checks every name, folder and file, deletes them all,
    and checks that the FAT and the root folder are as they were.
    5 times over. Then it writes to the drive itself in four different
    ways, 250 times each.
L = long test. The same, taking turns over and over until you press a
    key. This is the one to trust: the fault often waits until the
    machine is warm, so leave it running for an hour or more. It shows
    how many went wrong so far and when the first one was. If the
    folders get damaged it makes no more of them, and carries on with
    the other writes. The log has the time of each failure, a line
    every 10 minutes, and how many bytes were lost each time.
C = chip check. Watches the DMA address counter, which must not move by
    itself. Nothing goes to the drive. Any key stops it.
A = floppy drive and 1772 tests. They have their own menu, see
    FLOPPY.TXT.

In the long test:
 Folder rounds   folders and files, made by your hard disk driver
 Your driver     your driver writing to one file, checked each time
 32-bit writes   STEDMA's own writes, the way which sets the fault off
 16-bit writes   STEDMA's own writes, the way which avoids it
 Counter steps   the chip check: how often the counter moved by itself

What the result means:
 PASS       no data was lost this time. A pass in Q, or in L after a few
            minutes, does not clear the machine. Run L for longer.
 CLASSIC    32-bit writes lost data (or in C, moved the counter) and
            16-bit ones did not. That is the classic STE fault.
 DAMAGED    files or folders were wrong, but STEDMA's own writes were
            not. If "Your driver" is bad as well, it is the driver's
            writes. Otherwise check the drive, cable and power supply.
 EVERY MODE all the ways of writing failed. Something else is wrong as
            well: check the drive, cable and power supply.
 NO FAULT   (C only) nothing seen this time. That is not a pass. Try it
            warm, and Q or L is the real proof.
 CAN'T TELL (C only) the counter can't be read on this machine, as in
            some emulators.

How it was tested:
 My own STE with the C025913-38 DMA chip, loop test, chips heated by
 hand, same drive and program each time:

   Original Motorola 68000   81 of 3300 writes bad
   HC 68000                   0 of 2000 writes bad
   My STE536 accelerator      0 of 5250 writes bad

 With the original CPU: 16-bit writes 0 of 1320 bad, 32-bit writes 59
 of 1320, my hard disk driver 22 of 660. Cold, it passed.

 So the HC CPU, the classic fix, cured it. There are many ways the DMA
 can fail, and no single fix covers them all. The HC CPU and the other
 causes and fixes are all in my STE DMA Survival Guide:
 www.exxosforum.co.uk/atari/last/DMASG/index.htm

 Those runs were with STEDMA 1.1. The code which writes to the disk has
 not changed since.

 Version 1.5 also had 42 runs in an emulator, with the fault added and
 without it, all with the right answer. The long
 test with the new folder check and C has run on my STE with the
 STE536 for 34 minutes, no errors. How the floppy tests were tested
 is in FLOPPY.TXT.

If a partition gets wrecked, don't use it until it has been cleared.
My PARTCLR program can do that (github.com/exxosuk/STEDMA, PARTCLR
folder).
Results are added to STEDMA.LOG.

Q and L need an ACSI drive. IDE and SCSI drives get just the folder
test. It will not run on a Falcon. It has been used on one real STE and
in an emulator, not on an ST, Mega STE or TT.

Thanks to:
 Christian Zietz, who found the difference between word (16-bit) and
 long word (32-bit) writes to the DMA chip: the long ones set the
 fault off, and word ones avoid it.
 www.chzsoft.de/site/hardware/new-atari-ste-bad-dma-investigation
 Atarinside, whose BADDMA gave me the idea of checking the DMA address
 counter. The code in STEDMA is its own.
 github.com/Atarinside/BADDMA
 Everyone who tried the fixes on their own machines and reported back.

Licence: for private, non-commercial use only. Credit to exxos must
always be kept. You can share it for free, unchanged. If you change it
or use any part of it and give that out, you must publish the complete
source under the same licence. Nothing may be sold. See LICENSE.TXT.
(Copies taken before 27 Dec 2026 stay under the GNU GPL they came with.)

Files:
 STEDMA.PRG   the program
 FLOPPY.TXT   the floppy and 1772 tests
 STEDMA.PNG   example screen of the long test, from an emulator set up to
              have the fault
 CHIPCHK.PNG  the same for the chip check
 SOURCE       stedma.c, floppy.c, crt0.S, build.sh (gcc-m68k-linux-gnu)
 LICENSE.TXT  the licence
