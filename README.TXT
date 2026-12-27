STEDMA 1.4 (27 Dec 2026) - STE bad DMA and floppy tester
by exxos - www.exxosforum.co.uk

Tests an STE for the classic "bad DMA" fault, the one which wrecks a
hard drive partition when you make a few folders. Also tests the floppy
drive, the 1772 floppy chip and the bus between that and the DMA chip.

USE AT YOUR OWN RISK. It works for me, but it may not work for
others. There is no warranty of any kind, and no promises it won't go
rogue and start a family.

F AND L WRITE TO YOUR HARD DRIVE. If your machine has the fault, they
can wreck the partition you pick. Use a spare one with nothing on it
that you want, and back up your other partitions first. C writes to no
hard drive at all. A only ever uses floppy drive A:.

To use it:
 1. Start the ST in plain TOS (not MiNT or MagiC), with your hard disk
    driver loaded for F and L.
 2. Run STEDMA.PRG from floppy, so the log is saved there.
 3. Pick C, F, L or A. For F and L, pick the drive letter and press Y.

C = chip check. Watches the DMA address counter, which
    must not move by itself. Nothing goes to the drive. SPACE stops it.
F = full test. Writes to the drive in four different ways, 250 times
    each, then makes and checks folders and files, 5 times over.
L = loop. The same writes plus your own hard disk driver, taking
    turns, over and over. It shows how many went wrong so far. Good
    for a fault which only shows up when the machine is warm. SPACE
    stops it. Let the machine cool, then press SPACE again.
A = floppy drive and 1772 tests. They have their own menu, see
    FLOPPY.TXT.

The letters in loop mode:
 P = 16-bit writes with a pause     W = 16-bit writes
 L = 32-bit writes                  A = 32-bit writes, all registers
 D = your own hard disk driver      C = false steps in the chip check

What the result means:
 PASS       no data was lost this time. The fault can come and go with
            temperature, so test it warm as well as cold.
 CLASSIC    32-bit writes lost data (or in C, moved the counter) and
            16-bit ones did not. That is the classic STE fault.
 EVERY MODE all the ways of writing failed. Something else is wrong as
            well: check the drive, cable and power supply.
 NO FAULT   (C only) nothing seen this time. That is not a pass. Try it
            warm, and F or L is the real proof.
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

 The HC CPU is the classic fix, which I first found in 2017. It has
 worked on several of my own machines and many other people have
 confirmed it on theirs. I have never said it will fix every machine.
 There are many ways the DMA can fail: the power supply, the drive's
 cable and the drive's own firmware have all turned out to be the cause
 for people on my forum. That is why I wrote the STE DMA Survival
 Guide. If the loop still finds bad writes with an HC CPU fitted, go
 through the rest of it:
 www.exxosforum.co.uk/atari/last/DMASG/index.htm

 Also 27 runs in an emulator, with the fault added and without it, all
 with the right answer. The C test is new and has only been run in the
 emulator so far. How the floppy tests were tested is in FLOPPY.TXT.

If a partition gets wrecked, my PARTCLR program can empty it again
(github.com/exxosuk/STEDMA, PARTCLR folder).
Results are added to STEDMA.LOG.

F and L need an ACSI drive. IDE and SCSI drives get just the folder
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

Licence: GNU GPL version 3 or later, with added terms. You can use, copy
and change it, but credit to exxos must be kept, changed versions must
say they are changed, and the source must be given out with them. See
LICENSE and ADDITIONAL-TERMS.txt.

Files:
 STEDMA.PRG   the program
 FLOPPY.TXT   the floppy and 1772 tests
 STEDMA.PNG   example screen of the loop, from an emulator set up to
              have the fault
 CHIPCHK.PNG  the same for the chip check
 SOURCE       stedma.c, floppy.c, crt0.S, build.sh (gcc-m68k-linux-gnu)
 LICENSE      the GNU GPL version 3
 ADDITIONAL-TERMS.txt   the credit terms
