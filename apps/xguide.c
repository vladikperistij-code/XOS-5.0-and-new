#include "xguide.h"
#include "../kernel/drivers/GPU.h"
#include "../kernel/kernel.h"
#include "../kernel/string.h"

#define XGUIDE_PAGE_COUNT 6
#define XGUIDE_BTN_W 80
#define XGUIDE_BTN_H 24

static int guide_open = 0;
static int guide_x = XGUIDE_DEFAULT_X;
static int guide_y = XGUIDE_DEFAULT_Y;
static int guide_page = 0;


static void xguide_draw_line(const char* text, int line, unsigned int color) {
    draw_string_scaled(text, guide_x + 24, guide_y + 54 + line * 18, color, 1);
}

static void xguide_draw_button(int x, int y, const char* label) {
    fill_rect(x, y, XGUIDE_BTN_W, XGUIDE_BTN_H, 0x002E3A55);
    fill_rect(x, y, XGUIDE_BTN_W, 1, 0x00FFFFFF);
    fill_rect(x, y + XGUIDE_BTN_H - 1, XGUIDE_BTN_W, 1, 0x00FFFFFF);
    fill_rect(x, y, 1, XGUIDE_BTN_H, 0x00FFFFFF);
    fill_rect(x + XGUIDE_BTN_W - 1, y, 1, XGUIDE_BTN_H, 0x00FFFFFF);
    draw_string_scaled(label, x + 12, y + 6, 0x00FFFFFF, 1);
}

static void xguide_draw_page_label(void) {
    char page_text[32];
    xos_copy(page_text, "Page ", sizeof(page_text));
    xos_append_number(page_text, sizeof(page_text), guide_page + 1);
    xos_append_char(page_text, sizeof(page_text), '/');
    xos_append_number(page_text, sizeof(page_text), XGUIDE_PAGE_COUNT);
    draw_string_scaled(page_text, guide_x + XGUIDE_W - 94, guide_y + 30, 0x00FFD700, 1);
}

void xguide_init(void) {
    guide_open = 0;
    guide_x = XGUIDE_DEFAULT_X;
    guide_y = XGUIDE_DEFAULT_Y;
    guide_page = 0;
}

void xguide_open_window(void) {
    guide_open = 1;
    kernel_trigger_desktop_redraw();
}

int xguide_is_active(void) {
    return guide_open;
}

void xguide_set_position(int x, int y) {
    guide_x = x;
    guide_y = y;
}

void xguide_get_position(int* x, int* y) {
    if (x) *x = guide_x;
    if (y) *y = guide_y;
}

int xguide_contains_point(int x, int y) {
    return x >= guide_x && x < guide_x + XGUIDE_W &&
           y >= guide_y && y < guide_y + XGUIDE_WINDOW_H;
}

int xguide_is_title_bar_hit(int x, int y) {
    if (!xguide_contains_point(x, y)) return 0;
    if (y >= guide_y + 24) return 0;
    if (x >= guide_x + XGUIDE_W - 25) return 0;
    return 1;
}

void xguide_draw(BootInfo* binfo) {
    (void)binfo;
    if (!guide_open) return;

    gpu_draw_window(guide_x, guide_y, XGUIDE_W, XGUIDE_WINDOW_H, "XOS Guide");
    xguide_draw_page_label();

    if (guide_page == 0) {
        xguide_draw_line("Explorer", 0, 0x00FFD700);
        xguide_draw_line("New: clear name and content fields.", 2, 0x00FFFFFF);
        xguide_draw_line("Folder: create folder from Name.", 3, 0x00FFFFFF);
        xguide_draw_line("Open: enter folder, edit file, or run XBIN.", 4, 0x00FFFFFF);
        xguide_draw_line("Save: write file in the current folder.", 5, 0x00FFFFFF);
        xguide_draw_line("Back: go to parent folder.", 6, 0x00FFFFFF);
        xguide_draw_line("Delete: removes file or empty folder.", 7, 0x00FFFFFF);
    } else if (guide_page == 1) {
        xguide_draw_line("XCC Compiler", 0, 0x00FFD700);
        xguide_draw_line("Open desktop icon xcc.c.", 2, 0x00FFFFFF);
        xguide_draw_line("Output: target file, for example hello.bin.", 3, 0x00FFFFFF);
        xguide_draw_line("Source: write a small C-like program.", 4, 0x00FFFFFF);
        xguide_draw_line("Compile: save XBIN file to XFS.", 5, 0x00FFFFFF);
        xguide_draw_line("Run: compile and start the program.", 6, 0x00FFFFFF);
        xguide_draw_line("Load: load source from file.", 7, 0x00FFFFFF);
        xguide_draw_line("Save: save source to file.", 8, 0x00FFFFFF);
        xguide_draw_line("Sample: load example source.", 9, 0x00FFFFFF);
    } else if (guide_page == 2) {
        xguide_draw_line("XCC Basic Commands", 0, 0x00FFD700);
        xguide_draw_line("print('hello');", 2, 0x00FFFFFF);
        xguide_draw_line("clear(0x001a1a1a);", 3, 0x00FFFFFF);
        xguide_draw_line("rect(x,y,w,h,color);", 4, 0x00FFFFFF);
        xguide_draw_line("text(x,y,'message',color);", 5, 0x00FFFFFF);
        xguide_draw_line("Colors use 0x00RRGGBB format.", 7, 0x00808080);
        xguide_draw_line("Example: 0x00ffffff is white.", 8, 0x00808080);
    } else if (guide_page == 3) {
        xguide_draw_line("XCC Graphics Commands", 0, 0x00FFD700);
        xguide_draw_line("line(x0,y0,x1,y1,color);", 2, 0x00FFFFFF);
        xguide_draw_line("circle(cx,cy,radius,color);", 3, 0x00FFFFFF);
        xguide_draw_line("pixel(x,y,color);", 4, 0x00FFFFFF);
        xguide_draw_line("Draw lines, circles, pixels.", 6, 0x00808080);
    } else if (guide_page == 4) {
        xguide_draw_line("XCC Utility Commands", 0, 0x00FFD700);
        xguide_draw_line("delay(ms);", 2, 0x00FFFFFF);
        xguide_draw_line("rand(min,max);", 3, 0x00FFFFFF);
        xguide_draw_line("delay pauses execution.", 5, 0x00808080);
        xguide_draw_line("rand shows random number.", 6, 0x00808080);
    } else {
        xguide_draw_line("Example Program", 0, 0x00FFD700);
        xguide_draw_line("int main() {", 2, 0x00FFFFFF);
        xguide_draw_line(" clear(0x001a1a1a);", 3, 0x00FFFFFF);
        xguide_draw_line(" print('hello from xos');", 4, 0x00FFFFFF);
        xguide_draw_line(" line(10,10,200,10,0x00ff0000);", 5, 0x00FFFFFF);
        xguide_draw_line(" circle(100,150,30,0x0000ff00);", 6, 0x00FFFFFF);
        xguide_draw_line(" delay(500);", 7, 0x00FFFFFF);
        xguide_draw_line(" return 0;", 8, 0x00FFFFFF);
        xguide_draw_line("}", 9, 0x00FFFFFF);
    }

    xguide_draw_button(guide_x + 24, guide_y + XGUIDE_WINDOW_H - 40, "Prev");
    xguide_draw_button(guide_x + XGUIDE_W - 104, guide_y + XGUIDE_WINDOW_H - 40, "Next");
}

void xguide_on_click(int x, int y) {
    int prev_x = guide_x + 24;
    int next_x = guide_x + XGUIDE_W - 104;
    int btn_y = guide_y + XGUIDE_WINDOW_H - 40;

    if (!guide_open) return;
    if (!xguide_contains_point(x, y)) return;

    if (x >= guide_x + XGUIDE_W - 25 && x <= guide_x + XGUIDE_W &&
        y >= guide_y && y <= guide_y + 24) {
        guide_open = 0;
        kernel_trigger_desktop_redraw();
        return;
    }

    if (x >= prev_x && x < prev_x + XGUIDE_BTN_W &&
        y >= btn_y && y < btn_y + XGUIDE_BTN_H) {
        if (guide_page > 0) guide_page--;
        kernel_trigger_desktop_redraw();
        return;
    }

    if (x >= next_x && x < next_x + XGUIDE_BTN_W &&
        y >= btn_y && y < btn_y + XGUIDE_BTN_H) {
        if (guide_page < XGUIDE_PAGE_COUNT - 1) guide_page++;
        kernel_trigger_desktop_redraw();
    }
}
