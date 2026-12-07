# ByteOS

A custom x86 operating system and command-line shell built from scratch in NASM Assembly and C++ on Windows.

## Project Structure

* `boot/` — 16-bit boot sector, GDT, and protected-mode switch routines
* `kernel/` — Kernel entry point, direct VGA text-mode driver (`0xB8000`), PS/2 keyboard input (`0x60`/`0x64`), shell commands, and `textwall` ATA PIO note storage
* `run.bat` — Build, disk image preparation, and QEMU launch script
* `make_iso.py` — Bootable ISO image generator from the disk image

## Toolchain & Requirements

* MSYS2 UCRT64 (`g++ -m32 -ffreestanding`, `ld -m i386pe`, `objcopy`)
* NASM
* QEMU (`qemu-system-x86_64`)

## Build and Run

```bat
run.bat
To build a bootable ISO image:

python make_iso.py
qemu-system-x86_64 -cdrom byteos.iso -boot d -hda byteos.img
Shell Commands
help — List available commands

ver — Display ByteOS version info

clear — Clear the VGA screen

textwall — List saved note files on disk

textwall <name> — Open or create a note file (ENTER to save, ESC to exit)
