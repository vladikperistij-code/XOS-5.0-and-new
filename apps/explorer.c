#include "explorer.h"
#include "xbin.h"
#include "../xfs/xfs.h"
#include "../kernel/drivers/GPU.h"

#include "../kernel/kernel.h"

static int explorer_x = EXPLORER_DEFAULT_X;
static int explorer_y = EXPLORER_DEFAULT_Y;

#define EXPLORER_X explorer_x
#define EXPLORER_Y explorer_y

#define LIST_X (EXPLORER_X + 10)
#define LIST_Y (EXPLORER_Y + 32)
#define LIST_W 180
#define LIST_H 180
#define ROW_H 22

#define NAME_X (EXPLORER_X + 210)
#define NAME_Y (EXPLORER_Y + 32)
#define NAME_W 200
#define NAME_H 20

#define CONTENT_X (EXPLORER_X + 210)
#define CONTENT_Y (EXPLORER_Y + 60)
#define CONTENT_W 200
#define CONTENT_H 120

#define BTN_X (EXPLORER_X + 210)
#define BTN_Y (EXPLORER_Y + 190)
#define BTN_W 62
#define BTN_H 22
#define BTN_GAP 7
#define BTN_X2 (BTN_X + BTN_W + BTN_GAP)
#define BTN_X3 (BTN_X + 2 * (BTN_W + BTN_GAP))
#define BTN_Y2 (BTN_Y + BTN_H + 10)

static int explorer_open = 0;
static int explorer_selected = -1;
static int explorer_current_dir = XFS_PARENT_ROOT;
static int explorer_input_mode = 0; // 0-none, 1-name, 2-content
static char explorer_filename[MAX_FILENAME];
static char explorer_content[MAX_FILE_SIZE];
static char explorer_status[64];

static int explorer_strlen(const char* s) {
    int len = 0;
    while (s[len]) len++;
    return len;
}

static void explorer_strncpy(char* dst, const char* src, int max) {
    int i = 0;
    while (i < max - 1 && src[i]) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

static void explorer_set_status(const char* msg) {
    explorer_strncpy(explorer_status, msg, sizeof(explorer_status));
}

static void explorer_int_to_str(int value, char* buf) {
    int i = 0;
    if (value == 0) {
        buf[i++] = '0';
    } else {
        char tmp[12];
        int j = 0;
        while (value > 0) {
            tmp[j++] = (value % 10) + '0';
            value /= 10;
        }
        while (j > 0) buf[i++] = tmp[--j];
    }
    buf[i] = '\0';
}

static void explorer_draw_button(int x, int y, const char* label) {
    fill_rect(x, y, BTN_W, BTN_H, 0x002E3A55);
    fill_rect(x, y, BTN_W, 1, 0x00FFFFFF);
    fill_rect(x, y + BTN_H - 1, BTN_W, 1, 0x00FFFFFF);
    fill_rect(x, y, 1, BTN_H, 0x00FFFFFF);
    fill_rect(x + BTN_W - 1, y, 1, BTN_H, 0x00FFFFFF);
    draw_string_scaled(label, x + 5, y + 5, 0x00FFFFFF, 1);
}

static void explorer_draw_text_box(int x, int y, int w, int h, int active) {
    fill_rect(x, y, w, h, 0x001A1A1A);
    unsigned int edge = active ? 0x00FFD700 : 0x00FFFFFF;
    fill_rect(x, y, w, 1, edge);
    fill_rect(x, y + h - 1, w, 1, edge);
    fill_rect(x, y, 1, h, edge);
    fill_rect(x + w - 1, y, 1, h, edge);
}

static void explorer_draw_wrapped_text(const char* text, int x, int y, int w, int h) {
    int max_cols = (w - 8) / 9;
    int max_lines = (h - 8) / 18;
    int line = 0;
    int col = 0;
    char linebuf[32];
    int idx = 0;

    for (int i = 0; text[i] && line < max_lines; i++) {
        char c = text[i];
        if (c == '\n' || col >= max_cols) {
            linebuf[col] = '\0';
            draw_string_scaled(linebuf, x + 4, y + 4 + line * 18, 0x00FFFFFF, 1);
            line++;
            col = 0;
            idx = 0;
            if (c == '\n') continue;
        }
        linebuf[idx++] = c;
        col++;
        if (col >= max_cols) {
            linebuf[col] = '\0';
            draw_string_scaled(linebuf, x + 4, y + 4 + line * 18, 0x00FFFFFF, 1);
            line++;
            col = 0;
            idx = 0;
        }
    }
    if (col > 0 && line < max_lines) {
        linebuf[col] = '\0';
        draw_string_scaled(linebuf, x + 4, y + 4 + line * 18, 0x00FFFFFF, 1);
    }
}

static int explorer_select_file_row(int row) {
    int row_index = 0;
    if (explorer_current_dir != XFS_PARENT_ROOT) {
        if (row == 0) return -2;
        row_index = 1;
    }
    for (int i = 0; i < MAX_FILES; i++) {
        if (filesystem[i].used && xfs_get_parent(i) == explorer_current_dir) {
            if (row_index == row) return i;
            row_index++;
        }
    }
    return -1;
}

void explorer_draw(BootInfo* binfo) {
    (void)binfo;
    gpu_draw_window(EXPLORER_X, EXPLORER_Y, EXPLORER_W, EXPLORER_HEIGHT, "Explorer");

    draw_string_scaled("Path:", LIST_X, LIST_Y - 18, 0x00FFFFFF, 1);
    if (explorer_current_dir == XFS_PARENT_ROOT) {
        draw_string_scaled("/", LIST_X + 45, LIST_Y - 18, 0x00FFD700, 1);
    } else {
        draw_string_scaled(filesystem[explorer_current_dir].name, LIST_X + 45, LIST_Y - 18, 0x00FFD700, 1);
    }
    draw_string_scaled("Name:", NAME_X, NAME_Y - 18, 0x00FFFFFF, 1);
    draw_string_scaled("Content:", CONTENT_X, CONTENT_Y - 18, 0x00FFFFFF, 1);
    draw_string_scaled("Status:", EXPLORER_X + 10, EXPLORER_Y + EXPLORER_HEIGHT - 30, 0x00FFFFFF, 1);

    explorer_draw_text_box(LIST_X, LIST_Y, LIST_W, LIST_H, 0);
    explorer_draw_text_box(NAME_X, NAME_Y, NAME_W, NAME_H, explorer_input_mode == 1);
    explorer_draw_text_box(CONTENT_X, CONTENT_Y, CONTENT_W, CONTENT_H, explorer_input_mode == 2);

    draw_string_scaled(explorer_filename, NAME_X + 4, NAME_Y + 4, 0x00FFFFFF, 1);
    explorer_draw_wrapped_text(explorer_content, CONTENT_X, CONTENT_Y, CONTENT_W, CONTENT_H);

    // Малюємо статус безпосередньо
    draw_string_scaled(explorer_status, EXPLORER_X + 75, EXPLORER_Y + EXPLORER_HEIGHT - 30, 0x00FFD700, 1);

    explorer_draw_button(BTN_X, BTN_Y, "New");
    explorer_draw_button(BTN_X2, BTN_Y, "Folder");
    explorer_draw_button(BTN_X3, BTN_Y, "Open");
    explorer_draw_button(BTN_X, BTN_Y2, "Save");
    explorer_draw_button(BTN_X2, BTN_Y2, "Back");
    explorer_draw_button(BTN_X3, BTN_Y2, "Delete");

    int row_index = 0;
    int y = LIST_Y + 4;
    if (explorer_current_dir != XFS_PARENT_ROOT) {
        draw_string_scaled("..", LIST_X + 4, y, 0x00FFD700, 1);
        draw_string_scaled("[UP]", LIST_X + LIST_W - 36, y, 0x00FFD700, 1);
        y += ROW_H;
        row_index++;
    }
    for (int i = 0; i < MAX_FILES; i++) {
        if (filesystem[i].used && xfs_get_parent(i) == explorer_current_dir) {
            unsigned int bg = (i == explorer_selected) ? 0x00575757 : 0x00000000;
            if (bg) fill_rect(LIST_X + 2, y - 2, LIST_W - 4, ROW_H, bg);
            draw_string_scaled(filesystem[i].name, LIST_X + 4, y, 0x00FFFFFF, 1);
            if (xfs_is_dir(i)) {
                draw_string_scaled("[DIR]", LIST_X + LIST_W - 44, y, 0x00FFD700, 1);
            } else {
                char sizebuf[16];
                explorer_int_to_str(filesystem[i].size, sizebuf);
                int sl = explorer_strlen(sizebuf);
                sizebuf[sl++] = ' ';
                sizebuf[sl++] = 'B';
                sizebuf[sl] = '\0';
                draw_string_scaled(sizebuf, LIST_X + LIST_W - 40, y, 0x00FFD700, 1);
            }
            y += ROW_H;
            row_index++;
        }
    }

    if ((explorer_current_dir == XFS_PARENT_ROOT && row_index == 0) ||
        (explorer_current_dir != XFS_PARENT_ROOT && row_index == 1)) {
        int empty_y = explorer_current_dir == XFS_PARENT_ROOT ? LIST_Y + 4 : LIST_Y + 4 + ROW_H;
        draw_string_scaled("(no files)", LIST_X + 4, empty_y, 0x00808080, 1);
    }
}

void explorer_init() {
    explorer_open = 0;
    explorer_x = EXPLORER_DEFAULT_X;
    explorer_y = EXPLORER_DEFAULT_Y;
    explorer_selected = -1;
    explorer_current_dir = XFS_PARENT_ROOT;
    explorer_input_mode = 0;
    explorer_filename[0] = '\0';
    explorer_content[0] = '\0';
    explorer_status[0] = '\0';
}

void explorer_open_window() {
    explorer_open = 1;
    explorer_selected = -1;
    explorer_current_dir = XFS_PARENT_ROOT;
    explorer_input_mode = 0;
    kernel_trigger_desktop_redraw();
    explorer_set_status("Explorer opened");
    // explorer_draw буде викликано в циклі ядра
}

int explorer_is_active() {
    return explorer_open;
}

void explorer_set_position(int x, int y) {
    explorer_x = x;
    explorer_y = y;
}

void explorer_get_position(int* x, int* y) {
    if (x) *x = explorer_x;
    if (y) *y = explorer_y;
}

int explorer_contains_point(int x, int y) {
    return x >= EXPLORER_X && x < EXPLORER_X + EXPLORER_W &&
           y >= EXPLORER_Y && y < EXPLORER_Y + EXPLORER_HEIGHT;
}

int explorer_is_title_bar_hit(int x, int y) {
    if (!explorer_contains_point(x, y)) return 0;
    if (y >= EXPLORER_Y + 24) return 0;
    if (x >= EXPLORER_X + EXPLORER_W - 25) return 0;
    return 1;
}

static void explorer_select_file(int index) {
    if (index < 0 || index >= MAX_FILES) return;
    explorer_selected = index;
    explorer_strncpy(explorer_filename, filesystem[index].name, MAX_FILENAME);
    if (xfs_is_dir(index)) {
        explorer_content[0] = '\0';
        explorer_input_mode = 1;
        explorer_set_status("Selected folder");
    } else {
        explorer_strncpy(explorer_content, filesystem[index].data, MAX_FILE_SIZE);
        explorer_input_mode = 2;
        explorer_set_status("Selected file");
    }
}

static void explorer_save_current() {
    int idx = xfs_find_in(explorer_filename, explorer_current_dir);
    if (explorer_filename[0] == '\0') {
        explorer_set_status("Filename required");
        return;
    }
    if (idx >= 0 && xfs_is_dir(idx)) {
        explorer_set_status("Cannot save folder");
        return;
    }
    if (idx < 0) {
        idx = xfs_create_in(explorer_filename, explorer_current_dir);
        if (idx < 0) {
            explorer_set_status("Disk full");
            return;
        }
    }
    xfs_write_in(explorer_filename, explorer_current_dir, explorer_content);
    xfs_sync();
    explorer_selected = idx;
    explorer_set_status("Saved file");
}

static void explorer_create_folder() {
    int idx;
    if (explorer_filename[0] == '\0') {
        explorer_set_status("Folder name required");
        explorer_input_mode = 1;
        return;
    }
    if (xfs_find_in(explorer_filename, explorer_current_dir) >= 0) {
        explorer_set_status("Name already exists");
        return;
    }
    idx = xfs_mkdir_in(explorer_filename, explorer_current_dir);
    if (idx < 0) {
        explorer_set_status("Disk full");
        return;
    }
    xfs_sync();
    explorer_selected = idx;
    explorer_content[0] = '\0';
    explorer_input_mode = 1;
    explorer_set_status("Created folder");
}

static void explorer_open_selected() {
    if (explorer_selected < 0) {
        explorer_set_status("No item selected");
        return;
    }
    if (xfs_is_dir(explorer_selected)) {
        explorer_current_dir = explorer_selected;
        explorer_selected = -1;
        explorer_filename[0] = '\0';
        explorer_content[0] = '\0';
        explorer_input_mode = 0;
        explorer_set_status("Opened folder");
    } else {
        if (xbin_run_file(filesystem[explorer_selected].name, filesystem[explorer_selected].data)) {
            explorer_set_status("Running binary");
        } else {
            explorer_select_file(explorer_selected);
            explorer_set_status("Opened file");
        }
    }
}

static void explorer_go_back() {
    if (explorer_current_dir == XFS_PARENT_ROOT) {
        explorer_set_status("Already at root");
        return;
    }
    explorer_current_dir = xfs_get_parent(explorer_current_dir);
    explorer_selected = -1;
    explorer_filename[0] = '\0';
    explorer_content[0] = '\0';
    explorer_input_mode = 0;
    explorer_set_status("Back");
}

static void explorer_new_file() {
    explorer_selected = -1;
    explorer_filename[0] = '\0';
    explorer_content[0] = '\0';
    explorer_input_mode = 1;
    explorer_set_status("New file");
}

void explorer_on_click(int x, int y) {
    if (!explorer_open) return;

    // Перевірка чи клік у межах вікна провідника
    if (!explorer_contains_point(x, y)) {
        return;
    }

    // Логіка закриття вікна
    if (x >= EXPLORER_X + EXPLORER_W - 25 && x <= EXPLORER_X + EXPLORER_W &&
        y >= EXPLORER_Y && y <= EXPLORER_Y + 24) {
        explorer_open = 0;
        kernel_trigger_desktop_redraw();
        return;
    }

    if (x >= LIST_X && x < LIST_X + LIST_W && y >= LIST_Y && y < LIST_Y + LIST_H) {
        int row = (y - LIST_Y) / ROW_H;
        int index = explorer_select_file_row(row);
        if (index == -2) {
            explorer_go_back();
            return;
        }
        if (index >= 0) {
            explorer_select_file(index);
            return;
        }
    }

    if (x >= NAME_X && x < NAME_X + NAME_W && y >= NAME_Y && y < NAME_Y + NAME_H) {
        explorer_input_mode = 1;
        explorer_set_status("Filename editing");
        return;
    }

    if (x >= CONTENT_X && x < CONTENT_X + CONTENT_W && y >= CONTENT_Y && y < CONTENT_Y + CONTENT_H) {
        explorer_input_mode = 2;
        explorer_set_status("Content editing");
        return;
    }

    if (x >= BTN_X && x < BTN_X + BTN_W && y >= BTN_Y && y < BTN_Y + BTN_H) {
        explorer_new_file();
        return;
    }

    if (x >= BTN_X2 && x < BTN_X2 + BTN_W && y >= BTN_Y && y < BTN_Y + BTN_H) {
        explorer_create_folder();
        return;
    }

    if (x >= BTN_X3 && x < BTN_X3 + BTN_W && y >= BTN_Y && y < BTN_Y + BTN_H) {
        explorer_open_selected();
        return;
    }

    if (x >= BTN_X && x < BTN_X + BTN_W && y >= BTN_Y2 && y < BTN_Y2 + BTN_H) {
        explorer_save_current();
        return;
    }

    if (x >= BTN_X2 && x < BTN_X2 + BTN_W && y >= BTN_Y2 && y < BTN_Y2 + BTN_H) {
        explorer_go_back();
        return;
    }

    if (x >= BTN_X3 && x < BTN_X3 + BTN_W && y >= BTN_Y2 && y < BTN_Y2 + BTN_H) {
        if (explorer_selected >= 0) {
            if (xfs_remove_index(explorer_selected) == 0) {
                explorer_selected = -1;
                explorer_filename[0] = '\0';
                explorer_content[0] = '\0';
                explorer_input_mode = 0;
                explorer_set_status("Deleted item");
            } else {
                explorer_set_status("Folder not empty");
            }
        } else {
            explorer_set_status("No file selected");
        }
        return;
    }
}

void explorer_on_key(char key) {
    if (!explorer_open || explorer_input_mode == 0) return;

    char* target = explorer_input_mode == 1 ? explorer_filename : explorer_content;
    int len = explorer_strlen(target);
    if (key == 8) {
        if (len > 0) target[len - 1] = '\0';
    } else if (key >= 32 && key < 127) {
        int max = (explorer_input_mode == 1) ? MAX_FILENAME : MAX_FILE_SIZE;
        if (len < max - 1) {
            target[len] = key;
            target[len + 1] = '\0';
        }
    }
}


