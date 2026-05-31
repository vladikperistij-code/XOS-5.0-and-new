#ifndef XCC_H_INCLUDED
#define XCC_H_INCLUDED

#include "../boot/boot_info.h"

#define XCC_DEFAULT_X 90
#define XCC_DEFAULT_Y 70
#define XCC_W 520
#define XCC_H 360

void xcc_init(void);
void xcc_open_window(void);
int xcc_is_active(void);
void xcc_draw(BootInfo* binfo);
void xcc_on_click(int x, int y);
void xcc_on_key(char key);
void xcc_set_position(int x, int y);
void xcc_get_position(int* x, int* y);
int xcc_contains_point(int x, int y);
int xcc_is_title_bar_hit(int x, int y);

#endif
