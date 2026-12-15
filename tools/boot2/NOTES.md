# Vendored boot2 sources (provenance)

The files in this directory are the RP2040 **second-stage bootloader**
exactly as shipped in the Raspberry Pi **pico-sdk** (BSD-3-Clause,
Copyright (c) 2019-2021 Raspberry Pi (Trading) Ltd.):

| File | pico-sdk origin |
|---|---|
| `boot2_w25q080.S` | `src/rp2040/boot_stage2/boot2_w25q080.S` |
| `boot2_helpers/exit_from_boot2.S` | `src/rp2040/boot_stage2/asminclude/boot2_helpers/` |
| `boot2_helpers/wait_ssi_ready.S` | same |
| `boot2_helpers/read_flash_sreg.S` | same |
| `pico/asm_helper.S` | `src/rp2040/pico_platform/include/pico/asm_helper.S` |
| `hardware/regs/addressmap.h`, `ssi.h`, `pads_qspi.h`, `m0plus.h` | `src/rp2040/hardware_regs/include/hardware/regs/` |
| `hardware/platform_defs.h` | `src/rp2040/hardware_regs/include/hardware/` |

**One local modification:** in `pico/asm_helper.S` the line
`#include "pico.h"` was removed (replaced with an explanatory comment),
because PillOS assembles boot2 standalone without the pico-sdk platform
headers. None of the macros used by boot2 depend on `pico.h`. All other
files are byte-identical to upstream.

Why vendor it? PillOS's whole pitch is "one toolchain, no SDK". The
bootrom REQUIRES a valid checksummed 256-byte boot2 that puts the W25Q
flash into continuous-read XIP mode before any application code can run.
Vendoring the SDK's boot2 (BSD-3) keeps this port self-contained and
buildable with nothing but `arm-none-eabi-gcc` + Python.
`tools/make_uf2.py` replicates pico-sdk's `pad_checksum` CRC algorithm.
