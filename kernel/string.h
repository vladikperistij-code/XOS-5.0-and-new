#ifndef STRING_H
#define STRING_H

int xos_strlen(const char* s);
void xos_copy(char* dst, const char* src, int max);
void xos_append_char(char* dst, int max, char c);
void xos_append_text(char* dst, int max, const char* text);
void xos_append_number(char* dst, int max, int value);

#endif
