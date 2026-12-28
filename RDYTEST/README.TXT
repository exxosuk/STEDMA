RDYTEST 1.2 (28 Dec 2026) - floppy chip reads with a 68030 accelerator
by exxos - www.exxosforum.co.uk

Counts bad reads of the floppy chip in an ST or STE with a 68030
accelerator. It is for when loading from floppy throws up drive errors
with the cache on, even though the disk is fine.

This is not the classic "bad DMA" fault with hard drives. STEDMA tests
for that one.

No disk is read or written, and nothing goes to the hard drive.

USE AT YOUR OWN RISK. It works for me, but it may not work for others.
There is no warranty of any kind.

PLEASE DON'T USE 1.1 ANY MORE. It could say PASS on a machine with the
fault, because it used whatever the last disk access had left in the
DMA chip's buffer. 1.2 fills that buffer itself.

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

Three lines show if the buffer makes a difference:
   as loaded  the buffer as it was when the program started
   all 00     filled with 00, the worst case. PASS and FAIL are for
              this one
   all FF     filled with FF
 "top" is the upper byte of the reads, which comes from the buffer.

PASS means your accelerator copes with it. It says nothing about the
classic hard drive fault.

If it says FAIL and you have a scope:
 You can check if it comes from the RDY line of the DMA chip, as it
 does on mine. Press a key, and don't change anything until the count
 at the end of its line has gone (about 12 seconds):
   1  with nothing on RDY
   2  with a scope probe on RDY, switched to 10X
   3  the same probe switched to 1X, if it has a switch
   4  anything else you want to try
 One photo of the screen then shows them all.

 RDY is pin 38 of the 40 pin DMA chip. On my STE, the type without a
 separate Blitter chip, it is also on the rear leg of R303, to the
 right of the YM2149. The other leg is 5V.

 Don't leave a capacitor on RDY. I tried 116pF, and the next thing the
 STE wrote to the floppy wrecked its directory.

FDCSCOPE.TOS 1.4, for looking at it with a scope:
 The same reads in a steady loop. UNPLUG everything from the printer
 port first, its strobe line gets pulses. Trigger on the falling edge
 of the strobe (printer port pin 1). The read is just to the left of
 it.
   W  a pulse after a WRONG read only
   E  a pulse after EVERY read
   L  as E, but with all the data lines low before the read
   F  as E, but with FF in the buffer instead of 00
 With L and F it should not go wrong. The keys also work while it
 runs, any other key ends it. DTACK is on the front leg of R102 on my
 STE, the other leg is 5V. Keep in mind that a probe on RDY makes the
 fault happen less, or not at all.

What goes wrong:
 When the data bus has been quiet for about a microsecond, all its
 lines are high. If the CPU then reads the floppy chip, the upper 8
 data lines come out of the DMA chip's own buffer. With zeros in it
 the chip has to pull all 8 of them low at the same moment, and that
 can make its RDY line jump up. The STE takes that as "ready" and
 gives DTACK to the CPU about 315ns too early, before the byte is
 there.

 The buffer still holds the end of the last disk access, so the fault
 comes and goes with what was read from the disk.

 An accelerator with its cache on leaves the bus quiet all the time. A
 68000 hardly ever does.

How it was tested:
 My own STE with the C025913-38 DMA chip and my STE536 accelerator,
 nothing on RDY:

   Normal firmware, buffer 00    79.1% bad
   Normal firmware, buffer FF    none
   New firmware, buffer 00       none in 11.5 million reads

 The new firmware is still being tested. With 1.1, normal firmware and
 all three in one go, 3.2 million reads each:

   Nothing on RDY         80.4% bad
   Scope probe at 10X     25.2% bad
   The same probe at 1X   none

 FDCSCOPE 1.4 has only been run in an emulator so far, 1.3 was used on
 my STE.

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
 RDYTEST.JPG   what RDYTEST 1.2 showed on my STE
 PROBE.JPG     the same with 1.1, with and without a scope probe
               on RDY
 SOURCE        rdytest.c, core.S, crt0.s and build.sh
               (m68k-atari-mint-gcc)
 LICENSE.TXT   the licence
