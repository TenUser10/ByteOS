# ByteOS

ByteOS is a lightweight 32-bit x86 protected-mode command-line operating system built with NASM Assembly and C++.

## Features

* **Interactive CLI Shell:** Runs directly in VGA text mode with keyboard input handling (`help`, `ver`, `clear`, `echo`, `time`, `info`, `reboot`).
* **textwall Note System:** Multi-file note editor with ATA PIO disk persistence across reboots (up to 8 files, 12-character names, up to 500 bytes per file; directory on LBA 27, data on LBA 28-35).
* **calculaty:** Built-in calculator supporting basic arithmetic (`+`, `-`, `*`, `/`) with `ESC` to exit back to the shell.
* **RTC Clock & Hardware Reboot:** Reads CMOS RTC time (`HH:MM:SS`) and reboots via keyboard controller port `0x64`.

## Build & Run

1. Build the kernel and disk image using `run.bat` (MSYS2 UCRT64 toolchain + NASM).
2. Generate the bootable ISO with `make_iso.py` if needed.
3. Launch in QEMU:

```bash
qemu-system-x86_64 -cdrom byteos.iso -boot d -hda byteos.img

Downloads & Links
• Download Page: https://tenuser10.github.io/ByteOS/
• GitHub Repository: https://github.com/TenUser10/ByteOS
• Ko-fi: https://ko-fi.com/tenuser10
• Author: TenUser10 (tenuser878@gmail.com)