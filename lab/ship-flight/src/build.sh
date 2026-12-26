#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-or-later
# Makes ship.hex, the lines ship_flight.py puts into the running game. Needs gcc (x86-64) and objcopy.
cd "$(dirname "$0")" || exit 1
t=$(mktemp -d) && gcc -O2 -mavx -mno-avx2 -ffreestanding -fPIC -fno-stack-protector -fcf-protection=none -fno-asynchronous-unwind-tables \
  -mno-red-zone -fno-math-errno -fno-tree-loop-distribute-patterns -nostdlib -static -Wl,--build-id=none -Wl,-T,ship.ld -Wall -Wextra -o "$t/ship.elf" ship.c \
  && objcopy -O binary "$t/ship.elf" "$t/ship.bin" && python3 -c "import sys;d=open(sys.argv[1],'rb').read();print('\n'.join(d[i:i+60].hex() for i in range(0,len(d),60)))" "$t/ship.bin" > ship.hex && echo "ship.hex $(wc -c < "$t/ship.bin")"
rm -r "$t"
