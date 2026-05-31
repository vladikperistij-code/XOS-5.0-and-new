#ifndef XGUIDE_H_INCLUDED
#define XGUIDE_H_INCLUDED

#include "../boot/boot_info.h"

#define XGUIDE_DEFAULT_X 150
#define XGUIDE_DEFAULT_Y 90
#define XGUIDE_W 500
#define XGUIDE_WINDOW_H 330

void xguide_init(void);
void xguide_open_window(void);
int xguide_is_active(void);
void xguide_draw(BootInfo* binfo);
void xguide_on_click(int x, int y);
void xguide_set_position(int x, int y);
void xguide_get_position(int* x, int* y);
int xguide_contains_point(int x, int y);
int xguide_is_title_bar_hit(int x, int y);

#endif
