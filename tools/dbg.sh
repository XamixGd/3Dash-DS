#!/bin/bash
# usage: tools/dbg.sh <levelIndex> <startBlock>  -> /tmp/dbg.nds (godmode, starts directly in the level)
cd "$(dirname "$0")/.."
O=build/dbg; mkdir -p $O
F="$EXTRA -DDEBUG_GOD -DDEBUG_LEVEL=$1 -DDEBUG_PRACTICE=0 -DDEBUG_X=$2"
CF="-mcpu=arm946e-s -marm -O2 -ffreestanding -fno-builtin -nostdlib -fno-stack-protector -Isource -ILevels -IAudio -Ibuild -IModels/Ds"
arm-none-eabi-gcc $CF $F -c source/arm9.c -o $O/arm9.o || exit 1
arm-none-eabi-gcc $CF -Tsource/arm9.ld -o $O/arm9.elf build/obj/crt0_9.o $O/arm9.o $(ls build/obj/*.o | grep -v 'crt0_9\|/arm9.o') -lgcc || exit 1
arm-none-eabi-objcopy -O binary $O/arm9.elf $O/arm9.bin
cp build/arm9.bin build/arm9.release; cp $O/arm9.bin build/arm9.bin
python3 tools/mkrom.py /tmp/dbg.nds >/dev/null; cp build/arm9.release build/arm9.bin
