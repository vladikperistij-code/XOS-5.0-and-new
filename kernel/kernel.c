#include "drivers/GPU.h"
#include "drivers/IDT.h"
#include "drivers/Keyboard.h"
#include "drivers/Mouse.h"
#include "drivers/RAM.h"
#include "drivers/CPU.h"
#include "drivers/RTC.h"
#include "drivers/Timer.h"
#include "../xfs/xfs.h"
#include "kernel.h"
#include "../apps/explorer.h"
#include "../apps/xinfo.h"
#include "../apps/xgame.h"
#include "../apps/xcc.h"
#include "../apps/xbin.h"
#include "../apps/xguide.h"

static int desktop_needs_redraw = 1;
static int desktop_redraw_in_progress = 0;
static int ui_layer_changed = 0;
static int start_menu_open = 0;
static int last_mouse_btn = 0;
static unsigned int last_drag_redraw_tick = 0;

typedef enum {
    DRAG_NONE = 0,
    DRAG_EXPLORER,
    DRAG_XINFO,
    DRAG_XGAME,
    DRAG_XCC,
    DRAG_XBIN,
    DRAG_XGUIDE
} WindowDragTarget;

static WindowDragTarget drag_target = DRAG_NONE;
static int drag_offset_x = 0;
static int drag_offset_y = 0;

typedef void (*DesktopAppAction)(void);

typedef struct {
    const char* label;
    DesktopAppAction action;
    unsigned int x;
    unsigned int y;
    int visible;
} DesktopAppIcon;

#define DESKTOP_ICON_X 20
#define DESKTOP_ICON_Y 80
#define DESKTOP_ICON_W 80
#define DESKTOP_ICON_H 80
#define DESKTOP_ICON_GAP 16

#define START_MENU_W 150
#define START_MENU_ITEM_H 24
#define START_MENU_PAD 4
#define START_MENU_ITEMS 3

static void launch_explorer(void) {
    if (!explorer_is_active()) {
        explorer_open_window();
    }
}

static void launch_xinfo(void) {
    if (!xinfo_is_active()) {
        xinfo_toggle();
    }
}

static void launch_xgame(void) {
    xgame_open_window();
}

static void launch_xcc(void) {
    if (!xcc_is_active()) {
        xcc_open_window();
    }
}

static void launch_xguide(void) {
    if (!xguide_is_active()) {
        xguide_open_window();
    }
}

static DesktopAppIcon desktop_icons[] = {
    {"explorer.c", launch_explorer, 0, 0, 0},
    {"xinfo.c", launch_xinfo, 0, 0, 0},
    {"xgame.c", launch_xgame, 0, 0, 0},
    {"xcc.c", launch_xcc, 0, 0, 0},
    {"guide.txt", launch_xguide, 0, 0, 0}
};

static int desktop_icon_count(void) {
    return (int)(sizeof(desktop_icons) / sizeof(desktop_icons[0]));
}

static int start_button_y(BootInfo* binfo) {
    return (int)binfo->ScreenHeight - PANEL_BTN_MARGIN - START_BTN_H;
}

static int start_button_hit(BootInfo* binfo, int x, int y) {
    int by = start_button_y(binfo);
    return x >= START_BTN_X && x < START_BTN_X + START_BTN_W &&
           y >= by && y < by + START_BTN_H;
}

static int start_menu_x(void) {
    return START_BTN_X;
}

static int start_menu_h(void) {
    return START_MENU_ITEMS * START_MENU_ITEM_H + START_MENU_PAD * 2;
}

static int start_menu_y(BootInfo* binfo) {
    return (int)binfo->ScreenHeight - PANEL_H - start_menu_h() - START_MENU_PAD;
}

static int start_menu_contains(BootInfo* binfo, int x, int y) {
    int mx = start_menu_x();
    int my = start_menu_y(binfo);
    return x >= mx && x < mx + START_MENU_W &&
           y >= my && y < my + start_menu_h();
}

static int start_menu_shutdown_hit(BootInfo* binfo, int x, int y) {
    int mx = start_menu_x() + START_MENU_PAD;
    int my = start_menu_y(binfo) + START_MENU_PAD;
    int mw = START_MENU_W - START_MENU_PAD * 2;
    return x >= mx && x < mx + mw &&
           y >= my && y < my + START_MENU_ITEM_H;
}

static int start_menu_snake_hit(BootInfo* binfo, int x, int y) {
    int mx = start_menu_x() + START_MENU_PAD;
    int my = start_menu_y(binfo) + START_MENU_PAD + START_MENU_ITEM_H * 2;
    int mw = START_MENU_W - START_MENU_PAD * 2;
    return x >= mx && x < mx + mw &&
           y >= my && y < my + START_MENU_ITEM_H;
}

static int start_menu_restart_hit(BootInfo* binfo, int x, int y) {
    int mx = start_menu_x() + START_MENU_PAD;
    int my = start_menu_y(binfo) + START_MENU_PAD + START_MENU_ITEM_H;
    int mw = START_MENU_W - START_MENU_PAD * 2;
    return x >= mx && x < mx + mw &&
           y >= my && y < my + START_MENU_ITEM_H;
}

static void kernel_power_off(void) {
    __asm__ volatile ("cli");
    outw(0x604, 0x2000);
    outw(0xB004, 0x2000);
    outw(0x4004, 0x3400);
    cpu_halt();
}

static void kernel_restart(void) {
    __asm__ volatile ("cli");
    outb(0x64, 0xFE);
    while (1) cpu_halt();
}

static int clamp_int(int value, int min_value, int max_value) {
    if (value < min_value) return min_value;
    if (value > max_value) return max_value;
    return value;
}

static void start_window_drag(WindowDragTarget target, int mouse_x, int mouse_y, int win_x, int win_y) {
    drag_target = target;
    drag_offset_x = mouse_x - win_x;
    drag_offset_y = mouse_y - win_y;
    last_drag_redraw_tick = 0;
}

static void stop_window_drag(void) {
    drag_target = DRAG_NONE;
}

static int drag_redraw_allowed(void) {
    unsigned int tick = timer_get_ticks();
    if (tick == last_drag_redraw_tick) return 0;
    last_drag_redraw_tick = tick;
    return 1;
}

static int try_start_window_drag(int x, int y) {
    int win_x, win_y;

    if (explorer_is_active() && explorer_is_title_bar_hit(x, y)) {
        explorer_get_position(&win_x, &win_y);
        start_window_drag(DRAG_EXPLORER, x, y, win_x, win_y);
        return 1;
    }

    if (xinfo_is_active() && xinfo_is_title_bar_hit(x, y)) {
        xinfo_get_position(&win_x, &win_y);
        start_window_drag(DRAG_XINFO, x, y, win_x, win_y);
        return 1;
    }

    if (xgame_is_active() && xgame_is_title_bar_hit(x, y)) {
        xgame_get_position(&win_x, &win_y);
        start_window_drag(DRAG_XGAME, x, y, win_x, win_y);
        return 1;
    }

    if (xcc_is_active() && xcc_is_title_bar_hit(x, y)) {
        xcc_get_position(&win_x, &win_y);
        start_window_drag(DRAG_XCC, x, y, win_x, win_y);
        return 1;
    }

    if (xbin_is_active() && xbin_is_title_bar_hit(x, y)) {
        xbin_get_position(&win_x, &win_y);
        start_window_drag(DRAG_XBIN, x, y, win_x, win_y);
        return 1;
    }

    if (xguide_is_active() && xguide_is_title_bar_hit(x, y)) {
        xguide_get_position(&win_x, &win_y);
        start_window_drag(DRAG_XGUIDE, x, y, win_x, win_y);
        return 1;
    }

    return 0;
}

static void update_window_drag(BootInfo* binfo, int mouse_x, int mouse_y, int mouse_pressed) {
    if (!mouse_pressed) {
        stop_window_drag();
        return;
    }

    if (drag_target == DRAG_NONE) return;
    if (!drag_redraw_allowed()) return;

    int new_x = mouse_x - drag_offset_x;
    int new_y = mouse_y - drag_offset_y;
    int max_y = (int)binfo->ScreenHeight - PANEL_H;

    if (drag_target == DRAG_EXPLORER) {
        int max_x = (int)binfo->ScreenWidth - EXPLORER_W;
        int limit_y = max_y - EXPLORER_HEIGHT;
        int old_x, old_y;
        explorer_get_position(&old_x, &old_y);
        if (max_x < 0) max_x = 0;
        if (limit_y < 0) limit_y = 0;
        new_x = clamp_int(new_x, 0, max_x);
        new_y = clamp_int(new_y, 0, limit_y);
        if (new_x == old_x && new_y == old_y) return;
        explorer_set_position(new_x, new_y);
        kernel_trigger_desktop_redraw();
        return;
    }

    if (drag_target == DRAG_XINFO) {
        int max_x = (int)binfo->ScreenWidth - INFO_WINDOW_W;
        int limit_y = max_y - INFO_WINDOW_H;
        int old_x, old_y;
        xinfo_get_position(&old_x, &old_y);
        if (max_x < 0) max_x = 0;
        if (limit_y < 0) limit_y = 0;
        new_x = clamp_int(new_x, 0, max_x);
        new_y = clamp_int(new_y, 0, limit_y);
        if (new_x == old_x && new_y == old_y) return;
        xinfo_set_position(new_x, new_y);
        kernel_trigger_desktop_redraw();
        return;
    }

    if (drag_target == DRAG_XGAME) {
        int max_x = (int)binfo->ScreenWidth - XGAME_W;
        int limit_y = max_y - XGAME_H;
        int old_x, old_y;
        xgame_get_position(&old_x, &old_y);
        if (max_x < 0) max_x = 0;
        if (limit_y < 0) limit_y = 0;
        new_x = clamp_int(new_x, 0, max_x);
        new_y = clamp_int(new_y, 0, limit_y);
        if (new_x == old_x && new_y == old_y) return;
        xgame_set_position(new_x, new_y);
        kernel_trigger_desktop_redraw();
        return;
    }

    if (drag_target == DRAG_XCC) {
        int max_x = (int)binfo->ScreenWidth - XCC_W;
        int limit_y = max_y - XCC_H;
        int old_x, old_y;
        xcc_get_position(&old_x, &old_y);
        if (max_x < 0) max_x = 0;
        if (limit_y < 0) limit_y = 0;
        new_x = clamp_int(new_x, 0, max_x);
        new_y = clamp_int(new_y, 0, limit_y);
        if (new_x == old_x && new_y == old_y) return;
        xcc_set_position(new_x, new_y);
        kernel_trigger_desktop_redraw();
        return;
    }

    if (drag_target == DRAG_XBIN) {
        int max_x = (int)binfo->ScreenWidth - XBIN_W;
        int limit_y = max_y - XBIN_H;
        int old_x, old_y;
        xbin_get_position(&old_x, &old_y);
        if (max_x < 0) max_x = 0;
        if (limit_y < 0) limit_y = 0;
        new_x = clamp_int(new_x, 0, max_x);
        new_y = clamp_int(new_y, 0, limit_y);
        if (new_x == old_x && new_y == old_y) return;
        xbin_set_position(new_x, new_y);
        kernel_trigger_desktop_redraw();
        return;
    }

    if (drag_target == DRAG_XGUIDE) {
        int max_x = (int)binfo->ScreenWidth - XGUIDE_W;
        int limit_y = max_y - XGUIDE_WINDOW_H;
        int old_x, old_y;
        xguide_get_position(&old_x, &old_y);
        if (max_x < 0) max_x = 0;
        if (limit_y < 0) limit_y = 0;
        new_x = clamp_int(new_x, 0, max_x);
        new_y = clamp_int(new_y, 0, limit_y);
        if (new_x == old_x && new_y == old_y) return;
        xguide_set_position(new_x, new_y);
        kernel_trigger_desktop_redraw();
    }
}

// Окремі обгортки для задач (майбутні "потоки")
void task_clock(BootInfo* binfo) {
    static char last_time[9] = {0};
    const char* now = rtc_time_to_string();
    int changed = 0;

    for (int i = 0; i < 9; i++) {
        if (last_time[i] != now[i]) {
            changed = 1;
            break;
        }
    }

    if (!desktop_redraw_in_progress && !changed) return;

    fill_rect(binfo->ScreenWidth - 85, binfo->ScreenHeight - 30, 80, 20, 0x001A1A1A);
    draw_string_scaled(now, binfo->ScreenWidth - 80, binfo->ScreenHeight - 28, 0xFFFFFFFF, 1);
    if (!desktop_redraw_in_progress) ui_layer_changed = 1;

    if (changed) {
        for (int i = 0; i < 9; i++) last_time[i] = now[i];
    }
}

void task_explorer(BootInfo* binfo) {
    if (desktop_redraw_in_progress && explorer_is_active()) {
        explorer_draw(binfo);
    }
}

void task_xinfo(BootInfo* binfo) {
    if (desktop_redraw_in_progress && xinfo_is_active()) {
        xinfo_draw(binfo);
    }
}

void task_xgame(BootInfo* binfo) {
    xgame_tick();
    if (desktop_redraw_in_progress && xgame_is_active()) {
        xgame_draw(binfo);
    }
}

void task_xcc(BootInfo* binfo) {
    if (desktop_redraw_in_progress && xcc_is_active()) {
        xcc_draw(binfo);
    }
}

void task_xbin(BootInfo* binfo) {
    if (desktop_redraw_in_progress && xbin_is_active()) {
        xbin_draw(binfo);
    }
}

void task_xguide(BootInfo* binfo) {
    if (desktop_redraw_in_progress && xguide_is_active()) {
        xguide_draw(binfo);
    }
}

void kernel_trigger_desktop_redraw() {
    desktop_needs_redraw = 1;
}

static void draw_desktop_icons(void) {
    int count = desktop_icon_count();
    gpu_set_icon_layout(DESKTOP_ICON_X, DESKTOP_ICON_Y, DESKTOP_ICON_W, DESKTOP_ICON_H, DESKTOP_ICON_GAP, DESKTOP_ICON_GAP);
    for (int i = 0; i < count; i++) {
        desktop_icons[i].visible = gpu_draw_icon_auto(desktop_icons[i].label, &desktop_icons[i].x, &desktop_icons[i].y);
    }
}

static int desktop_click_icon(int x, int y) {
    int count = desktop_icon_count();
    for (int i = 0; i < count; i++) {
        if (!desktop_icons[i].visible) continue;
        if (x >= (int)desktop_icons[i].x && x < (int)(desktop_icons[i].x + DESKTOP_ICON_W) &&
            y >= (int)desktop_icons[i].y && y < (int)(desktop_icons[i].y + DESKTOP_ICON_H)) {
            desktop_icons[i].action();
            return 1;
        }
    }
    return 0;
}

static void draw_start_menu(BootInfo* binfo) {
    if (!start_menu_open) return;

    int mx = start_menu_x();
    int my = start_menu_y(binfo);
    int menu_h = start_menu_h();
    int item_x = mx + START_MENU_PAD;
    int item_y = my + START_MENU_PAD;
    int item2_y = item_y + START_MENU_ITEM_H;
    int item3_y = item2_y + START_MENU_ITEM_H;
    int item_w = START_MENU_W - START_MENU_PAD * 2;

    fill_rect(mx, my, START_MENU_W, menu_h, 0x001A1A1A);
    fill_rect(mx, my, START_MENU_W, 1, 0x00FFFFFF);
    fill_rect(mx, my + menu_h - 1, START_MENU_W, 1, 0x00FFFFFF);
    fill_rect(mx, my, 1, menu_h, 0x00FFFFFF);
    fill_rect(mx + START_MENU_W - 1, my, 1, menu_h, 0x00FFFFFF);

    fill_rect(item_x, item_y, item_w, START_MENU_ITEM_H, 0x00AA0000);
    draw_string_scaled("Shutdown", item_x + 10, item_y + 6, 0x00FFFFFF, 1);

    fill_rect(item_x, item2_y, item_w, START_MENU_ITEM_H, 0x00606000);
    draw_string_scaled("Restart", item_x + 10, item2_y + 6, 0x00FFFFFF, 1);

    fill_rect(item_x, item3_y, item_w, START_MENU_ITEM_H, 0x002E3A55);
    draw_string_scaled("Snake", item_x + 10, item3_y + 6, 0x00FFFFFF, 1);
}

void draw_desktop(BootInfo* binfo) {
    draw_ukraine_flag();
    draw_panel();
    draw_desktop_icons();
    draw_start_menu(binfo);
    draw_tryzub(binfo->ScreenWidth / 2, binfo->ScreenHeight / 6, 12, 0xFFFFFFFF);
}

void desktop_on_click(BootInfo* binfo, int x, int y) {
    if (start_button_hit(binfo, x, y)) {
        start_menu_open = !start_menu_open;
        kernel_trigger_desktop_redraw();
        return;
    }

    if (start_menu_open) {
        if (start_menu_shutdown_hit(binfo, x, y)) {
            kernel_power_off();
            return;
        }
        if (start_menu_restart_hit(binfo, x, y)) {
            kernel_restart();
            return;
        }
        if (start_menu_snake_hit(binfo, x, y)) {
            launch_xgame();
            start_menu_open = 0;
            kernel_trigger_desktop_redraw();
            return;
        }
        if (start_menu_contains(binfo, x, y)) {
            return;
        }
        start_menu_open = 0;
        kernel_trigger_desktop_redraw();
    }

    if (x >= 15 && x < 150 && y >= 35 && y < 75) {
        xinfo_toggle();
        return;
    }

    if (xinfo_is_active()) {
        xinfo_handle_click(x, y);
        if (xinfo_is_active() && xinfo_contains_point(x, y)) return;
    }

    if (explorer_is_active()) {
        explorer_on_click(x, y);
        if (explorer_contains_point(x, y)) {
            kernel_trigger_desktop_redraw();
            return;
        }
    }

    if (xgame_is_active()) {
        xgame_on_click(x, y);
        if (xgame_contains_point(x, y)) {
            kernel_trigger_desktop_redraw();
            return;
        }
    }

    if (xcc_is_active()) {
        xcc_on_click(x, y);
        if (xcc_contains_point(x, y)) {
            kernel_trigger_desktop_redraw();
            return;
        }
    }

    if (xbin_is_active()) {
        xbin_on_click(x, y);
        if (xbin_contains_point(x, y)) {
            kernel_trigger_desktop_redraw();
            return;
        }
    }

    if (xguide_is_active()) {
        xguide_on_click(x, y);
        if (xguide_contains_point(x, y)) {
            kernel_trigger_desktop_redraw();
            return;
        }
    }

    if (desktop_click_icon(x, y)) {
        return;
    }
}

__attribute__((section(".text.entry")))
void _start(BootInfo* binfo) {
    gpu_init(binfo);
    draw_desktop(binfo);

    cpu_init_scheduler();
    ram_init(binfo);
    xfs_init();
    xfs_load();
    explorer_init();
    xinfo_init();
    xgame_init();
    xcc_init();
    xbin_init();
    xguide_init();
    idt_init();
    keyboard_init();
    mouse_init(binfo);
    timer_init();

    outb(0x21, 0xF8); // Master: Timer + Keyboard + Slave Cascade
    outb(0xA1, 0xEF); // Slave: Mouse
    __asm__ volatile ("sti");

    // Реєструємо процеси в менеджері
    cpu_add_task(task_clock, "System Clock", PRIORITY_DRIVER);
    cpu_add_task(task_xinfo, "System Info", PRIORITY_APP);
    cpu_add_task(task_explorer, "File Explorer", PRIORITY_APP);
    cpu_add_task(task_xgame, "Snake", PRIORITY_APP);
    cpu_add_task(task_xcc, "XCC Compiler", PRIORITY_APP);
    cpu_add_task(task_xbin, "XBIN Runner", PRIORITY_APP);
    cpu_add_task(task_xguide, "XOS Guide", PRIORITY_APP);

    kernel_trigger_desktop_redraw();
    xfs_print_info();
    int last_mouse_x = mouse_get_x();
    int last_mouse_y = mouse_get_y();
    while (1) {
        int mouse_x = mouse_get_x();
        int mouse_y = mouse_get_y();
        int mouse_moved = (mouse_x != last_mouse_x || mouse_y != last_mouse_y);
        int redraw_this_frame = desktop_needs_redraw;

        if (!redraw_this_frame && mouse_moved) {
            mouse_restore_cursor();
        }

        if (redraw_this_frame) {
            desktop_redraw_in_progress = 1;
            draw_desktop(binfo);
            desktop_needs_redraw = 0;
        } else {
            desktop_redraw_in_progress = 0;
        }

        int current_btn = mouse_left_pressed();
        if (current_btn && !last_mouse_btn) {
            if (!try_start_window_drag(mouse_x, mouse_y)) {
                desktop_on_click(binfo, mouse_x, mouse_y);
            }
        }
        update_window_drag(binfo, mouse_x, mouse_y, current_btn);
        last_mouse_btn = current_btn;

        cpu_run_scheduler(binfo);

        int need_cursor_redraw = redraw_this_frame || mouse_moved || ui_layer_changed;
        if (need_cursor_redraw) {
            if (!redraw_this_frame && !mouse_moved) {
                mouse_restore_cursor();
            }
            mouse_draw_cursor();
            last_mouse_x = mouse_x;
            last_mouse_y = mouse_y;
            ui_layer_changed = 0;
        }

        desktop_redraw_in_progress = 0;
        __asm__ volatile ("hlt");
    }
}




