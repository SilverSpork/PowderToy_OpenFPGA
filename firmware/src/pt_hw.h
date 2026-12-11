#pragma once
#include <stdint.h>

// Shared constants matching fpga/rtl/pt_pkg.sv (400x360 exact 4x = 1600x1440 10:9)
#define SIM_W      200
#define SIM_H      168
#define AIR_W      50
#define AIR_H      42
#define OVL_COLS   50
#define OVL_ROWS   30
#define OVL_STRIDE 64

// 7-bit temperature scale: degC = temp * 16 - 200 (14 = 24 C, 127 = 1832 C)
#define TEMP_LN2    1
#define TEMP_FREEZE 12
#define TEMP_ROOM   14
#define TEMP_WAX    16
#define TEMP_BOIL   19
#define TEMP_IGNITE 31
#define TEMP_HOT    68
#define TEMP_MELT   85
#define TEMP_PLASMA 125

// Display views
#define VIEW_FIRE     0
#define VIEW_STANDARD 1
#define VIEW_HEAT     2
#define VIEW_PRESSURE 3
#define VIEW_VELOCITY 4

// Gravity modes
#define GRAV_DOWN 0
#define GRAV_OFF  1
#define GRAV_UP   2

// Analogue Pocket cont1_key bits (verified on Pocket hardware: bit4=B, bit5=A!)
#define BTN_UP     (1u << 0)
#define BTN_DOWN   (1u << 1)
#define BTN_LEFT   (1u << 2)
#define BTN_RIGHT  (1u << 3)
#define BTN_B      (1u << 4)
#define BTN_A      (1u << 5)
#define BTN_X      (1u << 6)
#define BTN_Y      (1u << 7)
#define BTN_L      (1u << 8)
#define BTN_R      (1u << 9)
#define BTN_L2     (1u << 10)
#define BTN_R2     (1u << 11)
#define BTN_SELECT (1u << 14)
#define BTN_START  (1u << 15)

// UI palette indices (matches video_renderer.sv ui_color())
#define COL_TRANS   0
#define COL_DARK    1
#define COL_MID     2
#define COL_BORDER  3
#define COL_GRAY    4
#define COL_WHITE   5
#define COL_YELLOW  6
#define COL_ORANGE  7
#define COL_BLUE    8
#define COL_GREEN   9
#define COL_CYAN    10
#define COL_MAGENTA 11
#define COL_RED     12
#define COL_SAND    13
#define COL_INDIGO  14
#define COL_PUREW   15
#define COL_CONSOLE COL_DARK

// 30-bit Cell packing helpers (matches pt_pkg.sv)
static inline uint32_t pt_make_cell(uint32_t type, uint32_t ctype, uint32_t temp,
                                    uint32_t life, uint32_t deco) {
    return (type & 0x7Fu)
         | ((ctype & 0x7Fu) << 7)
         | ((temp & 0x7Fu) << 14)
         | ((life & 0x1Fu) << 21)
         | ((deco & 0x07u) << 26);
}

static inline uint32_t cell_type(uint32_t c)  { return c & 0x7Fu; }
static inline uint32_t cell_ctype(uint32_t c) { return (c >> 7) & 0x7Fu; }
static inline uint32_t cell_temp(uint32_t c)  { return (c >> 14) & 0x7Fu; }
static inline uint32_t cell_life(uint32_t c)  { return (c >> 21) & 0x1Fu; }
static inline uint32_t cell_deco(uint32_t c)  { return (c >> 26) & 0x07u; }

static inline uint16_t ovl_entry(uint8_t ch, uint8_t fg, uint8_t bg, uint8_t solid) {
    return (uint16_t)((ch & 0x7Fu) | ((solid & 1u) << 7) | ((fg & 0xFu) << 8) | ((bg & 0xFu) << 12));
}

static inline uint32_t pack_air_inj(int dp, int dvx, int dvy) {
    return ((uint32_t)(dp & 0xFFF)) | (((uint32_t)(dvx & 0x3FF)) << 12) | (((uint32_t)(dvy & 0x3FF)) << 22);
}

#ifdef HOST_SIM
// Desktop SDL2 co-simulator backend (implemented in sim/pt_sim.cpp)
uint32_t hw_read_ctrl(void);
void     hw_write_ctrl(uint32_t v);
void     hw_write_cmd(uint32_t v);
void     hw_write_cursor(uint8_t x, uint8_t y);
void     hw_write_canvas_rgb(uint32_t rgb);
uint32_t hw_read_canvas_rgb(void);
uint32_t hw_read_pad(void);
uint32_t hw_read_joy(void);
uint32_t hw_read_frame(void);
uint32_t hw_read_interact_evt(void);
uint32_t hw_read_interact_cfg(void);
uint32_t hw_read_air(uint8_t ax, uint8_t ay);
void     hw_inject_air(uint8_t ax, uint8_t ay, int dp, int dvx, int dvy);
uint32_t hw_read_rng(void);
void     hw_set_ovl(int col, int row, uint16_t val);
uint32_t hw_get_cell(int x, int y);
void     hw_set_cell(int x, int y, uint32_t val);
uint32_t hw_get_cell_raw(int x, int y);
void     hw_set_cell_raw(int x, int y, uint32_t val);
uint8_t  hw_get_wall(int x, int y);
void     hw_set_wall(int x, int y, uint8_t wt);
int      hw_poll_host_key(void);
int      hw_wait_vblank(void);
#else
// Bare-metal RV32I FPGA MMIO pointers
#define MMIO_BASE 0x10000000u
#define OVL_BASE  0x20000000u
#define CELL_BASE 0x30000000u
#define WALL_BASE 0x40000000u

#define REG_CTRL         (*(volatile uint32_t *)(MMIO_BASE + 0x00u))
#define REG_CMD          (*(volatile uint32_t *)(MMIO_BASE + 0x04u))
#define REG_CURSOR       (*(volatile uint32_t *)(MMIO_BASE + 0x08u))
#define REG_PAD1         (*(volatile uint32_t *)(MMIO_BASE + 0x0Cu))
#define REG_JOY1         (*(volatile uint32_t *)(MMIO_BASE + 0x10u))
#define REG_FRAME        (*(volatile uint32_t *)(MMIO_BASE + 0x14u))
#define REG_INTERACT_EVT (*(volatile uint32_t *)(MMIO_BASE + 0x18u))
#define REG_INTERACT_CFG (*(volatile uint32_t *)(MMIO_BASE + 0x1Cu))
#define REG_AIR_ADDR     (*(volatile uint32_t *)(MMIO_BASE + 0x20u))
#define REG_AIR_DATA     (*(volatile uint32_t *)(MMIO_BASE + 0x24u))
#define REG_RNG          (*(volatile uint32_t *)(MMIO_BASE + 0x28u))
#define REG_STATUS       (*(volatile uint32_t *)(MMIO_BASE + 0x2Cu))
#define REG_CANVAS_RGB   (*(volatile uint32_t *)(MMIO_BASE + 0x30u))

static inline uint32_t hw_read_ctrl(void)               { return REG_CTRL; }
static inline void     hw_write_ctrl(uint32_t v)        { REG_CTRL = v; }
static inline void     hw_write_cmd(uint32_t v)         { REG_CMD = v; }
static inline void     hw_write_cursor(uint8_t x, uint8_t y) { REG_CURSOR = (uint32_t)x | ((uint32_t)y << 8); }
static inline void     hw_write_canvas_rgb(uint32_t rgb){ REG_CANVAS_RGB = rgb & 0xFFFFFFu; }
static inline uint32_t hw_read_canvas_rgb(void)         { return REG_CANVAS_RGB & 0xFFFFFFu; }
static inline uint32_t hw_read_pad(void)                { return REG_PAD1; }
static inline uint32_t hw_read_joy(void)                { return REG_JOY1; }
static inline uint32_t hw_read_frame(void)              { return REG_FRAME; }
static inline uint32_t hw_read_interact_evt(void)       { return REG_INTERACT_EVT; }
static inline uint32_t hw_read_interact_cfg(void)       { return REG_INTERACT_CFG; }
static inline uint32_t hw_read_air(uint8_t ax, uint8_t ay) {
    REG_AIR_ADDR = (uint32_t)(ax & 63u) | ((uint32_t)(ay & 63u) << 8);
    return REG_AIR_DATA;
}
static inline void hw_inject_air(uint8_t ax, uint8_t ay, int dp, int dvx, int dvy) {
    REG_AIR_ADDR = (uint32_t)(ax & 63u) | ((uint32_t)(ay & 63u) << 8);
    REG_AIR_DATA = pack_air_inj(dp, dvx, dvy);
}
static inline uint32_t hw_read_rng(void)                { return REG_RNG; }
static inline void     hw_set_ovl(int col, int row, uint16_t val) {
    if ((unsigned)col < OVL_COLS && (unsigned)row < OVL_ROWS)
        ((volatile uint32_t *)OVL_BASE)[row * OVL_STRIDE + col] = val;
}
static inline uint32_t hw_get_cell(int x, int y) {
    if ((unsigned)x >= SIM_W || (unsigned)y >= SIM_H) return 0;
    return ((volatile uint32_t *)CELL_BASE)[(y << 8) | x];
}
static inline void hw_set_cell(int x, int y, uint32_t val) {
    if ((unsigned)x >= SIM_W || (unsigned)y >= SIM_H) return;
    ((volatile uint32_t *)CELL_BASE)[(y << 8) | x] = val;
}
static inline uint32_t hw_get_cell_raw(int x, int y) {
    if ((unsigned)x >= 256u || (unsigned)y >= SIM_H) return 0;
    return ((volatile uint32_t *)CELL_BASE)[(y << 8) | x];
}
static inline void hw_set_cell_raw(int x, int y, uint32_t val) {
    if ((unsigned)x >= 256u || (unsigned)y >= SIM_H) return;
    ((volatile uint32_t *)CELL_BASE)[(y << 8) | x] = val;
}
// FULL 200x168 1-particle-resolution Wall RAM (256-stride!)
static inline uint8_t hw_get_wall(int x, int y) {
    if ((unsigned)x >= SIM_W || (unsigned)y >= SIM_H) return 0;
    return (uint8_t)(((volatile uint32_t *)WALL_BASE)[(y << 8) | x] & 0xFu);
}
static inline void hw_set_wall(int x, int y, uint8_t wt) {
    if ((unsigned)x >= SIM_W || (unsigned)y >= SIM_H) return;
    ((volatile uint32_t *)WALL_BASE)[(y << 8) | x] = (uint32_t)(wt & 0xFu);
}
static inline int hw_poll_host_key(void) { return 0; }
static inline int hw_wait_vblank(void) {
    uint32_t f = REG_FRAME;
    while (REG_FRAME == f) { }
    return 1;
}
#endif
