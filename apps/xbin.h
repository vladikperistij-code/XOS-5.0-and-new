#ifndef XBIN_H_INCLUDED
#define XBIN_H_INCLUDED

#include "../boot/boot_info.h"

#define XBIN_DEFAULT_X 180
#define XBIN_DEFAULT_Y 130
#define XBIN_W 440
#define XBIN_H 300

void xbin_init(void);
int xbin_is_active(void);
int xbin_is_program(const char* program);
int xbin_run_file(const char* name, const char* program);
void xbin_draw(BootInfo* binfo);
void xbin_on_click(int x, int y);
void xbin_set_position(int x, int y);
void xbin_get_position(int* x, int* y);
int xbin_contains_point(int x, int y);
int xbin_is_title_bar_hit(int x, int y);

#endif
