#ifndef XGAME_H_INCLUDED
#define XGAME_H_INCLUDED

#include "../boot/boot_info.h"

#define XGAME_DEFAULT_X 260
#define XGAME_DEFAULT_Y 120
#define XGAME_W 360
#define XGAME_H 280

void xgame_init(void);
void xgame_open_window(void);
int xgame_is_active(void);
void xgame_tick(void);
void xgame_draw(BootInfo* binfo);
void xgame_on_click(int x, int y);
void xgame_on_key(char key);
void xgame_set_position(int x, int y);
void xgame_get_position(int* x, int* y);
int xgame_contains_point(int x, int y);
int xgame_is_title_bar_hit(int x, int y);

#endif
