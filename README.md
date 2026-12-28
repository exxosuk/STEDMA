# STEDMA 1.5

Tests an Atari STE for the classic "bad DMA" fault, the one which wrecks a hard drive partition when you make a few folders. It also tests the floppy drive, the 1772 floppy chip and the bus between that and the DMA chip.

There are two more programs in here: [RDYTEST](#rdytest-for-bad-floppy-chip-reads), for a different fault which I have only seen with a 68030 accelerator so far, and [PARTCLR](#partclr-for-a-wrecked-partition), which clears a wrecked partition.

**The later C398739-001A, often called the "good" DMA chip, does not solve the fault RDYTEST looks for.** I have tried one in my own STE and it has it as well.

By exxos - [exxosforum.co.uk](https://www.exxosforum.co.uk)

![The long test running in an emulator set up to have the fault](STEDMA.PNG)

## Read this first

**The Q and L tests write to your hard drive.** If your machine has the fault, they can wreck the partition you pick. Use a spare one with nothing on it that you want, and back up your other partitions first. The C test writes to no hard drive at all. The floppy tests only ever use drive A:, and refuse to write to a disk with files on it.

**Use at your own risk.** It works for me, but it may not work for others. There is no warranty of any kind.

## Using it

1. Start the ST in plain TOS (not MiNT or MagiC), with your hard disk driver loaded for Q and L.
2. Run STEDMA.PRG from floppy, so the log is saved there.
3. Pick a test:

| Key | Test | Writes to the hard drive? |
|---|---|---|
| Q | Quick test: folders and files through your own driver, then direct writes to the drive | Yes |
| L | Long test: the same, taking turns until you press a key | Yes |
| C | Checks the DMA chip on its own | No |
| A | Floppy drive and 1772 tests, with a menu of their own | Never the hard drive. The floppy only if you pick W |

**Use the long test if you want to be sure.** The fault often waits until the machine is warm, so a pass in the first few minutes doesn't clear it. Leave L running for an hour or more.

What the results mean is in [README.TXT](README.TXT), and [FLOPPY.TXT](FLOPPY.TXT) for the floppy tests.

Q and L need an ACSI drive. IDE and SCSI drives get just the folder test. It will not run on a Falcon. It has been used on one real STE and in an emulator, not on an ST, Mega STE or TT.

## What it looks for

The fault is in the writes, and what usually shows it is the desktop: make a few folders, save the desktop, open and close the window a few times, and the names turn to rubbish. So that is the main test.

1. **Folders and files.** It makes 24 folders, 24 files and one more file in the root folder, through your own hard disk driver. Then it makes TOS forget what it has in memory and read the disk again, as the desktop does when you press Esc in a window. Every name, folder and file is checked, then all of it is deleted. At the end the FAT and the root folder must be exactly as they were before.
2. **Direct writes.** STEDMA writes to its own test file in four different ways, 16-bit and 32-bit, and reads every one back. On a machine with the fault the 32-bit ones lose bytes and the 16-bit ones don't. This tells the classic fault from a bad drive, cable or power supply.
3. **Your own driver.** In the long test your hard disk driver writes to the same file, and that is checked straight off the disk.

If something is wrong it is read a second time. If it is right then, the write was fine and it counts as a bad read.

It looks at what ends up on the disk, not at which DMA chip is fitted. A "good" DMA chip doesn't always cure these problems.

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

The table shows it: the same machine went from 81 bad writes to none, just from swapping the CPU for an HC type, with the chips as hot as I dared.

There are many ways the DMA can fail, and no single fix covers them all. The HC CPU and the other causes and fixes are all in my [STE DMA Survival Guide](https://www.exxosforum.co.uk/atari/last/DMASG/index.htm).

### In an emulator

No emulator I know of has this fault, so I added it to Hatari, to make sure STEDMA finds it when it is there and keeps quiet when it isn't. For version 1.5 that was 42 runs of the hard drive tests with healthy and faulty machines, a 68000 and a 68030, TOS 1.02 to 2.06 and EmuTOS, different drivers and partitions, and a fault which only starts after a while, like it does with heat. Every one gave the right answer.

I also compared the old folder check with the new one on the same damaged disks. Seven folder rounds were damaged. The old check saw 4 of them and the new one saw all 7. In the other 3 only the FAT was damaged, and nothing looked wrong yet.

The floppy tests had another 34 runs in version 1.4, some clean and some with faults put in on purpose: wrong bits on the 1772's data bus, lost words, wrong DMA addresses, missed head steps, damaged tracks and false write protects. They have not changed.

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

### The long test on my STE

Version 1.5's long test has run on my STE with the STE536 and its new firmware fitted, on 28 December 2026. That was 34 minutes with the DMA chip and the GSTMCU heated up, and it includes the new folder check and the C test:

| Test | How many | Bad |
|---|---|---|
| Folder rounds | 73 | 0 |
| My installed hard disk driver | 730 | 0 |
| 32-bit writes | 1460 | 0 |
| 16-bit writes | 1460 | 0 |
| DMA address counter, C test | 292,000 | 0 |

So it keeps quiet on a machine which is fine. L runs the C test in turn with the real writes, and the log says at the end how often the two agreed.

### Not proven yet

The new folder check and the C test still have to be tried on the same STE with the original CPU, to see if they catch the real fault there. The merged version of the floppy tests has only been run on that STE with the STE536 fitted (42 passes, no errors), not with the original CPU either.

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

## RDYTEST, for bad floppy chip reads

This is a different fault from the classic one, but it comes from the same DMA chip. Loading from floppy throws up drive errors, even though the disk is fine. So far I have only seen it with a 68030 accelerator which has its cache turned on.

**Fitting the "good" DMA chip, the C398739-001A, does not cure it.** The RDY line jumps up with that one as well, and the reads go wrong (results below). What cured it here was new firmware in the accelerator.

**RDYTEST now runs on a stock STE or ST as well, so we can find out if it happens there too.** If you have one, please run it for ten seconds and let me know on [exxosforum.co.uk](https://www.exxosforum.co.uk) what it says, along with the number on your DMA chip. A PASS is just as useful as a FAIL.

When an accelerator is running from its cache and its own RAM, the data bus in the STE goes quiet and all its lines drift high. If the CPU then reads the floppy chip, the upper 8 data lines come out of the DMA chip's own buffer, which still holds the end of the last disk access. If there are zeros in it, the chip has to pull all 8 of them low at the same moment, and that can make its RDY line jump up. The STE takes that as "ready", so the CPU is given its answer before the floppy chip has put it there.

So it comes and goes, depending on what was read from the disk last. [RDYTEST](RDYTEST) fills that buffer itself, then does those reads over and over and counts the bad ones. No disk is used, and nothing goes to the hard drive.

![RDYTEST on my own STE with the STE536](RDYTEST/RDYTEST.JPG)

That is my own STE with the C025913-38 DMA chip and my STE536 accelerator, on 28 December 2026. On the left is its normal firmware. With $00 in the buffer 79% of the reads were bad, with $FF not a single one. On the right is new firmware which copes with it, and that had no bad reads in over 11 million. Since then it has also done 34 minutes of STEDMA's long test on an ACSI drive, with the DMA chip and the GSTMCU heated up, and there wasn't a single error. Copying 60 files from the hard drive to a floppy with both caches on went without a fault too, with every byte compared afterwards. The floppy tests in STEDMA then did 42 passes with the cache on: 11,295 sectors written, 11,295 read back and 209 sides formatted, with no errors.

What is connected to the RDY line makes a difference as well ([photo](RDYTEST/PROBE.JPG), all three done in one go). With nothing on it 80% of the reads were bad, with a scope probe on it 25%, and with the same probe switched to 1X, which loads the line more, there was not a single bad one in 3.2 million reads.

To be sure about it, I went back to the old firmware which has the fault, and stopped RDY from jumping up. Nothing else was changed, and RDYTEST went from FAIL to PASS, with not a single bad read in over 52 million. So RDY is what causes it.

I have also tried the later C398739-001A in the same STE, the one often called the "good" DMA chip. With the old firmware 68% of the reads were bad with $00 in the buffer, and it also goes wrong when all 8 lines have to go high at once. The same spike is there on RDY. With the new firmware it passes as well.

**Don't fit a capacitor to RDY because of that.** I tried 116pF, and the next thing the STE wrote to the floppy wrecked its directory. RDY is also used to hand over every word of a DMA transfer.

- It runs on any ST or STE with its 68000, or with a 68030 accelerator which has fast RAM.
- You don't need a scope to run it. PASS means your machine is fine with it, FAIL means it isn't.
- It also shows how long one read takes with 00 and with FF in the buffer. If the first one is shorter, DTACK came too early, even if the byte happened to be right.
- Version 1.4 has run on my own STE with the STE536 and both DMA chips: FAIL with the old firmware, PASS with the new one. With a plain 68000 it has only been run in an emulator so far, which is why I would like to see some real ones.
- Please don't use the older versions any more. 1.1 used whatever was left in the buffer, so it could say PASS on a machine with the fault, and 1.3 showed the wrong percentages with a C398739-001A and an accelerator.
- It says nothing about the classic hard drive fault, use STEDMA for that one.
- Not known yet: whether a stock STE, an ST, the IMP DMA chip or other accelerators do it, and whether it can upset a hard drive.

Instructions are in its [README.TXT](RDYTEST/README.TXT), and the source is in the same folder.

FDCSCOPE is in there as well, for a 68030 accelerator only. It does the same reads in a steady loop, so you can look at them on a scope. **Unplug anything on the printer port before you run that one**, as it uses the strobe line to trigger the scope. Version 1.5 has only been run in an emulator so far, 1.3 was used on my STE.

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

RDYTEST needs m68k-atari-mint-gcc instead (it was built with version 4.6.4):

```
cd RDYTEST/SOURCE
sh build.sh
```

## Changes

- **RDYTEST 1.3** (28 December 2026): runs on a stock 68000 as well, and shows how long a read takes, the CPU and the TOS version.
- **RDYTEST 1.2** and **FDCSCOPE 1.4** (28 December 2026): both fill the DMA chip's buffer themselves now, because the fault depends on what is in it. RDYTEST 1.1 could say PASS on a machine with the fault.
- **RDYTEST 1.1** with its source, and **FDCSCOPE 1.3** (28 December 2026) added to this repository. STEDMA itself has not changed.
- **Licence** (27 December 2026): from now on my own licence, below, in place of the GNU GPL. Copies taken before this change stay under the GPL they came with.
- **1.5** (28 December 2026): a quick test and a long test in place of the full test and the loop. The long test now makes folders as well, runs until you press a key, shows the time and logs when each failure happened and how many bytes were lost. The folder test makes TOS read everything back off the disk, checks the FAT and the root folder, and tells a bad read from a bad write.
- **1.4** (27 December 2026): the floppy and 1772 tests, which were a separate program called FLOPTEST, with one fix: a disk side which dropped out for a moment and came back was not counted. PARTCLR 1.0 added to this repository.
- **1.3** (27 December 2026): the C test, also run as part of F and L. The test is now picked before the drive letter. All text fits in low resolution.
- **1.2** (22 December 2026): first release.

## Licence

The full terms are in [LICENSE.TXT](LICENSE.TXT). In short:

- For private, non-commercial use only.
- Credit must always be kept: "Based on STEDMA by exxos - www.exxosforum.co.uk".
- You can share it for free, unchanged.
- If you change it, or use any part of it in your own work, and give that out, you must publish the complete source under the same licence and say it is changed.
- Nothing may be sold, and it may not be used commercially, without my written permission.
- There is no warranty of any kind.

PARTCLR and RDYTEST have the same licence, each with its own LICENSE.TXT.

## Thanks

- [Christian Zietz](https://www.chzsoft.de/site/hardware/new-atari-ste-bad-dma-investigation/), who found the difference between word (16-bit) and long word (32-bit) writes to the DMA chip: the long ones set the fault off, and word ones avoid it.
- ijor, who suggested looking at the RDY line, and pointed out that the upper byte of those reads comes from the DMA chip's buffers.
- [Atarinside](https://github.com/Atarinside/BADDMA), for the idea of checking the DMA address counter.
- Everyone who tried the fixes on their own machines and reported back.
