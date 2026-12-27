PARTCLR 1.0 (22 Dec 2026) - empty one hard disk partition
by exxos - www.exxosforum.co.uk

Puts one partition back to "just formatted" in a few seconds, for
when its folders are corrupted. The partition table and all other
drive letters are left alone.

EVERYTHING ON THE PARTITION YOU PICK IS LOST.

USE AT YOUR OWN RISK. It works for me, but it may not work for
others, and there is no warranty of any kind. Back up anything you
care about first, on all your partitions, not just the one you are
clearing.

To use it:
 1. Start the ST with your hard disk driver loaded, in plain TOS
    (not MiNT or MagiC).
 2. Run PARTCLR.PRG from a floppy or another partition.
 3. Pick the drive letter. It shows the size and what is in the root
    folder, so you can see it is the right one.
 4. Press Y to clear it. It checks its work afterwards.
 5. Press Esc when finished, then press RESET.

It will not touch: floppies, the drive the ST booted from, the drive
it was started from, FAT12 or FAT32 partitions, or a partition whose
layout does not make sense.

It can't repair a damaged partition table or boot sector, and it does
not look for bad sectors. The disk name is cleared as well.

Results are saved in PARTCLR.LOG.

How it was tested:
 On my STE it put a 476MB partition right after the bad DMA fault had
 wrecked its folders (that is the one in the picture). In an emulator,
 on disks filled with junk, with TOS 1.04, 2.06 and EmuTOS and
 partitions up to 490MB. Each disk was compared byte for byte before
 and after: only the chosen partition's FATs and root folder changed.
 Not tested with IDE or SCSI drives, or on a TT.

Licence: for private, non-commercial use only. Credit to exxos must
always be kept. You can share it for free, unchanged. If you change it
or use any part of it and give that out, you must publish the complete
source under the same licence. Nothing may be sold. See LICENSE.TXT.
(Copies taken before 27 Dec 2026 stay under the GNU GPL they came with.)

Files:
 PARTCLR.PRG  the program
 PARTCLR.JPG  example screen
 SOURCE       partclr.c, crt0.S and build.sh (gcc-m68k-linux-gnu)
 LICENSE.TXT  the licence
