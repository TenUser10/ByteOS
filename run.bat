@echo off
setlocal
set "PATH=C:\msys64\ucrt64\bin;C:\Program Files\NASM;C:\Program Files\qemu;%PATH%"

nasm -f bin boot\boot.asm -o boot\boot.bin
if errorlevel 1 goto :fail

nasm -f win32 kernel\kernel_entry.asm -o kernel\kernel_entry.o
if errorlevel 1 goto :fail

g++ -ffreestanding -m32 -fno-exceptions -fno-rtti -fno-leading-underscore -c kernel\kernel.cpp -o kernel\kernel.o
if errorlevel 1 goto :fail

ld -m i386pe -e _start -o kernel\kernel.exe --image-base 0x1000 kernel\kernel_entry.o kernel\kernel.o
if errorlevel 1 goto :fail

objcopy -O binary -j .text -j .rdata -j .data kernel\kernel.exe kernel\kernel.bin
if errorlevel 1 goto :fail

copy /b boot\boot.bin + kernel\kernel.bin byteos.img >nul
if errorlevel 1 goto :fail

fsutil file seteof byteos.img 32768 >nul
if errorlevel 1 goto :fail

qemu-system-x86_64 -no-reboot -drive format=raw,file=byteos.img
pause
goto :eof

:fail
echo Build failed.
pause
exit /b 1