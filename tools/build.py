#!/usr/bin/env python3
"""Build PillOS for RP2040 (bare metal) without pico-sdk.

Steps: compile the app (linked at flash+0x100), assemble the official
pico-sdk boot2 (BSD-3, vendored under tools/boot2/), checksum+pad it,
then emit build/PillOS.uf2 (drag-and-drop onto a Pico) and
build/PillOS.bin (combined flash image, load at 0x10000000).

Usage: python tools/build.py [--clean] [--werror]
"""
import argparse
import glob
import os
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FIRMWARE = os.path.join(ROOT, "firmware")
BUILD = os.path.join(ROOT, "build")
BOOT2 = os.path.join(ROOT, "tools", "boot2")
TARGET = "PillOS"
ARCH_FLAGS = ["-mcpu=cortex-m0plus", "-mthumb", "-mabi=aapcs"]


def find_toolchain():
    if shutil.which("arm-none-eabi-gcc"):
        return ""
    patterns = [
        r"C:\Program Files (x86)\Arm GNU Toolchain arm-none-eabi\*\bin",
        r"C:\Program Files\Arm GNU Toolchain arm-none-eabi\*\bin",
        r"C:\ST\STM32CubeIDE*\plugins\com.st.stm32cube.ide.mcu.externaltools.*\tools\bin",
        r"C:\Program Files\STMicroelectronics\STM32CubeIDE*\plugins\com.st.stm32cube.ide.mcu.externaltools.*\tools\bin",
        os.path.expanduser(r"~\AppData\Local\Programs\Arm GNU Toolchain*\bin"),
    ]
    for pat in patterns:
        for bin_dir in sorted(glob.glob(pat), reverse=True):
            if os.path.exists(os.path.join(bin_dir, "arm-none-eabi-gcc.exe")) or \
               os.path.exists(os.path.join(bin_dir, "arm-none-eabi-gcc")):
                print(f"[build] toolchain in {bin_dir}")
                return os.path.join(bin_dir, "arm-none-eabi-")
    return None


def run(cmd):
    print("[build] " + " ".join(str(c) for c in cmd))
    result = subprocess.run([str(c) for c in cmd])
    if result.returncode != 0:
        sys.exit(result.returncode)


def main():
    parser = argparse.ArgumentParser(description="Build PillOS for RP2040")
    parser.add_argument("--clean", action="store_true")
    parser.add_argument("--werror", action="store_true")
    args = parser.parse_args()

    if args.clean and os.path.isdir(BUILD):
        shutil.rmtree(BUILD)
    os.makedirs(BUILD, exist_ok=True)

    prefix = find_toolchain()
    if prefix is None:
        print("error: arm-none-eabi-gcc not found. Install the GNU Arm "
              "Embedded Toolchain or: winget install Arm.GnuArmEmbeddedToolchain",
              file=sys.stderr)
        sys.exit(1)

    cc = prefix + "gcc"
    ld = prefix + "ld"
    objcopy = prefix + "objcopy"
    size = prefix + "size"

    cflags = [cc] + ARCH_FLAGS + [
        "-std=c11", "-O2", "-g3", "-Wall", "-Wextra",
        "-ffunction-sections", "-fdata-sections",
        "-I", FIRMWARE,
    ]
    if args.werror:
        cflags.append("-Werror")

    objects = []
    for src in sorted(glob.glob(os.path.join(FIRMWARE, "*.c"))):
        obj = os.path.join(BUILD, os.path.splitext(os.path.basename(src))[0] + ".o")
        objects.append(obj)
        run(cflags + ["-c", src, "-o", obj])

    elf = os.path.join(BUILD, TARGET + ".elf")
    run([cc] + objects + ARCH_FLAGS + [
        "-T", os.path.join(FIRMWARE, "rp2040.ld"),
        "-specs=nano.specs",
        "-Wl,--gc-sections",
        "-Wl,--no-warn-rwx-segments",
        "-Wl,--print-memory-usage",
        "-Wl,-Map," + os.path.join(BUILD, TARGET + ".map"),
        "-lc", "-lm",
        "-o", elf,
    ])

    app_bin = os.path.join(BUILD, "app.bin")
    run([objcopy, "-O", "binary", elf, app_bin])
    run([size, elf])

    # --- boot2 (official pico-sdk W25Q080 second stage, vendored) ---
    boot2_obj = os.path.join(BUILD, "boot2.o")
    run([cc] + ARCH_FLAGS + ["-I", BOOT2, "-c",
                             os.path.join(BOOT2, "boot2_w25q080.S"),
                             "-o", boot2_obj])
    boot2_elf = os.path.join(BUILD, "boot2.elf")
    run([ld, "-Ttext=0", "--build-id=none", "-e", "_stage2_boot",
         boot2_obj, "-o", boot2_elf])
    boot2_bin = os.path.join(BUILD, "boot2.bin")
    run([objcopy, "-O", "binary", boot2_elf, boot2_bin])

    uf2 = os.path.join(BUILD, TARGET + ".uf2")
    flash_bin = os.path.join(BUILD, TARGET + ".bin")
    run([sys.executable, os.path.join(ROOT, "tools", "make_uf2.py"),
         boot2_bin, app_bin, uf2, flash_bin])
    print(f"\n[build] done: {uf2} (drag onto a Pico in BOOTSEL mode)")
    print(f"[build]        {flash_bin} (combined flash image, base 0x10000000)")


if __name__ == "__main__":
    main()
