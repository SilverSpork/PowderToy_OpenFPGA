#include "pt_hw.h"
#include "elements.h"

#ifndef HOST_SIM
// Tiny RV32I software arithmetic helpers (for -march=rv32i -nostdlib)
uint32_t __udivsi3(uint32_t n, uint32_t d) {
    uint32_t q = 0, r = 0;
    if (d == 0) return 0;
    for (int i = 31; i >= 0; i--) {
        r = (r << 1) | ((n >> i) & 1u);
        if (r >= d) { r -= d; q |= (1u << i); }
    }
    return q;
}
uint32_t __umodsi3(uint32_t n, uint32_t d) {
    uint32_t r = 0;
    if (d == 0) return 0;
    for (int i = 31; i >= 0; i--) {
        r = (r << 1) | ((n >> i) & 1u);
        if (r >= d) r -= d;
    }
    return r;
}
int32_t __divsi3(int32_t a, int32_t b) {
    int neg = ((a < 0) ^ (b < 0));
    uint32_t ua = (a < 0) ? (uint32_t)(-a) : (uint32_t)a;
    uint32_t ub = (b < 0) ? (uint32_t)(-b) : (uint32_t)b;
    uint32_t q = __udivsi3(ua, ub);
    return neg ? -(int32_t)q : (int32_t)q;
}
int32_t __modsi3(int32_t a, int32_t b) {
    int neg = (a < 0);
    uint32_t ua = (a < 0) ? (uint32_t)(-a) : (uint32_t)a;
    uint32_t ub = (b < 0) ? (uint32_t)(-b) : (uint32_t)b;
    uint32_t r = __umodsi3(ua, ub);
    return neg ? -(int32_t)r : (int32_t)r;
}
uint32_t __mulsi3(uint32_t a, uint32_t b) {
    uint32_t r = 0;
    while (b) { if (b & 1u) r += a; a <<= 1; b >>= 1; }
    return r;
}
#endif

// ============================================================================
// Freestanding minimal string / integer helpers
// ============================================================================
static int s_len(const char *s) {
    int n = 0;
    while (s[n]) n++;
    return n;
}

static char to_lower(char c) {
    return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
}

static char to_upper(char c) {
    return (c >= 'a' && c <= 'z') ? (char)(c - 32) : c;
}

static int s_icmp(const char *a, const char *b) {
    while (*a && *b) {
        char ca = to_lower(*a++), cb = to_lower(*b++);
        if (ca != cb) return (int)ca - (int)cb;
    }
    return (int)to_lower(*a) - (int)to_lower(*b);
}

static void s_copy(char *dst, const char *src, int maxn) {
    int i = 0;
    while (i < maxn - 1 && src[i]) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

static int s_atoi(const char *s, int *ok) {
    int neg = 0, val = 0, any = 0;
    while (*s == ' ') s++;
    if (*s == '-') { neg = 1; s++; }
    else if (*s == '+') { s++; }
    while (*s >= '0' && *s <= '9') {
        val = (val << 3) + (val << 1) + (*s - '0');
        any = 1;
        s++;
    }
    if (ok) *ok = any;
    return neg ? -val : val;
}

static int parse_hex24(const char *s, uint32_t *out) {
    if (*s == '#') s++;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) s += 2;
    uint32_t v = 0;
    int digits = 0;
    while (*s) {
        char c = *s++;
        uint32_t d;
        if (c >= '0' && c <= '9') d = (uint32_t)(c - '0');
        else if (c >= 'a' && c <= 'f') d = (uint32_t)(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') d = (uint32_t)(c - 'A' + 10);
        else return 0;
        v = (v << 4) | d;
        digits++;
    }
    if (digits != 6) return 0;
    *out = v & 0xFFFFFFu;
    return 1;
}

static void hex24_to_str(uint32_t rgb, char *buf) {
    static const char HEX[] = "0123456789ABCDEF";
    buf[0] = '#';
    for (int i = 0; i < 6; i++) buf[1 + i] = HEX[(rgb >> ((5 - i) * 4)) & 0xFu];
    buf[7] = '\0';
}

static void int_to_str(int v, char *buf) {
    char tmp[12];
    int n = 0, p = 0;
    if (v < 0) { buf[p++] = '-'; v = -v; }
    if (v == 0) { buf[p++] = '0'; buf[p] = '\0'; return; }
    while (v > 0) {
        int q = 0, r = v;
        while (r >= 1000) { r -= 1000; q += 100; }
        while (r >= 100)  { r -= 100;  q += 10;  }
        while (r >= 10)   { r -= 10;   q += 1;   }
        tmp[n++] = (char)('0' + r);
        v = q;
    }
    while (n > 0) buf[p++] = tmp[--n];
    buf[p] = '\0';
}

static int imul(int a, int b) {
    int neg = 0, res = 0;
    if (a < 0) { a = -a; neg = !neg; }
    if (b < 0) { b = -b; neg = !neg; }
    while (b) {
        if (b & 1) res += a;
        a <<= 1;
        b >>= 1;
    }
    return neg ? -res : res;
}

// ============================================================================
// Element Lookup Helpers
// ============================================================================
static const ElemInfo *elem_info_by_id(int id) {
    for (int i = 0; i < ELEM_DB_COUNT; i++) {
        if (ELEM_DB[i].id == id) return &ELEM_DB[i];
    }
    return &ELEM_DB[0];
}

static int elem_id_by_name(const char *name) {
    if (s_icmp(name, "empty") == 0 || s_icmp(name, "air") == 0 || s_icmp(name, "0") == 0)
        return PT_NONE;
    if (s_icmp(name, "stone") == 0) return PT_STNE;
    if (s_icmp(name, "glass") == 0) return PT_GLAS;
    if (s_icmp(name, "metal") == 0) return PT_METL;
    if (s_icmp(name, "water") == 0) return PT_WATR;
    if (s_icmp(name, "steam") == 0) return PT_WTRV;
    if (s_icmp(name, "smoke") == 0) return PT_SMKE;
    if (s_icmp(name, "plant") == 0) return PT_PLNT;
    if (s_icmp(name, "spark") == 0) return PT_SPRK;
    if (s_icmp(name, "clone") == 0) return PT_CLNE;
    if (s_icmp(name, "wall")  == 0) return PT_WALL;

    for (int i = 0; i < ELEM_DB_COUNT; i++) {
        if (ELEM_DB[i].id < PT_NUM && s_icmp(ELEM_DB[i].name, name) == 0)
            return ELEM_DB[i].id;
    }
    return -1;
}

// ============================================================================
// Overlay Drawing Primitives (50 x 30 hardware tilemap; rows 0..27 = sim, 28..29 = HUD)
// ============================================================================
static void ovl_clear_all(void) {
    for (int r = 0; r < OVL_ROWS; r++)
        for (int c = 0; c < OVL_COLS; c++)
            hw_set_ovl(c, r, 0);
}

static void ovl_clear_sim_area(void) {
    for (int r = 0; r < 28; r++)
        for (int c = 0; c < OVL_COLS; c++)
            hw_set_ovl(c, r, 0);
}

static void ovl_fill_rect(int c0, int r0, int w, int h, uint8_t fg, uint8_t bg, uint8_t solid) {
    uint16_t v = ovl_entry(' ', fg, bg, solid);
    for (int r = r0; r < r0 + h; r++)
        for (int c = c0; c < c0 + w; c++)
            hw_set_ovl(c, r, v);
}

static void ovl_puts(int col, int row, const char *s, uint8_t fg, uint8_t bg, uint8_t solid) {
    while (*s && col < OVL_COLS) {
        hw_set_ovl(col++, row, ovl_entry((uint8_t)*s++, fg, bg, solid));
    }
}

static void ovl_put_int(int col, int row, int v, uint8_t fg, uint8_t bg, uint8_t solid) {
    char buf[16];
    int_to_str(v, buf);
    ovl_puts(col, row, buf, fg, bg, solid);
}

// ============================================================================
// Canvas Color Presets & Interactive 24-Swatch Color Wheel
// ============================================================================
static const uint32_t BG_PRESETS[5] = {
    0x000000u, // 0: Black
    0x161E2Eu, // 1: Dark Slate
    0x0B2452u, // 2: Blue
    0x66B2FFu, // 3: Light Blue
    0xF2F4F8u  // 4: White
};
static const char *BG_PRESET_NAMES[5] = {
    "BLACK", "SLATE", "BLUE ", "LBLUE", "WHITE"
};
static const uint8_t BG_PRESET_COLS[5] = {
    COL_GRAY, COL_CYAN, COL_BLUE, COL_CYAN, COL_PUREW
};

static const uint32_t WHEEL_RGB[3][8] = {
    // Deep / Dark ring
    { 0x3A0A0Au, 0x3A1E08u, 0x363208u, 0x0A3012u, 0x082E38u, 0x0A1A48u, 0x260E4Cu, 0x3A0A2Cu },
    // Vivid / Mid ring
    { 0x8C1818u, 0x9C4A10u, 0x8E8214u, 0x167A2Cu, 0x147A94u, 0x1842A8u, 0x5A24B0u, 0xA81878u },
    // Pastel / Light ring
    { 0xE89090u, 0xF0B880u, 0xEAE494u, 0x94E0A2u, 0x8CE0EEu, 0x8EB8F8u, 0xB898F8u, 0xF498D8u }
};
// Distinct UI colors: IND uses dedicated COL_INDIGO (purple), MAG uses COL_MAGENTA (pink)!
static const uint8_t WHEEL_UI_COL[8] = {
    COL_RED, COL_ORANGE, COL_YELLOW, COL_GREEN, COL_CYAN, COL_BLUE, COL_INDIGO, COL_MAGENTA
};
static const char *WHEEL_HUE_NAMES[8] = {
    "RED", "ORG", "YEL", "GRN", "CYN", "BLU", "IND", "MAG"
};

// ============================================================================
// Global App State
// ============================================================================
typedef enum {
    UI_PLAY = 0,
    UI_ELEM_MENU = 1,
    UI_CONSOLE = 2,
    UI_COLOR_PICKER = 3
} UiMode;

static UiMode   g_mode          = UI_PLAY;
static int      g_cx            = 100;
static int      g_cy            = 84;
static int      g_prev_cx       = 100;
static int      g_prev_cy       = 84;
static int      g_dpad_hold     = 0;

static uint8_t  g_elem_pri      = PT_SAND;  // A button
static uint8_t  g_elem_sec      = PT_NONE;  // B button (eraser)
static uint8_t  g_elem_tri      = PT_FIRE;  // Y button

static int      g_brush_r       = 4;
static int      g_brush_shape   = 0;        // 0=circle, 1=square, 2=1px
static int      g_paused        = 0;
static int      g_air_en        = 1;
static int      g_heat_en       = 1;
static int      g_amb_heat      = 0;
static int      g_newt_grav     = 0;
static int      g_draw_deco     = 1;
static int      g_draw_grav     = 0;
static int      g_sand_fx       = 1;
static int      g_grav          = GRAV_DOWN;
static int      g_view          = VIEW_FIRE;
static uint32_t g_canvas_rgb    = 0x000000u;

// Dynamic Favorites category (Category 0 — A+X in Element Menu toggles!)
#define MAX_FAVS 16
static uint8_t  g_fav_items[MAX_FAVS] = { PT_SAND, PT_WATR, PT_FIRE, PT_C4 };
static int      g_fav_count           = 4;

static int      g_menu_cat            = 9;  // Start on POWDR (SAND)
static int      g_menu_idx            = 1;
static int      g_menu_on_tabs        = 0;
static int      g_menu_tab_win        = 6;
static int      g_menu_combo_guard    = 0;  // Prevents A+X favorite toggle from closing menu
static int      g_menu_ignore_x_rel   = 0;  // Ignores release of X that opened menu
static const char *g_menu_toast       = 0;
static int      g_menu_toast_timer    = 0;

static int      g_cp_row              = 0;
static int      g_cp_col              = 0;

static uint32_t g_prev_pad            = 0;
static uint32_t g_repeat_cnt          = 0;
static uint32_t g_ui_dirty            = 1;

// Stickman (STKM, STK2, and up to 4 AI Fighters FIGH)
#define MAX_STICKMEN 6
typedef struct {
    uint8_t active;
    uint8_t type;       // PT_STKM, PT_STK2, or PT_FIGH
    int     x;          // feet-center X (1..SIM_W-2)
    int     y;          // feet Y (6..SIM_H-2)
    int     vy;         // fixed-point vertical velocity (1/4 px per frame)
    int8_t  facing;     // -1 or +1
    uint8_t walk_phase;
    uint8_t elem;       // absorbed element to shoot!
    uint8_t shoot_cd;
    uint8_t ai_timer;
} Stickman;

static Stickman g_stickmen[MAX_STICKMEN];
static int      g_stkm_ctrl        = 0; // 0 = Cursor, 1 = STKM, 2 = STK2
static int      g_stkm_hover_id    = 0; // 1 = hovering STKM, 2 = hovering STK2
static int      g_stkm_hover_ticks = 0; // 120 frames = 2.0 seconds @ 60 FPS!

// Console / Terminal State (50x30 layout)
#define CON_LINES   10
#define CON_MAXLEN  46
#define CON_HIST    8

static char    g_con_log[CON_LINES][CON_MAXLEN];
static uint8_t g_con_col[CON_LINES];
static int     g_con_count = 0;
static char    g_con_in[CON_MAXLEN];
static int     g_con_in_len = 0;
static char    g_con_hist[CON_HIST][CON_MAXLEN];
static int     g_con_hist_cnt = 0;
static int     g_con_hist_pos = -1;

// D-pad OSK State
static int g_osk_row   = 2;
static int g_osk_col   = 0;
static int g_osk_shift = 0;

// ============================================================================
// Dynamic Category Accessors (handles Category 0 = Favorites seamlessly!)
// ============================================================================
static int cat_get_count(int cat) {
    if (cat == CAT_FAV) return g_fav_count;
    return CATEGORIES[cat].count;
}

static uint8_t cat_get_item(int cat, int idx) {
    if (cat == CAT_FAV) return (idx >= 0 && idx < g_fav_count) ? g_fav_items[idx] : PT_NONE;
    return CATEGORIES[cat].items[idx];
}

static int is_favorite(uint8_t id) {
    for (int i = 0; i < g_fav_count; i++)
        if (g_fav_items[i] == id) return 1;
    return 0;
}

static void sync_save_metadata_cfg(void);

static int toggle_favorite(uint8_t id) {
    if (id == TOOL_BGCOL) return 0;
    for (int i = 0; i < g_fav_count; i++) {
        if (g_fav_items[i] == id) {
            for (int j = i + 1; j < g_fav_count; j++) g_fav_items[j - 1] = g_fav_items[j];
            g_fav_count--;
            sync_save_metadata_cfg();
            return -1; // removed
        }
    }
    if (g_fav_count < MAX_FAVS) {
        g_fav_items[g_fav_count++] = id;
        sync_save_metadata_cfg();
        return 1; // added
    }
    return 0; // full
}

// ============================================================================
// Save Metadata Persistence (in cell_ram x=200..255 padding!)
//   - Row 0..167, x=200..228 : 200 1-particle walls packed 7 x 4-bit per 30-bit word!
//   - Row 0, x=250 : Canvas RGB (magic 0x2A)
//   - Row 0, x=251 : Flags & View (magic 0x2B)
//   - Row 0, x=252..255 : Favorites list (magic 0x2C + count + up to 16 IDs packed!)
// ============================================================================
#define META_MAGIC_BG   0x2Au
#define META_MAGIC_CFG  0x2Bu
#define META_MAGIC_FAV  0x2Cu

static void sync_save_metadata_cfg(void) {
    uint32_t w_bg  = ((uint32_t)META_MAGIC_BG << 24) | (g_canvas_rgb & 0xFFFFFFu);
    uint32_t flags = ((uint32_t)(g_air_en    & 1) << 0)
                   | ((uint32_t)(g_heat_en   & 1) << 1)
                   | ((uint32_t)(g_amb_heat  & 1) << 2)
                   | ((uint32_t)(g_newt_grav & 1) << 3)
                   | ((uint32_t)(g_draw_deco & 1) << 4)
                   | ((uint32_t)(g_draw_grav & 1) << 5)
                   | ((uint32_t)(g_sand_fx   & 1) << 6)
                   | ((uint32_t)(g_view      & 7) << 7)
                   | ((uint32_t)(g_grav      & 3) << 10);
    uint32_t w_cfg = ((uint32_t)META_MAGIC_CFG << 24) | flags;
    hw_set_cell_raw(250, 0, w_bg);
    hw_set_cell_raw(251, 0, w_cfg);

    // Pack Favorites count + up to 16 8-bit IDs into row 1, x=250..255 (3 IDs per 30-bit word!)
    hw_set_cell_raw(250, 1, ((uint32_t)META_MAGIC_FAV << 24) | (uint32_t)(g_fav_count & 0x1Fu));
    for (int g = 0; g < 6; g++) {
        uint32_t v0 = (g * 3 + 0 < g_fav_count) ? g_fav_items[g * 3 + 0] : 0u;
        uint32_t v1 = (g * 3 + 1 < g_fav_count) ? g_fav_items[g * 3 + 1] : 0u;
        uint32_t v2 = (g * 3 + 2 < g_fav_count) ? g_fav_items[g * 3 + 2] : 0u;
        hw_set_cell_raw(251 + g, 1, (v0 & 0xFFu) | ((v1 & 0xFFu) << 8) | ((v2 & 0xFFu) << 16));
    }
}

static void set_wall_synced(int x, int y, uint8_t wt) {
    if ((unsigned)x >= SIM_W || (unsigned)y >= SIM_H) return;
    hw_set_wall(x, y, wt);
    // Pack 7 x 4-bit walls per 30-bit padding word at cell_ram[y][200 + x/7]
    int grp = 0, rem = x;
    while (rem >= 7) { rem -= 7; grp++; }
    int shift = rem << 2;
    uint32_t w = hw_get_cell_raw(200 + grp, y);
    w = (w & ~(0xFu << shift)) | ((uint32_t)(wt & 0xFu) << shift);
    hw_set_cell_raw(200 + grp, y, w);
}

static void clear_all_walls(void) {
    for (int y = 0; y < SIM_H; y++) {
        for (int x = 0; x < SIM_W; x++) hw_set_wall(x, y, WL_NONE);
        for (int g = 0; g < 29; g++)    hw_set_cell_raw(200 + g, y, 0);
    }
}

static void set_canvas_rgb(uint32_t rgb) {
    g_canvas_rgb = rgb & 0xFFFFFFu;
    hw_write_canvas_rgb(g_canvas_rgb);
    sync_save_metadata_cfg();
}

static void sync_hw_ctrl(void) {
    uint32_t v = ((uint32_t)(g_paused      & 1) << 0)
               | ((uint32_t)(g_air_en      & 1) << 1)
               | ((uint32_t)(g_heat_en     & 1) << 2)
               | ((uint32_t)(g_grav        & 3) << 3)
               | ((uint32_t)(g_view        & 7) << 5)
               | ((uint32_t)((g_mode == UI_PLAY && g_stkm_ctrl == 0) ? 1 : 0) << 8)
               | ((uint32_t)(g_brush_shape & 3) << 9)
               | ((uint32_t)(g_brush_r    & 31) << 11)
               | ((uint32_t)(g_amb_heat    & 1) << 16)
               | ((uint32_t)(g_newt_grav   & 1) << 17)
               | ((uint32_t)(g_draw_deco   & 1) << 18)
               | ((uint32_t)(g_draw_grav   & 1) << 19)
               | ((uint32_t)(g_sand_fx     & 1) << 20);
    hw_write_ctrl(v);
    hw_write_cursor((uint8_t)g_cx, (uint8_t)g_cy);
    sync_save_metadata_cfg();
}

static void restore_save_metadata(void) {
    uint32_t w_bg = hw_get_cell_raw(250, 0);
    if (((w_bg >> 24) & 0x3Fu) == META_MAGIC_BG) {
        g_canvas_rgb = w_bg & 0xFFFFFFu;
        hw_write_canvas_rgb(g_canvas_rgb);
    }
    uint32_t w_cfg = hw_get_cell_raw(251, 0);
    if (((w_cfg >> 24) & 0x3Fu) == META_MAGIC_CFG) {
        g_air_en    = (int)((w_cfg >> 0) & 1u);
        g_heat_en   = (int)((w_cfg >> 1) & 1u);
        g_amb_heat  = (int)((w_cfg >> 2) & 1u);
        g_newt_grav = (int)((w_cfg >> 3) & 1u);
        g_draw_deco = (int)((w_cfg >> 4) & 1u);
        g_draw_grav = (int)((w_cfg >> 5) & 1u);
        g_sand_fx   = (int)((w_cfg >> 6) & 1u);
        g_view      = (int)((w_cfg >> 7) & 7u);
        g_grav      = (int)((w_cfg >> 10) & 3u);
    }
    uint32_t w_fav = hw_get_cell_raw(250, 1);
    if (((w_fav >> 24) & 0x3Fu) == META_MAGIC_FAV) {
        int cnt = (int)(w_fav & 0x1Fu);
        if (cnt > MAX_FAVS) cnt = MAX_FAVS;
        g_fav_count = cnt;
        for (int g = 0; g < 6; g++) {
            uint32_t p = hw_get_cell_raw(251 + g, 1);
            if (g * 3 + 0 < cnt) g_fav_items[g * 3 + 0] = (uint8_t)(p & 0xFFu);
            if (g * 3 + 1 < cnt) g_fav_items[g * 3 + 1] = (uint8_t)((p >> 8) & 0xFFu);
            if (g * 3 + 2 < cnt) g_fav_items[g * 3 + 2] = (uint8_t)((p >> 16) & 0xFFu);
        }
    }
    // Unpack full 200x168 1-particle walls
    for (int y = 0; y < SIM_H; y++) {
        int x = 0;
        for (int g = 0; g < 29 && x < SIM_W; g++) {
            uint32_t w = hw_get_cell_raw(200 + g, y);
            for (int k = 0; k < 7 && x < SIM_W; k++, x++) {
                hw_set_wall(x, y, (uint8_t)((w >> (k << 2)) & 0xFu));
            }
        }
    }
    sync_hw_ctrl();
    g_ui_dirty = 1;
}

// ============================================================================
// Playable Stickman (STKM, STK2) & AI Fighter (FIGH) Engine!
// ============================================================================
static void clear_all_stickmen(void) {
    for (int i = 0; i < MAX_STICKMEN; i++) g_stickmen[i].active = 0;
    g_stkm_ctrl = 0;
    g_stkm_hover_id = 0;
    g_stkm_hover_ticks = 0;
}

static void stickman_draw_cells(const Stickman *s, int draw) {
    // Articulated 3x6 stickman sprite:
    //   y-5:  O   (head top)
    //   y-4: OOO  (head mid)
    //   y-3:  |   (neck/arms)
    //   y-2: /|\  (torso + arms)
    //   y-1:  |   (hips)
    //   y  : / \  (animated walking legs!)
    int x = s->x, y = s->y;
    int leg = (s->walk_phase & 4) ? 1 : 0;
    static const int8_t OX[11] = {  0, -1, 0, 1,  0, -1, 0, 1,  0, -1, 1 };
    static const int8_t OY[11] = { -5, -4,-4,-4, -3, -2,-2,-2, -1,  0, 0 };

    uint32_t val = draw ? pt_make_cell(s->type, s->elem, TEMP_ROOM, 0, 0) : 0u;
    for (int i = 0; i < 11; i++) {
        int px = x + OX[i];
        int py = y + OY[i];
        if (i == 9  && leg) px += 1;
        if (i == 10 && leg) px -= 1;
        if ((unsigned)px >= SIM_W || (unsigned)py >= SIM_H) continue;
        if (draw) {
            uint32_t cur = cell_type(hw_get_cell(px, py));
            if (cur == PT_NONE || cur == s->type) hw_set_cell(px, py, val);
        } else {
            if (cell_type(hw_get_cell(px, py)) == s->type) hw_set_cell(px, py, 0u);
        }
    }
}

static void spawn_stickman(uint8_t type, int x, int y) {
    int slot = -1;
    if (type == PT_STKM) slot = 0;
    else if (type == PT_STK2) slot = 1;
    else {
        // Find free fighter slot 2..5 (or recycle oldest)
        for (int i = 2; i < MAX_STICKMEN; i++) {
            if (!g_stickmen[i].active) { slot = i; break; }
        }
        if (slot < 0) slot = 2;
    }
    if (g_stickmen[slot].active) stickman_draw_cells(&g_stickmen[slot], 0);
    if (x < 3) x = 3;
    if (x > SIM_W - 4) x = SIM_W - 4;
    if (y < 7) y = 7;
    if (y > SIM_H - 4) y = SIM_H - 4;
    Stickman *s = &g_stickmen[slot];
    s->active     = 1;
    s->type       = type;
    s->x          = x;
    s->y          = y;
    s->vy         = 0;
    s->facing     = 1;
    s->walk_phase = 0;
    s->elem       = (type == PT_FIGH) ? PT_FIRE : PT_DUST;
    s->shoot_cd   = 0;
    s->ai_timer   = 0;
    stickman_draw_cells(s, 1);

    // Selecting/placing STKM or STK2 hands D-pad control straight to it!
    if (type == PT_STKM || type == PT_STK2) {
        g_stkm_ctrl = (type == PT_STKM) ? 1 : 2;
        g_stkm_hover_ticks = 0;
        g_ui_dirty = 1;
        sync_hw_ctrl();
    }
}

static int stickman_solid_at(int x, int y, uint8_t my_type) {
    if (x < 1 || x >= SIM_W - 1 || y < 1 || y >= SIM_H - 1) return 1;
    uint8_t wl = hw_get_wall(x, y);
    if (wl == WL_WALL || wl == WL_CNDTW || wl == WL_AIR || wl == WL_EWALL ||
        wl == WL_LIQD || wl == WL_GAS || wl == WL_ENRGY) return 1;
    uint32_t c = hw_get_cell(x, y);
    uint32_t t = cell_type(c);
    if (t == PT_NONE || t == my_type || t == PT_FIRE || t == PT_SMKE ||
        t == PT_WTRV || t == PT_GAS || t == PT_OXYG || t == PT_CO2 ||
        t == PT_WATR || t == PT_OIL || t == PT_SLTW || t == PT_SOAP) return 0;
    return 1;
}

static void stickman_shoot(Stickman *s) {
    if (s->shoot_cd > 0) return;
    s->shoot_cd = 6;
    const ElemInfo *ei = elem_info_by_id(s->elem);
    int sx = s->x + s->facing * 3;
    int sy = s->y - 3;
    for (int dy = -1; dy <= 1; dy++) {
        for (int dx = 0; dx <= 1; dx++) {
            int px = sx + dx * s->facing;
            int py = sy + dy;
            if ((unsigned)px < SIM_W && (unsigned)py < SIM_H) {
                if (cell_type(hw_get_cell(px, py)) == PT_NONE) {
                    hw_set_cell(px, py, pt_make_cell(s->elem, 0, ei->def_temp,
                                (s->elem == PT_FIRE || s->elem == PT_PLSM) ? 24 : ei->def_life, 0));
                }
            }
        }
    }
    hw_inject_air((uint8_t)(sx >> 2), (uint8_t)(sy >> 2), 90, s->facing * 120, -20);
}

static void update_stickmen(uint32_t pad) {
    if (g_paused) return;

    for (int i = 0; i < MAX_STICKMEN; i++) {
        Stickman *s = &g_stickmen[i];
        if (!s->active) continue;

        // 1. Erase previous body before moving
        stickman_draw_cells(s, 0);

        // 2. Check hazards & absorb head element
        int dead = 0;
        for (int dy = -5; dy <= 0; dy++) {
            for (int dx = -1; dx <= 1; dx++) {
                int px = s->x + dx, py = s->y + dy;
                if ((unsigned)px >= SIM_W || (unsigned)py >= SIM_H) continue;
                uint32_t c = hw_get_cell(px, py);
                uint32_t t = cell_type(c);
                uint32_t tp = cell_temp(c);
                if (t == PT_LAVA || t == PT_ACID || t == PT_VOID || t == PT_BHOL ||
                    t == PT_PLSM || (t != PT_NONE && t != s->type && tp > 55)) {
                    dead = 1;
                } else if (dy <= -3 && t != PT_NONE && t != PT_WALL && t != PT_STKM &&
                           t != PT_STK2 && t != PT_FIGH && t != PT_DMND) {
                    s->elem = (uint8_t)t; // Absorb touching element!
                }
            }
        }
        if (dead) {
            for (int dy = -3; dy <= 0; dy++)
                for (int dx = -1; dx <= 1; dx++)
                    if ((unsigned)(s->x + dx) < SIM_W && (unsigned)(s->y + dy) < SIM_H)
                        hw_set_cell(s->x + dx, s->y + dy, pt_make_cell(PT_FIRE, 0, 72, 18, 0));
            s->active = 0;
            if ((i == 0 && g_stkm_ctrl == 1) || (i == 1 && g_stkm_ctrl == 2)) {
                g_stkm_ctrl = 0;
                g_ui_dirty = 1;
                sync_hw_ctrl();
            }
            continue;
        }

        if (s->shoot_cd > 0) s->shoot_cd--;

        // 3. Determine movement controls (Player D-pad vs AI Fighter)
        int move_x = 0, want_jump = 0, want_shoot = 0;
        int is_controlled = ((i == 0 && g_stkm_ctrl == 1) || (i == 1 && g_stkm_ctrl == 2));
        if (is_controlled && g_mode == UI_PLAY) {
            if (pad & BTN_LEFT)  { move_x = -1; s->facing = -1; }
            if (pad & BTN_RIGHT) { move_x =  1; s->facing =  1; }
            if (pad & BTN_UP)    want_jump = 1;
            if (pad & (BTN_DOWN | BTN_A)) want_shoot = 1;
        } else if (s->type == PT_FIGH) {
            // AI Fighter: chase nearest active STKM/STK2 or patrol
            int tx = -1;
            if (g_stickmen[0].active) tx = g_stickmen[0].x;
            else if (g_stickmen[1].active) tx = g_stickmen[1].x;
            s->ai_timer++;
            if (tx >= 0) {
                int dist = tx - s->x;
                if (dist > 10)       { move_x =  1; s->facing =  1; }
                else if (dist < -10) { move_x = -1; s->facing = -1; }
                if (dist > -28 && dist < 28 && (s->ai_timer & 15) == 0) want_shoot = 1;
            } else {
                if ((s->ai_timer & 63) == 0) s->facing = -s->facing;
                move_x = s->facing;
            }
            if (move_x != 0 && stickman_solid_at(s->x + move_x * 2, s->y - 1, s->type))
                want_jump = 1;
        }

        // 4. Horizontal walk + 2px slope climbing
        if (move_x != 0) {
            int nx = s->x + move_x;
            if (!stickman_solid_at(nx, s->y - 1, s->type) && !stickman_solid_at(nx, s->y - 3, s->type)) {
                s->x = nx;
                s->walk_phase++;
            } else if (!stickman_solid_at(nx, s->y - 2, s->type) && !stickman_solid_at(nx, s->y - 5, s->type)) {
                s->x = nx;
                s->y -= 1;
                s->walk_phase++;
            }
        }

        // 5. Gravity & Jumping
        int grounded = stickman_solid_at(s->x, s->y + 1, s->type) ||
                       stickman_solid_at(s->x - 1, s->y + 1, s->type) ||
                       stickman_solid_at(s->x + 1, s->y + 1, s->type);
        if (want_jump && (grounded || g_grav == GRAV_OFF)) {
            s->vy = -12; // snappy jump arc!
        }
        if (g_grav == GRAV_DOWN) {
            if (!grounded && s->vy < 12) s->vy += 1;
            else if (grounded && s->vy > 0) s->vy = 0;
        } else if (g_grav == GRAV_UP) {
            if (s->vy > -12) s->vy -= 1;
        } else {
            if (s->vy > 0) s->vy--; else if (s->vy < 0) s->vy++;
        }

        int dy_step = s->vy >> 2;
        if (dy_step > 0) {
            for (int k = 0; k < dy_step; k++) {
                if (!stickman_solid_at(s->x, s->y + 1, s->type)) s->y++;
                else { s->vy = 0; break; }
            }
        } else if (dy_step < 0) {
            for (int k = 0; k < -dy_step; k++) {
                if (!stickman_solid_at(s->x, s->y - 6, s->type)) s->y--;
                else { s->vy = 0; break; }
            }
        }

        if (s->x < 2) s->x = 2;
        if (s->x > SIM_W - 3) s->x = SIM_W - 3;
        if (s->y < 6) s->y = 6;
        if (s->y > SIM_H - 2) s->y = SIM_H - 2;

        if (want_shoot) stickman_shoot(s);

        // 6. Redraw stickman sprite into cell_ram
        stickman_draw_cells(s, 1);
    }
}

// ============================================================================
// Cell, 1-Particle Wall, Deco & Brush Painting
// ============================================================================
static void paint_cell(int x, int y, uint8_t id) {
    if ((unsigned)x >= SIM_W || (unsigned)y >= SIM_H) return;
    uint32_t rng = hw_read_rng();

    // Textured Wall Brushes — FULL 1-PARTICLE RESOLUTION (exact same scale as SAND!)
    if (id >= TOOL_WALL_BASE && id <= TOOL_WL_STASIS) {
        uint8_t wt = (uint8_t)(id - TOOL_WALL_BASE);
        set_wall_synced(x, y, wt);
        return;
    }

    // Decoration Paint Brushes
    if (id >= TOOL_DECO_BASE && id <= TOOL_DECO_MAG) {
        uint32_t cur = hw_get_cell(x, y);
        if (cell_type(cur) != PT_NONE) {
            uint32_t d = (uint32_t)(id - TOOL_DECO_BASE);
            hw_set_cell(x, y, pt_make_cell(cell_type(cur), cell_ctype(cur), cell_temp(cur), cell_life(cur), d));
        }
        return;
    }

    if (id < PT_NUM) {
        if (id == PT_NONE) {
            hw_set_cell(x, y, 0);
        } else if (id == PT_SPRK) {
            uint32_t cur = hw_get_cell(x, y);
            uint32_t t = cell_type(cur);
            if (t == PT_METL || t == PT_PSCN || t == PT_NSCN || t == PT_INST ||
                t == PT_WATR || t == PT_SLTW || t == PT_TTAN || t == PT_BRMT ||
                t == PT_SWCH || t == PT_HEAC || t == PT_COOL || t == PT_FRAY ||
                t == PT_WIRE || t == PT_INWR || t == PT_MERC || t == PT_PUMP ||
                t == PT_HSWC || t == PT_SHLD || t == PT_PCLN || t == PT_PVOD) {
                uint32_t nt = cell_temp(cur) + 1;
                if (nt > 127) nt = 127;
                hw_set_cell(x, y, pt_make_cell(PT_SPRK, t, nt, 4, cell_deco(cur)));
            }
        } else if (id == PT_TRON) {
            hw_set_cell(x, y, pt_make_cell(PT_TRON, 0, TEMP_ROOM, 0, rng & 3u));
        } else {
            const ElemInfo *ei = elem_info_by_id(id);
            hw_set_cell(x, y, pt_make_cell(id, 0, ei->def_temp, ei->def_life, 0));
        }
        return;
    }

    // Software Brush Tools
    if (id == TOOL_HEAT || id == TOOL_COOL) {
        uint32_t cur = hw_get_cell(x, y);
        if (cell_type(cur) != PT_NONE) {
            int t = (int)cell_temp(cur) + (id == TOOL_HEAT ? 6 : -6);
            if (t < 0) t = 0;
            if (t > 127) t = 127;
            hw_set_cell(x, y, pt_make_cell(cell_type(cur), cell_ctype(cur), (uint32_t)t,
                                           cell_life(cur), cell_deco(cur)));
        }
    } else if (id == TOOL_AIRP) {
        hw_inject_air((uint8_t)(x >> 2), (uint8_t)(y >> 2), 180, 0, 0);
    } else if (id == TOOL_AIRN) {
        hw_inject_air((uint8_t)(x >> 2), (uint8_t)(y >> 2), -180, 0, 0);
    } else if (id == TOOL_VAC) {
        hw_inject_air((uint8_t)(x >> 2), (uint8_t)(y >> 2), 0, 0, 0);
    } else if (id == TOOL_MIX) {
        int nx = x + ((int)(rng & 3) - 1);
        int ny = y + ((int)((rng >> 2) & 3) - 1);
        if ((unsigned)nx < SIM_W && (unsigned)ny < SIM_H) {
            uint32_t a = hw_get_cell(x, y);
            uint32_t b = hw_get_cell(nx, ny);
            if (cell_type(a) != PT_WALL && cell_type(b) != PT_WALL) {
                hw_set_cell(x, y, b);
                hw_set_cell(nx, ny, a);
            }
        }
    }
}

static void apply_brush(int cx, int cy, uint8_t id) {
    int r = g_brush_r;
    if (id == TOOL_BGCOL) return;
    if (id == PT_STKM || id == PT_STK2 || id == PT_FIGH) {
        spawn_stickman(id, cx, cy);
        return;
    }
    if (id == TOOL_AIRP || id == TOOL_AIRN) {
        hw_inject_air((uint8_t)(cx >> 2), (uint8_t)(cy >> 2), (id == TOOL_AIRP) ? 260 : -260, 0, 0);
        return;
    }
    if (id == TOOL_VAC) {
        hw_write_cmd(4u);
        return;
    }
    // BOTH Walls and Elements share the EXACT same brush radius (r=0 = 1 sand-particle size!)
    if (r == 0 || g_brush_shape == 2) {
        paint_cell(cx, cy, id);
        return;
    }
    int r2 = imul(r, r);
    for (int dy = -r; dy <= r; dy++) {
        for (int dx = -r; dx <= r; dx++) {
            if (g_brush_shape == 0 && (imul(dx, dx) + imul(dy, dy) > r2))
                continue;
            paint_cell(cx + dx, cy + dy, id);
        }
    }
}

static void apply_stroke(int x0, int y0, int x1, int y1, uint8_t id) {
    if (id == PT_STKM || id == PT_STK2 || id == PT_FIGH) {
        spawn_stickman(id, x1, y1);
        return;
    }
    int dx = x1 - x0; if (dx < 0) dx = -dx;
    int dy = y1 - y0; if (dy < 0) dy = -dy;
    int sx = (x0 < x1) ? 1 : -1;
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx - dy;
    for (;;) {
        apply_brush(x0, y0, id);
        if (x0 == x1 && y0 == y1) break;
        int e2 = err << 1;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 <  dx) { err += dx; y0 += sy; }
    }
}

static void draw_rect_cells(int x0, int y0, int w, int h, uint8_t id) {
    for (int y = y0; y < y0 + h; y++)
        for (int x = x0; x < x0 + w; x++)
            paint_cell(x, y, id);
}

static void draw_rect_walls(int x0, int y0, int w, int h, uint8_t wt) {
    for (int y = y0; y < y0 + h; y++)
        for (int x = x0; x < x0 + w; x++)
            set_wall_synced(x, y, wt);
}

// ============================================================================
// Interactive Powder Toy Boot Demo Scene (200 x 168 + 1px Textured Walls!)
// ============================================================================
static void load_demo_scene(void) {
    clear_all_stickmen();
    clear_all_walls();
    hw_write_cmd(2u | 4u);
    for (int i = 0; i < 4; i++) hw_wait_vblank();

    // 1. Left: Glass basin + Water + Plant + Sand CLNE fountain + 1px Textured Walls
    draw_rect_cells(10, 138, 60, 3, PT_GLAS);
    draw_rect_cells(10, 96,  3, 44, PT_GLAS);
    draw_rect_cells(67, 96,  3, 44, PT_GLAS);
    draw_rect_cells(14, 120, 52, 17, PT_WATR);
    draw_rect_cells(56, 124, 3, 12, PT_PLNT);
    draw_rect_cells(20, 56, 14, 3, PT_STNE);
    draw_rect_cells(46, 56, 14, 3, PT_STNE);
    draw_rect_cells(37, 26, 6, 3, PT_CLNE);
    draw_rect_cells(37, 29, 6, 2, PT_SAND);
    draw_rect_walls(16, 84, 48, 4, WL_POWDR); // Halftone powder sieve!
    draw_rect_walls(8,  40, 4,  8, WL_FAN);

    // 2. Center: Wood bridge + Gunpowder + C4 + Fuse + Glowing Lava Pot + Gas Wall vent
    draw_rect_cells(82, 138, 46, 3, PT_STNE);
    draw_rect_cells(85, 122, 40, 3, PT_WOOD);
    draw_rect_cells(88, 114, 14, 8, PT_GUNP);
    draw_rect_cells(106, 116, 10, 6, PT_C4);
    draw_rect_cells(84, 125, 3, 13, PT_WOOD);
    draw_rect_cells(123, 125, 3, 13, PT_WOOD);
    for (int i = 0; i < 14; i++) paint_cell(88 - i, 114 - (i >> 1), PT_FUSE);
    draw_rect_cells(90, 58, 24, 3, PT_STNE);
    draw_rect_cells(90, 46, 3, 14, PT_STNE);
    draw_rect_cells(111, 46, 3, 14, PT_STNE);
    draw_rect_cells(94, 51, 16, 7, PT_LAVA);
    draw_rect_walls(88, 32, 28, 4, WL_GAS); // Halftone green gas vent!

    // 3. Right: Live Electronics Circuit + Conductive & Basic Textured Walls + URAN/GLOW vial
    draw_rect_walls(140, 48, 52, 4, WL_CNDTW);
    draw_rect_walls(140, 136, 52, 4, WL_WALL);
    draw_rect_cells(144, 72, 5, 5, PT_BTRY);
    draw_rect_cells(149, 74, 14, 2, PT_METL);
    draw_rect_cells(163, 74, 5, 2, PT_PSCN);
    draw_rect_cells(168, 72, 14, 6, PT_LCRY);
    draw_rect_cells(149, 76, 2, 24, PT_METL);
    draw_rect_cells(149, 100, 20, 2, PT_INST);
    draw_rect_cells(169, 98, 8, 6, PT_FRAY);
    draw_rect_cells(144, 118, 22, 2, PT_TTAN);
    draw_rect_cells(144, 110, 2, 10, PT_TTAN);
    draw_rect_cells(164, 110, 2, 10, PT_TTAN);
    draw_rect_cells(147, 113, 8, 5, PT_URAN);
    draw_rect_cells(156, 113, 7, 5, PT_GLOW);

    // Bottom catch floor
    draw_rect_cells(0, SIM_H - 3, SIM_W, 3, PT_WALL);
    sync_save_metadata_cfg();
}

// ============================================================================
// Console / Terminal Engine
// ============================================================================
static void con_print(const char *msg, uint8_t col) {
    if (g_con_count < CON_LINES) {
        s_copy(g_con_log[g_con_count], msg, CON_MAXLEN);
        g_con_col[g_con_count] = col;
        g_con_count++;
    } else {
        for (int i = 1; i < CON_LINES; i++) {
            s_copy(g_con_log[i - 1], g_con_log[i], CON_MAXLEN);
            g_con_col[i - 1] = g_con_col[i];
        }
        s_copy(g_con_log[CON_LINES - 1], msg, CON_MAXLEN);
        g_con_col[CON_LINES - 1] = col;
    }
    g_ui_dirty = 1;
}

static int tokenize(char *line, char *argv[], int max_args) {
    int argc = 0;
    char *p = line;
    while (*p && argc < max_args) {
        while (*p == ' ') p++;
        if (!*p) break;
        argv[argc++] = p;
        while (*p && *p != ' ') p++;
        if (*p) *p++ = '\0';
    }
    return argc;
}

static void con_exec(const char *raw_cmd) {
    char buf[CON_MAXLEN];
    char prompt[CON_MAXLEN];
    s_copy(buf, raw_cmd, CON_MAXLEN);

    prompt[0] = '>'; prompt[1] = ' ';
    s_copy(prompt + 2, raw_cmd, CON_MAXLEN - 2);
    con_print(prompt, COL_WHITE);

    if (raw_cmd[0]) {
        if (g_con_hist_cnt < CON_HIST) {
            s_copy(g_con_hist[g_con_hist_cnt++], raw_cmd, CON_MAXLEN);
        } else {
            for (int i = 1; i < CON_HIST; i++) s_copy(g_con_hist[i - 1], g_con_hist[i], CON_MAXLEN);
            s_copy(g_con_hist[CON_HIST - 1], raw_cmd, CON_MAXLEN);
        }
        g_con_hist_pos = g_con_hist_cnt;
    }

    char *argv[6];
    int argc = tokenize(buf, argv, 6);
    if (argc == 0) return;
    const char *cmd = argv[0];

    if (s_icmp(cmd, "help") == 0 || s_icmp(cmd, "?") == 0) {
        con_print("Powder Toy Console Commands:", COL_CYAN);
        con_print(" !set <type|temp|ctype|life> <el|all> <v>", COL_WHITE);
        con_print(" !bg <black|white|blue|lblue|#RRGGBB>", COL_WHITE);
        con_print(" !ambheat|!newtgrav|!deco|!gravfld|!sandfx", COL_WHITE);
        con_print(" !air <on|off|clear> | !heat <on|off>", COL_WHITE);
        con_print(" !view <fire|std|heat|pres|vel> | !grav", COL_WHITE);
        con_print(" !fill <el> | !box [el] | !clear | !demo", COL_WHITE);
        con_print(" !boom | !step | !brush <0-16> | cls", COL_YELLOW);
        return;
    }
    if (s_icmp(cmd, "cls") == 0) { g_con_count = 0; g_ui_dirty = 1; return; }
    if (s_icmp(cmd, "!clear") == 0 || s_icmp(cmd, "!reset") == 0 || s_icmp(cmd, "clear") == 0) {
        clear_all_stickmen();
        clear_all_walls();
        hw_write_cmd(2u | 4u);
        con_print("Cleared canvas, walls & air.", COL_GREEN);
        return;
    }
    if (s_icmp(cmd, "!demo") == 0 || s_icmp(cmd, "demo") == 0) {
        load_demo_scene();
        con_print("Loaded Powder Toy demo lab.", COL_GREEN);
        return;
    }
    if (s_icmp(cmd, "!pause") == 0)  { g_paused = 1; sync_hw_ctrl(); con_print("Paused.", COL_YELLOW); return; }
    if (s_icmp(cmd, "!resume") == 0) { g_paused = 0; sync_hw_ctrl(); con_print("Resumed.", COL_GREEN); return; }
    if (s_icmp(cmd, "!step") == 0)   { hw_write_cmd(1u); con_print("Stepped 1 frame.", COL_GREEN); return; }

    if (s_icmp(cmd, "!bg") == 0 && argc >= 2) {
        uint32_t rgb = 0;
        if (s_icmp(argv[1], "black") == 0)      rgb = BG_PRESETS[0];
        else if (s_icmp(argv[1], "slate") == 0) rgb = BG_PRESETS[1];
        else if (s_icmp(argv[1], "blue") == 0)  rgb = BG_PRESETS[2];
        else if (s_icmp(argv[1], "lblue") == 0) rgb = BG_PRESETS[3];
        else if (s_icmp(argv[1], "white") == 0) rgb = BG_PRESETS[4];
        else if (!parse_hex24(argv[1], &rgb)) {
            con_print("Usage: !bg <black|blue|lblue|white|#RRGGBB>", COL_RED);
            return;
        }
        set_canvas_rgb(rgb);
        con_print("Canvas background color updated.", COL_GREEN);
        return;
    }
    if (s_icmp(cmd, "!ambheat") == 0 && argc >= 2) {
        g_amb_heat = (s_icmp(argv[1], "on") == 0 || s_icmp(argv[1], "1") == 0);
        sync_hw_ctrl(); con_print(g_amb_heat ? "Ambient Heat: ON" : "Ambient Heat: OFF", COL_GREEN); return;
    }
    if (s_icmp(cmd, "!newtgrav") == 0 && argc >= 2) {
        g_newt_grav = (s_icmp(argv[1], "on") == 0 || s_icmp(argv[1], "1") == 0);
        sync_hw_ctrl(); con_print(g_newt_grav ? "Newtonian Gravity: ON" : "Newtonian Gravity: OFF", COL_GREEN); return;
    }
    if (s_icmp(cmd, "!deco") == 0 && argc >= 2) {
        g_draw_deco = (s_icmp(argv[1], "on") == 0 || s_icmp(argv[1], "1") == 0);
        sync_hw_ctrl(); con_print(g_draw_deco ? "Draw Decorations: ON" : "Draw Decorations: OFF", COL_GREEN); return;
    }
    if (s_icmp(cmd, "!gravfld") == 0 && argc >= 2) {
        g_draw_grav = (s_icmp(argv[1], "on") == 0 || s_icmp(argv[1], "1") == 0);
        sync_hw_ctrl(); con_print(g_draw_grav ? "Draw Gravity Field: ON" : "Draw Gravity Field: OFF", COL_GREEN); return;
    }
    if (s_icmp(cmd, "!sandfx") == 0 && argc >= 2) {
        g_sand_fx = (s_icmp(argv[1], "on") == 0 || s_icmp(argv[1], "1") == 0);
        sync_hw_ctrl(); con_print(g_sand_fx ? "Sand Effect: ON" : "Sand Effect: OFF", COL_GREEN); return;
    }
    if (s_icmp(cmd, "!boom") == 0 || s_icmp(cmd, "boom") == 0) {
        for (int dy = -6; dy <= 6; dy++)
            for (int dx = -6; dx <= 6; dx++)
                if (imul(dx, dx) + imul(dy, dy) <= 36)
                    paint_cell(g_cx + dx, g_cy + dy, PT_PLSM);
        hw_inject_air((uint8_t)(g_cx >> 2), (uint8_t)(g_cy >> 2), 1800, 0, 0);
        con_print("BOOM! Shockwave injected.", COL_ORANGE);
        return;
    }
    if (s_icmp(cmd, "!air") == 0 && argc >= 2) {
        if (s_icmp(argv[1], "on") == 0)         { g_air_en = 1; sync_hw_ctrl(); con_print("Air CFD: ON", COL_GREEN); }
        else if (s_icmp(argv[1], "off") == 0)   { g_air_en = 0; sync_hw_ctrl(); con_print("Air CFD: OFF", COL_YELLOW); }
        else if (s_icmp(argv[1], "clear") == 0) { hw_write_cmd(4u); con_print("Air cleared.", COL_GREEN); }
        else con_print("Usage: !air <on|off|clear>", COL_RED);
        return;
    }
    if (s_icmp(cmd, "!heat") == 0 && argc >= 2) {
        if (s_icmp(argv[1], "on") == 0)       { g_heat_en = 1; sync_hw_ctrl(); con_print("Heat sim: ON", COL_GREEN); }
        else if (s_icmp(argv[1], "off") == 0) { g_heat_en = 0; sync_hw_ctrl(); con_print("Heat sim: OFF", COL_YELLOW); }
        else con_print("Usage: !heat <on|off>", COL_RED);
        return;
    }
    if (s_icmp(cmd, "!grav") == 0 && argc >= 2) {
        if (s_icmp(argv[1], "down") == 0)     { g_grav = GRAV_DOWN; sync_hw_ctrl(); con_print("Gravity: DOWN", COL_GREEN); }
        else if (s_icmp(argv[1], "off") == 0) { g_grav = GRAV_OFF;  sync_hw_ctrl(); con_print("Gravity: ZERO-G", COL_CYAN); }
        else if (s_icmp(argv[1], "up") == 0)  { g_grav = GRAV_UP;   sync_hw_ctrl(); con_print("Gravity: INVERTED UP", COL_YELLOW); }
        else con_print("Usage: !grav <down|off|up>", COL_RED);
        return;
    }
    if (s_icmp(cmd, "!view") == 0 && argc >= 2) {
        if (s_icmp(argv[1], "fire") == 0)      g_view = VIEW_FIRE;
        else if (s_icmp(argv[1], "std") == 0)  g_view = VIEW_STANDARD;
        else if (s_icmp(argv[1], "heat") == 0) g_view = VIEW_HEAT;
        else if (s_icmp(argv[1], "pres") == 0) g_view = VIEW_PRESSURE;
        else if (s_icmp(argv[1], "vel") == 0)  g_view = VIEW_VELOCITY;
        else { con_print("Usage: !view <fire|std|heat|pres|vel>", COL_RED); return; }
        sync_hw_ctrl(); con_print("Display view updated.", COL_GREEN); return;
    }
    if (s_icmp(cmd, "!brush") == 0 && argc >= 2) {
        int ok = 0, r = s_atoi(argv[1], &ok);
        if (!ok || r < 0 || r > 16) { con_print("Usage: !brush <0..16>", COL_RED); return; }
        g_brush_r = r; sync_hw_ctrl(); con_print("Brush radius updated.", COL_GREEN); return;
    }
    if (s_icmp(cmd, "!select") == 0 && argc >= 2) {
        int id = elem_id_by_name(argv[1]);
        if (id < 0) { con_print("Unknown element name.", COL_RED); return; }
        g_elem_pri = (uint8_t)id; g_ui_dirty = 1; con_print("Primary element selected.", COL_GREEN); return;
    }
    if (s_icmp(cmd, "!box") == 0) {
        int id = (argc >= 2) ? elem_id_by_name(argv[1]) : PT_WALL;
        if (id < 0) { con_print("Unknown element.", COL_RED); return; }
        draw_rect_cells(0, 0, SIM_W, 3, (uint8_t)id);
        draw_rect_cells(0, SIM_H - 3, SIM_W, 3, (uint8_t)id);
        draw_rect_cells(0, 0, 3, SIM_H, (uint8_t)id);
        draw_rect_cells(SIM_W - 3, 0, 3, SIM_H, (uint8_t)id);
        con_print("Border box drawn.", COL_GREEN); return;
    }
    if (s_icmp(cmd, "!fill") == 0 && argc >= 2) {
        int id = elem_id_by_name(argv[1]);
        if (id < 0) { con_print("Unknown element.", COL_RED); return; }
        draw_rect_cells(0, 0, SIM_W, SIM_H, (uint8_t)id);
        con_print("Canvas filled.", COL_GREEN); return;
    }
    if (s_icmp(cmd, "!set") == 0 && argc >= 4) {
        const char *prop = argv[1], *tgt = argv[2], *val = argv[3];
        int match_all = (s_icmp(tgt, "all") == 0);
        int match_id  = match_all ? -1 : elem_id_by_name(tgt);
        if (!match_all && match_id < 0) { con_print("Unknown target element.", COL_RED); return; }

        int mode = -1, nval = 0, ok = 0;
        if (s_icmp(prop, "type") == 0) {
            mode = 0; nval = elem_id_by_name(val);
            if (nval < 0) { con_print("Unknown element value.", COL_RED); return; }
        } else if (s_icmp(prop, "ctype") == 0) {
            mode = 1; nval = elem_id_by_name(val);
            if (nval < 0) { con_print("Unknown ctype element.", COL_RED); return; }
        } else if (s_icmp(prop, "temp") == 0) {
            mode = 2; int degc = s_atoi(val, &ok);
            if (!ok) { con_print("Expected integer degC.", COL_RED); return; }
            nval = (degc + 200) >> 4; if (nval < 0) nval = 0; if (nval > 127) nval = 127;
        } else if (s_icmp(prop, "life") == 0) {
            mode = 3; nval = s_atoi(val, &ok);
            if (!ok) { con_print("Expected integer 0..31.", COL_RED); return; }
            if (nval < 0) nval = 0;
            if (nval > 31) nval = 31;
        } else { con_print("Prop must be type|ctype|temp|life.", COL_RED); return; }

        int changed = 0;
        for (int y = 0; y < SIM_H; y++) {
            for (int x = 0; x < SIM_W; x++) {
                uint32_t c = hw_get_cell(x, y);
                uint32_t t = cell_type(c);
                if (match_all) {
                    if (t == PT_NONE && mode != 0) continue;
                    if (t == PT_NONE && mode == 0 && nval == PT_NONE) continue;
                } else if ((int)t != match_id) continue;
                if (mode == 0) {
                    if (nval == PT_NONE) hw_set_cell(x, y, 0);
                    else hw_set_cell(x, y, pt_make_cell((uint32_t)nval, cell_ctype(c), cell_temp(c), cell_life(c), cell_deco(c)));
                } else if (mode == 1) hw_set_cell(x, y, pt_make_cell(t, (uint32_t)nval, cell_temp(c), cell_life(c), cell_deco(c)));
                else if (mode == 2)   hw_set_cell(x, y, pt_make_cell(t, cell_ctype(c), (uint32_t)nval, cell_life(c), cell_deco(c)));
                else if (mode == 3)   hw_set_cell(x, y, pt_make_cell(t, cell_ctype(c), cell_temp(c), (uint32_t)nval, cell_deco(c)));
                changed++;
            }
        }
        char out[CON_MAXLEN], num[16];
        int_to_str(changed, num);
        s_copy(out, "Updated particles: ", CON_MAXLEN);
        int l = s_len(out);
        s_copy(out + l, num, CON_MAXLEN - l);
        con_print(out, COL_GREEN);
        return;
    }
    con_print("Unknown command. Type 'help'.", COL_RED);
}

// ============================================================================
// On-Screen Keyboard (OSK)
// ============================================================================
#define OSK_ROWS 5
static const char *OSK_MACROS[10] = {
    "!set ", "type ", "temp ", "all ", "watr", "lava", "fire", "!bg ", "!boom", "!demo"
};
static const char OSK_ROW1[] = "1234567890-_";
static const char OSK_ROW2[] = "qwertyuiop!/";
static const char OSK_ROW3[] = "asdfghjkl:#";
static const char OSK_ROW4[] = "zxcvbnm.,";

static void con_insert_char(char ch) {
    if (g_con_in_len < CON_MAXLEN - 2) {
        g_con_in[g_con_in_len++] = ch;
        g_con_in[g_con_in_len] = '\0';
        g_ui_dirty = 1;
    }
}
static void con_insert_str(const char *s) { while (*s) con_insert_char(*s++); }
static void con_backspace(void) {
    if (g_con_in_len > 0) { g_con_in[--g_con_in_len] = '\0'; g_ui_dirty = 1; }
}

static void osk_press_current(void) {
    if (g_osk_row == 0) {
        int idx = (g_osk_col > 9) ? 9 : g_osk_col;
        if (idx == 9 && g_con_in_len == 0) { con_exec("!demo"); return; }
        if (idx == 8 && g_con_in_len == 0) { con_exec("!boom"); return; }
        con_insert_str(OSK_MACROS[idx]);
    } else if (g_osk_row == 1) {
        con_insert_char(OSK_ROW1[g_osk_col]);
    } else if (g_osk_row == 2) {
        char c = OSK_ROW2[g_osk_col];
        con_insert_char(g_osk_shift ? to_upper(c) : c);
    } else if (g_osk_row == 3) {
        if (g_osk_col == 11) con_backspace();
        else { char c = OSK_ROW3[g_osk_col]; con_insert_char(g_osk_shift ? to_upper(c) : c); }
    } else if (g_osk_row == 4) {
        if (g_osk_col == 0)       { g_osk_shift = !g_osk_shift; g_ui_dirty = 1; }
        else if (g_osk_col <= 9)  { char c = OSK_ROW4[g_osk_col - 1]; con_insert_char(g_osk_shift ? to_upper(c) : c); }
        else if (g_osk_col == 10) con_insert_char(' ');
        else { con_exec(g_con_in); g_con_in_len = 0; g_con_in[0] = '\0'; }
    }
}

// ============================================================================
// UI Renderers (50 x 30 crisp 8x12 font @ 400x360 = exact 4x 1600x1440 10:9!)
// ============================================================================
static void render_bottom_hud(void) {
    ovl_fill_rect(0, 28, OVL_COLS, 2, COL_WHITE, COL_DARK, 1);

    // Row 28: Top status row
    ovl_puts(0,  28, g_paused ? "PAUSE" : "60FPS", g_paused ? COL_RED : COL_GREEN, COL_DARK, 1);
    const char *vname = (g_view == VIEW_FIRE) ? "FIRE" : (g_view == VIEW_STANDARD) ? "STD " :
                        (g_view == VIEW_HEAT) ? "HEAT" : (g_view == VIEW_PRESSURE) ? "PRES" : "VEL ";
    ovl_puts(6,  28, vname, COL_YELLOW, COL_DARK, 1);
    ovl_puts(11, 28, g_air_en ? "AIR" : "air", g_air_en ? COL_CYAN : COL_GRAY, COL_DARK, 1);
    ovl_puts(15, 28, g_heat_en ? (g_amb_heat ? "AH" : "HT") : "ht",
             g_heat_en ? (g_amb_heat ? COL_RED : COL_ORANGE) : COL_GRAY, COL_DARK, 1);
    ovl_puts(18, 28, g_newt_grav ? "G:N" : ((g_grav == GRAV_DOWN) ? "G:D" : (g_grav == GRAV_OFF) ? "G:0" : "G:U"),
             g_newt_grav ? COL_CYAN : COL_WHITE, COL_DARK, 1);

    if (g_stkm_ctrl != 0) {
        ovl_puts(22, 28, (g_stkm_ctrl == 1) ? "CTRL:STKM" : "CTRL:STK2", COL_GREEN, COL_DARK, 1);
        ovl_puts(32, 28, "D-Pad:Move A:Fire", COL_CYAN, COL_DARK, 1);
    } else {
        ovl_puts(22, 28, "R:", COL_GRAY, COL_DARK, 1);
        ovl_put_int(24, 28, g_brush_r, COL_WHITE, COL_DARK, 1);
        const ElemInfo *ep = elem_info_by_id(g_elem_pri);
        const ElemInfo *es = elem_info_by_id(g_elem_sec);
        const ElemInfo *et = elem_info_by_id(g_elem_tri);
        ovl_puts(28, 28, "A:", COL_GREEN, COL_DARK, 1);
        ovl_puts(30, 28, ep->name, ep->ui_col, COL_DARK, 1);
        ovl_puts(35, 28, "B:", COL_RED, COL_DARK, 1);
        ovl_puts(37, 28, es->name, es->ui_col, COL_DARK, 1);
        ovl_puts(42, 28, "Y:", COL_CYAN, COL_DARK, 1);
        ovl_puts(44, 28, et->name, et->ui_col, COL_DARK, 1);
    }

    // Row 29: Button mapping legend
    if (g_stkm_ctrl != 0) {
        ovl_puts(1, 29, "L/R:Back to Cursor  UP:Jump  DN/A:Shoot X:Menu", COL_YELLOW, COL_DARK, 1);
    } else {
        ovl_puts(1, 29, "X:Menu L/R:Size A/B/Y:Draw SEL:OSK START:Pause", COL_GRAY, COL_DARK, 1);
    }
}

static void render_hover_inspector(void) {
    if (g_mode != UI_PLAY) return;
    for (int r = 0; r < 2; r++)
        for (int c = 24; c < OVL_COLS; c++)
            hw_set_ovl(c, r, 0);

    ovl_fill_rect(24, 0, 26, 2, COL_WHITE, COL_DARK, 0);
    if (g_stkm_ctrl != 0) {
        const Stickman *s = &g_stickmen[g_stkm_ctrl - 1];
        ovl_puts(25, 0, (g_stkm_ctrl == 1) ? "STKM ACTIVE" : "STK2 ACTIVE", COL_GREEN, COL_DARK, 0);
        ovl_puts(38, 0, "EL:", COL_GRAY, COL_DARK, 0);
        ovl_puts(41, 0, elem_info_by_id(s->elem)->name, COL_YELLOW, COL_DARK, 0);
        ovl_puts(25, 1, "Press L or R for Cursor", COL_CYAN, COL_DARK, 0);
        return;
    }

    if (g_stkm_hover_ticks > 15 && g_stkm_hover_id != 0) {
        ovl_puts(25, 0, (g_stkm_hover_id == 1) ? "HOVER STKM ->" : "HOVER STK2 ->", COL_YELLOW, COL_DARK, 0);
        ovl_puts(39, 0, (g_stkm_hover_ticks > 60) ? "1s!" : "2s..", COL_GREEN, COL_DARK, 0);
        ovl_puts(25, 1, "Hold over to D-Pad ctrl!", COL_CYAN, COL_DARK, 0);
        return;
    }

    uint32_t cell = hw_get_cell(g_cx, g_cy);
    uint32_t t  = cell_type(cell);
    uint32_t ct = cell_ctype(cell);
    int degc    = ((int)cell_temp(cell) << 4) - 200;
    uint32_t lf = cell_life(cell);
    uint8_t  wl = hw_get_wall(g_cx, g_cy);

    uint32_t air = hw_read_air((uint8_t)(g_cx >> 2), (uint8_t)(g_cy >> 2));
    int pres = (int)((int16_t)((air & 0xFFFu) << 4)) >> 4;
    const ElemInfo *ei = elem_info_by_id((int)t);

    if (t == PT_NONE && wl != WL_NONE) {
        const ElemInfo *wi = elem_info_by_id(TOOL_WALL_BASE + wl);
        ovl_puts(25, 0, wi->name, wi->ui_col, COL_DARK, 0);
    } else {
        ovl_puts(25, 0, ei->name, (t == PT_NONE) ? COL_GRAY : ei->ui_col, COL_DARK, 0);
    }
    if (ct != PT_NONE && (t == PT_CLNE || t == PT_BCLN || t == PT_PCLN || t == PT_CONV || t == PT_LAVA || t == PT_SPRK)) {
        ovl_puts(30, 0, "(", COL_GRAY, COL_DARK, 0);
        ovl_puts(31, 0, elem_info_by_id((int)ct)->name, COL_YELLOW, COL_DARK, 0);
        ovl_puts(35, 0, ")", COL_GRAY, COL_DARK, 0);
    }
    if (t != PT_NONE) {
        ovl_put_int(37, 0, degc, (degc > 200) ? COL_ORANGE : (degc < 5) ? COL_CYAN : COL_WHITE, COL_DARK, 0);
        ovl_puts(43, 0, "C L", COL_GRAY, COL_DARK, 0);
        ovl_put_int(46, 0, (int)lf, COL_WHITE, COL_DARK, 0);
    } else {
        ovl_puts(37, 0, "24C", COL_GRAY, COL_DARK, 0);
    }

    ovl_puts(25, 1, "XY:", COL_GRAY, COL_DARK, 0);
    ovl_put_int(28, 1, g_cx, COL_WHITE, COL_DARK, 0);
    ovl_puts(32, 1, ",", COL_GRAY, COL_DARK, 0);
    ovl_put_int(33, 1, g_cy, COL_WHITE, COL_DARK, 0);
    ovl_puts(38, 1, "P:", COL_GRAY, COL_DARK, 0);
    ovl_put_int(40, 1, pres >> 4, (pres > 16) ? COL_ORANGE : (pres < -16) ? COL_BLUE : COL_WHITE, COL_DARK, 0);
    ovl_puts(45, 1, (g_brush_shape == 0) ? "CIR" : (g_brush_shape == 1) ? "SQR" : "1PX", COL_CYAN, COL_DARK, 0);
}

static void sync_menu_tab_window(void) {
    if (g_menu_cat < g_menu_tab_win) g_menu_tab_win = g_menu_cat;
    if (g_menu_cat >= g_menu_tab_win + 7) g_menu_tab_win = g_menu_cat - 6;
    if (g_menu_tab_win < 0) g_menu_tab_win = 0;
    if (g_menu_tab_win > CAT_COUNT - 7) g_menu_tab_win = CAT_COUNT - 7;
}

static void render_elem_menu(void) {
    ovl_clear_sim_area();
    sync_menu_tab_window();

    ovl_fill_rect(0, 1, 50, 26, COL_WHITE, COL_DARK, 0);
    ovl_fill_rect(0, 1, 50, 1, COL_PUREW, COL_BORDER, 1);
    ovl_puts(1, 1, "ELEMENTS [A/B/Y:Map A+X:Fav START:BG X:Close]", COL_YELLOW, COL_BORDER, 1);

    // Scrollable 7-Tab Category Strip (Row 3) across all 15 categories (FAV first!)
    if (g_menu_tab_win > 0)
        hw_set_ovl(0, 3, ovl_entry('<', COL_YELLOW, COL_DARK, 1));
    if (g_menu_tab_win + 7 < CAT_COUNT)
        hw_set_ovl(49, 3, ovl_entry('>', COL_YELLOW, COL_DARK, 1));

    for (int slot = 0; slot < 7; slot++) {
        int i = g_menu_tab_win + slot;
        int col = 1 + imul(slot, 7);
        int is_cur = (i == g_menu_cat);
        uint8_t bg = is_cur ? (g_menu_on_tabs ? COL_ORANGE : COL_BORDER) : COL_MID;
        uint8_t fg = is_cur ? COL_PUREW : CATEGORIES[i].color;
        ovl_puts(col, 3, "      ", fg, bg, 1);
        if (is_cur && g_menu_on_tabs) {
            hw_set_ovl(col, 3, ovl_entry('[', COL_YELLOW, bg, 1));
            ovl_puts(col + 1, 3, CATEGORIES[i].name, fg, bg, 1);
        } else {
            ovl_puts(col + 1, 3, CATEGORIES[i].name, fg, bg, 1);
        }
    }

    int count = cat_get_count(g_menu_cat);
    if (count == 0) {
        g_menu_idx = 0;
        ovl_puts(4, 10, "No Favorites pinned yet!", COL_YELLOW, COL_DARK, 0);
        ovl_puts(4, 12, "Hover any element and press A+X to pin it.", COL_WHITE, COL_DARK, 0);
    } else {
        if (g_menu_idx >= count) g_menu_idx = count - 1;
        if (g_menu_idx < 0) g_menu_idx = 0;

        for (int i = 0; i < count; i++) {
            int gx = i & 3;
            int gy = i >> 2;
            int c = 2 + imul(gx, 12);
            int r = 5 + imul(gy, 4);
            uint8_t eid = cat_get_item(g_menu_cat, i);
            const ElemInfo *ei = elem_info_by_id(eid);
            int sel = (!g_menu_on_tabs && i == g_menu_idx);
            uint8_t bg = sel ? COL_BLUE : COL_MID;
            uint8_t fg = sel ? COL_PUREW : ei->ui_col;
            ovl_fill_rect(c, r, 10, 3, fg, bg, 1);
            ovl_puts(c + 3, r + 1, ei->name, fg, bg, 1);
            if (is_favorite(eid)) hw_set_ovl(c + 8, r, ovl_entry('*', COL_YELLOW, bg, 1));
            if (eid == g_elem_pri) ovl_puts(c + 1, r + 2, "A", COL_GREEN, bg, 1);
            if (eid == g_elem_sec) ovl_puts(c + 4, r + 2, "B", COL_RED, bg, 1);
            if (eid == g_elem_tri) ovl_puts(c + 7, r + 2, "Y", COL_CYAN, bg, 1);
        }
    }

    // Description & Controls Footer (rows 22..25) — FULL English Category & Element Names!
    ovl_fill_rect(1, 22, 48, 4, COL_WHITE, COL_MID, 1);
    if (g_menu_on_tabs || count == 0) {
        ovl_puts(2, 23, "CATEGORY (", COL_YELLOW, COL_MID, 1);
        int col_p = 12;
        ovl_put_int(col_p, 23, g_menu_cat + 1, COL_WHITE, COL_MID, 1);
        col_p += (g_menu_cat + 1 >= 10) ? 2 : 1;
        ovl_puts(col_p, 23, "/15): ", COL_YELLOW, COL_MID, 1);
        ovl_puts(col_p + 6, 23, CATEGORIES[g_menu_cat].full_name, COL_PUREW, COL_MID, 1);
        ovl_puts(2, 24, "LEFT/RIGHT: Switch category  DOWN: Pick  X:Cls", COL_GRAY, COL_MID, 1);
    } else {
        const ElemInfo *cur = elem_info_by_id(cat_get_item(g_menu_cat, g_menu_idx));
        ovl_puts(2, 23, cur->name, cur->ui_col, COL_MID, 1);
        ovl_puts(7, 23, "-", COL_GRAY, COL_MID, 1);
        ovl_puts(9, 23, cur->desc, COL_WHITE, COL_MID, 1);
        if (g_menu_toast && g_menu_toast_timer > 0) {
            ovl_puts(2, 24, g_menu_toast, COL_YELLOW, COL_MID, 1);
        } else {
            ovl_puts(2, 24, "A/B/Y:Map  A+X:Fav  SEL:Brush(", COL_GRAY, COL_MID, 1);
            ovl_puts(32, 24, (g_brush_shape == 0) ? "CIR" : (g_brush_shape == 1) ? "SQR" : "1PX", COL_CYAN, COL_MID, 1);
            ovl_puts(35, 24, ") START:BG", COL_YELLOW, COL_MID, 1);
        }
    }
}

static void render_color_picker(void) {
    ovl_clear_sim_area();
    // Leave top rows 0..3 transparent so user sees live Canvas Background Color directly!
    ovl_fill_rect(1, 4, 48, 23, COL_WHITE, COL_DARK, 0);
    ovl_fill_rect(1, 4, 48, 1, COL_PUREW, COL_BORDER, 1);
    ovl_puts(2, 4, "CANVAS COLOR WHEEL [A:OK B/X:Back]", COL_YELLOW, COL_BORDER, 1);

    char hex[10];
    hex24_to_str(g_canvas_rgb, hex);
    ovl_puts(40, 4, hex, COL_CYAN, COL_BORDER, 1);

    // Row 0 of picker (screen row 6): 5 Presets
    ovl_puts(2, 6, "PRESETS:", COL_GRAY, COL_DARK, 0);
    for (int i = 0; i < 5; i++) {
        int c = 11 + imul(i, 7);
        int sel = (g_cp_row == 0 && g_cp_col == i);
        uint8_t bg = sel ? COL_ORANGE : COL_MID;
        uint8_t fg = sel ? COL_PUREW  : BG_PRESET_COLS[i];
        ovl_fill_rect(c, 6, 6, 1, fg, bg, 1);
        ovl_puts(c + 1, 6, BG_PRESET_NAMES[i], fg, bg, 1);
    }

    // Rows 1..3 of picker: 24-Swatch Color Wheel — IND is true Purple (COL_INDIGO), MAG is Pink!
    static const char *RING_LBL[3] = { "DEEP ", "VIVID", "LIGHT" };
    ovl_puts(2, 8, "COLOR WHEEL (Hue x Brightness - Live Preview):", COL_CYAN, COL_DARK, 0);
    for (int r = 0; r < 3; r++) {
        int sr = 10 + imul(r, 2);
        ovl_puts(2, sr, RING_LBL[r], COL_GRAY, COL_DARK, 0);
        for (int h = 0; h < 8; h++) {
            int c = 8 + imul(h, 5);
            int sel = (g_cp_row == (1 + r) && g_cp_col == h);
            uint8_t hue = WHEEL_UI_COL[h];
            uint8_t bg, fg, sol;
            if (sel) {
                bg = COL_PUREW; fg = COL_DARK; sol = 1;
            } else if (r == 0) {
                // DEEP ring: dark translucent tint with colored text
                bg = COL_DARK;  fg = hue;      sol = 1;
            } else if (r == 1) {
                // VIVID ring: rich saturated hue block (IND=Purple, MAG=Pink!)
                bg = hue;       fg = (hue == COL_YELLOW || hue == COL_CYAN) ? COL_DARK : COL_PUREW; sol = 1;
            } else {
                // LIGHT ring: pastel bright block with hue text
                bg = COL_WHITE; fg = hue;      sol = 1;
            }
            ovl_fill_rect(c, sr, 4, 1, fg, bg, sol);
            ovl_puts(c + 1, sr, WHEEL_HUE_NAMES[h], fg, bg, sol);
        }
    }

    // Rows 4..6 of picker: Fine RGB Sliders
    int vals[3] = {
        (int)((g_canvas_rgb >> 16) & 0xFFu),
        (int)((g_canvas_rgb >> 8)  & 0xFFu),
        (int)(g_canvas_rgb & 0xFFu)
    };
    static const char *CH_LBL[3] = { "RED  ", "GREEN", "BLUE " };
    static const uint8_t CH_COL[3] = { COL_RED, COL_GREEN, COL_BLUE };

    ovl_puts(2, 16, "FINE RGB TUNING (LEFT/RIGHT adjusts by 8):", COL_CYAN, COL_DARK, 0);
    for (int ch = 0; ch < 3; ch++) {
        int sr = 18 + imul(ch, 2);
        int sel = (g_cp_row == (4 + ch));
        ovl_puts(2, sr, CH_LBL[ch], sel ? COL_YELLOW : CH_COL[ch], sel ? COL_BORDER : COL_DARK, 1);
        int filled = vals[ch] >> 3;
        for (int k = 0; k < 32; k++) {
            uint8_t bg = (k <= filled) ? CH_COL[ch] : COL_MID;
            hw_set_ovl(9 + k, sr, ovl_entry((k == filled) ? '|' : ' ', COL_PUREW, bg, 1));
        }
        ovl_put_int(42, sr, vals[ch], COL_PUREW, COL_DARK, 1);
    }

    ovl_puts(2, 24, "Color is saved automatically in Pocket Memories", COL_GREEN, COL_DARK, 0);
    ovl_puts(2, 25, "Top strip shows live canvas color behind panel.", COL_GRAY, COL_DARK, 0);
}

static void render_console_and_osk(void) {
    ovl_clear_sim_area();

    ovl_fill_rect(0, 0, 50, 13, COL_WHITE, COL_DARK, 0);
    ovl_fill_rect(0, 0, 50, 1, COL_PUREW, COL_BORDER, 1);
    ovl_puts(1, 0, "CONSOLE [START:Run L/R:Hist SEL:Close]", COL_YELLOW, COL_BORDER, 1);

    for (int i = 0; i < g_con_count && i < CON_LINES; i++) {
        ovl_puts(1, 1 + i, g_con_log[i], g_con_col[i], COL_DARK, 0);
    }

    ovl_fill_rect(1, 12, 48, 1, COL_PUREW, COL_DARK, 1);
    ovl_puts(1, 12, "> ", COL_GREEN, COL_DARK, 1);
    ovl_puts(3, 12, g_con_in, COL_PUREW, COL_DARK, 1);
    if (3 + g_con_in_len < 48)
        hw_set_ovl(3 + g_con_in_len, 12, ovl_entry(0x01, COL_YELLOW, COL_DARK, 1));

    ovl_fill_rect(0, 14, 50, 13, COL_WHITE, COL_DARK, 0);
    ovl_fill_rect(0, 14, 50, 1, COL_CYAN, COL_MID, 1);
    ovl_puts(1, 14, "OSK [A:Key B:Del X:Spc Y:Shft START:Run]", COL_CYAN, COL_MID, 1);

    for (int c = 0; c < 10; c++) {
        int sel = (g_osk_row == 0 && g_osk_col == c);
        uint8_t bg = sel ? COL_ORANGE : COL_MID;
        uint8_t fg = sel ? COL_PUREW  : COL_YELLOW;
        int x = imul(c, 5);
        ovl_fill_rect(x, 16, 4, 1, fg, bg, 1);
        char lbl[5];
        s_copy(lbl, (c == 9) ? "demo" : (c == 8) ? "boom" : OSK_MACROS[c], 5);
        ovl_puts(x, 16, lbl, fg, bg, 1);
    }
    for (int c = 0; c < 12; c++) {
        int sel = (g_osk_row == 1 && g_osk_col == c);
        uint8_t bg = sel ? COL_BLUE : COL_MID, fg = sel ? COL_PUREW : COL_WHITE;
        int x = 1 + imul(c, 4);
        ovl_fill_rect(x, 18, 3, 1, fg, bg, 1);
        hw_set_ovl(x + 1, 18, ovl_entry((uint8_t)OSK_ROW1[c], fg, bg, 1));
    }
    for (int c = 0; c < 12; c++) {
        int sel = (g_osk_row == 2 && g_osk_col == c);
        uint8_t bg = sel ? COL_BLUE : COL_MID, fg = sel ? COL_PUREW : COL_WHITE;
        int x = 1 + imul(c, 4);
        char ch = g_osk_shift ? to_upper(OSK_ROW2[c]) : OSK_ROW2[c];
        ovl_fill_rect(x, 20, 3, 1, fg, bg, 1);
        hw_set_ovl(x + 1, 20, ovl_entry((uint8_t)ch, fg, bg, 1));
    }
    for (int c = 0; c < 12; c++) {
        int sel = (g_osk_row == 3 && g_osk_col == c);
        uint8_t bg = sel ? (c == 11 ? COL_RED : COL_BLUE) : COL_MID;
        uint8_t fg = sel ? COL_PUREW : (c == 11 ? COL_RED : COL_WHITE);
        int x = 1 + imul(c, 4);
        ovl_fill_rect(x, 22, 3, 1, fg, bg, 1);
        if (c == 11) ovl_puts(x, 22, "DEL", fg, bg, 1);
        else { char ch = g_osk_shift ? to_upper(OSK_ROW3[c]) : OSK_ROW3[c]; hw_set_ovl(x + 1, 22, ovl_entry((uint8_t)ch, fg, bg, 1)); }
    }
    for (int c = 0; c < 12; c++) {
        int sel = (g_osk_row == 4 && g_osk_col == c);
        uint8_t bg = sel ? (c == 11 ? COL_GREEN : COL_BLUE) : (c == 0 && g_osk_shift ? COL_BORDER : COL_MID);
        uint8_t fg = sel ? COL_PUREW : (c == 11 ? COL_GREEN : (c == 0 ? COL_YELLOW : COL_WHITE));
        int x = 1 + imul(c, 4);
        ovl_fill_rect(x, 24, 3, 1, fg, bg, 1);
        if (c == 0)       ovl_puts(x, 24, g_osk_shift ? "CAP" : "shf", fg, bg, 1);
        else if (c == 10) ovl_puts(x, 24, "SPC", fg, bg, 1);
        else if (c == 11) ovl_puts(x, 24, "RUN", fg, bg, 1);
        else { char ch = g_osk_shift ? to_upper(OSK_ROW4[c - 1]) : OSK_ROW4[c - 1]; hw_set_ovl(x + 1, 24, ovl_entry((uint8_t)ch, fg, bg, 1)); }
    }
    ovl_puts(1, 26, "Try: !bg lblue | !newtgrav on | !boom | help", COL_GRAY, COL_DARK, 0);
}

// ============================================================================
// Input & Core Menu Handlers
// ============================================================================
static void handle_interact_events(void) {
    uint32_t evt = hw_read_interact_evt();
    if (evt == 0) return;

    uint32_t act = evt & 0xFu;
    if (act == 1) {
        clear_all_stickmen();
        clear_all_walls();
        hw_write_cmd(2u | 4u);
        g_ui_dirty = 1;
    } else if (act == 2) {
        g_mode = (g_mode == UI_CONSOLE) ? UI_PLAY : UI_CONSOLE;
        if (g_mode == UI_PLAY) ovl_clear_sim_area();
        g_ui_dirty = 1;
        sync_hw_ctrl();
    } else if (act == 3) {
        load_demo_scene();
        g_ui_dirty = 1;
    }

    if (evt & 0x10u) {
        uint32_t cfg = hw_read_interact_cfg();
        g_view      = (int)(cfg & 7u);
        g_air_en    = (int)((cfg >> 3) & 1u);
        g_heat_en   = (int)((cfg >> 4) & 1u);
        g_amb_heat  = (int)((cfg >> 5) & 1u);
        g_newt_grav = (int)((cfg >> 6) & 1u);
        g_draw_deco = (int)((cfg >> 7) & 1u);
        g_draw_grav = (int)((cfg >> 8) & 1u);
        g_sand_fx   = (int)((cfg >> 9) & 1u);
        g_grav      = (int)((cfg >> 10) & 3u);
        g_ui_dirty = 1;
        sync_hw_ctrl();
    }

    if (evt & 0x20u) {
        uint32_t cfg = hw_read_interact_cfg();
        uint32_t idx = (cfg >> 12) & 7u;
        if (idx < 5u) set_canvas_rgb(BG_PRESETS[idx]);
        g_ui_dirty = 1;
    }

    if (evt & 0x40u) {
        clear_all_stickmen();
        restore_save_metadata();
    }
}

static void step_play_mode(uint32_t pad, uint32_t pressed, uint32_t rep) {
    // X -> Open Element Menu! (Item 2)
    if (pressed & BTN_X) {
        g_mode = UI_ELEM_MENU;
        g_menu_on_tabs = 0;
        g_menu_combo_guard = 0;
        g_menu_ignore_x_rel = 1;
        g_menu_toast = 0;
        g_menu_toast_timer = 0;
        g_ui_dirty = 1;
        sync_hw_ctrl();
        return;
    }

    // SELECT -> Open Console & D-pad OSK! (Item 2)
    if (pressed & BTN_SELECT) {
        g_mode = UI_CONSOLE;
        g_ui_dirty = 1;
        sync_hw_ctrl();
        return;
    }

    // START -> Pause / Resume
    if (pressed & BTN_START) {
        g_paused = !g_paused;
        g_ui_dirty = 1;
        sync_hw_ctrl();
    }

    // If D-pad is currently controlling STKM or STK2 (Item 6):
    if (g_stkm_ctrl != 0) {
        // Pressing L or R deselects Stickman and returns D-pad to the cursor!
        if (pressed & (BTN_L | BTN_R)) {
            int sid = g_stkm_ctrl - 1;
            if (g_stickmen[sid].active) {
                g_cx = g_stickmen[sid].x;
                g_cy = g_stickmen[sid].y - 3;
            }
            g_stkm_ctrl = 0;
            g_stkm_hover_ticks = 0;
            g_ui_dirty = 1;
            sync_hw_ctrl();
        }
        return;
    }

    // L / R -> Decrease / Increase Brush Size (0..16, 0 = exact 1 sand-particle size!)
    if ((pressed | rep) & BTN_L) {
        if (g_brush_r > 0) { g_brush_r--; g_ui_dirty = 1; sync_hw_ctrl(); }
    }
    if ((pressed | rep) & BTN_R) {
        if (g_brush_r < 16) { g_brush_r++; g_ui_dirty = 1; sync_hw_ctrl(); }
    }

    // Smooth D-pad cursor acceleration
    int dpad_active = (pad & (BTN_LEFT | BTN_RIGHT | BTN_UP | BTN_DOWN)) != 0;
    if (dpad_active) { if (g_dpad_hold < 60) g_dpad_hold++; }
    else g_dpad_hold = 0;
    int speed = (g_dpad_hold <= 10) ? 1 : (g_dpad_hold <= 24) ? 2 : 3;

    int dx = 0, dy = 0;
    if (pad & BTN_LEFT)  dx -= speed;
    if (pad & BTN_RIGHT) dx += speed;
    if (pad & BTN_UP)    dy -= speed;
    if (pad & BTN_DOWN)  dy += speed;

    uint32_t pad_type = (hw_read_pad() >> 28) & 0xFu;
    uint32_t joy = hw_read_joy();
    if (pad_type == 3u || (pad_type == 0u && joy != 0u)) {
        int jx = (int)(joy & 0xFFu) - 128;
        int jy = (int)((joy >> 8) & 0xFFu) - 128;
        if (jx < -36) dx -= (jx < -90) ? 3 : 1;
        if (jx >  36) dx += (jx >  90) ? 3 : 1;
        if (jy < -36) dy -= (jy < -90) ? 3 : 1;
        if (jy >  36) dy += (jy >  90) ? 3 : 1;
    }

    g_prev_cx = g_cx; g_prev_cy = g_cy;
    g_cx += dx; g_cy += dy;
    if (g_cx < 0) g_cx = 0;
    if (g_cx >= SIM_W) g_cx = SIM_W - 1;
    if (g_cy < 0) g_cy = 0;
    if (g_cy >= SIM_H) g_cy = SIM_H - 1;
    hw_write_cursor((uint8_t)g_cx, (uint8_t)g_cy);

    // 2-Second Cursor Hover over STKM or STK2 -> D-Pad automatically takes control! (Item 6)
    int hover_found = 0;
    for (int sidx = 0; sidx < 2; sidx++) {
        if (!g_stickmen[sidx].active) continue;
        int hx = g_cx - g_stickmen[sidx].x; if (hx < 0) hx = -hx;
        int hy = g_cy - (g_stickmen[sidx].y - 3); if (hy < 0) hy = -hy;
        if (hx <= 5 && hy <= 5) { hover_found = sidx + 1; break; }
    }
    if (hover_found != 0 && !(pad & (BTN_A | BTN_B | BTN_Y))) {
        if (g_stkm_hover_id == hover_found) {
            g_stkm_hover_ticks++;
            if (g_stkm_hover_ticks >= 120) { // Exact 2.0 seconds @ 60 FPS!
                g_stkm_ctrl = hover_found;
                g_stkm_hover_ticks = 0;
                g_ui_dirty = 1;
                sync_hw_ctrl();
                return;
            }
        } else {
            g_stkm_hover_id = hover_found;
            g_stkm_hover_ticks = 1;
        }
    } else {
        g_stkm_hover_id = 0;
        g_stkm_hover_ticks = 0;
    }

    // Draw with A (Primary), B (Secondary), or Y (Tertiary)
    if (pad & BTN_A)      apply_stroke(g_prev_cx, g_prev_cy, g_cx, g_cy, g_elem_pri);
    else if (pad & BTN_B) apply_stroke(g_prev_cx, g_prev_cy, g_cx, g_cy, g_elem_sec);
    else if (pad & BTN_Y) apply_stroke(g_prev_cx, g_prev_cy, g_cx, g_cy, g_elem_tri);
}

static void step_elem_menu(uint32_t pad, uint32_t pressed, uint32_t released, uint32_t rep) {
    uint32_t nav = pressed | rep;
    if (g_menu_toast_timer > 0) {
        g_menu_toast_timer--;
        if (g_menu_toast_timer == 0) g_ui_dirty = 1;
    }

    int count = cat_get_count(g_menu_cat);

    // Item 6a: A + X pressed together toggles Favorite WITHOUT closing Element Menu!
    if (!g_menu_on_tabs && count > 0 &&
        (((pad & BTN_A) && (pressed & BTN_X)) || ((pad & BTN_X) && (pressed & BTN_A)))) {
        uint8_t picked = cat_get_item(g_menu_cat, g_menu_idx);
        int res = toggle_favorite(picked);
        g_menu_combo_guard = 1;
        g_menu_toast = (res > 0) ? "Pinned to Favorites (FAV)!" : (res < 0) ? "Removed from Favorites." : "Favorites full (max 16).";
        g_menu_toast_timer = 90;
        g_ui_dirty = 1;
        return;
    }

    // Item 3a: ONLY X button closes the Element Menu (fires cleanly on X release if not A+X!)
    if (released & BTN_X) {
        if (g_menu_ignore_x_rel) {
            g_menu_ignore_x_rel = 0;
        } else if (g_menu_combo_guard) {
            g_menu_combo_guard = 0;
        } else {
            g_mode = UI_PLAY;
            ovl_clear_sim_area();
            g_ui_dirty = 1;
            sync_hw_ctrl();
            return;
        }
    }
    if ((pressed & BTN_X) && !(pad & BTN_A)) {
        g_menu_ignore_x_rel = 0;
        g_menu_combo_guard = 0;
    }

    // START opens Canvas Color Wheel directly from Element Menu
    if (pressed & BTN_START) {
        g_mode = UI_COLOR_PICKER;
        g_ui_dirty = 1;
        sync_hw_ctrl();
        return;
    }

    // SELECT cycles Brush Shape (CIR / SQR / 1PX) inside Element Menu
    if (pressed & BTN_SELECT) {
        g_brush_shape = (g_brush_shape + 1) % 3;
        g_ui_dirty = 1;
        sync_hw_ctrl();
        return;
    }

    // L / R switch categories from anywhere
    if (nav & BTN_L) { g_menu_cat = (g_menu_cat + CAT_COUNT - 1) % CAT_COUNT; g_menu_idx = 0; g_ui_dirty = 1; }
    if (nav & BTN_R) { g_menu_cat = (g_menu_cat + 1) % CAT_COUNT;             g_menu_idx = 0; g_ui_dirty = 1; }
    count = cat_get_count(g_menu_cat);

    if (g_menu_on_tabs) {
        if (nav & BTN_LEFT)  { g_menu_cat = (g_menu_cat + CAT_COUNT - 1) % CAT_COUNT; g_menu_idx = 0; g_ui_dirty = 1; }
        if (nav & BTN_RIGHT) { g_menu_cat = (g_menu_cat + 1) % CAT_COUNT;             g_menu_idx = 0; g_ui_dirty = 1; }
        if ((nav & BTN_DOWN) || (pressed & BTN_A)) {
            if (cat_get_count(g_menu_cat) > 0) {
                g_menu_on_tabs = 0;
                g_menu_idx = 0;
                g_ui_dirty = 1;
            }
        }
        return;
    }

    if (count == 0) {
        if (nav & (BTN_UP | BTN_LEFT | BTN_RIGHT)) { g_menu_on_tabs = 1; g_ui_dirty = 1; }
        return;
    }

    // 4-column Element Grid Navigation
    if (nav & BTN_LEFT) {
        g_menu_idx = (g_menu_idx > 0) ? (g_menu_idx - 1) : (count - 1);
        g_ui_dirty = 1;
    }
    if (nav & BTN_RIGHT) {
        g_menu_idx = (g_menu_idx + 1 < count) ? (g_menu_idx + 1) : 0;
        g_ui_dirty = 1;
    }
    if (nav & BTN_UP) {
        if (g_menu_idx < 4) g_menu_on_tabs = 1;
        else                g_menu_idx -= 4;
        g_ui_dirty = 1;
    }
    if (nav & BTN_DOWN) {
        if (g_menu_idx + 4 < count) g_menu_idx += 4;
        else if (g_menu_idx < count - 1) g_menu_idx = count - 1;
        g_ui_dirty = 1;
    }

    // Item 3a: Pressing A, B, or Y JUST maps the element and STAYS in the Element Menu!
    uint8_t picked = cat_get_item(g_menu_cat, g_menu_idx);
    if ((pressed & BTN_A) && !(pad & BTN_X)) {
        if (picked == TOOL_BGCOL) {
            g_mode = UI_COLOR_PICKER;
            g_ui_dirty = 1;
            sync_hw_ctrl();
            return;
        }
        g_elem_pri = picked;
        // If STKM or STK2 is already alive on canvas and user selects it, arm D-pad control!
        if (picked == PT_STKM && g_stickmen[0].active) g_stkm_ctrl = 1;
        if (picked == PT_STK2 && g_stickmen[1].active) g_stkm_ctrl = 2;
        g_ui_dirty = 1;
    } else if (pressed & BTN_B) {
        if (picked != TOOL_BGCOL) {
            g_elem_sec = picked;
            g_ui_dirty = 1;
        }
    } else if (pressed & BTN_Y) {
        if (picked != TOOL_BGCOL) {
            g_elem_tri = picked;
            g_ui_dirty = 1;
        }
    }
}

static void step_color_picker(uint32_t pressed, uint32_t rep) {
    uint32_t nav = pressed | rep;

    if (pressed & (BTN_B | BTN_X | BTN_SELECT)) {
        g_mode = UI_ELEM_MENU;
        g_menu_ignore_x_rel = (pressed & BTN_X) ? 1 : 0;
        g_ui_dirty = 1;
        sync_hw_ctrl();
        return;
    }
    if (pressed & (BTN_A | BTN_START)) {
        if (g_cp_row == 0 && g_cp_col < 5)
            set_canvas_rgb(BG_PRESETS[g_cp_col]);
        else if (g_cp_row >= 1 && g_cp_row <= 3 && g_cp_col < 8)
            set_canvas_rgb(WHEEL_RGB[g_cp_row - 1][g_cp_col]);
        g_mode = UI_PLAY;
        ovl_clear_sim_area();
        g_ui_dirty = 1;
        sync_hw_ctrl();
        return;
    }

    if (nav & BTN_UP)   { g_cp_row = (g_cp_row > 0) ? (g_cp_row - 1) : 6; g_ui_dirty = 1; }
    if (nav & BTN_DOWN) { g_cp_row = (g_cp_row < 6) ? (g_cp_row + 1) : 0; g_ui_dirty = 1; }

    if (g_cp_row == 0) {
        if (g_cp_col > 4) g_cp_col = 4;
        if (nav & BTN_LEFT)  { g_cp_col = (g_cp_col > 0) ? (g_cp_col - 1) : 4; set_canvas_rgb(BG_PRESETS[g_cp_col]); g_ui_dirty = 1; }
        if (nav & BTN_RIGHT) { g_cp_col = (g_cp_col < 4) ? (g_cp_col + 1) : 0; set_canvas_rgb(BG_PRESETS[g_cp_col]); g_ui_dirty = 1; }
        if (nav & (BTN_UP | BTN_DOWN)) set_canvas_rgb(BG_PRESETS[g_cp_col]);
    } else if (g_cp_row >= 1 && g_cp_row <= 3) {
        if (g_cp_col > 7) g_cp_col = 7;
        if (nav & BTN_LEFT)  { g_cp_col = (g_cp_col > 0) ? (g_cp_col - 1) : 7; set_canvas_rgb(WHEEL_RGB[g_cp_row - 1][g_cp_col]); g_ui_dirty = 1; }
        if (nav & BTN_RIGHT) { g_cp_col = (g_cp_col < 7) ? (g_cp_col + 1) : 0; set_canvas_rgb(WHEEL_RGB[g_cp_row - 1][g_cp_col]); g_ui_dirty = 1; }
        if (nav & (BTN_UP | BTN_DOWN)) set_canvas_rgb(WHEEL_RGB[g_cp_row - 1][g_cp_col]);
    } else {
        int ch = g_cp_row - 4;
        int shift = (2 - ch) * 8;
        int val = (int)((g_canvas_rgb >> shift) & 0xFFu);
        int changed = 0;
        if (nav & BTN_LEFT)  { val -= 8; if (val < 0) val = 0; changed = 1; }
        if (nav & BTN_RIGHT) { val += 8; if (val > 255) val = 255; changed = 1; }
        if (changed) {
            uint32_t mask = ~(0xFFu << shift);
            set_canvas_rgb((g_canvas_rgb & mask) | ((uint32_t)val << shift));
            g_ui_dirty = 1;
        }
    }
}

static void step_console_mode(uint32_t pressed, uint32_t rep) {
    uint32_t nav = pressed | rep;

    // SELECT closes Console & OSK (Item 2)
    if (pressed & BTN_SELECT) {
        g_mode = UI_PLAY;
        ovl_clear_sim_area();
        g_ui_dirty = 1;
        sync_hw_ctrl();
        return;
    }

    int hk;
    while ((hk = hw_poll_host_key()) != 0) {
        if (hk == 27) {
            g_mode = UI_PLAY; ovl_clear_sim_area(); g_ui_dirty = 1; sync_hw_ctrl(); return;
        } else if (hk == '\r' || hk == '\n') {
            con_exec(g_con_in); g_con_in_len = 0; g_con_in[0] = '\0';
        } else if (hk == 8 || hk == 127) con_backspace();
        else if (hk >= 32 && hk <= 126)  con_insert_char((char)hk);
    }

    int max_c = (g_osk_row == 0) ? 9 : 11;
    if (nav & BTN_UP)    { g_osk_row = (g_osk_row + OSK_ROWS - 1) % OSK_ROWS; g_ui_dirty = 1; }
    if (nav & BTN_DOWN)  { g_osk_row = (g_osk_row + 1) % OSK_ROWS;            g_ui_dirty = 1; }
    max_c = (g_osk_row == 0) ? 9 : 11;
    if (g_osk_col > max_c) g_osk_col = max_c;
    if (nav & BTN_LEFT)  { g_osk_col = (g_osk_col == 0) ? max_c : g_osk_col - 1; g_ui_dirty = 1; }
    if (nav & BTN_RIGHT) { g_osk_col = (g_osk_col >= max_c) ? 0 : g_osk_col + 1; g_ui_dirty = 1; }

    if (pressed & BTN_A)     osk_press_current();
    if (pressed & BTN_B)     con_backspace();
    if (pressed & BTN_X)     con_insert_char(' ');
    if (pressed & BTN_Y)     { g_osk_shift = !g_osk_shift; g_ui_dirty = 1; }
    if (pressed & BTN_START) { con_exec(g_con_in); g_con_in_len = 0; g_con_in[0] = '\0'; }
    if ((pressed & BTN_L) && g_con_hist_cnt > 0) {
        if (g_con_hist_pos > 0) g_con_hist_pos--;
        s_copy(g_con_in, g_con_hist[g_con_hist_pos], CON_MAXLEN);
        g_con_in_len = s_len(g_con_in); g_ui_dirty = 1;
    }
    if ((pressed & BTN_R) && g_con_hist_cnt > 0) {
        if (g_con_hist_pos + 1 < g_con_hist_cnt) {
            g_con_hist_pos++;
            s_copy(g_con_in, g_con_hist[g_con_hist_pos], CON_MAXLEN);
            g_con_in_len = s_len(g_con_in);
        } else { g_con_hist_pos = g_con_hist_cnt; g_con_in_len = 0; g_con_in[0] = '\0'; }
        g_ui_dirty = 1;
    }
}

// ============================================================================
// Main Entry Point
// ============================================================================
#ifdef HOST_SIM
int pt_firmware_main(void)
#else
int main(void)
#endif
{
    ovl_clear_all();
    clear_all_stickmen();
    set_canvas_rgb(0x000000u);
    sync_hw_ctrl();

    con_print("openfpga-PowderToy v2.1 (60 FPS HW Core)", COL_CYAN);
    con_print("93 elems | 1px Walls | FAV | SPEC | STKM", COL_GRAY);
    con_print("X:Menu | SEL:OSK | L/R:Size | A/B/Y:Draw", COL_GREEN);

    load_demo_scene();
    g_ui_dirty = 1;

    while (hw_wait_vblank()) {
        handle_interact_events();

        uint32_t pad      = hw_read_pad() & 0xFFFFu;
        uint32_t pressed  = pad & ~g_prev_pad;
        uint32_t released = g_prev_pad & ~pad;

        uint32_t dir_mask = BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT | BTN_L | BTN_R;
        uint32_t rep = 0;
        if (pad & dir_mask) {
            g_repeat_cnt++;
            if (g_repeat_cnt > 18 && ((g_repeat_cnt & 3u) == 0))
                rep = pad & dir_mask;
        } else {
            g_repeat_cnt = 0;
        }
        g_prev_pad = pad;

        if (g_mode == UI_PLAY) {
            int hk = hw_poll_host_key();
            if (hk == '`' || hk == '~' || hk == '\t') {
                g_mode = UI_CONSOLE; g_ui_dirty = 1; sync_hw_ctrl();
            } else {
                step_play_mode(pad, pressed, rep);
            }
        } else if (g_mode == UI_ELEM_MENU) {
            step_elem_menu(pad, pressed, released, rep);
        } else if (g_mode == UI_COLOR_PICKER) {
            step_color_picker(pressed, rep);
        } else if (g_mode == UI_CONSOLE) {
            step_console_mode(pressed, rep);
        }

        // Update playable Stickmen & AI Fighters at 60 Hz!
        update_stickmen(pad);

        if (g_ui_dirty) {
            render_bottom_hud();
            if (g_mode == UI_ELEM_MENU) render_elem_menu();
            else if (g_mode == UI_COLOR_PICKER) render_color_picker();
            else if (g_mode == UI_CONSOLE) render_console_and_osk();
            g_ui_dirty = 0;
        }

        if (g_mode == UI_PLAY) {
            render_hover_inspector();
        }
    }
    return 0;
}
