#ifndef XINFO_H
#define XINFO_H

#include "../boot/boot_info.h"

#define INFO_WINDOW_DEFAULT_X 200
#define INFO_WINDOW_DEFAULT_Y 100
#define INFO_WINDOW_W 400
#define INFO_WINDOW_H 250

typedef struct {
    int active;
    int mouse_over_close;
    int x;
    int y;
} XInfoWindow;

void xinfo_init(void);
void xinfo_draw(BootInfo* binfo);
void xinfo_handle_click(int x, int y);
void xinfo_toggle(void);
int xinfo_is_active(void);
void xinfo_set_position(int x, int y);
void xinfo_get_position(int* x, int* y);
int xinfo_contains_point(int x, int y);
int xinfo_is_title_bar_hit(int x, int y);

#endif
