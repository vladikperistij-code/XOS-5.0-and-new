#include "xinfo.h"
#include "../kernel/drivers/GPU.h"
#include "../kernel/drivers/CPU.h"
#include "../kernel/drivers/RAM.h"
#include "../kernel/drivers/RTC.h"
#include "../kernel/kernel.h"

static XInfoWindow win;

void xinfo_init(void) {
    win.active = 0;
    win.mouse_over_close = 0;
    win.x = INFO_WINDOW_DEFAULT_X;
    win.y = INFO_WINDOW_DEFAULT_Y;
}

void xinfo_set_position(int x, int y) {
    win.x = x;
    win.y = y;
}

void xinfo_get_position(int* x, int* y) {
    if (x) *x = win.x;
    if (y) *y = win.y;
}

int xinfo_contains_point(int x, int y) {
    return x >= win.x && x < win.x + INFO_WINDOW_W &&
           y >= win.y && y < win.y + INFO_WINDOW_H;
}

int xinfo_is_title_bar_hit(int x, int y) {
    if (!xinfo_contains_point(x, y)) return 0;
    if (y >= win.y + 24) return 0;
    if (x >= win.x + INFO_WINDOW_W - 25) return 0;
    return 1;
}

void xinfo_draw(BootInfo* binfo) {
    (void)binfo;
    if (!win.active) return;

    gpu_draw_window(win.x, win.y, INFO_WINDOW_W, INFO_WINDOW_H, "System Information");

    draw_string_scaled("Processor:", win.x + 20, win.y + 50, 0x00FFFFFF, 1);
    draw_string_scaled(cpu_get_vendor(), win.x + 110, win.y + 50, 0x00FFD700, 1);

    draw_string_scaled("Total RAM:", win.x + 20, win.y + 80, 0x00FFFFFF, 1);
    draw_string_scaled(ram_to_string(get_actual_ram()), win.x + 110, win.y + 80, 0x00FFD700, 1);
    draw_string_scaled("MB", win.x + 150, win.y + 80, 0x00FFFFFF, 1);

    draw_string_scaled("XOS Version: 4.0 New (Kernel x64)", win.x + 20, win.y + 120, 0x00808080, 1);
}

void xinfo_toggle(void) {
    win.active = !win.active;
    kernel_trigger_desktop_redraw();
}

int xinfo_is_active(void) {
    return win.active;
}

void xinfo_handle_click(int x, int y) {
    if (!win.active) return;
    if (!xinfo_contains_point(x, y)) return;

    if (x >= win.x + INFO_WINDOW_W - 25 && x <= win.x + INFO_WINDOW_W &&
        y >= win.y && y <= win.y + 24) {
        win.active = 0;
        kernel_trigger_desktop_redraw();
    }
}
