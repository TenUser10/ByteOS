# ByteOS x86

A 32-bit x86 operating system featuring a VGA Mode 13h (`320x200`) graphical desktop, PS/2 mouse and keyboard input, CMOS RTC clock, command-line shell, ATA-backed note editor (`TWFS`), and integer calculator.

![ByteOS Desktop](screenshots/desktop.png)

## Key Features

- **Bootloader & Protected Mode:** Loads the kernel from disk via BIOS LBA Extended Read (`INT 13h`, `AH = 42h`) into `0x1000`, sets up the GDT, and switches into 32-bit Protected Mode.
- **Desktop GUI (`320x200`):** Renders the desktop scene, taskbar, **MENU** button, real-time CMOS RTC clock, mouse cursor, and application icons (**Shell**, **Textwall**, **Calculaty**, **Reboot**).
- **ByteOS Shell:** Supports `help`, `ver`, `clear`, `desktop`, `calculaty`, `time`, `info`, `reboot`, `echo <text>`, `textwall`, and `textwall <filename>`.
- **Textwall (`TWFS`):** Note editor that reads and writes file data directly through ATA ports (`0x1F0–0x1F7`).
- **Calculaty:** Basic integer calculator supporting `+`, `-`, `*`, and `/`.

## Screenshots

| Desktop & Apps | Shell & Tools |
| :---: | :---: |
| ![Desktop](screenshots/desktop.png) | ![Shell](screenshots/shell.png) |
| ![Textwall](screenshots/textwall.png) | ![Calculaty](screenshots/calculaty.png) |

## Toolchain & Environment

- **NASM** (assembles the 16-bit bootloader and 32-bit `kernel_entry.asm`)
- **MSYS2 UCRT64 Toolchain** (`g++`, `ld`, `objcopy` targeting `i386pe` / `-m32`)
- **QEMU** (`qemu-system-x86_64`) to run `byteos.img`
- **Windows Batch Script** (`run.bat`)

## Project Structure

```text
ByteOS/
├── boot/
│   ├── boot.asm
│   ├── disk.asm
│   ├── gdt.asm
│   ├── print_16.asm
│   ├── print_32.asm
│   └── switch_pm.asm
├── kernel/
│   ├── kernel_entry.asm
│   ├── kernel.cpp
│   ├── keyboard.h
│   └── link.ld
└── run.bat
