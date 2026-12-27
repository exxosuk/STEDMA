# STEDMA 1.4

Tests an Atari STE for the classic "bad DMA" fault, the one which wrecks a hard drive partition when you make a few folders. It also tests the floppy drive, the 1772 floppy chip and the bus between that and the DMA chip.

By exxos - [exxosforum.co.uk](https://www.exxosforum.co.uk)

![The loop running in an emulator set up to have the fault](STEDMA.PNG)

## Read this first

**The F and L tests write to your hard drive.** If your machine has the fault, they can wreck the partition you pick. Use a spare one with nothing on it that you want, and back up your other partitions first. The C test writes to no hard drive at all. The floppy tests only ever use drive A:, and refuse to write to a disk with files on it.

**Use at your own risk.** It works for me, but it may not work for others. There is no warranty of any kind.

## Using it

1. Start the ST in plain TOS (not MiNT or MagiC), with your hard disk driver loaded for F and L.
2. Run STEDMA.PRG from floppy, so the log is saved there.
3. Pick a test:

| Key | Test | Writes to the hard drive? |
|---|---|---|
| C | Checks the DMA chip on its own | No |
| F | Full test: direct writes, then folders and files through your own driver | Yes |
| L | Loop: every kind of write takes turns until you press SPACE, for a fault which only shows when the machine is warm | Yes |
| A | Floppy drive and 1772 tests, with a menu of their own | Never the hard drive. The floppy only if you pick W |

What the results mean is in [README.TXT](README.TXT), and [FLOPPY.TXT](FLOPPY.TXT) for the floppy tests.

F and L need an ACSI drive. IDE and SCSI drives get just the folder test. It will not run on a Falcon. It has been used on one real STE and in an emulator, not on an ST, Mega STE or TT.

## How it was tested

### On a real STE with the fault

My own STE, with the C025913-38 DMA chip and TOS 2.06. Cold, it passed everything. Then I heated the chips by hand with the test running, and the fault turned up:

- The folder test lost nearly everything: 3 names left out of 48.
- 32-bit writes lost 12 bytes after the first 32, exactly what Christian Zietz measured on his own machine.

Then the loop, with the same STE, hard drive and program each time, changing only the CPU, and the chips heated every time:

| CPU fitted | Writes checked | Bad writes |
|---|---|---|
| Original Motorola 68000 (NMOS) | 3300 | **81** |
| HC 68000 | 2000 | **0** |
| My STE536 accelerator (68030) | 5250 | **0** |

The 81 bad writes with the original CPU split up like this:

| Kind of write | Writes checked | Bad writes |
|---|---|---|
| 16-bit | 1320 | 0 |
| 32-bit | 1320 | 59 |
| My installed hard disk driver | 660 | 22 |

These runs were done on 22 December 2026 with STEDMA 1.1. The code which writes to the disk has not changed since.

### The HC CPU, the classic fix

I first found that swapping the CPU for an HC type cured this in February 2017, and it is written up on my [DMA fix page](https://www.exxosforum.co.uk/atari/last/DMAfix/index.htm). It is also in my [STE DMA Survival Guide](https://www.exxosforum.co.uk/atari/last/DMASG/index.htm), along with the other causes and fixes, such as pull-ups and the power supply.

It is a solid fix. It has worked on several of my own machines, and many other people have confirmed it on theirs over the years. For example:

- Oliver de Font, on more than one STE with the -38 DMA chip (user reports on the [DMA fix page](https://www.exxosforum.co.uk/atari/last/DMAfix/index.htm))
- [Dlfrsilver](https://www.exxosforum.co.uk/forum/viewtopic.php?p=140333#p140333), where changing the DMA chip did not help but the HC CPU did
- [dad664npc](https://www.exxosforum.co.uk/forum/viewtopic.php?p=103966#p103966), whose STE had the hard drive write problems and was fine with the HC CPU fitted
- [rubber_jonnie](https://www.exxosforum.co.uk/forum/viewtopic.php?p=23549#p23549), who says that change on its own is enough to resolve DMA issues on the STE

The table above puts numbers on it: the same machine went from 81 bad writes to none, just from swapping the CPU, with the chips as hot as I dared.

I have never said it will fix every machine. There are many ways the DMA can fail, and no single fix covers them all, which is exactly why the survival guide was written. For example, these people on my forum had no luck with the HC CPU on its own, and it turned out to be something else:

- [The power supply](https://www.exxosforum.co.uk/forum/viewtopic.php?p=124174#p124174), cured by recapping it properly
- [The drive's cable](https://www.exxosforum.co.uk/forum/viewtopic.php?p=140797#p140797)
- [The drive's own firmware](https://www.exxosforum.co.uk/forum/viewtopic.php?p=57519#p57519)

It also matters where the CPU came from, as faulty and fake ones are about.

Christian Zietz writes that his STE still failed with an HC CPU. I have not seen that machine, so I can't say why.

So if the loop still finds bad writes with an HC CPU fitted, go through the rest of the guide.

### In an emulator

No emulator I know of has this fault, so I added it to Hatari, to make sure STEDMA finds it when it is there and keeps quiet when it isn't. For the hard drive tests that was 27 runs with healthy and faulty machines, a 68000 and a 68030, TOS 1.04, 1.62, 2.06 and EmuTOS, different drivers and partitions, and a fault which comes and goes like it does with heat. Every one gave the right answer. The floppy tests had another 34 runs, some clean and some with faults put in on purpose: wrong bits on the 1772's data bus, lost words, wrong DMA addresses, missed head steps, damaged tracks and false write protects.

### The floppy tests

These were a program of their own called FLOPTEST, and are now merged into STEDMA. FLOPTEST 1.2 ran 33 passes on my STE with the STE536 fitted, with nothing wrong:

| Test | How many | Wrong |
|---|---|---|
| 1772 registers written and read back | 293,124 reads | 0 |
| DMA address counter written and read back | 64,400 | 0 |
| Write protect, track 0 and index signals | 399,807 looks | 0 |
| Sectors written | 8,748 | 0 |
| Sectors read | 8,748 | 0 |
| Disk sides formatted and checked | 161 | 0 |

### Not proven yet

The C test is new and has only been run in the emulator so far, and so has the merged version of the floppy tests. The C test still has to be tried on my faulty STE. Until then, F and L are the real proof. L also runs the C test in turn with the real writes, and says at the end how often the two agreed.

## The C test

![The C test finding the fault in the emulator](CHIPCHK.PNG)

When the fault happens, the DMA address counter moves on by itself and bytes get skipped. The C test watches that counter while it writes to a register inside the DMA chip. If the counter moves when it shouldn't, the fault is there. No command and no data goes to the drive.

If it finds nothing, that is not a pass. The fault can come and go with heat, so check it warm as well.

The idea of watching the DMA address counter comes from [BADDMA](https://github.com/Atarinside/BADDMA) by Atarinside. The code in STEDMA is its own.

## The floppy and 1772 tests

TOS tries a bad floppy sector 3 times and says nothing if a later try works. These tests talk to the floppy chip directly, one try at a time, and write down every failure. They do it with the machine quiet, with the CPU busy and with the blitter busy. Press A, then:

| Key | Test | Writes to the floppy? |
|---|---|---|
| W | Write, read and format. Needs a disk with no files on it | Yes |
| R | Read only | No |
| B | Only the 1772 chip bus, the DMA address counter and the drive signals | No |

The chip bus test writes the 1772's registers and reads them back thousands of times. If a value comes back wrong, it says which data line it was. A bad line there is one way to get a false "write protected" message.

## PARTCLR, for a wrecked partition

[PARTCLR](PARTCLR) puts one hard drive partition back to "just formatted" in a few seconds, for when STEDMA or the fault itself has wrecked its folders. The partition table and the other drive letters are left alone. **Everything on the partition you pick is lost.** Instructions are in its [README.TXT](PARTCLR/README.TXT), and the source is in the same folder.

![PARTCLR about to clear the wrecked partition on my STE](PARTCLR/PARTCLR.JPG)

## Building it

Needs gcc-m68k-linux-gnu, binutils and python3:

```
cd SOURCE
sh build.sh
cd ../PARTCLR/SOURCE
sh build.sh
```

## Changes

- **1.4** (27 December 2026): the floppy and 1772 tests, which were a separate program called FLOPTEST, with one fix: a disk side which dropped out for a moment and came back was not counted. PARTCLR 1.0 added to this repository.
- **1.3** (27 December 2026): the C test, also run as part of F and L. The test is now picked before the drive letter. All text fits in low resolution.
- **1.2** (22 December 2026): first release.

## Licence

GNU GPL version 3 or later ([LICENSE](LICENSE)), with added terms ([ADDITIONAL-TERMS.txt](ADDITIONAL-TERMS.txt)). In short:

- You can use it, copy it and change it.
- Credit must be kept: "Based on STEDMA by exxos - www.exxosforum.co.uk".
- Changed versions must say they are changed.
- If you give it out, changed or not, or use any of it in your own program, the complete source must be made available under the same licence.

## Thanks

- [Christian Zietz](https://www.chzsoft.de/site/hardware/new-atari-ste-bad-dma-investigation/), who found the difference between word (16-bit) and long word (32-bit) writes to the DMA chip: the long ones set the fault off, and word ones avoid it.
- [Atarinside](https://github.com/Atarinside/BADDMA), for the idea of checking the DMA address counter.
- Everyone who tried the fixes on their own machines and reported back.
