STE DMA chip tests 1.4 (28 December 2026)
by exxos - www.exxosforum.co.uk

NEW: RDYTEST 1.4 also gives the right numbers with the C398739-001A DMA
chip. With an accelerator and that chip 1.3 showed the wrong ones.
Please don't use RDYTEST 1.0 or 1.1 any more, they could say PASS on a
machine with the fault.

What this is about
  On my STE with the C025913-38 DMA chip and a 68030 board, reads of
  the floppy chip came back wrong when the cache was on. The top 8
  data lines of such a read come out of the DMA chip's own buffer. If
  all the data lines are high just before the read and the buffer
  holds 00, the chip pulls all 8 down at once and its RDY line jumps
  up with it. The STE can take that as "ready" and give DTACK to the
  CPU about 315ns too early, before the byte is there.
  The later C398739-001A, often called the "good" DMA chip, does NOT
  solve this. It does it as well, and it also goes wrong when the 8
  lines all go up at once.

What they need
  RDYTEST: any ST or STE with its 68000, or with a 68030 board that
  has fast RAM and TOS 2.06 or later or EmuTOS.
  FDCSCOPE: only the 68030 board.
  No disk is read or written.

RDYTEST.TOS 1.4 - counts the bad reads
  Start it from the desktop and leave it for ten seconds. It does
  80,000 reads at a time with 00 in the DMA chip's buffer, and shows
  PASS on green if they were all good, or FAIL on red. There is one
  sign for each go: a dot = all good, 2 = 20 to 29% wrong, 7 = 70 to
  79% wrong and so on, S = right byte but the read was cut short,
  L = only the "low bus" test went wrong. "status" is the right answer
  of the floppy chip which the reads are compared with.
  "us a read" is how long one read takes with 00 and with FF in the
  buffer. The two should be the same. If the first one is shorter,
  DTACK came too early.
  Four lines show if the buffer makes a difference:
    as loaded  the buffer as it was when the program started
    all 00     filled with 00
    all FF     filled with FF
    FF after a low bus   filled with FF, and all data lines low just
               before the read, so that 8 of them go up at once
  "top" is the upper byte as it was read back.
  Keys 1 to 4 are only for people with a scope, to compare what is on
  the RDY line. Press one and don't change anything until the count at
  the end of its line has gone (12 seconds with a 68030, about 35 with
  a 68000):
    1  with nothing on RDY
    2  with a scope probe on RDY, switched to 10X
    3  the same probe switched to 1X, if it has a switch
    4  anything else you want to try
  Any other key ends it.

  My STE536 with nothing on RDY: 00 about 79% wrong with the
  C025913-38 and 68% with the C398739-001A, FF none. With the new
  firmware: none wrong with either chip.

  Don't leave a capacitor on RDY. I tried 116pF, and the next thing
  the STE wrote to the floppy wrecked its directory.

FDCSCOPE.TOS 1.5 - the same reads in a steady loop for a scope
  Unplug everything from the printer port first, its strobe line gets
  pulses. Trigger on the falling edge of the strobe, the read is just
  to the left of it.
    W  a pulse after a WRONG read only
    E  a pulse after EVERY read
    L  as E, but with all data lines low before the read
    F  as E, but with FF in the buffer instead of 00
  With L and F it should not go wrong. The keys also work while it
  runs, any other key ends it.

Where to put the probes, on my STE (the type without a separate
Blitter chip)
  DTACK   R102, front leg (the other leg is 5V)
  RDY     R303, rear leg (the other leg is 5V), right of the YM2149
  Strobe  printer port pin 1

What to report
  The machine, any accelerator board and its firmware, the number on
  the DMA chip (C025913-38, C398739-001A or IMP), and a photo of it.
  A PASS is just as useful as a FAIL.

Tested on
  My STE536 in an STE, with the C025913-38 and the C398739-001A. With
  a plain 68000 RDYTEST has only been run in an emulator so far, and
  so has FDCSCOPE 1.5.

Licence: see LICENSE.TXT. Free for private use, credit always,
nothing is to be sold.
