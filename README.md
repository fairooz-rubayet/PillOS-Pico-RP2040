# PillOS for Raspberry Pi Pico (RP2040)

![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)
![Platform: RP2040](https://img.shields.io/badge/Platform-RP2040%20(Pico)-blue.svg)
![Language: C11](https://img.shields.io/badge/Language-C11-orange.svg)
![Kernel: preemptive round-robin](https://img.shields.io/badge/Kernel-preemptive%20round--robin-green.svg)

**PillOS on the Raspberry Pi Pico — bare metal, no pico-sdk.**
Hold BOOTSEL, drag `PillOS.uf2` onto the Pico, open a serial terminal,
and your Pico boots into a mini computer: preemptive kernel, interactive
shell, heartbeat LED, optional OLED dashboard. One port in the
[PillOS family](https://github.com/fairooz-rubayet/PillOS); the kernel/shell
core is shared, only the board layer differs. Details:
[`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md).

```
[boot] PillOS 1.0.0 starting
[boot] core clock: 125 MHz
[boot] UART1 console ready (115200 baud, 8N1)
[boot] kernel ready (1 ms tick, 10 ms time slice)
[boot] shell task created
[boot] led task created (GPIO25 LED, blinking)
[boot] no OLED found (optional - continuing without)
[boot] oled task created
[boot] 4 tasks ready - starting scheduler

   ____  _ _ _    ___  ____   ___
  |  _ \ (_) | |  / _ \/ ___| / _ \
  | |_) | | | | | | | \___ \| | | |
  |  __/ | | | |_| |_| |___) | |_| |
  |_|    |_|_|_|  \___/|____/ \___/

PillOS 1.0.0 - tiny OS for RP2040 (Raspberry Pi Pico) (Cortex-M0+ @ 125 MHz)
Type 'help' for commands.

pill>
```

## Features

- **Preemptive round-robin kernel** (Cortex-M0+): SysTick slices, PendSV
  switches on PSP written in Thumb-1-safe assembly (M0+ has no 32-bit
  LDM/STM encodings), blocking delays, yield. Static stacks with
  paint-based high-water marks (`tasks` command).
- **Interactive UART shell:** Tab completion, arrow-key history,
  backspace editing; `help about version info tasks mem uptime led echo
  calc clear oled reboot`.
- **Demo tasks:** GPIO25 heartbeat LED + SSD1306 OLED dashboard over
  bit-banged I2C (GP2/GP3, open-drain pads). No display? Driver probes
  and idles quietly.
- **Self-contained build:** genuine pico-sdk boot2 vendored under
  `tools/boot2/` (BSD-3, see its NOTES.md) — assembled and checksummed
  by the build, **no pico-sdk checkout required**. Only
  `arm-none-eabi-gcc` + Python.
- **Host-tested portable modules** (calc + ring buffer): 52 checks.

### Size (measured reference build)

| Region | Used | Total | |
|---|---|---|---|
| Flash (app) | 19,080 B | 2 MiB | 0.9% (+ 256 B boot2) |
| RAM | 14,736 B | 256 KiB | 5.6% (incl. 12 KiB stack-pool reservation) |

## Hardware & wiring

| Part | Notes |
|---|---|
| Raspberry Pi Pico (RP2040) | or any W25Q-flash RP2040 board with a Pico-style UF2 bootloader |
| USB-TTL adapter (3.3 V) | console: GP0 (TX) / GP1 (RX) |
| SSD1306 OLED (optional) | I2C addr `0x3C` on GP2/GP3 |

**Console:** PL011 UART0 on **GP0 (TX) → adapter RX, GP1 (RX) → adapter
TX**, GND common, **115200 8N1**. (GP0/GP1 are the Pico's default serial
pins, same as MicroPython/Arduino `Serial` defaults.)

**OLED (optional):** VCC→3.3 V, GND→GND, SCL→GP2, SDA→GP3.

## Quick start

1. **Easiest:** download `PillOS.uf2` from the
   [latest GitHub Release](../../releases). Hold **BOOTSEL** while
   plugging USB, drag the `.uf2` onto `RPI-RP2`, release. Done — it
   reboots straight into PillOS.
2. **Build it yourself:** `winget install Arm.GnuArmEmbeddedToolchain`
   (Windows) / `apt install gcc-arm-none-eabi` / `brew install --cask gcc-arm-embedded`,
   then `python tools/build.py` (or `make`) → `build/PillOS.uf2`.
3. Serial terminal at **115200 8N1** wired to GP0/GP1, type `help`.

Try: `calc (2+3)*4-10/3`, `led blink 200`, `tasks`, `info`,
`he`+Tab completion, up-arrow history.

## How flashing works here

RP2040's bootrom requires a checksummed 256-byte second-stage bootloader
that puts the QSPI flash into continuous-read XIP mode. PillOS vendors
the official pico-sdk `boot2_w25q080` (BSD-3) under `tools/boot2/`,
assembles it during the build, pads+checksums it with a faithful
reimplementation of pico-sdk's `pad_checksum`
(`tools/make_uf2.py`), prepends it to the app (linked at
`0x10000100`), and wraps the result as a standard RP2040 UF2
(family `0xE48BFF56`). `build/PillOS.bin` is the same combined flash
image for picotool/OpenOCD users (load address `0x10000000`).

## Configuration

All tunables in [`firmware/config.h`](firmware/config.h). UART pins are
GP0/GP1 in `uart.c`; OLED pins GP2/GP3 in `i2c_bitbang.c`; LED GP25 in
`board.c`. Core clock 125 MHz (XOSC→PLL) in `board.c` — change the PLL
post-dividers there if you want a different speed (UART divisor follows
`SystemCoreClock` automatically).

## Project structure

```
firmware/
├── config.h            tunables + chip identity
├── main.c              boot: clocks → UART → tasks → scheduler
├── kernel.c/.h         scheduling policy (shared across ports)
├── port.c/.h           Cortex-M0+ PendSV/SysTick port (Thumb-1 safe)
├── board.c/.h          XOSC→PLL 125 MHz, GPIO25 LED, newlib stubs
├── uart.c/.h           PL011 UART0 (GP0/GP1), RX ring, printf
├── shell.c/.h          interactive shell + commands
├── calc.c/.h ringbuf.h portable, host-tested modules
├── apps.c/.h           LED task + OLED dashboard task
├── oled.c/.h           SSD1306 driver + 3×5 font
├── i2c_bitbang.c/.h    software I2C (open-drain pads) GP2/GP3
├── rp2040_regs.h       minimal register map (no pico-sdk)
├── startup_rp2040.c    vector table (IRQ20 = UART0), VTOR, reset
└── rp2040.ld           linker script (app at flash+0x100)
tools/
├── build.py            full bare-metal build (app + boot2 + UF2)
├── make_uf2.py         boot2 pad/checksum + UF2 packaging
└── boot2/              vendored pico-sdk boot2 (BSD-3, see NOTES.md)
tests/host_test.c       PC tests (52 checks)
docs/ARCHITECTURE.md    how it works + how to extend
```

## Limitations (honest list)

- **Core 0 only** — core 1 is never started (PillOS tasks are strictly
  single-core; nothing here multicore-schedules).
- W25Q080-class flash boot2 (covers Pico's W25Q16JV too, per upstream);
  exotic flash chips need a different vendored boot2.
- No heap/filesystem/networking in the kernel; shell owns the console;
  tasks that return park forever.
  Details in [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md).

## Testing

```sh
gcc -std=c11 -Wall -Wextra -I firmware tests/host_test.c firmware/calc.c -o host_test
./host_test
```

## Credits & License

PillOS itself: MIT (see [LICENSE](LICENSE)). The second-stage bootloader
under `tools/boot2/` is Copyright (c) 2019-2021 Raspberry Pi (Trading)
Ltd., BSD-3-Clause, from the pico-sdk — see `tools/boot2/NOTES.md`.
