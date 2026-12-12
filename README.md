# ByteOS x86
# ByteOS x86

A 32-bit x86 operating system featuring a VGA Mode 13h (`320x200`) graphical desktop, PS/2 mouse and keyboard input, CMOS RTC clock, command-line shell, ATA-backed note editor (`TWFS`), and integer calculator.

![ByteOS Desktop](byteos desktop.png)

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
A 32-bit x86 operating system featuring a VGA Mode 13h (`320x200`) graphical desktop, PS/2 mouse and keyboard input, CMOS RTC clock, command-line shell, ATA-backed note editor (`TWFS`), and integer calculator.

## Key Features

- **Bootloader & Protected Mode:** Loads the kernel from disk via BIOS LBA Extended Read (`INT 13h`, `AH = 42h`) into `0x1000`, sets up the GDT, and switches into 32-bit Protected Mode[cite: 1, 2, 11].
- **Desktop GUI (`320x200`):** Renders the desktop scene, taskbar, **MENU** button, real-time CMOS RTC clock, mouse cursor, and application icons (**Shell**, **Textwall**, **Calculaty**, **Reboot**)[cite: 5, 11].
- **ByteOS Shell:** Supports `help`, `ver`, `clear`, `desktop`, `calculaty`, `time`, `info`, `reboot`, `echo <text>`, `textwall`, and `textwall <filename>`.
- **Textwall (`TWFS`):** Note editor that reads and writes file data directly through ATA ports (`0x1F0–0x1F7`).
- **Calculaty:** Basic integer calculator supporting `+`, `-`, `*`, and `/`.

## Toolchain & Environment

- **NASM** (assembles the 16-bit bootloader and 32-bit `kernel_entry.asm`)[cite: 2, 4, 5]
- **MSYS2 UCRT64 Toolchain** (`g++`, `ld`, `objcopy` targeting `i386pe` / `-m32`)
- **QEMU** (`qemu-system-x86_64`) to run `byteos.img`
- **Windows Batch Script** (`run.bat`)[cite: 5]

## Project Structure

```text
ByteOS/
├── boot/
│   ├── boot.asm        # Boot sector (org 0x7c00), stack setup, and calls to load_kernel / switch_to_pm
│   ├── disk.asm        # Loads the kernel into KERNEL_OFFSET (0x1000) via BIOS LBA (AH = 42h)[cite: 11]
│   ├── gdt.asm         # Global Descriptor Table (Code 0x08, Data 0x10)[cite: 1]
│   ├── print_16.asm    # Real-mode string output via BIOS INT 10h[cite: 3]
│   ├── print_32.asm    # 32-bit protected-mode text-mode output
│   └── switch_pm.asm   # Transitions CPU from 16-bit Real Mode to 32-bit Protected Mode[cite: 2]
├── kernel/
│   ├── kernel_entry.asm# Entry point _start, zero-fills .bss, and calls byteos_main[cite: 4, 5]
│   ├── kernel.cpp      # VGA 320x200 graphics, Desktop, Shell, Calculaty, Textwall & ATA driver[cite: 5]
│   ├── keyboard.h      # PS/2 keyboard and mouse handling
│   └── link.ld         # Linker script laying out kernel sections[cite: 5]
└── run.bat             # Build and QEMU launch script[cite: 5]
