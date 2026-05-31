#include "xgame.h"
#include "../kernel/drivers/GPU.h"
#include "../kernel/drivers/RTC.h"
#include "../kernel/kernel.h"

#define GRID_W 20
#define GRID_H 14
#define CELL_SIZE 12
#define MAX_SNAKE (GRID_W * GRID_H)
#define BOARD_X_OFF 20
#define BOARD_Y_OFF 40
#define TICK_DIV 10

static int game_open = 0;
static int game_x = XGAME_DEFAULT_X;
static int game_y = XGAME_DEFAULT_Y;
static int snake_x[MAX_SNAKE];
static int snake_y[MAX_SNAKE];
static int snake_len = 0;
static int food_x = 0;
static int food_y = 0;
static int dir_x = 1;
static int dir_y = 0;
static int next_dir_x = 1;
static int next_dir_y = 0;
static int tick_counter = 0;
static int score = 0;
static int game_over = 0;
static unsigned int rng_state = 0x00C0FFEEu;

static unsigned int xgame_rand(void) {
    rng_state = rng_state * 1664525u + 1013904223u;
    return rng_state;
}

static void xgame_seed_rng(void) {
    int h, m, s;
    rtc_get_time(&h, &m, &s);
    rng_state ^= (unsigned int)((h << 16) ^ (m << 8) ^ s);
    rng_state ^= 0x9E3779B9u;
}

static void xgame_int_to_str(int value, char* out) {
    int i = 0;
    if (value == 0) {
        out[0] = '0';
        out[1] = '\0';
        return;
    }
    if (value < 0) {
        out[i++] = '-';
        value = -value;
    }
    char tmp[12];
    int t = 0;
    while (value > 0 && t < 11) {
        tmp[t++] = (char)('0' + (value % 10));
        value /= 10;
    }
    while (t > 0) out[i++] = tmp[--t];
    out[i] = '\0';
}

static int xgame_cell_occupied(int x, int y) {
    for (int i = 0; i < snake_len; i++) {
        if (snake_x[i] == x && snake_y[i] == y) return 1;
    }
    return 0;
}

static void xgame_spawn_food(void) {
    for (int i = 0; i < 256; i++) {
        int fx = (int)(xgame_rand() % GRID_W);
        int fy = (int)(xgame_rand() % GRID_H);
        if (!xgame_cell_occupied(fx, fy)) {
            food_x = fx;
            food_y = fy;
            return;
        }
    }
    food_x = -1;
    food_y = -1;
}

static void xgame_reset(void) {
    snake_len = 3;
    snake_x[0] = GRID_W / 2;
    snake_y[0] = GRID_H / 2;
    snake_x[1] = snake_x[0] - 1;
    snake_y[1] = snake_y[0];
    snake_x[2] = snake_x[1] - 1;
    snake_y[2] = snake_y[1];
    dir_x = 1;
    dir_y = 0;
    next_dir_x = 1;
    next_dir_y = 0;
    tick_counter = 0;
    score = 0;
    game_over = 0;
    xgame_spawn_food();
}

void xgame_init(void) {
    game_open = 0;
    game_x = XGAME_DEFAULT_X;
    game_y = XGAME_DEFAULT_Y;
    xgame_seed_rng();
    xgame_reset();
}

void xgame_open_window(void) {
    game_open = 1;
    xgame_reset();
    kernel_trigger_desktop_redraw();
}

int xgame_is_active(void) {
    return game_open;
}

void xgame_set_position(int x, int y) {
    game_x = x;
    game_y = y;
}

void xgame_get_position(int* x, int* y) {
    if (x) *x = game_x;
    if (y) *y = game_y;
}

int xgame_contains_point(int x, int y) {
    return x >= game_x && x < game_x + XGAME_W &&
           y >= game_y && y < game_y + XGAME_H;
}

int xgame_is_title_bar_hit(int x, int y) {
    if (!xgame_contains_point(x, y)) return 0;
    if (y >= game_y + 24) return 0;
    if (x >= game_x + XGAME_W - 25) return 0;
    return 1;
}

void xgame_tick(void) {
    if (!game_open || game_over) return;

    tick_counter++;
    if (tick_counter < TICK_DIV) return;
    tick_counter = 0;

    if (next_dir_x != -dir_x || next_dir_y != -dir_y) {
        dir_x = next_dir_x;
        dir_y = next_dir_y;
    }

    int nx = snake_x[0] + dir_x;
    int ny = snake_y[0] + dir_y;

    if (nx < 0 || ny < 0 || nx >= GRID_W || ny >= GRID_H) {
        game_over = 1;
        kernel_trigger_desktop_redraw();
        return;
    }

    for (int i = 0; i < snake_len; i++) {
        if (snake_x[i] == nx && snake_y[i] == ny) {
            game_over = 1;
            kernel_trigger_desktop_redraw();
            return;
        }
    }

    int grow = (nx == food_x && ny == food_y);
    int new_len = snake_len + ((grow && snake_len < MAX_SNAKE) ? 1 : 0);
    for (int i = new_len - 1; i > 0; i--) {
        snake_x[i] = snake_x[i - 1];
        snake_y[i] = snake_y[i - 1];
    }
    snake_x[0] = nx;
    snake_y[0] = ny;
    snake_len = new_len;

    if (grow) {
        score++;
        xgame_spawn_food();
    }

    kernel_trigger_desktop_redraw();
}

void xgame_draw(BootInfo* binfo) {
    (void)binfo;
    if (!game_open) return;

    gpu_draw_window(game_x, game_y, XGAME_W, XGAME_H, "Snake");

    int board_x = game_x + BOARD_X_OFF;
    int board_y = game_y + BOARD_Y_OFF;
    int board_w = GRID_W * CELL_SIZE;
    int board_h = GRID_H * CELL_SIZE;

    fill_rect(board_x - 2, board_y - 2, board_w + 4, board_h + 4, 0x00FFFFFF);
    fill_rect(board_x, board_y, board_w, board_h, 0x000D1A0D);

    for (int i = 0; i < snake_len; i++) {
        unsigned int color = (i == 0) ? 0x0000FF66 : 0x0000AA44;
        int px = board_x + snake_x[i] * CELL_SIZE + 1;
        int py = board_y + snake_y[i] * CELL_SIZE + 1;
        fill_rect(px, py, CELL_SIZE - 2, CELL_SIZE - 2, color);
    }

    if (food_x >= 0 && food_y >= 0) {
        int fx = board_x + food_x * CELL_SIZE + 2;
        int fy = board_y + food_y * CELL_SIZE + 2;
        fill_rect(fx, fy, CELL_SIZE - 4, CELL_SIZE - 4, 0x00FF3333);
    }

    draw_string_scaled("WASD: Move", game_x + 270, game_y + 48, 0x00FFFFFF, 1);
    draw_string_scaled("R: Restart", game_x + 270, game_y + 66, 0x00FFFFFF, 1);

    char score_text[24] = "Score: ";
    char score_value[12];
    xgame_int_to_str(score, score_value);
    int si = 7;
    int sj = 0;
    while (score_value[sj] && si < 23) score_text[si++] = score_value[sj++];
    score_text[si] = '\0';
    draw_string_scaled(score_text, game_x + 270, game_y + 96, 0x00FFD700, 1);

    if (game_over) {
        draw_string_scaled("GAME OVER", game_x + 268, game_y + 130, 0x00FF4444, 1);
        draw_string_scaled("Press R", game_x + 276, game_y + 148, 0x00FFFFFF, 1);
    }
}

void xgame_on_click(int x, int y) {
    if (!game_open) return;
    if (!xgame_contains_point(x, y)) return;

    if (x >= game_x + XGAME_W - 25 && x <= game_x + XGAME_W &&
        y >= game_y && y <= game_y + 24) {
        game_open = 0;
        kernel_trigger_desktop_redraw();
    }
}

void xgame_on_key(char key) {
    if (!game_open) return;

    if (key >= 'A' && key <= 'Z') key = (char)(key - 'A' + 'a');

    if (key == 'r') {
        xgame_reset();
        kernel_trigger_desktop_redraw();
        return;
    }

    if (game_over) return;

    if (key == 'w') {
        next_dir_x = 0;
        next_dir_y = -1;
    } else if (key == 's') {
        next_dir_x = 0;
        next_dir_y = 1;
    } else if (key == 'a') {
        next_dir_x = -1;
        next_dir_y = 0;
    } else if (key == 'd') {
        next_dir_x = 1;
        next_dir_y = 0;
    }
}
