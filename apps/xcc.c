#include "xcc.h"
#include "xbin.h"
#include "../xfs/xfs.h"
#include "../kernel/drivers/GPU.h"
#include "../kernel/kernel.h"
#include "../kernel/string.h"

#define XCC_SOURCE_MAX 2048
#define XCC_OUTPUT_MAX 2048
#define XCC_STATUS_MAX 64

#define XCC_NAME_X (xcc_x + 20)
#define XCC_NAME_Y (xcc_y + 48)
#define XCC_NAME_W 180
#define XCC_NAME_H 22

#define XCC_SRC_X (xcc_x + 20)
#define XCC_SRC_Y (xcc_y + 92)
#define XCC_SRC_W 480
#define XCC_SRC_H 170
#define XCC_SRC_LINES 9
#define XCC_SRC_COLS 56

#define XCC_BTN_Y (xcc_y + 276)
#define XCC_BTN_W 70
#define XCC_BTN_H 24
#define XCC_BTN_GAP 10

static int xcc_open = 0;
static int xcc_x = XCC_DEFAULT_X;
static int xcc_y = XCC_DEFAULT_Y;
static int xcc_input_mode = 0; // 0-none, 1-output name, 2-source
static char xcc_output_name[MAX_FILENAME];
static char xcc_source[XCC_SOURCE_MAX];
static char xcc_status[XCC_STATUS_MAX];
static int xcc_cursor_pos = 0; // cursor position in source
static int xcc_scroll_line = 0; // scroll line offset
static int xcc_cursor_visible = 1; // cursor blink state

static int xcc_starts_with_at(const char* s, int pos, const char* word) {
    int i = 0;
    while (word[i]) {
        if (s[pos + i] != word[i]) return 0;
        i++;
    }
    return 1;
}

static void xcc_set_status(const char* msg) {
    xos_copy(xcc_status, msg, XCC_STATUS_MAX);
}

static int xcc_is_space(char c) {
    return c == ' ' || c == '\n' || c == '\t' || c == '\r';
}

static void xcc_skip_space(const char* src, int* pos) {
    while (xcc_is_space(src[*pos])) (*pos)++;
}

static int xcc_parse_number(const char* src, int* pos, int* out) {
    int value = 0;
    int digits = 0;
    int base = 10;

    xcc_skip_space(src, pos);
    if (src[*pos] == '0' && (src[*pos + 1] == 'x' || src[*pos + 1] == 'X')) {
        base = 16;
        *pos += 2;
    }
    while (src[*pos]) {
        char c = src[*pos];
        int digit = -1;
        if (c >= '0' && c <= '9') digit = c - '0';
        if (c >= 'a' && c <= 'f') digit = c - 'a' + 10;
        if (c >= 'A' && c <= 'F') digit = c - 'A' + 10;
        if (digit < 0 || digit >= base) break;
        value = value * base + digit;
        digits++;
        (*pos)++;
    }
    if (digits == 0) return 0;
    *out = value;
    xcc_skip_space(src, pos);
    if (src[*pos] == ',') (*pos)++;
    return 1;
}

static int xcc_parse_string(const char* src, int* pos, char* out, int max) {
    int i = 0;
    char quote;

    xcc_skip_space(src, pos);
    quote = src[*pos];
    if (quote != '"' && quote != '\'') return 0;
    (*pos)++;
    while (src[*pos] && src[*pos] != quote && i < max - 1) {
        out[i++] = src[*pos];
        (*pos)++;
    }
    out[i] = '\0';
    if (src[*pos] != quote) return 0;
    (*pos)++;
    xcc_skip_space(src, pos);
    if (src[*pos] == ',') (*pos)++;
    return 1;
}

static int xcc_find_open_paren(const char* src, int* pos) {
    while (src[*pos] && src[*pos] != '(') (*pos)++;
    if (src[*pos] != '(') return 0;
    (*pos)++;
    return 1;
}

static void xcc_emit_print(char* out, int max, const char* text) {
    xos_append_text(out, max, "P|");
    xos_append_text(out, max, text);
    xos_append_char(out, max, '\n');
}

static void xcc_emit_clear(char* out, int max, int color) {
    xos_append_text(out, max, "C|");
    xos_append_number(out, max, color);
    xos_append_char(out, max, '\n');
}

static void xcc_emit_rect(char* out, int max, int x, int y, int w, int h, int color) {
    xos_append_text(out, max, "R|");
    xos_append_number(out, max, x);
    xos_append_char(out, max, '|');
    xos_append_number(out, max, y);
    xos_append_char(out, max, '|');
    xos_append_number(out, max, w);
    xos_append_char(out, max, '|');
    xos_append_number(out, max, h);
    xos_append_char(out, max, '|');
    xos_append_number(out, max, color);
    xos_append_char(out, max, '\n');
}

static void xcc_emit_line(char* out, int max, int x0, int y0, int x1, int y1, int color) {
    xos_append_text(out, max, "L|");
    xos_append_number(out, max, x0);
    xos_append_char(out, max, '|');
    xos_append_number(out, max, y0);
    xos_append_char(out, max, '|');
    xos_append_number(out, max, x1);
    xos_append_char(out, max, '|');
    xos_append_number(out, max, y1);
    xos_append_char(out, max, '|');
    xos_append_number(out, max, color);
    xos_append_char(out, max, '\n');
}

static void xcc_emit_circle(char* out, int max, int cx, int cy, int radius, int color) {
    xos_append_text(out, max, "I|");
    xos_append_number(out, max, cx);
    xos_append_char(out, max, '|');
    xos_append_number(out, max, cy);
    xos_append_char(out, max, '|');
    xos_append_number(out, max, radius);
    xos_append_char(out, max, '|');
    xos_append_number(out, max, color);
    xos_append_char(out, max, '\n');
}

static void xcc_emit_pixel(char* out, int max, int x, int y, int color) {
    xos_append_text(out, max, "X|");
    xos_append_number(out, max, x);
    xos_append_char(out, max, '|');
    xos_append_number(out, max, y);
    xos_append_char(out, max, '|');
    xos_append_number(out, max, color);
    xos_append_char(out, max, '\n');
}

static void xcc_emit_delay(char* out, int max, int ms) {
    xos_append_text(out, max, "D|");
    xos_append_number(out, max, ms);
    xos_append_char(out, max, '\n');
}

static void xcc_emit_rand(char* out, int max, int min, int max_val) {
    xos_append_text(out, max, "R|");
    xos_append_number(out, max, min);
    xos_append_char(out, max, '|');
    xos_append_number(out, max, max_val);
    xos_append_char(out, max, '\n');
}

static void xcc_emit_text(char* out, int max, int x, int y, int color, const char* text) {
    xos_append_text(out, max, "T|");
    xos_append_number(out, max, x);
    xos_append_char(out, max, '|');
    xos_append_number(out, max, y);
    xos_append_char(out, max, '|');
    xos_append_number(out, max, color);
    xos_append_char(out, max, '|');
    xos_append_text(out, max, text);
    xos_append_char(out, max, '\n');
}

static int xcc_compile_to(char* out, int max) {
    int instructions = 0;
    out[0] = '\0';
    xos_append_text(out, max, "XBIN1\n");

    for (int pos = 0; xcc_source[pos]; pos++) {
        if (xcc_starts_with_at(xcc_source, pos, "print")) {
            char text[96];
            pos += 5;
            if (!xcc_find_open_paren(xcc_source, &pos)) return -1;
            if (!xcc_parse_string(xcc_source, &pos, text, sizeof(text))) return -1;
            xcc_emit_print(out, max, text);
            instructions++;
        } else if (xcc_starts_with_at(xcc_source, pos, "clear")) {
            int color;
            pos += 5;
            if (!xcc_find_open_paren(xcc_source, &pos)) return -1;
            if (!xcc_parse_number(xcc_source, &pos, &color)) return -1;
            xcc_emit_clear(out, max, color);
            instructions++;
        } else if (xcc_starts_with_at(xcc_source, pos, "rect")) {
            int x, y, w, h, color;
            pos += 4;
            if (!xcc_find_open_paren(xcc_source, &pos)) return -1;
            if (!xcc_parse_number(xcc_source, &pos, &x)) return -1;
            if (!xcc_parse_number(xcc_source, &pos, &y)) return -1;
            if (!xcc_parse_number(xcc_source, &pos, &w)) return -1;
            if (!xcc_parse_number(xcc_source, &pos, &h)) return -1;
            if (!xcc_parse_number(xcc_source, &pos, &color)) return -1;
            xcc_emit_rect(out, max, x, y, w, h, color);
            instructions++;
        } else if (xcc_starts_with_at(xcc_source, pos, "text")) {
            int x, y, color;
            char text[96];
            pos += 4;
            if (!xcc_find_open_paren(xcc_source, &pos)) return -1;
            if (!xcc_parse_number(xcc_source, &pos, &x)) return -1;
            if (!xcc_parse_number(xcc_source, &pos, &y)) return -1;
            if (!xcc_parse_string(xcc_source, &pos, text, sizeof(text))) return -1;
            if (!xcc_parse_number(xcc_source, &pos, &color)) return -1;
            xcc_emit_text(out, max, x, y, color, text);
            instructions++;
        } else if (xcc_starts_with_at(xcc_source, pos, "line")) {
            int x0, y0, x1, y1, color;
            pos += 4;
            if (!xcc_find_open_paren(xcc_source, &pos)) return -1;
            if (!xcc_parse_number(xcc_source, &pos, &x0)) return -1;
            if (!xcc_parse_number(xcc_source, &pos, &y0)) return -1;
            if (!xcc_parse_number(xcc_source, &pos, &x1)) return -1;
            if (!xcc_parse_number(xcc_source, &pos, &y1)) return -1;
            if (!xcc_parse_number(xcc_source, &pos, &color)) return -1;
            xcc_emit_line(out, max, x0, y0, x1, y1, color);
            instructions++;
        } else if (xcc_starts_with_at(xcc_source, pos, "circle")) {
            int cx, cy, radius, color;
            pos += 6;
            if (!xcc_find_open_paren(xcc_source, &pos)) return -1;
            if (!xcc_parse_number(xcc_source, &pos, &cx)) return -1;
            if (!xcc_parse_number(xcc_source, &pos, &cy)) return -1;
            if (!xcc_parse_number(xcc_source, &pos, &radius)) return -1;
            if (!xcc_parse_number(xcc_source, &pos, &color)) return -1;
            xcc_emit_circle(out, max, cx, cy, radius, color);
            instructions++;
        } else if (xcc_starts_with_at(xcc_source, pos, "pixel")) {
            int x, y, color;
            pos += 5;
            if (!xcc_find_open_paren(xcc_source, &pos)) return -1;
            if (!xcc_parse_number(xcc_source, &pos, &x)) return -1;
            if (!xcc_parse_number(xcc_source, &pos, &y)) return -1;
            if (!xcc_parse_number(xcc_source, &pos, &color)) return -1;
            xcc_emit_pixel(out, max, x, y, color);
            instructions++;
        } else if (xcc_starts_with_at(xcc_source, pos, "delay")) {
            int ms;
            pos += 5;
            if (!xcc_find_open_paren(xcc_source, &pos)) return -1;
            if (!xcc_parse_number(xcc_source, &pos, &ms)) return -1;
            xcc_emit_delay(out, max, ms);
            instructions++;
        } else if (xcc_starts_with_at(xcc_source, pos, "rand")) {
            int min, max_val;
            pos += 4;
            if (!xcc_find_open_paren(xcc_source, &pos)) return -1;
            if (!xcc_parse_number(xcc_source, &pos, &min)) return -1;
            if (!xcc_parse_number(xcc_source, &pos, &max_val)) return -1;
            xcc_emit_rand(out, max, min, max_val);
            instructions++;
        }
    }

    return instructions > 0 ? 0 : -1;
}

static int xcc_compile_save(char* compiled) {
    int idx;

    if (xcc_output_name[0] == '\0') {
        xcc_set_status("Output name required");
        xcc_input_mode = 1;
        return 0;
    }
    if (xcc_compile_to(compiled, XCC_OUTPUT_MAX) != 0) {
        xcc_set_status("Compile error");
        return 0;
    }

    idx = xfs_find(xcc_output_name);
    if (idx >= 0 && xfs_is_dir(idx)) {
        xcc_set_status("Name is folder");
        return 0;
    }
    if (idx < 0) {
        idx = xfs_create(xcc_output_name);
        if (idx < 0) {
            xcc_set_status("Disk full");
            return 0;
        }
    }
    xfs_write(xcc_output_name, compiled);
    xfs_sync();
    xcc_set_status("Compiled to XBIN");
    return 1;
}

static void xcc_load_source(void) {
    int idx = xfs_find(xcc_output_name);
    if (idx < 0) {
        xcc_set_status("File not found");
        return;
    }
    if (xfs_is_dir(idx)) {
        xcc_set_status("Cannot load folder");
        return;
    }
    const char* content = xfs_read(xcc_output_name);
    if (content) {
        xos_copy(xcc_source, content, XCC_SOURCE_MAX);
        xcc_set_status("Source loaded");
    } else {
        xcc_set_status("Load failed");
    }
}

static void xcc_save_source(void) {
    if (xcc_output_name[0] == '\0') {
        xcc_set_status("Output name required");
        xcc_input_mode = 1;
        return;
    }
    int idx = xfs_find(xcc_output_name);
    if (idx >= 0 && xfs_is_dir(idx)) {
        xcc_set_status("Name is folder");
        return;
    }
    if (idx < 0) {
        idx = xfs_create(xcc_output_name);
        if (idx < 0) {
            xcc_set_status("Disk full");
            return;
        }
    }
    xfs_write(xcc_output_name, xcc_source);
    xfs_sync();
    xcc_set_status("Source saved");
}

static void xcc_load_sample(void) {
    xos_copy(xcc_output_name, "hello.bin", MAX_FILENAME);
    xos_copy(xcc_source,
             "int main() {\n"
             " clear(0x001a1a1a);\n"
             " print('hello from xos');\n"
             " rect(20,80,140,45,0x0000aa44);\n"
             " text(30,96,'my first app',0x00ffffff);\n"
             " line(10,10,200,10,0x00ff0000);\n"
             " circle(100,150,30,0x0000ff00);\n"
             " pixel(50,50,0x00ffff00);\n"
             " return 0;\n"
             "}",
             XCC_SOURCE_MAX);
    xcc_set_status("Sample loaded");
}

static void xcc_draw_button(int x, int y, const char* label) {
    fill_rect(x, y, XCC_BTN_W, XCC_BTN_H, 0x002E3A55);
    fill_rect(x, y, XCC_BTN_W, 1, 0x00FFFFFF);
    fill_rect(x, y + XCC_BTN_H - 1, XCC_BTN_W, 1, 0x00FFFFFF);
    fill_rect(x, y, 1, XCC_BTN_H, 0x00FFFFFF);
    fill_rect(x + XCC_BTN_W - 1, y, 1, XCC_BTN_H, 0x00FFFFFF);
    draw_string_scaled(label, x + 8, y + 6, 0x00FFFFFF, 1);
}

static void xcc_draw_text_box(int x, int y, int w, int h, int active) {
    unsigned int edge = active ? 0x00FFD700 : 0x00FFFFFF;
    fill_rect(x, y, w, h, 0x001A1A1A);
    fill_rect(x, y, w, 1, edge);
    fill_rect(x, y + h - 1, w, 1, edge);
    fill_rect(x, y, 1, h, edge);
    fill_rect(x + w - 1, y, 1, h, edge);
}

static void xcc_draw_source(void) {
    int line = 0;
    int col = 0;
    char buf[64];
    int bi = 0;
    int cursor_line = 0;
    int cursor_col = 0;
    int current_pos = 0;
    int found_cursor = 0;

    // Calculate cursor position
    for (int i = 0; i <= xcc_cursor_pos && !found_cursor; i++) {
        if (xcc_source[i] == '\n' || col >= XCC_SRC_COLS) {
            cursor_line++;
            col = 0;
            if (xcc_source[i] == '\n') continue;
        }
        col++;
        if (i == xcc_cursor_pos) {
            cursor_col = col - 1;
            found_cursor = 1;
        }
    }

    // Auto-scroll to keep cursor visible
    if (cursor_line < xcc_scroll_line) xcc_scroll_line = cursor_line;
    if (cursor_line >= xcc_scroll_line + XCC_SRC_LINES) xcc_scroll_line = cursor_line - XCC_SRC_LINES + 1;

    // Draw visible lines
    int display_line = 0;
    int source_line = 0;
    for (int i = 0; xcc_source[i] && display_line < XCC_SRC_LINES; i++) {
        char c = xcc_source[i];
        if (c == '\n' || col >= XCC_SRC_COLS) {
            if (source_line >= xcc_scroll_line) {
                buf[bi] = '\0';
                draw_string_scaled(buf, XCC_SRC_X + 6, XCC_SRC_Y + 6 + display_line * 18, 0x00FFFFFF, 1);
                display_line++;
            }
            source_line++;
            col = 0;
            bi = 0;
            if (c == '\n') continue;
        }
        if (source_line >= xcc_scroll_line) {
            buf[bi++] = c;
            if (bi >= 63) bi = 62;
        }
        col++;
    }
    if (bi > 0 && display_line < XCC_SRC_LINES && source_line >= xcc_scroll_line) {
        buf[bi] = '\0';
        draw_string_scaled(buf, XCC_SRC_X + 6, XCC_SRC_Y + 6 + display_line * 18, 0x00FFFFFF, 1);
    }

    // Draw cursor if visible and in source mode
    if (xcc_input_mode == 2 && xcc_cursor_visible) {
        int cursor_display_line = cursor_line - xcc_scroll_line;
        if (cursor_display_line >= 0 && cursor_display_line < XCC_SRC_LINES) {
            int cursor_x = XCC_SRC_X + 6 + cursor_col * 9;
            int cursor_y = XCC_SRC_Y + 6 + cursor_display_line * 18;
            fill_rect(cursor_x, cursor_y, 9, 18, 0x00FFD700);
            char cursor_char = xcc_source[xcc_cursor_pos];
            if (cursor_char == '\0' || cursor_char == '\n') cursor_char = ' ';
            char cstr[2] = {cursor_char, '\0'};
            draw_string_scaled(cstr, cursor_x, cursor_y, 0x00000000, 1);
        }
    }
}

void xcc_init(void) {
    xcc_open = 0;
    xcc_x = XCC_DEFAULT_X;
    xcc_y = XCC_DEFAULT_Y;
    xcc_input_mode = 0;
    xcc_output_name[0] = '\0';
    xcc_source[0] = '\0';
    xcc_status[0] = '\0';
    xcc_cursor_pos = 0;
    xcc_scroll_line = 0;
    xcc_cursor_visible = 1;
}

void xcc_open_window(void) {
    xcc_open = 1;
    if (xcc_source[0] == '\0') xcc_load_sample();
    kernel_trigger_desktop_redraw();
}

int xcc_is_active(void) {
    return xcc_open;
}

void xcc_set_position(int x, int y) {
    xcc_x = x;
    xcc_y = y;
}

void xcc_get_position(int* x, int* y) {
    if (x) *x = xcc_x;
    if (y) *y = xcc_y;
}

int xcc_contains_point(int x, int y) {
    return x >= xcc_x && x < xcc_x + XCC_W &&
           y >= xcc_y && y < xcc_y + XCC_H;
}

int xcc_is_title_bar_hit(int x, int y) {
    if (!xcc_contains_point(x, y)) return 0;
    if (y >= xcc_y + 24) return 0;
    if (x >= xcc_x + XCC_W - 25) return 0;
    return 1;
}

void xcc_draw(BootInfo* binfo) {
    (void)binfo;
    if (!xcc_open) return;

    gpu_draw_window(xcc_x, xcc_y, XCC_W, XCC_H, "XCC C Compiler");
    draw_string_scaled("Output:", XCC_NAME_X, XCC_NAME_Y - 18, 0x00FFFFFF, 1);
    draw_string_scaled("Source:", XCC_SRC_X, XCC_SRC_Y - 18, 0x00FFFFFF, 1);

    xcc_draw_text_box(XCC_NAME_X, XCC_NAME_Y, XCC_NAME_W, XCC_NAME_H, xcc_input_mode == 1);
    xcc_draw_text_box(XCC_SRC_X, XCC_SRC_Y, XCC_SRC_W, XCC_SRC_H, xcc_input_mode == 2);
    draw_string_scaled(xcc_output_name, XCC_NAME_X + 6, XCC_NAME_Y + 6, 0x00FFFFFF, 1);
    xcc_draw_source();

    xcc_draw_button(XCC_SRC_X, XCC_BTN_Y, "Compile");
    xcc_draw_button(XCC_SRC_X + XCC_BTN_W + XCC_BTN_GAP, XCC_BTN_Y, "Run");
    xcc_draw_button(XCC_SRC_X + 2 * (XCC_BTN_W + XCC_BTN_GAP), XCC_BTN_Y, "Sample");
    xcc_draw_button(XCC_SRC_X + 3 * (XCC_BTN_W + XCC_BTN_GAP), XCC_BTN_Y, "Load");
    xcc_draw_button(XCC_SRC_X + 4 * (XCC_BTN_W + XCC_BTN_GAP), XCC_BTN_Y, "Save");
    xcc_draw_button(XCC_SRC_X + 5 * (XCC_BTN_W + XCC_BTN_GAP), XCC_BTN_Y, "Clear");

    draw_string_scaled("Supports: print, clear, rect, text, line, circle, pixel, delay, rand", XCC_SRC_X, xcc_y + XCC_H - 42, 0x00808080, 1);
    draw_string_scaled("Status:", XCC_SRC_X, xcc_y + XCC_H - 24, 0x00FFFFFF, 1);
    draw_string_scaled(xcc_status, XCC_SRC_X + 68, xcc_y + XCC_H - 24, 0x00FFD700, 1);
}

void xcc_on_click(int x, int y) {
    char compiled[XCC_OUTPUT_MAX];
    if (!xcc_open) return;
    if (!xcc_contains_point(x, y)) return;

    if (x >= xcc_x + XCC_W - 25 && x <= xcc_x + XCC_W &&
        y >= xcc_y && y <= xcc_y + 24) {
        xcc_open = 0;
        kernel_trigger_desktop_redraw();
        return;
    }

    if (x >= XCC_NAME_X && x < XCC_NAME_X + XCC_NAME_W &&
        y >= XCC_NAME_Y && y < XCC_NAME_Y + XCC_NAME_H) {
        xcc_input_mode = 1;
        xcc_set_status("Editing output name");
        return;
    }

    if (x >= XCC_SRC_X && x < XCC_SRC_X + XCC_SRC_W &&
        y >= XCC_SRC_Y && y < XCC_SRC_Y + XCC_SRC_H) {
        xcc_input_mode = 2;
        xcc_set_status("Editing source");
        return;
    }

    if (y >= XCC_BTN_Y && y < XCC_BTN_Y + XCC_BTN_H) {
        if (x >= XCC_SRC_X && x < XCC_SRC_X + XCC_BTN_W) {
            xcc_compile_save(compiled);
            return;
        }
        if (x >= XCC_SRC_X + XCC_BTN_W + XCC_BTN_GAP &&
            x < XCC_SRC_X + 2 * XCC_BTN_W + XCC_BTN_GAP) {
            if (xcc_compile_save(compiled)) {
                xbin_run_file(xcc_output_name, compiled);
                xcc_set_status("Compiled and running");
            }
            return;
        }
        if (x >= XCC_SRC_X + 2 * (XCC_BTN_W + XCC_BTN_GAP) &&
            x < XCC_SRC_X + 3 * XCC_BTN_W + 2 * XCC_BTN_GAP) {
            xcc_load_sample();
            return;
        }
        if (x >= XCC_SRC_X + 3 * (XCC_BTN_W + XCC_BTN_GAP) &&
            x < XCC_SRC_X + 4 * XCC_BTN_W + 3 * XCC_BTN_GAP) {
            xcc_load_source();
            return;
        }
        if (x >= XCC_SRC_X + 4 * (XCC_BTN_W + XCC_BTN_GAP) &&
            x < XCC_SRC_X + 5 * XCC_BTN_W + 4 * XCC_BTN_GAP) {
            xcc_save_source();
            return;
        }
        if (x >= XCC_SRC_X + 5 * (XCC_BTN_W + XCC_BTN_GAP) &&
            x < XCC_SRC_X + 6 * XCC_BTN_W + 5 * XCC_BTN_GAP) {
            xcc_source[0] = '\0';
            xcc_set_status("Source cleared");
            xcc_input_mode = 2;
            return;
        }
    }
}

void xcc_on_key(char key) {
    char* target;
    int max;
    int len;

    if (!xcc_open || xcc_input_mode == 0) return;

    target = xcc_input_mode == 1 ? xcc_output_name : xcc_source;
    max = xcc_input_mode == 1 ? MAX_FILENAME : XCC_SOURCE_MAX;
    len = xos_strlen(target);

    if (xcc_input_mode == 2) {
        // Handle navigation keys in source mode
        if (key == 75) { // Left arrow
            if (xcc_cursor_pos > 0) xcc_cursor_pos--;
            kernel_trigger_desktop_redraw();
            return;
        }
        if (key == 77) { // Right arrow
            if (xcc_cursor_pos < len) xcc_cursor_pos++;
            kernel_trigger_desktop_redraw();
            return;
        }
        if (key == 72) { // Up arrow
            // Move cursor up one line
            int pos = xcc_cursor_pos;
            int col = 0;
            int prev_newline = -1;
            for (int i = 0; i < pos; i++) {
                if (xcc_source[i] == '\n') {
                    prev_newline = i;
                }
            }
            if (prev_newline >= 0) {
                int prev_prev_newline = -1;
                for (int i = 0; i < prev_newline; i++) {
                    if (xcc_source[i] == '\n') {
                        prev_prev_newline = i;
                    }
                }
                if (prev_prev_newline >= 0) {
                    int target_pos = prev_prev_newline + 1 + (pos - prev_newline - 1);
                    if (target_pos <= prev_newline) target_pos = prev_newline;
                    xcc_cursor_pos = target_pos;
                } else {
                    xcc_cursor_pos = 0;
                }
            }
            kernel_trigger_desktop_redraw();
            return;
        }
        if (key == 80) { // Down arrow
            // Move cursor down one line
            int pos = xcc_cursor_pos;
            int next_newline = -1;
            for (int i = pos; xcc_source[i]; i++) {
                if (xcc_source[i] == '\n') {
                    next_newline = i;
                    break;
                }
            }
            if (next_newline >= 0) {
                int next_next_newline = -1;
                for (int i = next_newline + 1; xcc_source[i]; i++) {
                    if (xcc_source[i] == '\n') {
                        next_next_newline = i;
                        break;
                    }
                }
                int line_start = next_newline + 1;
                int offset = pos - line_start;
                if (next_next_newline >= 0) {
                    int target_pos = line_start + offset;
                    if (target_pos >= next_next_newline) target_pos = next_next_newline - 1;
                    xcc_cursor_pos = target_pos;
                } else {
                    xcc_cursor_pos = len;
                }
            }
            kernel_trigger_desktop_redraw();
            return;
        }
    }

    if (key == 8) {
        if (xcc_input_mode == 2 && xcc_cursor_pos > 0) {
            // Delete character before cursor
            len = xos_strlen(target);
            for (int i = xcc_cursor_pos - 1; i < len; i++) {
                target[i] = target[i + 1];
            }
            xcc_cursor_pos--;
        } else if (len > 0) {
            target[len - 1] = '\0';
        }
    } else if (key == '\n') {
        if (xcc_input_mode == 2) {
            xos_append_char(target, max, '\n');
            xcc_cursor_pos++;
        }
    } else if (key >= 32 && key < 127) {
        if (xcc_input_mode == 2) {
            // Insert at cursor position
            len = xos_strlen(target);
            if (len < max - 1) {
                for (int i = len; i > xcc_cursor_pos; i--) {
                    target[i] = target[i - 1];
                }
                target[xcc_cursor_pos] = key;
                target[len + 1] = '\0';
                xcc_cursor_pos++;
            }
        } else {
            xos_append_char(target, max, key);
        }
    }
    kernel_trigger_desktop_redraw();
}
