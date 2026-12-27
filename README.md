# STEDMA 1.2

Tests a hard drive on the Atari STE's ACSI port for the classic "bad DMA" fault, the one which wrecks a partition when you make a few folders.

By exxos - [exxosforum.co.uk](https://www.exxosforum.co.uk)

![STEDMA running in an emulator set up to have the fault](STEDMA.PNG)

## Read this first

**It writes to your hard drive.** If your machine has the fault, the test can wreck the partition you pick. Use a spare one with nothing on it that you want, and back up your other partitions first.

**Use at your own risk.** It works for me, but it may not work for others. There is no warranty of any kind.

## Using it

1. Start the ST with your hard disk driver loaded, in plain TOS (not MiNT or MagiC).
2. Run STEDMA.PRG from floppy, so the log is saved there.
3. Pick the drive letter, press Y, then F for the full test or L for the loop.

The loop is good for a fault which only shows up when the machine is warm. What the results mean is in [README.TXT](README.TXT).

ACSI drives only. IDE and SCSI drives get just the folder test. It will not run on a Falcon. It has been used on one real STE and in an emulator, not on an ST, Mega STE or TT.

## Building it

Needs gcc-m68k-linux-gnu, binutils and python3:

```
cd SOURCE
sh build.sh
```

## Licence

GNU GPL version 3 or later ([LICENSE](LICENSE)), with added terms ([ADDITIONAL-TERMS.txt](ADDITIONAL-TERMS.txt)). In short:

- You can use it, copy it and change it.
- Credit must be kept: "Based on STEDMA by exxos - www.exxosforum.co.uk".
- Changed versions must say they are changed.
- If you give it out, changed or not, or use any of it in your own program, the complete source must be made available under the same licence.

Thanks to Christian Zietz, who worked out what causes the fault.
