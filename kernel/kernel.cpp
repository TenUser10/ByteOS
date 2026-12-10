#include "keyboard.h"

extern "C" void byteos_main();

static const unsigned char COL_DESKTOP = 3;
static const unsigned char COL_WIN_BG = 7;
static const unsigned char COL_TITLE = 1;
static const unsigned char COL_WHITE = 15;
static const unsigned char COL_DARK = 8;
static const unsigned char COL_BLACK = 0;
static const unsigned char COL_GREEN = 10;
static const unsigned char COL_BLUE_HI = 9;

static unsigned char back_buf[320 * 200];

static int cursor_x = 0;
static int cursor_y = 0;
static int win_origin_x = 12;
static int win_origin_y = 22;
static int win_cols = 48;
static int win_rows = 18;
static unsigned char term_fg = COL_GREEN;
static unsigned char term_bg = COL_BLACK;

static const int MAX_FILES = 8;
static const int NAME_MAX = 12;
static const int NOTE_MAX = 500;
static const unsigned int INDEX_LBA = 27;
static const unsigned int DATA_LBA_START = 28;

struct FileEntry {
    int used;
    char name[NAME_MAX];
    int name_len;
    int data_len;
};

static FileEntry files[MAX_FILES];
static int index_loaded = 0;
static char work_buf[NOTE_MAX];

static void set_vga_mode_13h() {
    static const unsigned char regs[] = {
        0x63,
        0x03, 0x01, 0x0F, 0x00, 0x0E,
        0x5F, 0x4F, 0x50, 0x82, 0x54, 0x80, 0xBF, 0x1F,
        0x00, 0x41, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x9C, 0x0E, 0x8F, 0x28, 0x40, 0x96, 0xB9, 0xA3,
        0xFF,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x05, 0x0F,
        0xFF,
        0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
        0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F,
        0x41, 0x00, 0x0F, 0x00, 0x00
    };

    outb(0x3C2, regs[0]);

    for (unsigned char i = 0; i < 5; i++) {
        outb(0x3C4, i);
        outb(0x3C5, regs[1 + i]);
    }

    outb(0x3D4, 0x03);
    outb(0x3D5, (unsigned char)(inb(0x3D5) | 0x80));
    outb(0x3D4, 0x11);
    outb(0x3D5, (unsigned char)(inb(0x3D5) & ~0x80));

    for (unsigned char i = 0; i < 25; i++) {
        outb(0x3D4, i);
        outb(0x3D5, regs[6 + i]);
    }

    for (unsigned char i = 0; i < 9; i++) {
        outb(0x3CE, i);
        outb(0x3CF, regs[31 + i]);
    }

    for (unsigned char i = 0; i < 21; i++) {
        (void)inb(0x3DA);
        outb(0x3C0, i);
        outb(0x3C0, regs[40 + i]);
    }
    (void)inb(0x3DA);
    outb(0x3C0, 0x20);
}

static void put_pixel(int x, int y, unsigned char col) {
    if (x >= 0 && x < 320 && y >= 0 && y < 200) {
        back_buf[y * 320 + x] = col;
    }
}

static void fill_rect(int x, int y, int w, int h, unsigned char col) {
    for (int py = y; py < y + h; py++) {
        if (py < 0 || py >= 200) continue;
        for (int px = x; px < x + w; px++) {
            if (px < 0 || px >= 320) continue;
            back_buf[py * 320 + px] = col;
        }
    }
}

static void draw_bevel_box(int x, int y, int w, int h, unsigned char fill, int sunken) {
    fill_rect(x, y, w, h, fill);
    unsigned char tl = sunken ? COL_DARK : COL_WHITE;
    unsigned char br = sunken ? COL_WHITE : COL_DARK;
    for (int i = 0; i < w; i++) {
        put_pixel(x + i, y, tl);
        put_pixel(x + i, y + h - 1, br);
    }
    for (int j = 0; j < h; j++) {
        put_pixel(x, y + j, tl);
        put_pixel(x + w - 1, y + j, br);
    }
}

static void get_glyph_5x7(char c, unsigned char out[7]) {
    for (int i = 0; i < 7; i++) out[i] = 0;
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');

    if (c == 'A') { out[0] = 0x0E; out[1] = 0x11; out[2] = 0x11; out[3] = 0x1F; out[4] = 0x11; out[5] = 0x11; out[6] = 0x11; }
    else if (c == 'B') { out[0] = 0x1E; out[1] = 0x11; out[2] = 0x11; out[3] = 0x1E; out[4] = 0x11; out[5] = 0x11; out[6] = 0x1E; }
    else if (c == 'C') { out[0] = 0x0E; out[1] = 0x11; out[2] = 0x10; out[3] = 0x10; out[4] = 0x10; out[5] = 0x11; out[6] = 0x0E; }
    else if (c == 'D') { out[0] = 0x1C; out[1] = 0x12; out[2] = 0x11; out[3] = 0x11; out[4] = 0x11; out[5] = 0x12; out[6] = 0x1C; }
    else if (c == 'E') { out[0] = 0x1F; out[1] = 0x10; out[2] = 0x10; out[3] = 0x1E; out[4] = 0x10; out[5] = 0x10; out[6] = 0x1F; }
    else if (c == 'F') { out[0] = 0x1F; out[1] = 0x10; out[2] = 0x10; out[3] = 0x1E; out[4] = 0x10; out[5] = 0x10; out[6] = 0x10; }
    else if (c == 'G') { out[0] = 0x0E; out[1] = 0x11; out[2] = 0x10; out[3] = 0x17; out[4] = 0x11; out[5] = 0x11; out[6] = 0x0F; }
    else if (c == 'H') { out[0] = 0x11; out[1] = 0x11; out[2] = 0x11; out[3] = 0x1F; out[4] = 0x11; out[5] = 0x11; out[6] = 0x11; }
    else if (c == 'I') { out[0] = 0x0E; out[1] = 0x04; out[2] = 0x04; out[3] = 0x04; out[4] = 0x04; out[5] = 0x04; out[6] = 0x0E; }
    else if (c == 'J') { out[0] = 0x07; out[1] = 0x02; out[2] = 0x02; out[3] = 0x02; out[4] = 0x12; out[5] = 0x12; out[6] = 0x0C; }
    else if (c == 'K') { out[0] = 0x11; out[1] = 0x12; out[2] = 0x14; out[3] = 0x18; out[4] = 0x14; out[5] = 0x12; out[6] = 0x11; }
    else if (c == 'L') { out[0] = 0x10; out[1] = 0x10; out[2] = 0x10; out[3] = 0x10; out[4] = 0x10; out[5] = 0x10; out[6] = 0x1F; }
    else if (c == 'M') { out[0] = 0x11; out[1] = 0x1B; out[2] = 0x15; out[3] = 0x15; out[4] = 0x11; out[5] = 0x11; out[6] = 0x11; }
    else if (c == 'N') { out[0] = 0x11; out[1] = 0x19; out[2] = 0x15; out[3] = 0x13; out[4] = 0x11; out[5] = 0x11; out[6] = 0x11; }
    else if (c == 'O') { out[0] = 0x0E; out[1] = 0x11; out[2] = 0x11; out[3] = 0x11; out[4] = 0x11; out[5] = 0x11; out[6] = 0x0E; }
    else if (c == 'P') { out[0] = 0x1E; out[1] = 0x11; out[2] = 0x11; out[3] = 0x1E; out[4] = 0x10; out[5] = 0x10; out[6] = 0x10; }
    else if (c == 'Q') { out[0] = 0x0E; out[1] = 0x11; out[2] = 0x11; out[3] = 0x11; out[4] = 0x15; out[5] = 0x12; out[6] = 0x0D; }
    else if (c == 'R') { out[0] = 0x1E; out[1] = 0x11; out[2] = 0x11; out[3] = 0x1E; out[4] = 0x14; out[5] = 0x12; out[6] = 0x11; }
    else if (c == 'S') { out[0] = 0x0F; out[1] = 0x10; out[2] = 0x10; out[3] = 0x0E; out[4] = 0x01; out[5] = 0x01; out[6] = 0x1E; }
    else if (c == 'T') { out[0] = 0x1F; out[1] = 0x04; out[2] = 0x04; out[3] = 0x04; out[4] = 0x04; out[5] = 0x04; out[6] = 0x04; }
    else if (c == 'U') { out[0] = 0x11; out[1] = 0x11; out[2] = 0x11; out[3] = 0x11; out[4] = 0x11; out[5] = 0x11; out[6] = 0x0E; }
    else if (c == 'V') { out[0] = 0x11; out[1] = 0x11; out[2] = 0x11; out[3] = 0x11; out[4] = 0x11; out[5] = 0x0A; out[6] = 0x04; }
    else if (c == 'W') { out[0] = 0x11; out[1] = 0x11; out[2] = 0x11; out[3] = 0x15; out[4] = 0x15; out[5] = 0x1B; out[6] = 0x11; }
    else if (c == 'X') { out[0] = 0x11; out[1] = 0x11; out[2] = 0x0A; out[3] = 0x04; out[4] = 0x0A; out[5] = 0x11; out[6] = 0x11; }
    else if (c == 'Y') { out[0] = 0x11; out[1] = 0x11; out[2] = 0x0A; out[3] = 0x04; out[4] = 0x04; out[5] = 0x04; out[6] = 0x04; }
    else if (c == 'Z') { out[0] = 0x1F; out[1] = 0x01; out[2] = 0x02; out[3] = 0x04; out[4] = 0x08; out[5] = 0x10; out[6] = 0x1F; }
    else if (c == '0') { out[0] = 0x0E; out[1] = 0x11; out[2] = 0x13; out[3] = 0x15; out[4] = 0x19; out[5] = 0x11; out[6] = 0x0E; }
    else if (c == '1') { out[0] = 0x04; out[1] = 0x0C; out[2] = 0x04; out[3] = 0x04; out[4] = 0x04; out[5] = 0x04; out[6] = 0x0E; }
    else if (c == '2') { out[0] = 0x0E; out[1] = 0x11; out[2] = 0x01; out[3] = 0x02; out[4] = 0x04; out[5] = 0x08; out[6] = 0x1F; }
    else if (c == '3') { out[0] = 0x1F; out[1] = 0x02; out[2] = 0x04; out[3] = 0x02; out[4] = 0x01; out[5] = 0x11; out[6] = 0x0E; }
    else if (c == '4') { out[0] = 0x02; out[1] = 0x06; out[2] = 0x0A; out[3] = 0x12; out[4] = 0x1F; out[5] = 0x02; out[6] = 0x02; }
    else if (c == '5') { out[0] = 0x1F; out[1] = 0x10; out[2] = 0x1E; out[3] = 0x01; out[4] = 0x01; out[5] = 0x11; out[6] = 0x0E; }
    else if (c == '6') { out[0] = 0x06; out[1] = 0x08; out[2] = 0x10; out[3] = 0x1E; out[4] = 0x11; out[5] = 0x11; out[6] = 0x0E; }
    else if (c == '7') { out[0] = 0x1F; out[1] = 0x01; out[2] = 0x02; out[3] = 0x04; out[4] = 0x08; out[5] = 0x08; out[6] = 0x08; }
    else if (c == '8') { out[0] = 0x0E; out[1] = 0x11; out[2] = 0x11; out[3] = 0x0E; out[4] = 0x11; out[5] = 0x11; out[6] = 0x0E; }
    else if (c == '9') { out[0] = 0x0E; out[1] = 0x11; out[2] = 0x11; out[3] = 0x0F; out[4] = 0x01; out[5] = 0x02; out[6] = 0x0C; }
    else if (c == '>') { out[0] = 0x10; out[1] = 0x08; out[2] = 0x04; out[3] = 0x02; out[4] = 0x04; out[5] = 0x08; out[6] = 0x10; }
    else if (c == '<') { out[0] = 0x02; out[1] = 0x04; out[2] = 0x08; out[3] = 0x10; out[4] = 0x08; out[5] = 0x04; out[6] = 0x02; }
    else if (c == '=') { out[0] = 0x00; out[1] = 0x00; out[2] = 0x1F; out[3] = 0x00; out[4] = 0x1F; out[5] = 0x00; out[6] = 0x00; }
    else if (c == '+') { out[0] = 0x00; out[1] = 0x04; out[2] = 0x04; out[3] = 0x1F; out[4] = 0x04; out[5] = 0x04; out[6] = 0x00; }
    else if (c == '-') { out[0] = 0x00; out[1] = 0x00; out[2] = 0x00; out[3] = 0x1F; out[4] = 0x00; out[5] = 0x00; out[6] = 0x00; }
    else if (c == '*') { out[0] = 0x00; out[1] = 0x15; out[2] = 0x0E; out[3] = 0x1F; out[4] = 0x0E; out[5] = 0x15; out[6] = 0x00; }
    else if (c == '/') { out[0] = 0x01; out[1] = 0x02; out[2] = 0x02; out[3] = 0x04; out[4] = 0x08; out[5] = 0x08; out[6] = 0x10; }
    else if (c == ':') { out[0] = 0x00; out[1] = 0x04; out[2] = 0x04; out[3] = 0x00; out[4] = 0x04; out[5] = 0x04; out[6] = 0x00; }
    else if (c == ';') { out[0] = 0x00; out[1] = 0x04; out[2] = 0x04; out[3] = 0x00; out[4] = 0x04; out[5] = 0x04; out[6] = 0x08; }
    else if (c == '.') { out[0] = 0x00; out[1] = 0x00; out[2] = 0x00; out[3] = 0x00; out[4] = 0x00; out[5] = 0x0C; out[6] = 0x0C; }
    else if (c == ',') { out[0] = 0x00; out[1] = 0x00; out[2] = 0x00; out[3] = 0x00; out[4] = 0x04; out[5] = 0x04; out[6] = 0x08; }
    else if (c == '[') { out[0] = 0x0E; out[1] = 0x08; out[2] = 0x08; out[3] = 0x08; out[4] = 0x08; out[5] = 0x08; out[6] = 0x0E; }
    else if (c == ']') { out[0] = 0x0E; out[1] = 0x02; out[2] = 0x02; out[3] = 0x02; out[4] = 0x02; out[5] = 0x02; out[6] = 0x0E; }
}

static void draw_char_px(int x, int y, char c, unsigned char fg, unsigned char bg, int opaque) {
    unsigned char g[7];
    get_glyph_5x7(c, g);
    for (int row = 0; row < 8; row++) {
        unsigned char bits = (row < 7) ? g[row] : 0;
        for (int col = 0; col < 6; col++) {
            int on = (col < 5) && ((bits & (1 << (4 - col))) != 0);
            if (on) {
                put_pixel(x + col, y + row, fg);
            }
            else if (opaque) {
                put_pixel(x + col, y + row, bg);
            }
        }
    }
}

static void present_screen() {
    volatile unsigned char* vga = (volatile unsigned char*)0xA0000;
    for (int i = 0; i < 320 * 200; i++) {
        vga[i] = back_buf[i];
    }
    static const unsigned char ptr[8][8] = {
        { 1,0,0,0,0,0,0,0 },
        { 1,1,0,0,0,0,0,0 },
        { 1,2,1,0,0,0,0,0 },
        { 1,2,2,1,0,0,0,0 },
        { 1,2,2,2,1,0,0,0 },
        { 1,2,2,1,1,0,0,0 },
        { 1,1,2,1,0,0,0,0 },
        { 0,0,1,0,0,0,0,0 }
    };
    for (int r = 0; r < 8; r++) {
        for (int c = 0; c < 8; c++) {
            if (ptr[r][c] == 0) continue;
            int px = mouse_x + c;
            int py = mouse_y + r;
            if (px >= 0 && px < 320 && py >= 0 && py < 200) {
                vga[py * 320 + px] = (ptr[r][c] == 1) ? COL_BLACK : COL_WHITE;
            }
        }
    }
}

static unsigned char read_cmos(unsigned char reg) {
    outb(0x70, reg);
    return inb(0x71);
}

static unsigned char bcd_to_bin(unsigned char val) {
    return (unsigned char)((val & 0x0F) + ((val >> 4) * 10));
}

static void get_rtc_hms(unsigned char* hr, unsigned char* min, unsigned char* sec) {
    while ((read_cmos(0x0A) & 0x80) != 0) {
    }
    *sec = read_cmos(0x00);
    *min = read_cmos(0x02);
    *hr = read_cmos(0x04);
    unsigned char status_b = read_cmos(0x0B);
    if ((status_b & 0x04) == 0) {
        *sec = bcd_to_bin(*sec);
        *min = bcd_to_bin(*min);
        *hr = bcd_to_bin(*hr);
    }
}

static void draw_taskbar() {
    draw_bevel_box(0, 182, 320, 18, COL_WIN_BG, 0);
    draw_bevel_box(3, 184, 38, 14, COL_WIN_BG, 0);
    fill_rect(6, 187, 7, 7, COL_WHITE);
    put_pixel(8, 189, COL_BLACK);
    put_pixel(10, 189, COL_BLACK);
    put_pixel(9, 191, COL_BLUE_HI);
    draw_char_px(16, 187, 'M', COL_BLACK, COL_WIN_BG, 0);
    draw_char_px(22, 187, 'e', COL_BLACK, COL_WIN_BG, 0);
    draw_char_px(28, 187, 'n', COL_BLACK, COL_WIN_BG, 0);
    draw_char_px(34, 187, 'u', COL_BLACK, COL_WIN_BG, 0);

    draw_bevel_box(262, 184, 54, 14, COL_WIN_BG, 1);
    unsigned char h, m, s;
    get_rtc_hms(&h, &m, &s);
    draw_char_px(266, 187, (char)('0' + (h / 10)), COL_BLACK, COL_WIN_BG, 0);
    draw_char_px(272, 187, (char)('0' + (h % 10)), COL_BLACK, COL_WIN_BG, 0);
    draw_char_px(278, 187, ':', COL_BLACK, COL_WIN_BG, 0);
    draw_char_px(284, 187, (char)('0' + (m / 10)), COL_BLACK, COL_WIN_BG, 0);
    draw_char_px(290, 187, (char)('0' + (m % 10)), COL_BLACK, COL_WIN_BG, 0);
    draw_char_px(296, 187, ':', COL_BLACK, COL_WIN_BG, 0);
    draw_char_px(302, 187, (char)('0' + (s / 10)), COL_BLACK, COL_WIN_BG, 0);
    draw_char_px(308, 187, (char)('0' + (s % 10)), COL_BLACK, COL_WIN_BG, 0);
}

static void draw_desktop_icon(int x, int y, unsigned char badge_col, char glyph, const char* label, int len) {
    draw_bevel_box(x + 12, y, 24, 22, COL_WHITE, 0);
    fill_rect(x + 15, y + 3, 18, 16, badge_col);
    draw_char_px(x + 21, y + 7, glyph, COL_WHITE, badge_col, 0);
    int tx = x + 24 - (len * 3);
    for (int i = 0; i < len; i++) {
        draw_char_px(tx + i * 6, y + 25, label[i], COL_WHITE, COL_DESKTOP, 0);
    }
}

static void draw_desktop_scene(int menu_open) {
    fill_rect(0, 0, 320, 182, COL_DESKTOP);

    char lbl_sh[5] = { 'S','h','e','l','l' };
    char lbl_tw[8] = { 'T','e','x','t','w','a','l','l' };
    char lbl_ca[9] = { 'C','a','l','c','u','l','a','t','y' };
    char lbl_rb[6] = { 'R','e','b','o','o','t' };

    draw_desktop_icon(14, 14, COL_BLACK, '>', lbl_sh, 5);
    draw_desktop_icon(14, 54, COL_TITLE, 'T', lbl_tw, 8);
    draw_desktop_icon(14, 94, 2, '=', lbl_ca, 9);
    draw_desktop_icon(14, 134, 4, 'R', lbl_rb, 6);

    draw_bevel_box(196, 12, 112, 46, COL_WIN_BG, 0);
    fill_rect(198, 14, 108, 11, COL_TITLE);
    draw_char_px(201, 16, 'B', COL_WHITE, COL_TITLE, 0);
    draw_char_px(207, 16, 'y', COL_WHITE, COL_TITLE, 0);
    draw_char_px(213, 16, 't', COL_WHITE, COL_TITLE, 0);
    draw_char_px(219, 16, 'e', COL_WHITE, COL_TITLE, 0);
    draw_char_px(225, 16, 'O', COL_WHITE, COL_TITLE, 0);
    draw_char_px(231, 16, 'S', COL_WHITE, COL_TITLE, 0);
    draw_char_px(237, 16, ' ', COL_WHITE, COL_TITLE, 0);
    draw_char_px(243, 16, 'x', COL_WHITE, COL_TITLE, 0);
    draw_char_px(249, 16, '8', COL_WHITE, COL_TITLE, 0);
    draw_char_px(255, 16, '6', COL_WHITE, COL_TITLE, 0);

    draw_char_px(202, 30, 'C', COL_BLACK, COL_WIN_BG, 0);
    draw_char_px(208, 30, 'l', COL_BLACK, COL_WIN_BG, 0);
    draw_char_px(214, 30, 'i', COL_BLACK, COL_WIN_BG, 0);
    draw_char_px(220, 30, 'c', COL_BLACK, COL_WIN_BG, 0);
    draw_char_px(226, 30, 'k', COL_BLACK, COL_WIN_BG, 0);
    draw_char_px(232, 30, ' ', COL_BLACK, COL_WIN_BG, 0);
    draw_char_px(238, 30, 'a', COL_BLACK, COL_WIN_BG, 0);
    draw_char_px(244, 30, 'n', COL_BLACK, COL_WIN_BG, 0);
    draw_char_px(250, 30, ' ', COL_BLACK, COL_WIN_BG, 0);
    draw_char_px(256, 30, 'i', COL_BLACK, COL_WIN_BG, 0);
    draw_char_px(262, 30, 'c', COL_BLACK, COL_WIN_BG, 0);
    draw_char_px(268, 30, 'o', COL_BLACK, COL_WIN_BG, 0);
    draw_char_px(274, 30, 'n', COL_BLACK, COL_WIN_BG, 0);

    draw_char_px(202, 42, 'E', COL_BLACK, COL_WIN_BG, 0);
    draw_char_px(208, 42, 'S', COL_BLACK, COL_WIN_BG, 0);
    draw_char_px(214, 42, 'C', COL_BLACK, COL_WIN_BG, 0);
    draw_char_px(220, 42, ' ', COL_BLACK, COL_WIN_BG, 0);
    draw_char_px(226, 42, '=', COL_BLACK, COL_WIN_BG, 0);
    draw_char_px(232, 42, ' ', COL_BLACK, COL_WIN_BG, 0);
    draw_char_px(238, 42, 'D', COL_BLACK, COL_WIN_BG, 0);
    draw_char_px(244, 42, 'e', COL_BLACK, COL_WIN_BG, 0);
    draw_char_px(250, 42, 's', COL_BLACK, COL_WIN_BG, 0);
    draw_char_px(256, 42, 'k', COL_BLACK, COL_WIN_BG, 0);
    draw_char_px(262, 42, 't', COL_BLACK, COL_WIN_BG, 0);
    draw_char_px(268, 42, 'o', COL_BLACK, COL_WIN_BG, 0);
    draw_char_px(274, 42, 'p', COL_BLACK, COL_WIN_BG, 0);

    if (menu_open) {
        draw_bevel_box(3, 114, 86, 68, COL_WIN_BG, 0);
        fill_rect(5, 116, 12, 64, COL_TITLE);
        char m1[5] = { 'S','h','e','l','l' };
        char m2[8] = { 'T','e','x','t','w','a','l','l' };
        char m3[9] = { 'C','a','l','c','u','l','a','t','y' };
        char m4[6] = { 'R','e','b','o','o','t' };
        for (int i = 0; i < 5; i++) draw_char_px(22 + i * 6, 120, m1[i], COL_BLACK, COL_WIN_BG, 0);
        for (int i = 0; i < 8; i++) draw_char_px(22 + i * 6, 136, m2[i], COL_BLACK, COL_WIN_BG, 0);
        for (int i = 0; i < 9; i++) draw_char_px(22 + i * 6, 152, m3[i], COL_BLACK, COL_WIN_BG, 0);
        for (int i = 0; i < 6; i++) draw_char_px(22 + i * 6, 168, m4[i], COL_BLACK, COL_WIN_BG, 0);
    }

    draw_taskbar();
}

static void open_app_window(const char* title, int tlen, unsigned char fg, unsigned char bg) {
    draw_bevel_box(8, 8, 304, 170, COL_WIN_BG, 0);
    fill_rect(10, 10, 300, 12, COL_TITLE);
    for (int i = 0; i < tlen; i++) {
        draw_char_px(14 + i * 6, 12, title[i], COL_WHITE, COL_TITLE, 0);
    }
    draw_bevel_box(296, 11, 12, 10, COL_WIN_BG, 0);
    draw_char_px(299, 12, 'X', COL_BLACK, COL_WIN_BG, 0);

    win_origin_x = 14;
    win_origin_y = 26;
    win_cols = 48;
    win_rows = 18;
    term_fg = fg;
    term_bg = bg;
    fill_rect(12, 24, 296, 150, term_bg);
    cursor_x = 0;
    cursor_y = 0;
    present_screen();
}

void clear_screen() {
    fill_rect(win_origin_x - 2, win_origin_y - 2, win_cols * 6 + 8, win_rows * 8 + 6, term_bg);
    cursor_x = 0;
    cursor_y = 0;
    present_screen();
}

void put_char(char c) {
    if (c == '\n') {
        cursor_x = 0;
        cursor_y++;
    }
    else if (c == '\b') {
        if (cursor_x > 0) {
            cursor_x--;
            draw_char_px(win_origin_x + cursor_x * 6, win_origin_y + cursor_y * 8, ' ', term_fg, term_bg, 1);
        }
    }
    else {
        draw_char_px(win_origin_x + cursor_x * 6, win_origin_y + cursor_y * 8, c, term_fg, term_bg, 1);
        cursor_x++;
    }

    if (cursor_x >= win_cols) {
        cursor_x = 0;
        cursor_y++;
    }
    if (cursor_y >= win_rows) {
        fill_rect(win_origin_x - 2, win_origin_y - 2, win_cols * 6 + 8, win_rows * 8 + 6, term_bg);
        cursor_x = 0;
        cursor_y = 0;
    }
    present_screen();
}

void print_prompt() {
    put_char('>');
    put_char(' ');
}

static void ata_wait_bsy() {
    for (int i = 0; i < 100000; i++) {
        if ((inb(0x1F7) & 0x80) == 0) {
            return;
        }
    }
}

static void ata_wait_drq() {
    for (int i = 0; i < 100000; i++) {
        if ((inb(0x1F7) & 0x08) != 0) {
            return;
        }
    }
}

static void read_sector(unsigned int lba, unsigned char* sec) {
    ata_wait_bsy();
    outb(0x1F6, (unsigned char)(0xE0 | ((lba >> 24) & 0x0F)));
    outb(0x1F2, 1);
    outb(0x1F3, (unsigned char)(lba & 0xFF));
    outb(0x1F4, (unsigned char)((lba >> 8) & 0xFF));
    outb(0x1F5, (unsigned char)((lba >> 16) & 0xFF));
    outb(0x1F7, 0x20);

    ata_wait_bsy();
    ata_wait_drq();

    for (int i = 0; i < 256; i++) {
        unsigned short w = inw(0x1F0);
        sec[i * 2] = (unsigned char)(w & 0xFF);
        sec[i * 2 + 1] = (unsigned char)((w >> 8) & 0xFF);
    }
}

static void write_sector(unsigned int lba, const unsigned char* sec) {
    ata_wait_bsy();
    outb(0x1F6, (unsigned char)(0xE0 | ((lba >> 24) & 0x0F)));
    outb(0x1F2, 1);
    outb(0x1F3, (unsigned char)(lba & 0xFF));
    outb(0x1F4, (unsigned char)((lba >> 8) & 0xFF));
    outb(0x1F5, (unsigned char)((lba >> 16) & 0xFF));
    outb(0x1F7, 0x30);

    ata_wait_bsy();
    ata_wait_drq();

    for (int i = 0; i < 256; i++) {
        unsigned short w = (unsigned short)sec[i * 2] | ((unsigned short)sec[i * 2 + 1] << 8);
        outw(0x1F0, w);
    }

    ata_wait_bsy();
    outb(0x1F7, 0xE7);
    ata_wait_bsy();
}

static void load_index() {
    if (index_loaded) {
        return;
    }
    index_loaded = 1;

    for (int i = 0; i < MAX_FILES; i++) {
        files[i].used = 0;
        files[i].name_len = 0;
        files[i].data_len = 0;
    }

    unsigned char sec[512];
    read_sector(INDEX_LBA, sec);

    if (sec[0] == 'T' && sec[1] == 'W' && sec[2] == 'F' && sec[3] == 'S') {
        int count = sec[4];
        if (count > MAX_FILES) {
            count = MAX_FILES;
        }
        int pos = 8;
        for (int i = 0; i < count; i++) {
            int nlen = sec[pos];
            int dlen = (int)sec[pos + 1] | ((int)sec[pos + 2] << 8);
            if (nlen > 0 && nlen <= NAME_MAX && dlen >= 0 && dlen < NOTE_MAX) {
                files[i].used = 1;
                files[i].name_len = nlen;
                files[i].data_len = dlen;
                for (int k = 0; k < NAME_MAX; k++) {
                    files[i].name[k] = (char)sec[pos + 3 + k];
                }
            }
            pos += 16;
        }
    }
}

static void save_index() {
    unsigned char sec[512];
    for (int i = 0; i < 512; i++) {
        sec[i] = 0;
    }
    sec[0] = 'T';
    sec[1] = 'W';
    sec[2] = 'F';
    sec[3] = 'S';
    sec[4] = (unsigned char)MAX_FILES;

    int pos = 8;
    for (int i = 0; i < MAX_FILES; i++) {
        if (files[i].used) {
            sec[pos] = (unsigned char)files[i].name_len;
            sec[pos + 1] = (unsigned char)(files[i].data_len & 0xFF);
            sec[pos + 2] = (unsigned char)((files[i].data_len >> 8) & 0xFF);
            for (int k = 0; k < files[i].name_len && k < NAME_MAX; k++) {
                sec[pos + 3 + k] = (unsigned char)files[i].name[k];
            }
        }
        pos += 16;
    }

    write_sector(INDEX_LBA, sec);
}

static int name_matches(const FileEntry* f, const char* name, int name_len) {
    if (!f->used || f->name_len != name_len) {
        return 0;
    }
    for (int i = 0; i < name_len; i++) {
        if (f->name[i] != name[i]) {
            return 0;
        }
    }
    return 1;
}

static int find_or_create_file(const char* name, int name_len) {
    load_index();
    for (int i = 0; i < MAX_FILES; i++) {
        if (name_matches(&files[i], name, name_len)) {
            return i;
        }
    }
    for (int i = 0; i < MAX_FILES; i++) {
        if (!files[i].used) {
            files[i].used = 1;
            files[i].name_len = name_len;
            files[i].data_len = 0;
            for (int k = 0; k < NAME_MAX; k++) {
                files[i].name[k] = (k < name_len) ? name[k] : 0;
            }
            return i;
        }
    }
    return -1;
}

static void load_file_content(int idx) {
    for (int i = 0; i < NOTE_MAX; i++) {
        work_buf[i] = 0;
    }
    unsigned char sec[512];
    read_sector(DATA_LBA_START + (unsigned int)idx, sec);

    int saved_len = (int)sec[510] | ((int)sec[511] << 8);
    if (saved_len > 0 && saved_len < 510) {
        files[idx].data_len = saved_len;
    }

    int dlen = files[idx].data_len;
    if (dlen < 0) {
        dlen = 0;
    }
    if (dlen >= NOTE_MAX) {
        dlen = NOTE_MAX - 1;
    }
    files[idx].data_len = dlen;

    for (int i = 0; i < dlen; i++) {
        work_buf[i] = (char)sec[i];
    }
}

static void save_file_content(int idx, int dlen) {
    unsigned char sec[512];
    for (int i = 0; i < 512; i++) {
        sec[i] = 0;
    }
    if (dlen < 0) {
        dlen = 0;
    }
    if (dlen >= NOTE_MAX) {
        dlen = NOTE_MAX - 1;
    }
    for (int i = 0; i < dlen; i++) {
        sec[i] = (unsigned char)work_buf[i];
    }
    sec[510] = (unsigned char)(dlen & 0xFF);
    sec[511] = (unsigned char)((dlen >> 8) & 0xFF);

    write_sector(DATA_LBA_START + (unsigned int)idx, sec);
    files[idx].data_len = dlen;
    save_index();
}

static void print_int(int val) {
    if (val == 0) {
        put_char('0');
        return;
    }
    if (val < 0) {
        put_char('-');
        val = -val;
    }
    char digits[12];
    int n = 0;
    while (val > 0 && n < 12) {
        digits[n++] = (char)('0' + (val % 10));
        val /= 10;
    }
    for (int i = n - 1; i >= 0; i--) {
        put_char(digits[i]);
    }
}

static void eval_expr(const char* buf, int len) {
    int i = 0;
    while (i < len && buf[i] == ' ') i++;
    if (i >= len) return;

    int a = 0;
    int has_a = 0;
    while (i < len && buf[i] >= '0' && buf[i] <= '9') {
        a = a * 10 + (buf[i] - '0');
        has_a = 1;
        i++;
    }
    while (i < len && buf[i] == ' ') i++;
    if (!has_a || i >= len) {
        put_char('E'); put_char('r'); put_char('r'); put_char('\n');
        return;
    }
    char op = buf[i++];
    while (i < len && buf[i] == ' ') i++;

    int b = 0;
    int has_b = 0;
    while (i < len && buf[i] >= '0' && buf[i] <= '9') {
        b = b * 10 + (buf[i] - '0');
        has_b = 1;
        i++;
    }
    if (!has_b) {
        put_char('E'); put_char('r'); put_char('r'); put_char('\n');
        return;
    }

    if (op == '+') { print_int(a + b); put_char('\n'); }
    else if (op == '-') { print_int(a - b); put_char('\n'); }
    else if (op == '*') { print_int(a * b); put_char('\n'); }
    else if (op == '/') {
        if (b == 0) {
            put_char('D'); put_char('i'); put_char('v'); put_char('0'); put_char('\n');
        }
        else {
            print_int(a / b);
            put_char('\n');
        }
    }
    else {
        put_char('E'); put_char('r'); put_char('r'); put_char('\n');
    }
}

static void run_calculaty_app() {
    char title[9] = { 'C','a','l','c','u','l','a','t','y' };
    open_app_window(title, 9, COL_BLACK, COL_WHITE);
    put_char('E'); put_char('S'); put_char('C'); put_char('='); put_char('E'); put_char('X'); put_char('I'); put_char('T');
    put_char('\n');
    put_char('='); put_char(' ');

    char line[32];
    int line_len = 0;

    while (true) {
        int moved = 0;
        char c = poll_input(&moved);
        if (moved) {
            present_screen();
        }
        if (mouse_clicked) {
            mouse_clicked = 0;
            if (mouse_x >= 296 && mouse_x <= 308 && mouse_y >= 11 && mouse_y <= 21) {
                return;
            }
        }
        if (c == 0) continue;
        if (c == 27) return;
        else if (c == '\n') {
            put_char('\n');
            eval_expr(line, line_len);
            line_len = 0;
            put_char('='); put_char(' ');
        }
        else if (c == '\b') {
            if (line_len > 0) {
                line_len--;
                put_char('\b');
            }
        }
        else if (line_len < 31) {
            line[line_len++] = c;
            put_char(c);
        }
    }
}

static void list_textwall_files() {
    load_index();
    int found = 0;
    for (int i = 0; i < MAX_FILES; i++) {
        if (files[i].used) {
            for (int k = 0; k < files[i].name_len; k++) {
                put_char(files[i].name[k]);
            }
            put_char(' ');
            found = 1;
        }
    }
    if (!found) {
        put_char('N'); put_char('o'); put_char(' ');
        put_char('f'); put_char('i'); put_char('l'); put_char('e'); put_char('s');
    }
    put_char('\n');
}

static void open_textwall_file(const char* name, int name_len) {
    if (name_len > NAME_MAX) {
        name_len = NAME_MAX;
    }
    int idx = find_or_create_file(name, name_len);
    if (idx < 0) {
        put_char('F'); put_char('u'); put_char('l'); put_char('l'); put_char('\n');
        return;
    }

    load_file_content(idx);
    int cur_len = files[idx].data_len;

    char title[8] = { 'T','e','x','t','w','a','l','l' };
    open_app_window(title, 8, COL_BLACK, COL_WHITE);

    for (int i = 0; i < name_len; i++) put_char(name[i]);
    put_char(' '); put_char('['); put_char('E'); put_char('N'); put_char('T'); put_char('E'); put_char('R');
    put_char('='); put_char('S'); put_char('A'); put_char('V'); put_char('E'); put_char(' ');
    put_char('E'); put_char('S'); put_char('C'); put_char('='); put_char('E'); put_char('X'); put_char('I'); put_char('T');
    put_char(']'); put_char('\n');

    for (int i = 0; i < cur_len; i++) {
        put_char(work_buf[i]);
    }

    while (true) {
        int moved = 0;
        char c = poll_input(&moved);
        if (moved) {
            present_screen();
        }
        if (mouse_clicked) {
            mouse_clicked = 0;
            if (mouse_x >= 296 && mouse_x <= 308 && mouse_y >= 11 && mouse_y <= 21) {
                return;
            }
        }
        if (c == 0) continue;
        if (c == 27) return;
        else if (c == '\n') {
            save_file_content(idx, cur_len);
            return;
        }
        else if (c == '\b') {
            if (cur_len > 0) {
                cur_len--;
                put_char('\b');
            }
        }
        else if (c == '\t') {
            for (int i = 0; i < 4 && cur_len < NOTE_MAX - 1; i++) {
                work_buf[cur_len++] = ' ';
                put_char(' ');
            }
        }
        else if (cur_len < NOTE_MAX - 1) {
            work_buf[cur_len++] = c;
            put_char(c);
        }
    }
}

static void print_rtc_time() {
    unsigned char h, m, s;
    get_rtc_hms(&h, &m, &s);
    put_char((char)('0' + (h / 10)));
    put_char((char)('0' + (h % 10)));
    put_char(':');
    put_char((char)('0' + (m / 10)));
    put_char((char)('0' + (m % 10)));
    put_char(':');
    put_char((char)('0' + (s / 10)));
    put_char((char)('0' + (s % 10)));
    put_char('\n');
}

static void reboot_system() {
    for (int i = 0; i < 100000; i++) {
        if ((inb(0x64) & 0x02) == 0) break;
    }
    outb(0x64, 0xFE);
    while (true) {
        asm volatile ("hlt");
    }
}

static int exec_cmd(const char* buf, int len) {
    if (len == 0) return 0;
    if (len == 7 && buf[0] == 'd' && buf[1] == 'e' && buf[2] == 's' && buf[3] == 'k' &&
        buf[4] == 't' && buf[5] == 'o' && buf[6] == 'p') {
        return 1;
    }
    if (len == 4 && buf[0] == 'h' && buf[1] == 'e' && buf[2] == 'l' && buf[3] == 'p') {
        put_char('h'); put_char('e'); put_char('l'); put_char('p'); put_char(' ');
        put_char('v'); put_char('e'); put_char('r'); put_char(' ');
        put_char('c'); put_char('l'); put_char('e'); put_char('a'); put_char('r'); put_char(' ');
        put_char('t'); put_char('e'); put_char('x'); put_char('t'); put_char('w'); put_char('a'); put_char('l'); put_char('l'); put_char(' ');
        put_char('c'); put_char('a'); put_char('l'); put_char('c'); put_char('u'); put_char('l'); put_char('a'); put_char('t'); put_char('y'); put_char(' ');
        put_char('e'); put_char('c'); put_char('h'); put_char('o'); put_char(' ');
        put_char('t'); put_char('i'); put_char('m'); put_char('e'); put_char(' ');
        put_char('i'); put_char('n'); put_char('f'); put_char('o'); put_char(' ');
        put_char('r'); put_char('e'); put_char('b'); put_char('o'); put_char('o'); put_char('t'); put_char('\n');
    }
    else if (len == 3 && buf[0] == 'v' && buf[1] == 'e' && buf[2] == 'r') {
        put_char('B'); put_char('y'); put_char('t'); put_char('e'); put_char('O'); put_char('S'); put_char(' ');
        put_char('0'); put_char('.'); put_char('2'); put_char(' ');
        put_char('G'); put_char('U'); put_char('I'); put_char('\n');
    }
    else if (len == 5 && buf[0] == 'c' && buf[1] == 'l' && buf[2] == 'e' && buf[3] == 'a' && buf[4] == 'r') {
        clear_screen();
    }
    else if (len == 9 && buf[0] == 'c' && buf[1] == 'a' && buf[2] == 'l' && buf[3] == 'c' &&
        buf[4] == 'u' && buf[5] == 'l' && buf[6] == 'a' && buf[7] == 't' && buf[8] == 'y') {
        run_calculaty_app();
        char title[12] = { 'B','y','t','e','O','S',' ','S','h','e','l','l' };
        open_app_window(title, 12, COL_GREEN, COL_BLACK);
    }
    else if (len == 4 && buf[0] == 't' && buf[1] == 'i' && buf[2] == 'm' && buf[3] == 'e') {
        print_rtc_time();
    }
    else if (len == 4 && buf[0] == 'i' && buf[1] == 'n' && buf[2] == 'f' && buf[3] == 'o') {
        put_char('x'); put_char('8'); put_char('6'); put_char(' ');
        put_char('3'); put_char('2'); put_char('0'); put_char('x'); put_char('2'); put_char('0'); put_char('0'); put_char(' ');
        put_char('P'); put_char('S'); put_char('2'); put_char(' ');
        put_char('A'); put_char('T'); put_char('A'); put_char('\n');
    }
    else if (len == 6 && buf[0] == 'r' && buf[1] == 'e' && buf[2] == 'b' &&
        buf[3] == 'o' && buf[4] == 'o' && buf[5] == 't') {
        reboot_system();
    }
    else if (len > 5 && buf[0] == 'e' && buf[1] == 'c' && buf[2] == 'h' && buf[3] == 'o' && buf[4] == ' ') {
        for (int i = 5; i < len; i++) put_char(buf[i]);
        put_char('\n');
    }
    else if (len == 8 && buf[0] == 't' && buf[1] == 'e' && buf[2] == 'x' && buf[3] == 't' &&
        buf[4] == 'w' && buf[5] == 'a' && buf[6] == 'l' && buf[7] == 'l') {
        list_textwall_files();
    }
    else if (len > 9 && buf[0] == 't' && buf[1] == 'e' && buf[2] == 'x' && buf[3] == 't' &&
        buf[4] == 'w' && buf[5] == 'a' && buf[6] == 'l' && buf[7] == 'l' && buf[8] == ' ') {
        open_textwall_file(buf + 9, len - 9);
        char title[12] = { 'B','y','t','e','O','S',' ','S','h','e','l','l' };
        open_app_window(title, 12, COL_GREEN, COL_BLACK);
    }
    else {
        put_char('U'); put_char('n'); put_char('k'); put_char('n'); put_char('o'); put_char('w'); put_char('n');
        put_char(' '); put_char('c'); put_char('m'); put_char('d'); put_char('\n');
    }
    return 0;
}

static void run_shell_app() {
    char title[12] = { 'B','y','t','e','O','S',' ','S','h','e','l','l' };
    open_app_window(title, 12, COL_GREEN, COL_BLACK);
    put_char('E'); put_char('S'); put_char('C'); put_char('=');
    put_char('D'); put_char('e'); put_char('s'); put_char('k'); put_char('t'); put_char('o'); put_char('p');
    put_char('\n');
    print_prompt();

    char cmd[64];
    int cmd_len = 0;

    while (true) {
        int moved = 0;
        char c = poll_input(&moved);
        if (moved) {
            present_screen();
        }
        if (mouse_clicked) {
            mouse_clicked = 0;
            if (mouse_x >= 296 && mouse_x <= 308 && mouse_y >= 11 && mouse_y <= 21) {
                return;
            }
        }
        if (c == 0) continue;
        if (c == 27) return;
        else if (c == '\b') {
            if (cmd_len > 0) {
                cmd_len--;
                put_char('\b');
            }
        }
        else if (c == '\n') {
            put_char('\n');
            if (exec_cmd(cmd, cmd_len)) {
                return;
            }
            cmd_len = 0;
            print_prompt();
        }
        else if (c == '\t') {
            for (int i = 0; i < 4 && cmd_len < 63; i++) {
                cmd[cmd_len++] = ' ';
                put_char(' ');
            }
        }
        else if (cmd_len < 63) {
            cmd[cmd_len++] = c;
            put_char(c);
        }
    }
}

extern "C" void byteos_main() {
    set_vga_mode_13h();
    flush_kbd_buffer();
    init_ps2_mouse();
    load_index();

    int menu_open = 0;
    unsigned char last_sec = 99;
    draw_desktop_scene(menu_open);
    present_screen();

    while (true) {
        unsigned char h, m, s;
        get_rtc_hms(&h, &m, &s);
        if (s != last_sec) {
            last_sec = s;
            draw_taskbar();
            present_screen();
        }

        int moved = 0;
        char k = poll_input(&moved);
        if (moved) {
            present_screen();
        }

        if (k == 27 && menu_open) {
            menu_open = 0;
            draw_desktop_scene(menu_open);
            present_screen();
        }

        if (mouse_clicked) {
            mouse_clicked = 0;
            int action = 0;

            if (mouse_x >= 3 && mouse_x <= 41 && mouse_y >= 184 && mouse_y <= 198) {
                menu_open = !menu_open;
                draw_desktop_scene(menu_open);
                present_screen();
            }
            else if (menu_open && mouse_x >= 16 && mouse_x <= 88 && mouse_y >= 116 && mouse_y <= 180) {
                if (mouse_y < 132) action = 1;
                else if (mouse_y < 148) action = 2;
                else if (mouse_y < 164) action = 3;
                else action = 4;
                menu_open = 0;
            }
            else if (mouse_x >= 14 && mouse_x <= 62 && mouse_y >= 14 && mouse_y <= 46) {
                action = 1;
            }
            else if (mouse_x >= 14 && mouse_x <= 62 && mouse_y >= 54 && mouse_y <= 86) {
                action = 2;
            }
            else if (mouse_x >= 14 && mouse_x <= 62 && mouse_y >= 94 && mouse_y <= 126) {
                action = 3;
            }
            else if (mouse_x >= 14 && mouse_x <= 62 && mouse_y >= 134 && mouse_y <= 166) {
                action = 4;
            }
            else if (menu_open) {
                menu_open = 0;
                draw_desktop_scene(menu_open);
                present_screen();
            }

            if (action == 1) {
                run_shell_app();
                draw_desktop_scene(0);
                present_screen();
            }
            else if (action == 2) {
                char def_name[4] = { 'n','o','t','e' };
                open_textwall_file(def_name, 4);
                draw_desktop_scene(0);
                present_screen();
            }
            else if (action == 3) {
                run_calculaty_app();
                draw_desktop_scene(0);
                present_screen();
            }
            else if (action == 4) {
                reboot_system();
            }
        }
    }
}