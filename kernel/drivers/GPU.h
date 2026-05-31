#ifndef GPU_H
#define GPU_H

#include "../../boot/boot_info.h"

#define COLOR_BLUE   0x000057B7
#define COLOR_YELLOW 0x00FFD700
#define COLOR_WHITE  0x00FFFFFF
#define PANEL_H 40
#define PANEL_BTN_MARGIN 5
#define START_BTN_X 5
#define START_BTN_W 80
#define START_BTN_H 30
#define SHUTDOWN_BTN_W 96
#define SHUTDOWN_BTN_H 30
#define SHUTDOWN_BTN_MARGIN 5

void gpu_init(BootInfo* binfo);
void put_pixel(unsigned int x, unsigned int y, unsigned int color);
unsigned int get_pixel(unsigned int x, unsigned int y);
void fill_rect(unsigned int x, unsigned int y, unsigned int w, unsigned int h, unsigned int color);
void draw_ukraine_flag();
void draw_tryzub(unsigned int x, unsigned int y, unsigned int scale, unsigned int color);
void draw_char_scaled(unsigned char c, unsigned int x, unsigned int y, unsigned int color, unsigned int scale);
void draw_string_scaled(const char* str, unsigned int x, unsigned int y, unsigned int color, unsigned int scale);
void draw_panel();
void gpu_set_icon_layout(unsigned int start_x, unsigned int start_y, unsigned int icon_w, unsigned int icon_h, unsigned int gap_x, unsigned int gap_y);
int gpu_draw_icon_auto(const char* label, unsigned int* out_x, unsigned int* out_y);
void draw_line(unsigned int x0, unsigned int y0, unsigned int x1, unsigned int y1, unsigned int color);
void draw_circle(unsigned int cx, unsigned int cy, unsigned int radius, unsigned int color);
void gpu_draw_window(unsigned int x, unsigned int y, unsigned int w, unsigned int h, const char* title);

#endif
