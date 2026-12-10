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

static int mouse_x = 160;
static int mouse_y = 100;
static int mouse_left = 0;
static int mouse_clicked = 0;
static unsigned char mouse_cycle = 0;
static unsigned char mouse_pkt[3];

static void ps2_wait_write() {
    for (int i = 0; i < 100000; i++) {
        if ((inb(0x64) & 0x02) == 0) {
            return;
        }
    }
}

static void ps2_wait_read() {
    for (int i = 0; i < 100000; i++) {
        if ((inb(0x64) & 0x01) != 0) {
            return;
        }
    }
}

static void ps2_mouse_write(unsigned char val) {
    ps2_wait_write();
    outb(0x64, 0xD4);
    ps2_wait_write();
    outb(0x60, val);
}

static void init_ps2_mouse() {
    ps2_wait_write();
    outb(0x64, 0xA8);

    ps2_wait_write();
    outb(0x64, 0x20);
    ps2_wait_read();
    unsigned char status = (unsigned char)(inb(0x60) | 0x02);
    status &= (unsigned char)(~0x20);
    ps2_wait_write();
    outb(0x64, 0x60);
    ps2_wait_write();
    outb(0x60, status);

    ps2_mouse_write(0xF6);
    ps2_wait_read();
    (void)inb(0x60);

    ps2_mouse_write(0xF4);
    ps2_wait_read();
    (void)inb(0x60);

    mouse_x = 160;
    mouse_y = 100;
    mouse_left = 0;
    mouse_clicked = 0;
    mouse_cycle = 0;
}

static void flush_kbd_buffer() {
    while ((inb(0x64) & 0x01) != 0) {
        (void)inb(0x60);
    }
}

static char decode_scancode(unsigned char sc) {
    if (sc == 0x01) return 27;
    if (sc == 0x1C) return '\n';
    if (sc == 0x0E) return '\b';
    if (sc == 0x0F) return '\t';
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
    return 0;
}

static char poll_input(int* mouse_moved) {
    if (mouse_moved) {
        *mouse_moved = 0;
    }
    unsigned char status = inb(0x64);
    if ((status & 0x01) == 0) {
        return 0;
    }
    unsigned char data = inb(0x60);
    if ((status & 0x20) != 0) {
        if (mouse_cycle == 0 && (data & 0x08) == 0) {
            return 0;
        }
        mouse_pkt[mouse_cycle++] = data;
        if (mouse_cycle == 3) {
            mouse_cycle = 0;
            int dx = (int)(signed char)mouse_pkt[1];
            int dy = (int)(signed char)mouse_pkt[2];
            mouse_x += dx;
            mouse_y -= dy;
            if (mouse_x < 0) mouse_x = 0;
            if (mouse_x > 312) mouse_x = 312;
            if (mouse_y < 0) mouse_y = 0;
            if (mouse_y > 192) mouse_y = 192;

            int now_left = (mouse_pkt[0] & 0x01) ? 1 : 0;
            if (now_left && !mouse_left) {
                mouse_clicked = 1;
            }
            mouse_left = now_left;
            if (mouse_moved) {
                *mouse_moved = 1;
            }
        }
        return 0;
    }
    if ((data & 0x80) != 0) {
        return 0;
    }
    return decode_scancode(data);
}

static char read_key() {
    while (true) {
        char c = poll_input(0);
        if (c != 0) {
            return c;
        }
    }
}

#endif