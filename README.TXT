STEDMA 1.2 (22 Dec 2026) - STE bad DMA tester
by exxos - www.exxosforum.co.uk

Tests a hard drive on the ACSI port for the classic STE "bad DMA"
fault, the one which wrecks a partition when you make a few folders.

USE AT YOUR OWN RISK. It works for me, but it may not work for
others. There is no warranty of any kind, and no promises it won't go
rogue and start a family.

IT WRITES TO YOUR HARD DRIVE. If your machine has the fault, the test
can wreck the partition you pick. Use a spare one with nothing on it
that you want, and back up your other partitions first.

To use it:
 1. Start the ST with your hard disk driver loaded, in plain TOS
    (not MiNT or MagiC).
 2. Run STEDMA.PRG from floppy, so the log is saved there.
 3. Pick the drive letter, press Y, then F or L.

F = full test. Writes to the drive in four different ways, 250 times
    each, then makes and checks folders and files, 5 times over.
L = loop. The same writes plus your own hard disk driver, taking
    turns, over and over. It shows how many went wrong so far. Good
    for a fault which only shows up when the machine is warm. SPACE
    stops it. Let the machine cool, then press SPACE again.

The letters in loop mode:
 P = 16-bit writes with a pause     W = 16-bit writes
 L = 32-bit writes                  A = 32-bit writes, all registers
 D = your own hard disk driver

What the result means:
 PASS       no data was lost this time. The fault can come and go with
            temperature, so test it warm as well as cold.
 CLASSIC    32-bit writes lost data and 16-bit writes with a pause did
            not. That is the classic STE fault.
 EVERY MODE all the ways of writing failed. Something else is wrong as
            well: check the drive, cable and power supply.

If a partition gets wrecked, my PARTCLR program can empty it again.
Results are added to STEDMA.LOG.

ACSI drives only. IDE and SCSI drives get just the folder test. It
will not run on a Falcon. It has been used on one real STE and in an
emulator, not on an ST, Mega STE or TT.

Thanks to Christian Zietz, who worked out what causes the fault.

Licence: GNU GPL version 3 or later, with added terms. You can use, copy
and change it, but credit to exxos must be kept, changed versions must
say they are changed, and the source must be given out with them. See
LICENSE and ADDITIONAL-TERMS.txt.

Files:
 STEDMA.PRG   the program
 STEDMA.PNG   example screen, from an emulator set up to have the
              fault on every 32-bit write
 SOURCE       stedma.c, crt0.S and build.sh (gcc-m68k-linux-gnu)
 LICENSE      the GNU GPL version 3
 ADDITIONAL-TERMS.txt   the credit terms
