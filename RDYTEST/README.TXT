RDYTEST 1.1 (28 Dec 2026) - floppy chip reads with a 68030 accelerator
by exxos - www.exxosforum.co.uk

Counts bad reads of the floppy chip in an ST or STE with a 68030
accelerator. It is for when loading from floppy throws up drive errors
with the cache on, even though the disk is fine.

This is not the classic "bad DMA" fault with hard drives. STEDMA tests
for that one.

No disk is read or written, and nothing goes to the hard drive.

USE AT YOUR OWN RISK. It works for me, but it may not work for others.
There is no warranty of any kind.

To use it:
 1. You need a 68030 accelerator with fast RAM, and TOS 2.06 or later
    or EmuTOS. On a plain 68000 it stops with a message. If it isn't
    in fast RAM it says so, because the fault can't show then.
 2. Run RDYTEST.TOS from the desktop. A few times a second it does
    80,000 reads, and shows PASS on green if none was wrong or FAIL on
    red if some were. You don't need a scope for this.
 3. Any key but 1 to 4 ends it.

There is one sign for each go: a dot = none wrong, 2 = 20 to 29%
wrong, 7 = 70 to 79% wrong and so on.

PASS means your accelerator copes with it. It says nothing about the
classic hard drive fault.

If it says FAIL and you have a scope:
 You can check if it comes from the RDY line of the DMA chip, as it
 does on mine. Press a key, and don't change anything until the count
 at the end of its line has gone (about 10 seconds):
   1  with nothing on RDY
   2  with a scope probe on RDY, switched to 10X
   3  the same probe switched to 1X, if it has a switch
   4  anything else you want to try
 One photo of the screen then shows them all.

 RDY is pin 38 of the 40 pin DMA chip. On my STE, the type without a
 separate Blitter chip, it is also on the rear leg of R303, to the
 right of the YM2149. The other leg is 5V.

FDCSCOPE.TOS 1.3, for looking at it with a scope:
 The same reads in a steady loop. UNPLUG everything from the printer
 port first, its strobe line gets pulses. Trigger on the falling edge
 of the strobe (printer port pin 1). The read is just to the left of
 it.
   W  a pulse after a WRONG read only
   E  a pulse after EVERY read
   L  as E, but with all the data lines low before the read, and then
      it does not go wrong
 The keys also work while it runs, any other key ends it. DTACK is on
 the front leg of R102 on my STE, the other leg is 5V. Keep in mind
 that a probe on RDY makes the fault happen less, or not at all.

What goes wrong:
 When the data bus has been quiet for about a microsecond, all its
 lines are high. If the CPU then reads the floppy chip, the DMA chip
 has to pull a lot of them low at the same moment, and that can make
 its RDY line jump up. The STE takes that as "ready" and gives DTACK
 to the CPU about 315ns too early, before the byte is there.

 An accelerator with its cache on leaves the bus quiet all the time. A
 68000 hardly ever does.

How it was tested:
 My own STE with the C025913-38 DMA chip and my STE536 accelerator,
 3.2 million reads each time:

   Nothing on RDY         80.4% bad
   Scope probe at 10X     25.2% bad
   The same probe at 1X   none

 So the more the line is loaded, the less it goes wrong. New firmware
 for the STE536 which copes with it is being tested. Also run in an
 emulator, with and without bad reads put in on purpose.

 Not tested on an ST, with other accelerators or with other DMA chips.

If you run it, I would like to hear about it on my forum: the machine,
the accelerator and its firmware, the number on the DMA chip, and what
the test shows.

Licence: for private, non-commercial use only. Credit to exxos must
always be kept. You can share it for free, unchanged. If you change it
or use any part of it and give that out, you must publish the complete
source under the same licence. Nothing may be sold. See LICENSE.TXT.

Files:
 RDYTEST.TOS   the program
 FDCSCOPE.TOS  the same reads in a steady loop, for a scope
 RDYTEST.JPG   what RDYTEST showed on my STE
 SOURCE        rdytest.c, core.S, crt0.s and build.sh
               (m68k-atari-mint-gcc)
 LICENSE.TXT   the licence
