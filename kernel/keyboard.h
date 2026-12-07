#ifndef KEYBOARD_H
#define KEYBOARD_H

static inline unsigned char inb(unsigned short port) {
    unsigned char ret;
    asm volatile ("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

static inline void outb(unsigned short port, unsigned char val) {
    asm volatile ("outb %0, %1" : : "a"(val), "Nd"(port));
}

static inline unsigned short inw(unsigned short port) {
    unsigned short ret;
    asm volatile ("inw %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

static inline void outw(unsigned short port, unsigned short val) {
    asm volatile ("outw %0, %1" : : "a"(val), "Nd"(port));
}

static void flush_kbd_buffer() {
    while ((inb(0x64) & 0x01) != 0) {
        (void)inb(0x60);
    }
}

static char read_key() {
    while (true) {
        unsigned char status = inb(0x64);
        if ((status & 0x01) != 0) {
            unsigned char sc = inb(0x60);
            if ((status & 0x20) != 0) {
                continue;
            }
            if ((sc & 0x80) != 0) {
                continue;
            }
            if (sc == 0x01) return 27;
            if (sc == 0x1C) return '\n';
            if (sc == 0x0E) return '\b';
            if (sc == 0x39) return ' ';
            if (sc == 0x02) return '1';
            if (sc == 0x03) return '2';
            if (sc == 0x04) return '3';
            if (sc == 0x05) return '4';
            if (sc == 0x06) return '5';
            if (sc == 0x07) return '6';
            if (sc == 0x08) return '7';
            if (sc == 0x09) return '8';
            if (sc == 0x0A) return '9';
            if (sc == 0x0B) return '0';
            if (sc == 0x0C) return '-';
            if (sc == 0x0D) return '+';
            if (sc == 0x37) return '*';
            if (sc == 0x10) return 'q';
            if (sc == 0x11) return 'w';
            if (sc == 0x12) return 'e';
            if (sc == 0x13) return 'r';
            if (sc == 0x14) return 't';
            if (sc == 0x15) return 'y';
            if (sc == 0x16) return 'u';
            if (sc == 0x17) return 'i';
            if (sc == 0x18) return 'o';
            if (sc == 0x19) return 'p';
            if (sc == 0x1E) return 'a';
            if (sc == 0x1F) return 's';
            if (sc == 0x20) return 'd';
            if (sc == 0x21) return 'f';
            if (sc == 0x22) return 'g';
            if (sc == 0x23) return 'h';
            if (sc == 0x24) return 'j';
            if (sc == 0x25) return 'k';
            if (sc == 0x26) return 'l';
            if (sc == 0x27) return ';';
            if (sc == 0x2C) return 'z';
            if (sc == 0x2D) return 'x';
            if (sc == 0x2E) return 'c';
            if (sc == 0x2F) return 'v';
            if (sc == 0x30) return 'b';
            if (sc == 0x31) return 'n';
            if (sc == 0x32) return 'm';
            if (sc == 0x33) return ',';
            if (sc == 0x34) return '.';
            if (sc == 0x35) return '/';
        }
    }
}

#endif