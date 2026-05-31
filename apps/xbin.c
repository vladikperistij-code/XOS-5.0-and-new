#include "xbin.h"
#include "../kernel/drivers/GPU.h"
#include "../kernel/drivers/Timer.h"
#include "../kernel/kernel.h"
#include "../kernel/string.h"

#define XBIN_PROGRAM_MAX 2048
#define XBIN_NAME_MAX 32

static int xbin_open = 0;
static int xbin_x = XBIN_DEFAULT_X;
static int xbin_y = XBIN_DEFAULT_Y;
static char xbin_name[XBIN_NAME_MAX];
static char xbin_program[XBIN_PROGRAM_MAX];

static int xbin_starts_with(const char* s, const char* prefix) {
    int i = 0;
    while (prefix[i]) {
        if (s[i] != prefix[i]) return 0;
        i++;
    }
    return 1;
}

static unsigned int xbin_rand_seed = 1;

static unsigned int xbin_rand(void) {
    xbin_rand_seed = (xbin_rand_seed * 1103515245 + 12345) & 0x7fffffff;
    return xbin_rand_seed;
}


static int xbin_read_number(const char** cursor) {
    int value = 0;
    int sign = 1;
    const char* p = *cursor;

    if (*p == '-') {
        sign = -1;
        p++;
    }
    while (*p >= '0' && *p <= '9') {
        value = value * 10 + (*p - '0');
        p++;
    }
    if (*p == '|') p++;
    *cursor = p;
    return value * sign;
}

static void xbin_read_text(const char** cursor, char* out, int max) {
    int i = 0;
    const char* p = *cursor;
    while (*p && *p != '\n' && i < max - 1) {
        out[i++] = *p++;
    }
    out[i] = '\0';
    while (*p && *p != '\n') p++;
    if (*p == '\n') p++;
    *cursor = p;
}

void xbin_init(void) {
    xbin_open = 0;
    xbin_x = XBIN_DEFAULT_X;
    xbin_y = XBIN_DEFAULT_Y;
    xbin_name[0] = '\0';
    xbin_program[0] = '\0';
}

int xbin_is_active(void) {
    return xbin_open;
}

int xbin_is_program(const char* program) {
    return program && xbin_starts_with(program, "XBIN1\n");
}

int xbin_run_file(const char* name, const char* program) {
    if (!xbin_is_program(program)) return 0;
    xos_copy(xbin_name, name, XBIN_NAME_MAX);
    xos_copy(xbin_program, program, XBIN_PROGRAM_MAX);
    xbin_open = 1;
    kernel_trigger_desktop_redraw();
    return 1;
}

void xbin_set_position(int x, int y) {
    xbin_x = x;
    xbin_y = y;
}

void xbin_get_position(int* x, int* y) {
    if (x) *x = xbin_x;
    if (y) *y = xbin_y;
}

int xbin_contains_point(int x, int y) {
    return x >= xbin_x && x < xbin_x + XBIN_W &&
           y >= xbin_y && y < xbin_y + XBIN_H;
}

int xbin_is_title_bar_hit(int x, int y) {
    if (!xbin_contains_point(x, y)) return 0;
    if (y >= xbin_y + 24) return 0;
    if (x >= xbin_x + XBIN_W - 25) return 0;
    return 1;
}

static void xbin_execute(void) {
    const char* p = xbin_program;
    int print_y = xbin_y + 52;
    int base_x = xbin_x + 20;
    int base_y = xbin_y + 44;

    if (!xbin_is_program(p)) {
        draw_string_scaled("Invalid XBIN program", base_x, print_y, 0x00FF4444, 1);
        return;
    }

    p += 6;
    fill_rect(base_x, base_y, XBIN_W - 40, XBIN_H - 62, 0x00000000);

    while (*p) {
        char op = *p++;
        if (*p == '|') p++;

        if (op == 'P') {
            char text[96];
            xbin_read_text(&p, text, sizeof(text));
            draw_string_scaled(text, base_x + 8, print_y, 0x00FFFFFF, 1);
            print_y += 18;
        } else if (op == 'C') {
            int color = xbin_read_number(&p);
            fill_rect(base_x, base_y, XBIN_W - 40, XBIN_H - 62, (unsigned int)color);
            while (*p && *p != '\n') p++;
            if (*p == '\n') p++;
        } else if (op == 'R') {
            int x = xbin_read_number(&p);
            int y = xbin_read_number(&p);
            int w = xbin_read_number(&p);
            int h = xbin_read_number(&p);
            int color = xbin_read_number(&p);
            fill_rect(base_x + x, base_y + y, w, h, (unsigned int)color);
            while (*p && *p != '\n') p++;
            if (*p == '\n') p++;
        } else if (op == 'T') {
            int x = xbin_read_number(&p);
            int y = xbin_read_number(&p);
            int color = xbin_read_number(&p);
            char text[96];
            xbin_read_text(&p, text, sizeof(text));
            draw_string_scaled(text, base_x + x, base_y + y, (unsigned int)color, 1);
        } else if (op == 'L') {
            int x0 = xbin_read_number(&p);
            int y0 = xbin_read_number(&p);
            int x1 = xbin_read_number(&p);
            int y1 = xbin_read_number(&p);
            int color = xbin_read_number(&p);
            draw_line(base_x + x0, base_y + y0, base_x + x1, base_y + y1, (unsigned int)color);
            while (*p && *p != '\n') p++;
            if (*p == '\n') p++;
        } else if (op == 'I') {
            int cx = xbin_read_number(&p);
            int cy = xbin_read_number(&p);
            int radius = xbin_read_number(&p);
            int color = xbin_read_number(&p);
            draw_circle(base_x + cx, base_y + cy, (unsigned int)radius, (unsigned int)color);
            while (*p && *p != '\n') p++;
            if (*p == '\n') p++;
        } else if (op == 'X') {
            int x = xbin_read_number(&p);
            int y = xbin_read_number(&p);
            int color = xbin_read_number(&p);
            put_pixel(base_x + x, base_y + y, (unsigned int)color);
            while (*p && *p != '\n') p++;
            if (*p == '\n') p++;
        } else if (op == 'D') {
            int ms = xbin_read_number(&p);
            timer_delay_ms((unsigned int)ms);
            while (*p && *p != '\n') p++;
            if (*p == '\n') p++;
        } else if (op == 'R') {
            int min = xbin_read_number(&p);
            int max = xbin_read_number(&p);
            int val = min + (xbin_rand() % (max - min + 1));
            char num_str[16];
            int t = 0;
            if (val == 0) {
                num_str[t++] = '0';
            } else {
                int tmp = val;
                while (tmp > 0 && t < 15) {
                    num_str[t++] = (char)('0' + (tmp % 10));
                    tmp /= 10;
                }
            }
            draw_string_scaled("Random:", base_x + 8, print_y, 0x00FFFFFF, 1);
            for (int i = t - 1; i >= 0; i--) {
                char c[2] = {num_str[i], '\0'};
                draw_string_scaled(c, base_x + 60 + (t - 1 - i) * 8, print_y, 0x00FFD700, 1);
            }
            print_y += 18;
            while (*p && *p != '\n') p++;
            if (*p == '\n') p++;
        } else {
            while (*p && *p != '\n') p++;
            if (*p == '\n') p++;
        }
    }
}

void xbin_draw(BootInfo* binfo) {
    (void)binfo;
    if (!xbin_open) return;

    gpu_draw_window(xbin_x, xbin_y, XBIN_W, XBIN_H, "XBIN Runner");
    draw_string_scaled("Program:", xbin_x + 20, xbin_y + 30, 0x00FFFFFF, 1);
    draw_string_scaled(xbin_name, xbin_x + 92, xbin_y + 30, 0x00FFD700, 1);
    xbin_execute();
}

void xbin_on_click(int x, int y) {
    if (!xbin_open) return;
    if (!xbin_contains_point(x, y)) return;

    if (x >= xbin_x + XBIN_W - 25 && x <= xbin_x + XBIN_W &&
        y >= xbin_y && y <= xbin_y + 24) {
        xbin_open = 0;
        kernel_trigger_desktop_redraw();
    }
}
