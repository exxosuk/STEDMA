# STEDMA 1.3

Tests an Atari STE for the classic "bad DMA" fault, the one which wrecks a hard drive partition when you make a few folders.

By exxos - [exxosforum.co.uk](https://www.exxosforum.co.uk)

![The loop running in an emulator set up to have the fault](STEDMA.PNG)

## Read this first

**The F and L tests write to your hard drive.** If your machine has the fault, they can wreck the partition you pick. Use a spare one with nothing on it that you want, and back up your other partitions first. The C test, new in 1.3, writes to no hard drive at all.

**Use at your own risk.** It works for me, but it may not work for others. There is no warranty of any kind.

## Using it

1. Start the ST in plain TOS (not MiNT or MagiC), with your hard disk driver loaded for F and L.
2. Run STEDMA.PRG from floppy, so the log is saved there.
3. Pick a test:

| Key | Test | Writes to the drive? |
|---|---|---|
| C | Checks the DMA chip on its own | No |
| F | Full test: direct writes, then folders and files through your own driver | Yes |
| L | Loop: every kind of write takes turns until you press SPACE, for a fault which only shows when the machine is warm | Yes |

What the results mean is in [README.TXT](README.TXT).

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

I first found that swapping the CPU for an HC type cured this in February 2017, and it is written up on my [DMA fix page](https://www.exxosforum.co.uk/atari/last/DMAfix/index.htm). It is also in my [STE DMA Survival Guide](https://www.exxosforum.co.uk/atari/last/DMASG/index.htm), along with the other causes and fixes, such as pull-ups and the power supply. The table above is that fix being put to the test: the same machine went from 81 bad writes to none, just from swapping the CPU, with the chips as hot as I dared.

It is one machine though, and it may not cure every one. Christian Zietz has an STE which still fails with an HC CPU fitted. So fit one, then run the loop again with the machine warm.

### In an emulator

No emulator I know of has this fault, so I added it to Hatari, to make sure STEDMA finds it when it is there and keeps quiet when it isn't. That was 27 runs with healthy and faulty machines, a 68000 and a 68030, TOS 1.04, 1.62, 2.06 and EmuTOS, different drivers and partitions, and a fault which comes and goes like it does with heat. Every one gave the right answer.

### Not proven yet

The C test is new and has only been run in the emulator so far. It still has to be tried on my faulty STE. Until then, F and L are the real proof. L also runs the C test in turn with the real writes, and says at the end how often the two agreed.

## The C test

![The C test finding the fault in the emulator](CHIPCHK.PNG)

When the fault happens, the DMA address counter moves on by itself and bytes get skipped. The C test watches that counter while it writes to a register inside the DMA chip. If the counter moves when it shouldn't, the fault is there. No command and no data goes to the drive.

If it finds nothing, that is not a pass. The fault can come and go with heat, so check it warm as well.

## Building it

Needs gcc-m68k-linux-gnu, binutils and python3:

```
cd SOURCE
sh build.sh
```

## Changes

- **1.3** (27 December 2026): the C test, also run as part of F and L. The test is now picked before the drive letter. All text fits in low resolution.
- **1.2** (22 December 2026): first release.

## Licence

GNU GPL version 3 or later ([LICENSE](LICENSE)), with added terms ([ADDITIONAL-TERMS.txt](ADDITIONAL-TERMS.txt)). In short:

- You can use it, copy it and change it.
- Credit must be kept: "Based on STEDMA by exxos - www.exxosforum.co.uk".
- Changed versions must say they are changed.
- If you give it out, changed or not, or use any of it in your own program, the complete source must be made available under the same licence.

Thanks to [Christian Zietz](https://www.chzsoft.de/site/hardware/new-atari-ste-bad-dma-investigation/), who worked out what causes the fault.
