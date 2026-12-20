#!/bin/bash
# Run the actual linked RV32 game functions, supplying missing mask-ROM routines.
set -eu
cd "$(dirname "$0")/.."
export PYTHONPATH="$PWD/.tools/host/usr/lib/python3/dist-packages:${PYTHONPATH:-}"
export LD_LIBRARY_PATH="$PWD/.tools/host/usr/lib/x86_64-linux-gnu:${LD_LIBRARY_PATH:-}"
if ! command -v riscv32-esp-elf-gcc >/dev/null;then
 export PATH="$HOME/.espressif/tools/riscv32-esp-elf/esp-14.2.0_20251107/riscv32-esp-elf/bin:$PATH"
fi
mkdir -p simulator/build
riscv32-esp-elf-gcc -march=rv32imc_zicsr_zifencei -mabi=ilp32 -nostdlib -Ttext=0x40080000 -Wl,-e,__addsf3 \
  -Wl,-u,__addsf3,-u,__subsf3,-u,__divsf3,-u,__mulsf3,-u,__floatsisf,-u,__fixsfsi \
  -Wl,-u,__eqsf2,-u,__gtsf2,-u,__lesf2,-u,__gesf2,-u,__ltsf2,-u,__nesf2,-u,__unordsf2 \
  -Wl,-u,memcpy,-u,memset,-u,memcmp,-u,memmove,-u,__fixunssfsi -lgcc -lc -lgcc -o simulator/build/rom.elf
if [ "$#" -eq 0 ]; then
    hash=$(sha256sum dist/*full-0x0.bin | cut -d' ' -f1)
    set -- "firmware/build/firmware/$hash/FoloToy-AI-Passport.elf"
fi
/usr/bin/python3 -u tests/cpu.py "$1"
