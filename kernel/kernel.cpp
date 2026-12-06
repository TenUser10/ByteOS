#include "keyboard.h"

extern "C" void byteos_main();

void clear_screen();
void put_char(char c);
void print_prompt();
void exec_cmd(const char* buf, int len);
void open_textwall_file(const char* name, int name_len);
void list_textwall_files();

static int cursor_x = 0;
static int cursor_y = 0;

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

extern "C" void byteos_main() {
    clear_screen();
    flush_kbd_buffer();
    load_index();

    put_char('B'); put_char('y'); put_char('t'); put_char('e'); put_char('O'); put_char('S');
    put_char(' '); put_char('S'); put_char('h'); put_char('e'); put_char('l'); put_char('l');
    put_char('\n');
    print_prompt();

    char cmd[64];
    int cmd_len = 0;

    while (true) {
        char c = read_key();
        if (c == '\b') {
            if (cmd_len > 0) {
                cmd_len--;
                put_char('\b');
            }
        }
        else if (c == '\n') {
            put_char('\n');
            exec_cmd(cmd, cmd_len);
            cmd_len = 0;
            print_prompt();
        }
        else if (c == '\t') {
            for (int i = 0; i < 4 && cmd_len < 63; i++) {
                cmd[cmd_len++] = ' ';
                put_char(' ');
            }
        }
        else if (c != 27) {
            if (cmd_len < 63) {
                cmd[cmd_len++] = c;
                put_char(c);
            }
        }
    }
}

void clear_screen() {
    volatile char* vga = (volatile char*)0xB8000;
    for (int i = 0; i < 80 * 25; i++) {
        vga[i * 2] = ' ';
        vga[i * 2 + 1] = 0x0A;
    }
    cursor_x = 0;
    cursor_y = 0;
}

void put_char(char c) {
    volatile char* vga = (volatile char*)0xB8000;
    if (c == '\n') {
        cursor_x = 0;
        cursor_y++;
    }
    else if (c == '\b') {
        if (cursor_x > 0) {
            cursor_x--;
            int index = (cursor_y * 80 + cursor_x) * 2;
            vga[index] = ' ';
        }
    }
    else {
        int index = (cursor_y * 80 + cursor_x) * 2;
        vga[index] = c;
        vga[index + 1] = 0x0A;
        cursor_x++;
    }

    if (cursor_x >= 80) {
        cursor_x = 0;
        cursor_y++;
    }
    if (cursor_y >= 25) {
        clear_screen();
    }
}

void print_prompt() {
    put_char('>');
    put_char(' ');
}

void list_textwall_files() {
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

void open_textwall_file(const char* name, int name_len) {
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
    clear_screen();

    for (int i = 0; i < name_len; i++) {
        put_char(name[i]);
    }
    put_char(' '); put_char('['); put_char('E'); put_char('N'); put_char('T'); put_char('E'); put_char('R');
    put_char('='); put_char('S'); put_char('A'); put_char('V'); put_char('E'); put_char(','); put_char(' ');
    put_char('E'); put_char('S'); put_char('C'); put_char('='); put_char('E'); put_char('X'); put_char('I'); put_char('T');
    put_char(']'); put_char('\n');

    for (int i = 0; i < cur_len; i++) {
        put_char(work_buf[i]);
    }

    while (true) {
        char c = read_key();
        if (c == 27) {
            clear_screen();
            return;
        }
        else if (c == '\n') {
            save_file_content(idx, cur_len);
            clear_screen();
            put_char('S'); put_char('a'); put_char('v'); put_char('e'); put_char('d'); put_char('\n');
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
        else {
            if (cur_len < NOTE_MAX - 1) {
                work_buf[cur_len++] = c;
                put_char(c);
            }
        }
    }
}

void exec_cmd(const char* buf, int len) {
    if (len == 0) {
        return;
    }
    if (len == 4 && buf[0] == 'h' && buf[1] == 'e' && buf[2] == 'l' && buf[3] == 'p') {
        put_char('C'); put_char('m'); put_char('d'); put_char('s'); put_char(':'); put_char(' ');
        put_char('h'); put_char('e'); put_char('l'); put_char('p'); put_char(' ');
        put_char('v'); put_char('e'); put_char('r'); put_char(' ');
        put_char('c'); put_char('l'); put_char('e'); put_char('a'); put_char('r'); put_char(' ');
        put_char('t'); put_char('e'); put_char('x'); put_char('t'); put_char('w'); put_char('a'); put_char('l'); put_char('l'); put_char('\n');
    }
    else if (len == 3 && buf[0] == 'v' && buf[1] == 'e' && buf[2] == 'r') {
        put_char('B'); put_char('y'); put_char('t'); put_char('e'); put_char('O'); put_char('S'); put_char(' ');
        put_char('0'); put_char('.'); put_char('1'); put_char(' ');
        put_char('x'); put_char('8'); put_char('6'); put_char('\n');
    }
    else if (len == 5 && buf[0] == 'c' && buf[1] == 'l' && buf[2] == 'e' && buf[3] == 'a' && buf[4] == 'r') {
        clear_screen();
    }
    else if (len == 8 && buf[0] == 't' && buf[1] == 'e' && buf[2] == 'x' && buf[3] == 't' &&
        buf[4] == 'w' && buf[5] == 'a' && buf[6] == 'l' && buf[7] == 'l') {
        list_textwall_files();
    }
    else if (len > 9 && buf[0] == 't' && buf[1] == 'e' && buf[2] == 'x' && buf[3] == 't' &&
        buf[4] == 'w' && buf[5] == 'a' && buf[6] == 'l' && buf[7] == 'l' && buf[8] == ' ') {
        open_textwall_file(buf + 9, len - 9);
    }
    else {
        put_char('U'); put_char('n'); put_char('k'); put_char('n'); put_char('o'); put_char('w'); put_char('n');
        put_char(' '); put_char('c'); put_char('m'); put_char('d'); put_char('\n');
    }
}