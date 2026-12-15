#include <stdio.h>

void c_bf_read_char(char* pos_ptr, int count) {
    for (int i = 0; i < count; i++) {
        *pos_ptr = getchar();
    }
}

void c_bf_print_char(char* pos_ptr, int count) {
    for (int i = 0; i < count; i++) {
        putchar(*pos_ptr);
    }
}

int c_bf_clamp_pos(int pos) {
    if (pos >= 30000) {
        return pos - 30000;
    }
    if (pos < 0) {
        return 30000 + pos;
    }

    return pos;
}
