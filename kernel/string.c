#include "string.h"

int xos_strlen(const char* s) {
    int len = 0;
    while (s[len]) len++;
    return len;
}

void xos_copy(char* dst, const char* src, int max) {
    int i = 0;
    while (i < max - 1 && src[i]) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

void xos_append_char(char* dst, int max, char c) {
    int len = xos_strlen(dst);
    if (len < max - 1) {
        dst[len] = c;
        dst[len + 1] = '\0';
    }
}

void xos_append_text(char* dst, int max, const char* text) {
    int i = 0;
    while (text[i]) {
        xos_append_char(dst, max, text[i]);
        i++;
    }
}

void xos_append_number(char* dst, int max, int value) {
    char tmp[16];
    int t = 0;

    if (value == 0) {
        xos_append_char(dst, max, '0');
        return;
    }
    if (value < 0) {
        xos_append_char(dst, max, '-');
        value = -value;
    }
    while (value > 0 && t < 15) {
        tmp[t++] = (char)('0' + (value % 10));
        value /= 10;
    }
    while (t > 0) {
        xos_append_char(dst, max, tmp[--t]);
    }
}
