#!/bin/bash
# C programs compiled for PowerPC and translated, against the same programs compiled for this PC: bash run.sh [WHAT ...]
# WHAT: plain, scratch (ppu.exe --scratch: registers that nobody reads any more stay out of memory), poison (the same, with nonsense in everything that the look at the program calls dead); none named: all three
# PPU=PROGRAM: another translator than build/tools/ppu.exe. SAME=1: the PowerPC programs of the last run. Both for mutate.py
K="$(realpath --relative-to=. "$(dirname "$0")/../../..")"; [ "$K" != . ] || { echo "start this in the folder of the game"; exit 2; }
CL="$(python -B "$K/tools/where.py" clang-cl | tr -d '\r')"; T=build/tests/programs; PPU="${PPU:-./build/tools/ppu.exe}"; WHAT="${*:-plain scratch poison}"; mkdir -p $T; set -e
for w in $WHAT; do case $w in plain|scratch|poison) ;; *) echo "not known: $w"; exit 2;; esac; done
F="-nologo -O2 -arch:AVX2 -clang:-ffp-contract=off -D_CRT_SECURE_NO_WARNINGS -I$K/runtime/include -w"
if [ -z "$SAME" ]; then
cat > $T/ppc.sh <<'S'
[ -f $K/tests/ppu/programs/prog.c ] || exit 1; B=$(ls -d /usr/lib/llvm*/bin | tail -1); T=build/tests/programs; set -e
for o in O1 O2 O3; do
  $B/clang --target=powerpc64-unknown-linux -mcpu=970 -maltivec -mabi=elfv2 -$o -ffreestanding -fno-builtin -fno-jump-tables -ffp-contract=off -fno-pic -w -c $K/tests/ppu/programs/prog.c -o $T/$o.o
  $B/clang --target=powerpc64-unknown-linux -mcpu=970 -mabi=elfv2 -c $K/tests/ppu/programs/jump.s -o $T/jump.o
  # no-toc-optimize: the address of a function that is called through a pointer stands in the data, as it does in a game
  $B/ld.lld -static -e t_crc --image-base=0x10000000 --no-toc-optimize $T/$o.o $T/jump.o -o $T/$o.elf
  $B/llvm-nm $T/$o.elf | awk '$2 ~ /[Tt]/ {print $1, $3}' > $T/$o.names
done
S
rm -f $T/O?.elf; wsl -d "$(python -B "$K/tools/where.py" wsl | tr -d '\r')" -- env K="$K" bash -s < $T/ppc.sh 2>&1 | tr -d '\0'; [ -f $T/O3.names ] && [ -f $T/O3.elf ]
"$CL" $F -c "$K/tests/ppu/programs/prog.c" -Fo$T/native.obj
fi
one() { case $2 in plain) how=;; scratch) how=--scratch;; poison) how="--scratch --poison";; esac; N=$T/$1_$2${OUT}; mkdir -p $N/obj
  "$PPU" --elf $T/$1.elf $T/$1.names $N/cpp --jobs 1 $how > $N/ppu.log 2>&1 || { tail -3 $N/ppu.log; return 1; }; grep -A4 -E "unsupported|setjmp|scratch" $N/ppu.log
  "$CL" $F -std:c++20 -EHsc "$K/tests/ppu/programs/main.cpp" $N/cpp/ppu_*.cpp $T/native.obj -Fe$N/t.exe -Fo$N/obj/ > $N/cl.log || { grep -m5 error $N/cl.log; return 1; }; timeout 60 $N/t.exe $T/$1.elf $T/$1.names; }
for w in $WHAT; do for o in O1 O2 O3; do (set +e; one $o $w > $T/$o$w$OUT.log 2>&1; echo $? > $T/$o$w$OUT.rc) & done; wait; done
r=0; for w in $WHAT; do for o in O1 O2 O3; do echo "-- PowerPC compiled with $o, translated: $w"; cat $T/$o$w$OUT.log; [ "$(cat $T/$o$w$OUT.rc)" = 0 ] || r=1; done; done; exit $r
