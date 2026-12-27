#!/bin/sh
# Copyright (C) 2026 exxos (www.exxosforum.co.uk)
# SPDX-License-Identifier: GPL-3.0-or-later
# Free software under the GNU GPL, version 3 or later, with added terms: credit must be kept and changed versions marked.
# See LICENSE and ADDITIONAL-TERMS.txt. There is NO WARRANTY of any kind.
# build.sh - builds STEDMA.PRG from stedma.c, floppy.c and crt0.S for the 68000 (TOS executable with relocation table).
# Needs: gcc-m68k-linux-gnu, binutils, python3. Run by hand: sh build.sh. Writes STEDMA.PRG, build.log, STEDMA.LST.
set -e
cd "$(dirname "$0")"; T=$(mktemp -d); X=m68k-linux-gnu
{ $X-gcc --version | head -1
$X-gcc -m68000 -Os -ffreestanding -fno-builtin -fno-pic -fno-pie -fno-stack-protector -fno-tree-loop-distribute-patterns -fomit-frame-pointer -mstrict-align -malign-int -fno-strict-aliasing -fno-store-merging -Wall -Wno-array-bounds -Wno-misleading-indentation -c stedma.c -o $T/a.o
$X-gcc -m68000 -Os -ffreestanding -fno-builtin -fno-pic -fno-pie -fno-stack-protector -fno-tree-loop-distribute-patterns -fomit-frame-pointer -mstrict-align -malign-int -fno-strict-aliasing -fno-store-merging -fno-expensive-optimizations -Wall -Wno-array-bounds -Wno-misleading-indentation -c floppy.c -o $T/b.o
$X-gcc -m68000 -c crt0.S -o $T/c.o
cat > $T/l.ld <<'L'
ENTRY(_start)
SECTIONS { . = 0; .text : { *c.o(.text) *(.text*) *(.rodata*) *(.data*) . = ALIGN(4); } .bss : { *(.bss*) *(COMMON) . = ALIGN(4); } /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) } }
L
$X-ld -z noexecstack --no-warn-rwx-segments -nostdlib --no-relax --emit-relocs -T $T/l.ld -o $T/p.elf $T/c.o $T/a.o $T/b.o
$X-objdump -d $T/p.elf > STEDMA.LST; $X-objcopy -O binary -j .text $T/p.elf $T/p.bin
$X-objdump -r $T/p.elf > $T/rel; $X-size -A $T/p.elf > $T/size
python3 - $T <<'P'
import re,struct,sys
T=sys.argv[1]; t=open(T+'/p.bin','rb').read(); bss=int(re.search(r'^\.bss\s+(\d+)',open(T+'/size').read(),re.M).group(1))
r=[]
for a,k in re.findall(r'^([0-9a-f]+)\s+(R_68K_\w+)',open(T+'/rel').read(),re.M):
    if k=='R_68K_32': r.append(int(a,16))
    elif not k.startswith('R_68K_PC'): sys.exit('bad reloc '+k)
r=sorted(set(r)); o=struct.pack('>I',r[0]); p=r[0]
for x in r[1:]:
    d=x-p; p=x
    while d>254: o+=b'\1'; d-=254
    o+=bytes([d])
open('STEDMA.PRG','wb').write(struct.pack('>HIIIIIIH',0x601a,len(t),0,bss,0,0,0,0)+t+o+b'\0')
print('STEDMA.PRG text',len(t),'bss',bss,'relocations',len(r))
P
} 2>&1 | tee build.log
rm -rf $T
