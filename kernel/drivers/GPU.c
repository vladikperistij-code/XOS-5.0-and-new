#include "GPU.h"
#include "font.h"

static BootInfo* g_binfo;

typedef struct {
    unsigned int start_x;
    unsigned int start_y;
    unsigned int icon_w;
    unsigned int icon_h;
    unsigned int gap_x;
    unsigned int gap_y;
    unsigned int next_slot;
    int initialized;
} IconLayoutState;

static IconLayoutState g_icon_layout = {0, 0, 80, 80, 16, 16, 0, 0};

void gpu_init(BootInfo* binfo) {
    g_binfo = binfo;
}

void put_pixel(unsigned int x, unsigned int y, unsigned int color) {
    if (x >= g_binfo->ScreenWidth || y >= g_binfo->ScreenHeight) return;
    g_binfo->FramebufferBase[y * g_binfo->PixelsPerScanLine + x] = color;
}

unsigned int get_pixel(unsigned int x, unsigned int y) {
    if (x >= g_binfo->ScreenWidth || y >= g_binfo->ScreenHeight) return 0;
    return g_binfo->FramebufferBase[y * g_binfo->PixelsPerScanLine + x];
}

void fill_rect(unsigned int x, unsigned int y, unsigned int w, unsigned int h, unsigned int color) {
    if (x >= g_binfo->ScreenWidth || y >= g_binfo->ScreenHeight) return;
    if (x + w > g_binfo->ScreenWidth) w = g_binfo->ScreenWidth - x;
    if (y + h > g_binfo->ScreenHeight) h = g_binfo->ScreenHeight - y;
    if (w == 0 || h == 0) return;

    unsigned int pitch = g_binfo->PixelsPerScanLine;
    for (unsigned int cy = 0; cy < h; cy++) {
        unsigned int* line = &g_binfo->FramebufferBase[(y + cy) * pitch + x];
        for (unsigned int cx = 0; cx < w; cx++) {
            line[cx] = color;
        }
    }
}

void draw_ukraine_flag() {
    fill_rect(0, 0, g_binfo->ScreenWidth, g_binfo->ScreenHeight / 2, COLOR_BLUE);
    fill_rect(0, g_binfo->ScreenHeight / 2, g_binfo->ScreenWidth, g_binfo->ScreenHeight / 2, COLOR_YELLOW);
}

void draw_tryzub(unsigned int x, unsigned int y, unsigned int scale, unsigned int color) {
    fill_rect(x, y, scale, scale * 6, color);
    fill_rect(x - scale * 3, y + scale * 2, scale, scale * 3, color);
    fill_rect(x + scale * 3, y + scale * 2, scale, scale * 3, color);
    fill_rect(x, y + scale * 6, scale, scale, color);
}

void draw_char_scaled(unsigned char c, unsigned int x, unsigned int y, unsigned int color, unsigned int scale) {
    if (c >= 128) c = '?';
    for (int row = 0; row < 16; row++) {
        for (int col = 0; col < 8; col++) {
            if ((font_8x16[c][row] >> (7 - col)) & 1) {
                fill_rect(x + col * scale, y + row * scale, scale, scale, color);
            }
        }
    }
}

void draw_string_scaled(const char* str, unsigned int x, unsigned int y, unsigned int color, unsigned int scale) {
    while (*str) {
        draw_char_scaled((unsigned char)*str, x, y, color, scale);
        x += (8 + 1) * scale;
        str++;
    }
}

void draw_panel() {
    unsigned int h = g_binfo->ScreenHeight;
    unsigned int start_y = h - PANEL_BTN_MARGIN - START_BTN_H;

    fill_rect(0, h - PANEL_H, g_binfo->ScreenWidth, PANEL_H, 0x001A1A1A);
    fill_rect(START_BTN_X, start_y, START_BTN_W, START_BTN_H, COLOR_BLUE);
    draw_string_scaled("START", START_BTN_X + 10, start_y + 7, COLOR_WHITE, 1);
}

void gpu_set_icon_layout(unsigned int start_x, unsigned int start_y, unsigned int icon_w, unsigned int icon_h, unsigned int gap_x, unsigned int gap_y) {
    g_icon_layout.start_x = start_x;
    g_icon_layout.start_y = start_y;
    g_icon_layout.icon_w = icon_w;
    g_icon_layout.icon_h = icon_h;
    g_icon_layout.gap_x = gap_x;
    g_icon_layout.gap_y = gap_y;
    g_icon_layout.next_slot = 0;
    g_icon_layout.initialized = 1;
}

static void gpu_draw_icon_shape(unsigned int x, unsigned int y, unsigned int w, unsigned int h, const char* label) {
    fill_rect(x, y, w, h, 0x002E3A55);
    fill_rect(x + 8, y + 12, 64, 40, 0x00FFD700);
    fill_rect(x + 8, y + 44, 46, 18, 0x00808080);
    draw_string_scaled(label, x + 5, y + 64, 0x00FFFFFF, 1);
    fill_rect(x - 2, y - 2, w + 4, 2, 0x00FFFFFF);
    fill_rect(x - 2, y + h, w + 4, 2, 0x00FFFFFF);
    fill_rect(x - 2, y, 2, h, 0x00FFFFFF);
    fill_rect(x + w, y, 2, h, 0x00FFFFFF);
}

int gpu_draw_icon_auto(const char* label, unsigned int* out_x, unsigned int* out_y) {
    if (!g_icon_layout.initialized) {
        gpu_set_icon_layout(20, 80, 80, 80, 16, 16);
    }

    if (!label || !g_binfo) return 0;

    unsigned int pitch_x = g_icon_layout.icon_w + g_icon_layout.gap_x;
    unsigned int pitch_y = g_icon_layout.icon_h + g_icon_layout.gap_y;
    if (pitch_x == 0 || pitch_y == 0) return 0;

    unsigned int usable_height = g_binfo->ScreenHeight > 40 ? g_binfo->ScreenHeight - 40 : g_binfo->ScreenHeight;
    if (g_icon_layout.start_x >= g_binfo->ScreenWidth || g_icon_layout.start_y >= usable_height) return 0;

    unsigned int free_w = g_binfo->ScreenWidth - g_icon_layout.start_x;
    unsigned int free_h = usable_height - g_icon_layout.start_y;
    unsigned int cols = free_w >= g_icon_layout.icon_w ? 1 + (free_w - g_icon_layout.icon_w) / pitch_x : 0;
    unsigned int rows = free_h >= g_icon_layout.icon_h ? 1 + (free_h - g_icon_layout.icon_h) / pitch_y : 0;

    if (cols == 0 || rows == 0) return 0;
    if (g_icon_layout.next_slot >= cols * rows) return 0;

    unsigned int slot = g_icon_layout.next_slot++;
    unsigned int col = slot % cols;
    unsigned int row = slot / cols;
    unsigned int x = g_icon_layout.start_x + col * pitch_x;
    unsigned int y = g_icon_layout.start_y + row * pitch_y;

    gpu_draw_icon_shape(x, y, g_icon_layout.icon_w, g_icon_layout.icon_h, label);

    if (out_x) *out_x = x;
    if (out_y) *out_y = y;
    return 1;
}

void draw_line(unsigned int x0, unsigned int y0, unsigned int x1, unsigned int y1, unsigned int color) {
    int dx = (int)x1 - (int)x0;
    int dy = (int)y1 - (int)y0;
    int abs_dx = dx < 0 ? -dx : dx;
    int abs_dy = dy < 0 ? -dy : dy;
    int steps = abs_dx > abs_dy ? abs_dx : abs_dy;
    if (steps == 0) {
        put_pixel(x0, y0, color);
        return;
    }
    float x_inc = (float)dx / (float)steps;
    float y_inc = (float)dy / (float)steps;
    float x = (float)x0;
    float y = (float)y0;
    for (int i = 0; i <= steps; i++) {
        put_pixel((unsigned int)(x + 0.5f), (unsigned int)(y + 0.5f), color);
        x += x_inc;
        y += y_inc;
    }
}

void draw_circle(unsigned int cx, unsigned int cy, unsigned int radius, unsigned int color) {
    int x = (int)radius;
    int y = 0;
    int err = 0;
    while (x >= y) {
        put_pixel(cx + x, cy + y, color);
        put_pixel(cx + y, cy + x, color);
        put_pixel(cx - y, cy + x, color);
        put_pixel(cx - x, cy + y, color);
        put_pixel(cx - x, cy - y, color);
        put_pixel(cx - y, cy - x, color);
        put_pixel(cx + y, cy - x, color);
        put_pixel(cx + x, cy - y, color);
        if (err <= 0) {
            y += 1;
            err += 2 * y + 1;
        } else {
            x -= 1;
            err -= 2 * x + 1;
        }
    }
}

void gpu_draw_window(unsigned int x, unsigned int y, unsigned int w, unsigned int h, const char* title) {
    if (w < 2 || h < 2) return;

    fill_rect(x, y, w, h, 0x001A1A1A);
    fill_rect(x, y, w, 24, 0x002E3A55);
    fill_rect(x, y, w, 1, 0x00FFFFFF);
    fill_rect(x, y + h - 1, w, 1, 0x00FFFFFF);
    fill_rect(x, y, 1, h, 0x00FFFFFF);
    fill_rect(x + w - 1, y, 1, h, 0x00FFFFFF);

    if (title) {
        draw_string_scaled(title, x + 10, y + 4, 0x00FFFFFF, 1);
    }

    if (w >= 25) {
        fill_rect(x + w - 25, y, 25, 24, 0x00AA0000);
        draw_string_scaled("X", x + w - 17, y + 4, 0x00FFFFFF, 1);
    }
}
