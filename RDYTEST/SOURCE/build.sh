#!/bin/sh
# Copyright (C) 2026 exxos (www.exxosforum.co.uk)
# Licence: LICENSE.TXT. Private, non-commercial use only; credit must be kept; changed or reused code must be published
# in full under the same licence; nothing may be sold. There is NO WARRANTY of any kind.
# build.sh - builds RDYTEST.TOS from rdytest.c, core.S and crt0.s. It is 68000 code and checks for a 68030 when it starts.
# Needs: m68k-atari-mint-gcc (made with version 4.6.4) for its compiler, strip and osbind.h, no other library. Run by hand: sh build.sh.
# Writes RDYTEST.TOS next to the source.
# -fno-defer-pop: Super() must not come between a call and gcc's late clean-up of its arguments.
# The printf line sets the program flags so that it loads into fast RAM if there is any. With a 68030 the fault can only show if the test loop keeps off the ST's bus.
set -e
cd "$(dirname "$0")"; X=m68k-atari-mint; O=RDYTEST.TOS
$X-gcc -m68000 -mshort -O2 -fomit-frame-pointer -fno-builtin -fno-defer-pop -nostdlib -Wall -Wno-unused crt0.s core.S rdytest.c -o $O -lgcc
$X-strip $O
printf '\0\0\0\7' | dd of=$O bs=1 seek=22 conv=notrunc 2>/dev/null
ls -l $O
