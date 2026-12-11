// openfpga-PowderToy Desktop SDL2 Co-Simulator (v2.0)
// Runs the EXACT same firmware/src/main.c against a bit-accurate model of
// elem_rom (84 elements), wall_ram (50x42 halftone walls), air_engine (Air+AmbHeat+NewtGrav),
// bloom_engine (50x42 RGB555), sim_engine (200x168), overlay_ram (50x30), and video_renderer (400x360).
//
// Controls on PC (mirrors Analogue Pocket v2.0 + optional direct keyboard in Console):
//   Arrows / WASD : D-pad (move cursor / navigate Element Menu / Color Wheel / OSK)
//   Z / Space / LMB : A (Draw Primary / OSK press / Map A)
//   X / RMB       : B (Draw Secondary / Eraser / Map B / Backspace)
//   Shift / MMB   : Y (Draw Tertiary / Map Y / OSK Shift)
//   E             : X (Open/Close Console & OSK / Brush Shape in Menu)
//   C             : Select (Open/Close Element Menu!)
//   Q / [         : L (Brush Size - / Prev Category / History prev)
//   R / ]         : R (Brush Size + / Next Category / History next)
//   Enter         : Start (Pause/Resume / Canvas Color Wheel in Menu / Console Run)
//   F5 / F9       : Save / Load .ptw (0x2A000 = 172,032 bytes w/ Canvas Color + Walls!)
//   F12           : Save PPM screenshot

#include <SDL2/SDL.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern "C" {
#define HOST_SIM
#include "../firmware/src/pt_hw.h"
#include "../firmware/src/elements.h"
int pt_firmware_main(void);
}
#include "font8x8.h"

static constexpr int VID_W     = 400;
static constexpr int VID_H     = 360;
static constexpr int SIM_VID_H = 336;
static constexpr int BLM_W     = 50;
static constexpr int BLM_H     = 42;

// Hardware state mirrors (256-stride matching Pocket .ptw / .sta 0x2A000 format!)
static uint32_t g_cells[SIM_H][256];
static uint8_t  g_walls[SIM_H][SIM_W];
static uint8_t  g_portal_elem = PT_NONE;
static int16_t  g_air_p[2][AIR_H][AIR_W];
static int16_t  g_air_vx[2][AIR_H][AIR_W];
static int16_t  g_air_vy[2][AIR_H][AIR_W];
static uint8_t  g_aheat[2][AIR_H][AIR_W];
static int8_t   g_gpot[2][AIR_H][AIR_W];
static int      g_air_buf = 0;

static uint8_t  g_blm_r[2][BLM_H][BLM_W], g_blm_g[2][BLM_H][BLM_W], g_blm_b[2][BLM_H][BLM_W];
static int      g_blm_buf = 0;
static uint16_t g_ovl[OVL_ROWS][OVL_COLS];
static uint32_t g_fb[VID_H * VID_W];

static uint32_t g_ctrl = (1u << 1) | (1u << 2) | (1u << 8) | (4u << 11) | (1u << 18) | (1u << 20);
static uint32_t g_canvas_rgb = 0x000000u;
static uint8_t  g_cur_x = 100, g_cur_y = 84;
static uint32_t g_pad = 0, g_joy = 0x80808080u;
static uint32_t g_frame = 0;
static uint32_t g_rng = 0x50542026u;
static uint32_t g_parity = 0;
static int      g_scan_dir = 0;
static uint32_t g_pending_evt = 0;
static uint32_t g_interact_cfg = 0;
static int      g_host_keys[32];
static int      g_hk_rd = 0, g_hk_wr = 0;

static SDL_Window   *g_win = nullptr;
static SDL_Renderer *g_ren = nullptr;
static SDL_Texture  *g_tex = nullptr;
static int           g_headless = 0;
static int           g_max_frames = 0;
static const char   *g_dump_ppm = nullptr;

struct HwElem {
    uint8_t cls, den, flam, cond, expl, ind, glow, hc, def_temp;
    uint32_t rgb;
};
enum { CLS_NONE=0, CLS_SOLID=1, CLS_POWDER=2, CLS_LIQUID=3, CLS_GAS=4, CLS_ENERGY=5 };

static HwElem g_er[128];

static void init_elem_rom() {
    memset(g_er, 0, sizeof(g_er));
    auto set = [&](int id, uint8_t cls, uint8_t den, uint8_t fl, uint8_t co, uint8_t ex,
                   uint8_t in, uint8_t gl, uint8_t hc, uint8_t dt, uint32_t rgb) {
        g_er[id] = {cls, den, fl, co, ex, in, gl, hc, dt, rgb};
    };
    // Solids (1..16)
    set(PT_WALL, CLS_SOLID, 15, 0,0,0,1,0,0, 14, 0x808080);
    set(PT_STNE, CLS_SOLID, 14, 0,0,0,0,0,1, 14, 0xA0A0A0);
    set(PT_WOOD, CLS_SOLID, 12, 1,0,0,0,0,1, 14, 0x9C6B30);
    set(PT_GLAS, CLS_SOLID, 14, 0,0,0,1,0,1, 14, 0x486070);
    set(PT_METL, CLS_SOLID, 15, 0,1,0,0,0,3, 14, 0x505874);
    set(PT_BRMT, CLS_SOLID, 14, 0,1,0,0,0,3, 14, 0x745864);
    set(PT_ICE , CLS_SOLID, 12, 0,0,0,0,0,2,  9, 0xA0E0FF);
    set(PT_INSL, CLS_SOLID, 13, 1,0,0,0,0,0, 14, 0xAA9990);
    set(PT_CLNE, CLS_SOLID, 15, 0,0,0,1,0,0, 14, 0xFFD010);
    set(PT_VOID, CLS_SOLID, 15, 0,0,0,1,0,0, 14, 0x881020);
    set(PT_DMND, CLS_SOLID, 15, 0,0,0,1,0,3, 14, 0xCCFFFF);
    set(PT_TTAN, CLS_SOLID, 15, 0,1,0,1,0,3, 14, 0x90A0A8);
    set(PT_COAL, CLS_SOLID, 13, 1,0,0,0,0,1, 14, 0x343434);
    set(PT_WAX , CLS_SOLID, 12, 1,0,0,0,0,1, 14, 0xF0F0C8);
    set(PT_SPNG, CLS_SOLID, 12, 1,0,0,0,0,1, 14, 0xFFCC30);
    set(PT_SHLD, CLS_SOLID, 15, 0,1,0,1,0,1, 14, 0xA0A0D0);
    // Powders (17..26)
    set(PT_DUST, CLS_POWDER, 9,  1,0,0,0,0,1, 14, 0xFFE0A0);
    set(PT_SAND, CLS_POWDER, 11, 0,0,0,0,0,1, 14, 0xE0C070);
    set(PT_GUNP, CLS_POWDER, 10, 1,0,1,0,0,1, 14, 0xC0C0D0);
    set(PT_SALT, CLS_POWDER, 10, 0,0,0,0,0,1, 14, 0xF0F0F8);
    set(PT_SNOW, CLS_POWDER, 8,  0,0,0,0,0,1,  9, 0xD8F4FF);
    set(PT_BCOL, CLS_POWDER, 10, 1,0,0,0,0,1, 14, 0x444444);
    set(PT_THRM, CLS_POWDER, 11, 1,0,0,0,0,1, 14, 0xA08090);
    set(PT_PLNT, CLS_SOLID,  11, 1,0,0,0,0,1, 14, 0x18A830);
    set(PT_YEST, CLS_POWDER, 9,  1,0,0,0,0,1, 14, 0xEEEEA0);
    set(PT_CLST, CLS_POWDER, 10, 0,0,0,0,0,1, 14, 0xC8A880);
    // Liquids (27..38)
    set(PT_WATR, CLS_LIQUID, 6, 0,1,0,0,0,2, 14, 0x2048E8);
    set(PT_OIL , CLS_LIQUID, 5, 1,0,0,0,0,1, 14, 0x504018);
    set(PT_LAVA, CLS_LIQUID, 7, 0,0,0,0,1,2,100, 0xFF5010);
    set(PT_ACID, CLS_LIQUID, 6, 0,0,0,0,1,1, 14, 0xE050FF);
    set(PT_NITR, CLS_LIQUID, 6, 1,0,1,0,0,1, 14, 0x20E020);
    set(PT_DESL, CLS_LIQUID, 5, 1,0,1,0,0,1, 14, 0x704018);
    set(PT_LN2 , CLS_LIQUID, 5, 0,0,0,0,0,3,  1, 0x80D0FF);
    set(PT_SLTW, CLS_LIQUID, 7, 0,1,0,0,0,2, 14, 0x4060F0);
    set(PT_MWAX, CLS_LIQUID, 5, 1,0,0,0,0,1, 18, 0xE0E0A0);
    set(PT_DEUT, CLS_LIQUID, 7, 0,0,0,0,1,2, 14, 0x002080);
    set(PT_GLOW, CLS_LIQUID, 6, 0,0,0,0,1,1, 14, 0x80FF40);
    set(PT_MERC, CLS_LIQUID, 9, 0,1,0,0,0,3, 14, 0x98A0A8);
    // Gases & Energy (39..48)
    set(PT_FIRE, CLS_GAS,    2, 0,0,0,0,1,3, 68, 0xFF4800);
    set(PT_SMKE, CLS_GAS,    2, 0,0,0,0,0,1, 26, 0x444444);
    set(PT_WTRV, CLS_GAS,    2, 0,0,0,0,0,1, 22, 0x98B0D0);
    set(PT_GAS , CLS_GAS,    3, 1,0,0,0,0,1, 14, 0xE0FF20);
    set(PT_HYGN, CLS_GAS,    1, 1,0,1,0,0,1, 14, 0x5070FF);
    set(PT_OXYG, CLS_GAS,    2, 0,0,0,0,0,1, 14, 0x80B8FF);
    set(PT_CO2 , CLS_GAS,    4, 0,0,0,0,0,1, 14, 0x666666);
    set(PT_PLSM, CLS_GAS,    1, 0,0,0,0,1,3,125, 0xC0A0FF);
    set(PT_NBLE, CLS_GAS,    2, 0,1,0,0,1,1, 14, 0xE05030);
    set(PT_FWRK, CLS_ENERGY, 8, 0,0,1,0,1,1, 70, 0xFF4080);
    // Explosives (49..53)
    set(PT_C4  , CLS_SOLID,  13, 1,0,1,0,0,1, 14, 0xFF80E0);
    set(PT_FUSE, CLS_SOLID,  12, 1,0,0,0,0,1, 14, 0x009000);
    set(PT_BOMB, CLS_POWDER, 11, 0,0,1,0,1,1, 14, 0xFFF288);
    set(PT_TNT , CLS_SOLID,  13, 1,0,1,0,0,1, 14, 0xD04030);
    set(PT_RBMB, CLS_POWDER, 10, 1,0,1,0,0,1, 14, 0xE02868);
    // Electronics (54..61)
    set(PT_SPRK, CLS_ENERGY, 15, 0,0,0,0,1,2, 16, 0xFFFF80);
    set(PT_PSCN, CLS_SOLID,  14, 0,1,0,0,0,2, 14, 0xC85050);
    set(PT_NSCN, CLS_SOLID,  14, 0,1,0,0,0,2, 14, 0x5050C8);
    set(PT_INST, CLS_SOLID,  14, 0,1,0,0,0,2, 14, 0xD0D0D0);
    set(PT_SWCH, CLS_SOLID,  14, 0,1,0,0,0,1, 14, 0x185020);
    set(PT_BTRY, CLS_SOLID,  15, 0,0,0,1,0,1, 14, 0x806030);
    set(PT_WIRE, CLS_SOLID,  14, 0,1,0,0,0,1, 14, 0xFF8800);
    set(PT_INWR, CLS_SOLID,  14, 0,1,0,0,0,0, 14, 0x585858);
    // Powered Materials (62..68)
    set(PT_HEAC, CLS_SOLID,  14, 0,1,0,0,0,3, 14, 0xC03020);
    set(PT_COOL, CLS_SOLID,  14, 0,1,0,0,0,3, 14, 0x2090D0);
    set(PT_LCRY, CLS_SOLID,  14, 0,0,0,0,0,1, 14, 0x305050);
    set(PT_FRAY, CLS_SOLID,  15, 0,1,0,1,0,1, 14, 0x20A8C8);
    set(PT_PCLN, CLS_SOLID,  15, 0,0,0,1,0,1, 14, 0x907010);
    set(PT_PVOD, CLS_SOLID,  15, 0,0,0,1,0,1, 14, 0x601030);
    set(PT_HSWC, CLS_SOLID,  14, 0,0,0,0,0,3, 14, 0x802020);
    // Sensors (69..71)
    set(PT_DTEC, CLS_SOLID,  14, 0,0,0,1,0,1, 14, 0xFFCC40);
    set(PT_TSNS, CLS_SOLID,  14, 0,0,0,1,0,1, 14, 0xFF4860);
    set(PT_PSNS, CLS_SOLID,  14, 0,0,0,1,0,1, 14, 0x4080FF);
    // Force (72..75)
    set(PT_BHOL, CLS_SOLID,  15, 0,0,0,1,1,1, 14, 0x281038);
    set(PT_WHOL, CLS_SOLID,  15, 0,0,0,1,1,1, 14, 0xE8F8FF);
    set(PT_GRAV, CLS_POWDER, 11, 0,0,0,0,1,1, 14, 0x20E0B0);
    set(PT_PUMP, CLS_SOLID,  15, 0,0,0,1,0,1, 14, 0x3058C0);
    // Radioactive (76..79)
    set(PT_URAN, CLS_POWDER, 12, 0,0,0,0,1,2, 14, 0x70A020);
    set(PT_PLUT, CLS_POWDER, 12, 0,0,0,0,1,2, 14, 0x388020);
    set(PT_NEUT, CLS_ENERGY, 1,  0,0,0,0,1,1, 20, 0x40FFE0);
    set(PT_PHOT, CLS_ENERGY, 1,  0,0,0,0,1,1, 14, 0xFFFFFF);
    // Life & Special (80..92)
    set(PT_GOL , CLS_SOLID,  10, 0,0,0,0,1,1, 14, 0x10C820);
    set(PT_VIRS, CLS_LIQUID, 6,  0,0,0,0,1,1, 14, 0xE020C0);
    set(PT_SOAP, CLS_LIQUID, 5,  0,0,0,0,0,1, 14, 0xE8F0FF);
    set(PT_PRTI, CLS_SOLID,  15, 0,0,0,1,1,1, 14, 0xFF8820);
    set(PT_PRTO, CLS_SOLID,  15, 0,0,0,1,1,1, 14, 0x2088FF);
    set(PT_BCLN, CLS_SOLID,  13, 0,0,0,0,0,1, 14, 0xFFD860);
    set(PT_CONV, CLS_SOLID,  15, 0,0,0,1,0,1, 14, 0x20C8A8);
    set(PT_VENT, CLS_SOLID,  15, 0,0,0,1,0,1, 14, 0x80D8FF);
    set(PT_VACU, CLS_SOLID,  15, 0,0,0,1,0,1, 14, 0x603090);
    set(PT_TRON, CLS_ENERGY, 10, 0,0,0,0,1,1, 14, 0x40FFFF);
    set(PT_STKM, CLS_SOLID,  15, 0,0,0,1,1,1, 14, 0xFFE0A8);
    set(PT_STK2, CLS_SOLID,  15, 0,0,0,1,1,1, 14, 0x80FFB0);
    set(PT_FIGH, CLS_SOLID,  15, 0,0,0,1,1,1, 14, 0xFF4848);
}

static inline uint32_t next_rng() {
    uint32_t b = ((g_rng >> 31) ^ (g_rng >> 21) ^ (g_rng >> 1) ^ g_rng) & 1u;
    g_rng = (g_rng << 1) | b;
    return g_rng;
}

static inline int clamp_i(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

static inline uint32_t mk(uint32_t t, uint32_t ct, uint32_t tp, uint32_t lf, uint32_t dc, uint32_t par) {
    return pt_make_cell(t, ct, tp, lf, dc) | ((par & 1u) << 29);
}

static bool wall_blocks(uint8_t wt, uint8_t cls) {
    switch (wt) {
        case WL_WALL: case WL_CNDTW: case WL_AIR: return true;
        case WL_LIQD:  return cls != CLS_LIQUID;
        case WL_POWDR: return cls != CLS_POWDER;
        case WL_GAS:   return cls != CLS_GAS;
        case WL_ENRGY: return cls != CLS_ENERGY;
        default:       return false;
    }
}

static void air_step() {
    int air_en = (g_ctrl >> 1) & 1;
    int amb_en = (g_ctrl >> 16) & 1;
    int ng_en  = (g_ctrl >> 17) & 1;
    int src = g_air_buf, dst = src ^ 1;

    for (int y = 0; y < AIR_H; y++) {
        for (int x = 0; x < AIR_W; x++) {
            uint8_t w = g_walls[(y << 2) + 1][(x << 2) + 1];
            bool border = (x == 0 || x == AIR_W - 1 || y == 0 || y == AIR_H - 1);
            bool blk = (w == WL_WALL || w == WL_CNDTW || w == WL_NOAIR);

            if ((!air_en && !ng_en) || border || blk) {
                g_air_p[dst][y][x] = g_air_vx[dst][y][x] = g_air_vy[dst][y][x] = 0;
            } else {
                int gfx = ng_en ? (g_gpot[src][y][x+1] - g_gpot[src][y][x-1]) : 0;
                int gfy = ng_en ? (g_gpot[src][y+1][x] - g_gpot[src][y-1][x]) : 0;

                int p_avg  = (g_air_p[src][y][x]*4 + g_air_p[src][y-1][x] + g_air_p[src][y+1][x] + g_air_p[src][y][x-1] + g_air_p[src][y][x+1]) >> 3;
                int div_v  = (g_air_vx[src][y][x-1] - g_air_vx[src][y][x+1] + g_air_vy[src][y-1][x] - g_air_vy[src][y+1][x]) >> 2;
                int p_new  = air_en ? (p_avg - (p_avg >> 6) + div_v) : 0;

                int vx_avg = (g_air_vx[src][y][x]*4 + g_air_vx[src][y-1][x] + g_air_vx[src][y+1][x] + g_air_vx[src][y][x-1] + g_air_vx[src][y][x+1]) >> 3;
                int dp_x   = air_en ? ((g_air_p[src][y][x-1] - g_air_p[src][y][x+1]) >> 2) : 0;
                int vx_new = vx_avg - (vx_avg >> 5) + dp_x + (w == WL_FAN ? 36 : 0) + gfx;

                int vy_avg = (g_air_vy[src][y][x]*4 + g_air_vy[src][y-1][x] + g_air_vy[src][y+1][x] + g_air_vy[src][y][x-1] + g_air_vy[src][y][x+1]) >> 3;
                int dp_y   = air_en ? ((g_air_p[src][y-1][x] - g_air_p[src][y+1][x]) >> 2) : 0;
                int vy_new = vy_avg - (vy_avg >> 5) + dp_y + gfy;

                g_air_p[dst][y][x]  = (int16_t)clamp_i(p_new,  -2040, 2040);
                g_air_vx[dst][y][x] = (int16_t)clamp_i(vx_new, -508,  508);
                g_air_vy[dst][y][x] = (int16_t)clamp_i(vy_new, -508,  508);
            }

            if (!amb_en || border) {
                g_aheat[dst][y][x] = TEMP_ROOM;
            } else {
                int hs = g_aheat[src][y][x]*4 + g_aheat[src][y-1][x] + g_aheat[src][y+1][x] + g_aheat[src][y][x-1] + g_aheat[src][y][x+1];
                g_aheat[dst][y][x] = (uint8_t)(hs >> 3);
            }

            if (!ng_en || border || w == WL_GRVTY) {
                g_gpot[dst][y][x] = 0;
            } else {
                int gs = g_gpot[src][y][x]*4 + g_gpot[src][y-1][x] + g_gpot[src][y+1][x] + g_gpot[src][y][x-1] + g_gpot[src][y][x+1];
                int ga = gs >> 3;
                if (ga > 1) ga--; else if (ga < -1) ga++; else ga = 0;
                g_gpot[dst][y][x] = (int8_t)clamp_i(ga, -126, 126);
            }
        }
    }
    g_air_buf = dst;
}

static bool can_disp(const HwElem &me, int nb_id) {
    if (nb_id == PT_NONE) return true;
    const HwElem &nb = g_er[nb_id];
    if (me.cls == CLS_POWDER && (nb.cls == CLS_LIQUID || nb.cls == CLS_GAS)) return true;
    if (me.cls == CLS_LIQUID && nb.cls == CLS_GAS) return true;
    if (me.cls == CLS_LIQUID && nb.cls == CLS_LIQUID && me.den > nb.den) return true;
    return false;
}

static void sim_step() {
    int air_en  = (g_ctrl >> 1) & 1;
    int heat_en = (g_ctrl >> 2) & 1;
    int amb_en  = (g_ctrl >> 16) & 1;
    int ng_en   = (g_ctrl >> 17) & 1;
    int grav    = (g_ctrl >> 3) & 3;
    g_scan_dir ^= 1;
    g_parity   ^= 1;

    int y0 = (grav == GRAV_UP) ? 0 : (SIM_H - 1);
    int y1 = (grav == GRAV_UP) ? SIM_H : -1;
    int yd = (grav == GRAV_UP) ? 1 : -1;

    for (int sy = y0; sy != y1; sy += yd) {
        for (int xi = 0; xi < SIM_W; xi++) {
            int sx = g_scan_dir ? xi : (SIM_W - 1 - xi);
            uint32_t c_self = g_cells[sy][sx];
            uint32_t st = cell_type(c_self);
            if (st == PT_NONE || ((c_self >> 29) & 1u) == g_parity) continue;

            uint8_t ws = g_walls[sy][sx];
            if (ws == WL_ABSRB) { g_cells[sy][sx] = 0; continue; }
            if (ws == WL_STASIS) { g_cells[sy][sx] = (c_self & ~(1u<<29)) | (g_parity<<29); continue; }
            if (st == PT_STKM || st == PT_STK2 || st == PT_FIGH) continue;

            uint32_t r = next_rng();
            const HwElem &se = g_er[st];
            int sct = cell_ctype(c_self), stp = cell_temp(c_self), sl = cell_life(c_self), sdc = cell_deco(c_self);

            int ap  = g_air_p[g_air_buf][sy >> 2][sx >> 2];
            int avx = g_air_vx[g_air_buf][sy >> 2][sx >> 2];
            int avy = g_air_vy[g_air_buf][sy >> 2][sx >> 2];
            int ah  = g_aheat[g_air_buf][sy >> 2][sx >> 2];

            if (amb_en && se.hc) {
                if (stp > ah + 1) stp--;
                else if (stp + 1 < ah) stp++;
                g_aheat[g_air_buf][sy >> 2][sx >> 2] = (uint8_t)((ah + stp) >> 1);
            }
            if (ng_en) {
                int gm = (st == PT_BHOL) ? 60 : (st == PT_WHOL) ? -60 : (st == PT_URAN || st == PT_PLUT || st == PT_STNE || st == PT_METL) ? 8 : 0;
                if (gm) g_gpot[g_air_buf][sy >> 2][sx >> 2] = (int8_t)clamp_i(g_gpot[g_air_buf][sy >> 2][sx >> 2] + gm, -126, 126);
            }

            bool riser = (st==PT_FIRE||st==PT_SMKE||st==PT_WTRV||st==PT_GAS||st==PT_HYGN||st==PT_OXYG||st==PT_PLSM||st==PT_NBLE||st==PT_FWRK||st==PT_NEUT||st==PT_PHOT);
            int dy = (grav == GRAV_OFF) ? ((avy > 10) ? 1 : (avy < -10) ? -1 : ((r&1)?1:-1))
                   : (grav == GRAV_UP)  ? (riser ? 1 : -1)
                   :                      (riser ? -1 : 1);
            int dx = (avx > 12) ? 1 : (avx < -12) ? -1 : ((r & 2) ? 1 : -1);

            int nx[4], ny[4];
            if (se.cls == CLS_SOLID || st == PT_SPRK || st == PT_PLNT) {
                nx[0]=sx; ny[0]=sy-1; nx[1]=sx; ny[1]=sy+1; nx[2]=sx-1; ny[2]=sy; nx[3]=sx+1; ny[3]=sy;
            } else {
                nx[0]=sx; ny[0]=sy+dy; nx[1]=sx+dx; ny[1]=sy+dy; nx[2]=sx-dx; ny[2]=sy+dy; nx[3]=sx+dx; ny[3]=sy;
            }
            bool nok[4];
            for (int k = 0; k < 4; k++) nok[k] = (nx[k]>=0 && nx[k]<SIM_W && ny[k]>=0 && ny[k]<SIM_H);

            int rk = (r >> 2) & 3;
            bool nbok = nok[rk];
            int nbx = nx[rk], nby = ny[rk];
            uint32_t nb = nbok ? g_cells[nby][nbx] : 0;
            uint32_t nt = cell_type(nb);
            const HwElem &ne = g_er[nt];
            int nct = cell_ctype(nb), ntp = cell_temp(nb), nl = cell_life(nb), ndc = cell_deco(nb);

            uint32_t out_self = mk(st, sct, stp, sl, sdc, g_parity);
            uint32_t out_tgt  = nb;
            int tx = nbx, ty = nby;
            bool wr_tgt = false, reacted = false;

            if (heat_en && nbok && nt != PT_NONE && se.hc && ne.hc) {
                int shift = (se.hc == 3 || ne.hc == 3) ? 2 : 3;
                int diff = (ntp - stp) >> shift;
                if (diff) {
                    stp = clamp_i(stp + diff, 0, 127);
                    ntp = clamp_i(ntp - diff, 0, 127);
                    out_self = mk(st, sct, stp, sl, sdc, g_parity);
                    out_tgt  = mk(nt, nct, ntp, nl, ndc, (nb >> 29) & 1u);
                    wr_tgt = true;
                }
            }

            if (st == PT_FIRE) {
                if (sl <= 1) { out_self = ((r>>4)&3)==0 ? mk(PT_SMKE,0,26,22,0,g_parity) : 0; reacted=true; }
                else { sl--; if (stp > 45) stp--; out_self = mk(st,sct,stp,sl,sdc,g_parity); }
            } else if (st == PT_PLSM) {
                if (sl <= 1) { out_self = mk(PT_FIRE,0,80,18,0,g_parity); reacted=true; }
                else { sl--; out_self = mk(st,sct,125,sl,sdc,g_parity); }
            } else if (st == PT_SMKE) {
                if (sl <= 1 && ((r>>4)&7)==0) { out_self = 0; reacted=true; }
                else if (sl > 0 && ((r>>4)&3)==0) { sl--; out_self = mk(st,sct,stp,sl,sdc,g_parity); }
            } else if (st == PT_NEUT || st == PT_PHOT) {
                if (sl <= 1) { out_self = 0; reacted=true; }
                else { sl--; out_self = mk(st,sct,stp,sl,sdc,g_parity); }
            } else if (st == PT_SPRK) {
                if (sl <= 1) { out_self = mk(sct ? sct : PT_METL, 0, stp, 3, sdc, g_parity); reacted = true; }
                else {
                    sl--; out_self = mk(st, sct, stp, sl, sdc, g_parity);
                    if (nbok && sl >= 2) {
                        bool cc = ne.cond && nl == 0 && nt != PT_SPRK;
                        if (nt == PT_SWCH) cc = (nl >= 8);
                        if (sct == PT_NSCN && nt == PT_PSCN) cc = false;
                        if (cc) {
                            out_tgt = mk(PT_SPRK, nt, clamp_i(ntp+1,0,127), 4, ndc, g_parity); wr_tgt = true;
                            if (nt == PT_FRAY && air_en) hw_inject_air(sx>>2, sy>>2, 180, 60, 0);
                        } else if (sct == PT_PSCN && (nt == PT_SWCH || nt == PT_LCRY || nt == PT_PCLN || nt == PT_PVOD || nt == PT_HSWC)) {
                            out_tgt = mk(nt, nct, ntp, 12, ndc, g_parity); wr_tgt = true;
                        } else if (sct == PT_NSCN && (nt == PT_SWCH || nt == PT_LCRY || nt == PT_PCLN || nt == PT_PVOD || nt == PT_HSWC)) {
                            out_tgt = mk(nt, nct, ntp, 0, ndc, g_parity); wr_tgt = true;
                        } else if (nt == PT_NBLE) {
                            out_tgt = mk(PT_PLSM, 0, 120, 20, ndc, g_parity); wr_tgt = true;
                        } else if (ne.expl || ne.flam) {
                            out_tgt = mk(PT_FIRE, 0, 90, 26, 0, g_parity); wr_tgt = true;
                            if (ne.expl && air_en) hw_inject_air(sx>>2, sy>>2, 600, 0, 0);
                        }
                    }
                    reacted = true;
                }
            } else if (se.cond && st != PT_SWCH && st != PT_LCRY && sl > 0) {
                sl--; out_self = mk(st,sct,stp,sl,sdc,g_parity);
            }

            if (!reacted && nbok) {
                if (st == PT_CLNE || (st == PT_PCLN && sl >= 8)) {
                    if (sct == 0 && nt != 0 && nt != PT_CLNE && nt != PT_PCLN && nt != PT_VOID && nt != PT_WALL)
                        out_self = mk(st, nt, stp, sl, sdc, g_parity);
                    else if (sct != 0 && nt == 0) {
                        out_tgt = mk(sct, 0, g_er[sct].def_temp, (sct==PT_FIRE||sct==PT_PLSM)?24:0, 0, g_parity);
                        wr_tgt = true;
                    }
                    reacted = true;
                } else if (st == PT_VOID || (st == PT_PVOD && sl >= 8) || st == PT_BHOL) {
                    if (nt != 0 && !ne.ind) { out_tgt = 0; wr_tgt = true; }
                    reacted = true;
                } else if (st == PT_BTRY) {
                    if (ne.cond && nl == 0 && nt != PT_SPRK && nt != PT_SWCH) {
                        out_tgt = mk(PT_SPRK, nt, ntp, 4, ndc, g_parity); wr_tgt = true;
                    }
                    reacted = true;
                } else if (st == PT_PLUT && ((r>>4)&31)==0 && nt == 0) {
                    out_tgt = mk(PT_NEUT, 0, 24, 28, 0, g_parity); wr_tgt = true;
                } else if (st == PT_URAN && abs(ap) > 40) {
                    stp = clamp_i(stp + 4, 0, 127); out_self = mk(st,sct,stp,sl,sdc,g_parity);
                } else if (st == PT_RBMB && nt == PT_WATR) {
                    out_self = mk(PT_PLSM, 0, 120, 24, 0, g_parity); out_tgt = mk(PT_FIRE, 0, 95, 24, 0, g_parity);
                    wr_tgt = true; reacted = true;
                    if (air_en) hw_inject_air(sx>>2, sy>>2, 900, 0, 0);
                } else if (st == PT_PLNT && nt == PT_WATR && ((r>>5)&7)==0) {
                    out_tgt = mk(PT_PLNT, 0, TEMP_ROOM, 0, 0, g_parity); wr_tgt = true;
                } else if (st == PT_WATR) {
                    if (nt == PT_FIRE) { out_self = mk(PT_WTRV,0,26,0,sdc,g_parity); out_tgt=0; wr_tgt=true; reacted=true; }
                    else if (nt == PT_LAVA) { out_self = mk(PT_WTRV,0,34,0,sdc,g_parity); out_tgt=mk(nct?nct:PT_STNE,0,46,0,ndc,g_parity); wr_tgt=true; reacted=true; }
                } else if (st == PT_PRTI && nt != 0 && !ne.ind) {
                    g_portal_elem = (uint8_t)nt; out_tgt = 0; wr_tgt = true; reacted = true;
                } else if (st == PT_PRTO && nt == 0 && g_portal_elem != 0) {
                    out_tgt = mk(g_portal_elem, 0, g_er[g_portal_elem].def_temp, 0, 0, g_parity); wr_tgt = true; reacted = true;
                } else if (st == PT_VENT) {
                    if (air_en) hw_inject_air(sx>>2, sy>>2, 140, 0, 0);
                    reacted = true;
                } else if (st == PT_VACU) {
                    if (air_en) hw_inject_air(sx>>2, sy>>2, -140, 0, 0);
                    reacted = true;
                } else if (st == PT_BOMB && nt && nt != PT_BOMB && nt != PT_CLNE) {
                    out_self = mk(PT_PLSM,0,125,24,0,g_parity); out_tgt = mk(PT_FIRE,0,110,26,0,g_parity);
                    wr_tgt = true; reacted = true;
                    if (air_en) hw_inject_air(sx>>2, sy>>2, 900, 0, 0);
                }
            }

            if (!reacted) {
                if (se.expl && (stp >= TEMP_IGNITE || (nbok && (nt==PT_FIRE||nt==PT_PLSM||nt==PT_LAVA||nt==PT_SPRK)))) {
                    out_self = mk((st==PT_C4||st==PT_NITR)?PT_PLSM:PT_FIRE, 0, 115, 26, 0, g_parity);
                    if (air_en) hw_inject_air(sx>>2, sy>>2, 850, 0, 0);
                    reacted = true;
                } else if (se.flam && st != PT_FUSE && (stp >= TEMP_IGNITE || (nbok && (nt==PT_FIRE||nt==PT_PLSM||nt==PT_LAVA) && ((r>>4)&3)==0))) {
                    out_self = mk(PT_FIRE,0,80,24,0,g_parity); reacted = true;
                } else if (st == PT_SAND && stp >= TEMP_MELT) {
                    out_self = mk(PT_GLAS,0,stp,0,sdc,g_parity); reacted = true;
                } else if ((st==PT_STNE||st==PT_METL||st==PT_GLAS) && stp >= TEMP_MELT) {
                    out_self = mk(PT_LAVA,st,stp,0,sdc,g_parity); reacted = true;
                } else if (st == PT_LAVA && stp < TEMP_MELT - 12) {
                    out_self = mk(sct?sct:PT_STNE,0,stp,0,sdc,g_parity); reacted = true;
                }
            }

            if (!reacted && !wr_tgt && (se.cls==CLS_POWDER||se.cls==CLS_LIQUID||se.cls==CLS_GAS||st==PT_FWRK||st==PT_NEUT||st==PT_PHOT)) {
                auto try_move = [&](int idx) -> bool {
                    if (!nok[idx]) return false;
                    uint8_t wn = g_walls[ny[idx]][nx[idx]];
                    if (wall_blocks(wn, se.cls)) return false;
                    uint32_t oc = g_cells[ny[idx]][nx[idx]];
                    if (!can_disp(se, cell_type(oc))) return false;
                    out_tgt  = mk(st,sct,stp,sl,sdc,g_parity);
                    out_self = mk(cell_type(oc),cell_ctype(oc),cell_temp(oc),cell_life(oc),cell_deco(oc),g_parity);
                    tx = nx[idx]; ty = ny[idx]; wr_tgt = true;
                    return true;
                };
                if (!try_move(0) && !try_move(1) && !try_move(2)) {
                    if (se.cls==CLS_LIQUID || se.cls==CLS_GAS || (air_en && (avx > 24 || avx < -24)))
                        try_move(3);
                }
            }

            g_cells[sy][sx] = out_self;
            if (wr_tgt) g_cells[ty][tx] = out_tgt;

            // Emit 2D Hardware Bloom (50x42 RGB555)
            int ot = cell_type(out_self), otp = cell_temp(out_self), olf = cell_life(out_self);
            int br = -1, bg = 0, bb = 0;
            if (ot == PT_FIRE)      { br=31; bg=16; bb=2; }
            else if (ot == PT_PLSM) { br=26; bg=20; bb=31; }
            else if (ot == PT_LAVA) { br=31; bg=10; bb=1; }
            else if (ot == PT_SPRK) { br=31; bg=30; bb=12; }
            else if (ot == PT_ACID) { br=20; bg=4;  bb=26; }
            else if (ot == PT_GLOW || ot == PT_URAN) { br=10; bg=28; bb=8; }
            else if (ot == PT_NEUT) { br=8;  bg=30; bb=28; }
            else if (ot == PT_PHOT) { br=30; bg=30; bb=30; }
            else if (ot == PT_LCRY && olf >= 8) { br=12; bg=28; bb=30; }
            else if (ot != 0 && otp >= 72)      { br=20; bg=6;  bb=1; }
            if (br >= 0) {
                g_blm_r[g_blm_buf][sy >> 2][sx >> 2] = (uint8_t)br;
                g_blm_g[g_blm_buf][sy >> 2][sx >> 2] = (uint8_t)bg;
                g_blm_b[g_blm_buf][sy >> 2][sx >> 2] = (uint8_t)bb;
            }
        }
    }

    int src = g_blm_buf, dst = src ^ 1;
    auto blur5 = [](int c, int n, int s, int w, int e) -> uint8_t {
        int v = (c * 3 + n + s + w + e) >> 3;
        return (uint8_t)(v > 1 ? v - 1 : 0);
    };
    for (int y = 0; y < BLM_H; y++) {
        int yn = y > 0 ? y - 1 : 0, ys = y < BLM_H - 1 ? y + 1 : BLM_H - 1;
        for (int x = 0; x < BLM_W; x++) {
            int xw = x > 0 ? x - 1 : 0, xe = x < BLM_W - 1 ? x + 1 : BLM_W - 1;
            g_blm_r[dst][y][x] = blur5(g_blm_r[src][y][x], g_blm_r[src][yn][x], g_blm_r[src][ys][x], g_blm_r[src][y][xw], g_blm_r[src][y][xe]);
            g_blm_g[dst][y][x] = blur5(g_blm_g[src][y][x], g_blm_g[src][yn][x], g_blm_g[src][ys][x], g_blm_g[src][y][xw], g_blm_g[src][y][xe]);
            g_blm_b[dst][y][x] = blur5(g_blm_b[src][y][x], g_blm_b[src][yn][x], g_blm_b[src][ys][x], g_blm_b[src][y][xw], g_blm_b[src][y][xe]);
        }
    }
    g_blm_buf = dst;
}

static uint32_t ui_col(uint8_t idx) {
    static const uint32_t P[16] = {
        0x000000,0x141820,0x222A38,0x3A4860,0x8898B0,0xE8EEF8,0xFFE040,0xFF6030,
        0x3898FF,0x40E068,0x40E8F0,0xF040B8,0xFF3848,0xD8B868,0x6A30D8,0xFFFFFF
    };
    return P[idx & 15];
}

static uint32_t deco_col(uint8_t d) {
    static const uint32_t D[8] = {
        0x000000,0xFF3030,0xFF9020,0xFFE830,0x30E850,0x30E8FF,0x4070FF,0xF040FF
    };
    return D[d & 7];
}

static uint32_t heat_col(uint8_t t) {
    if (t < 12) return (0<<16) | (20<<8) | (80 + ((t & 15) << 3));
    if (t < 32) return (((t-12)<<3)<<16) | (20<<8) | (160 - ((t-12)<<2));
    if (t < 70) return (220<<16) | (((t-32)<<2)<<8) | 32;
    return (255<<16) | ((200 + (t>>1))<<8) | ((t-70)<<2);
}

static bool wall_px(uint8_t wt, int wx, int wy, uint32_t &rgb) {
    bool dot      = ((wx & 1) == 1 && (wy & 1) == 1);
    bool fine_dot = (((wx ^ wy) & 1) == 0);
    bool diag     = (((wx + wy) & 1) == 0);
    bool vstripe  = ((wx & 1) == 0);
    bool bevel    = ((wx & 3) == 0 || (wy & 3) == 0);
    switch (wt) {
        case WL_WALL:   rgb = bevel ? 0x626268 : 0x888890; return true;
        case WL_CNDTW:  rgb = dot ? 0xE0E0E8 : 0x282830; return true;
        case WL_EWALL:  rgb = bevel ? 0x9696A0 : 0x505058; return bevel || dot;
        case WL_DTECT:  rgb = 0xFF5850; return dot;
        case WL_FAN:    rgb = 0x8088FF; return dot;
        case WL_LIQD:   rgb = 0x90C0FF; return diag;
        case WL_ABSRB:  rgb = 0x74747C; return fine_dot;
        case WL_AIR:    rgb = 0x585864; return dot;
        case WL_POWDR:  rgb = 0x8C8068; return dot;
        case WL_CNDTR:  rgb = dot ? 0xFFFF30 : 0x505014; return dot || diag;
        case WL_GAS:    rgb = 0x57B87C; return dot;
        case WL_GRVTY:  rgb = (wy & 1) ? 0xFFEE10 : 0xB8A200; return vstripe;
        case WL_ENRGY:  rgb = 0xFFAA10; return diag;
        case WL_NOAIR:  rgb = 0xE0E0E0; return dot;
        case WL_STASIS: rgb = 0xB030D0; return dot;
        default:        return false;
    }
}

static void render_video() {
    int view     = (g_ctrl >> 5) & 7;
    int cur_e    = (g_ctrl >> 8) & 1;
    int bshp     = (g_ctrl >> 9) & 3;
    int br       = (g_ctrl >> 11) & 31;
    int deco_en  = (g_ctrl >> 18) & 1;
    int dgrav_en = (g_ctrl >> 19) & 1;
    int sfx_en   = (g_ctrl >> 20) & 1;

    for (int y = 0; y < VID_H; y++) {
        for (int x = 0; x < VID_W; x++) {
            uint32_t px = 0x10141C;
            if (y < SIM_VID_H) {
                int r = (g_canvas_rgb >> 16) & 255;
                int g = (g_canvas_rgb >> 8) & 255;
                int b = g_canvas_rgb & 255;

                // Gravity field overlay
                if (dgrav_en) {
                    int gp = g_gpot[g_air_buf][y >> 3][x >> 3];
                    int ga = abs(gp);
                    if ((x & 15) == 0 || (y & 15) == 0) {
                        r = clamp_i(r + 12, 0, 255);
                        g = clamp_i(g + 34 + (ga >> 1), 0, 255);
                        b = clamp_i(b + 26 + (ga >> 2), 0, 255);
                    } else if (ga > 2) {
                        r = clamp_i(r + (gp < 0 ? ga : 0), 0, 255);
                        g = clamp_i(g + ga, 0, 255);
                        b = clamp_i(b + (gp > 0 ? ga : 0), 0, 255);
                    }
                }

                // Textured Desktop Wall (FULL 1-particle resolution!)
                uint32_t wrgb = 0;
                if (wall_px(g_walls[y >> 1][x >> 1], x & 7, y & 7, wrgb)) {
                    r = (wrgb >> 16) & 255; g = (wrgb >> 8) & 255; b = wrgb & 255;
                }

                uint32_t cell = g_cells[y >> 1][x >> 1];
                int et = cell_type(cell), etp = cell_temp(cell), elf = cell_life(cell), edc = cell_deco(cell);
                if (et != PT_NONE) {
                    uint32_t rgb = g_er[et].rgb;
                    r = (rgb >> 16) & 255; g = (rgb >> 8) & 255; b = rgb & 255;
                    int shimmer = (((x >> 1) + (y >> 1) + (int)(g_frame >> 2)) & 15) == 0;
                    int grain = (((x & 1) ^ ((y >> 1) & 1) ^ (et & 1)) << 3)
                              | ((((x >> 1) & 1) ^ (y & 1) ^ ((et >> 1) & 1)) << 2)
                              | ((((x >> 2) ^ (y >> 2)) & 1) << 1)
                              | ((x ^ y) & 1);
                    if (et == PT_FIRE)      { r=255; g = elf>14 ? 220 : (elf<<3); b = elf>20 ? 96 : 8; }
                    else if (et == PT_PLSM) { r=232; g = elf>12 ? 208 : 152; b = 255; }
                    else if (et == PT_LAVA) { r=255; g = etp>102 ? 176 : (etp>88 ? 104 : 56); b = etp>110 ? 64 : 12; }
                    else if ((et == PT_WATR || et == PT_SLTW || et == PT_SOAP) && shimmer) { r=clamp_i(r+28,0,255); g=clamp_i(g+36,0,255); b=clamp_i(b+20,0,255); }
                    else if (et == PT_SWCH || et == PT_HSWC) { if (elf>=8){r=64;g=244;b=88;} }
                    else if (et == PT_LCRY) { if (elf>=8){r=208;g=255;b=255;} }
                    else {
                        if (sfx_en && (g_er[et].cls == CLS_POWDER || g_er[et].cls == CLS_SOLID)) {
                            if ((grain >> 2) == 0) { r=clamp_i(r-22,2,255); g=clamp_i(g-22,2,255); b=clamp_i(b-22,2,255); }
                            else if ((grain >> 2) == 3) {
                                int d = ((grain & 3) << 2) + 12;
                                r=clamp_i(r+d,0,255); g=clamp_i(g+d-2,0,255); b=clamp_i(b+d-4,0,255);
                            }
                        }
                        if (etp >= 65) { r=clamp_i(r+((etp-65)<<1),0,255); g=clamp_i(g+(etp-65),0,255); }
                    }
                    if (deco_en && edc) {
                        uint32_t dc = deco_col((uint8_t)edc);
                        r = (r + ((dc >> 16) & 255)) >> 1;
                        g = (g + ((dc >> 8) & 255)) >> 1;
                        b = (b + (dc & 255)) >> 1;
                    }
                }

                int br_g = g_blm_r[g_blm_buf][y >> 3][x >> 3] << 3;
                int bg_g = g_blm_g[g_blm_buf][y >> 3][x >> 3] << 3;
                int bb_g = g_blm_b[g_blm_buf][y >> 3][x >> 3] << 3;
                int ap   = g_air_p[g_air_buf][y >> 3][x >> 3];
                int avx  = g_air_vx[g_air_buf][y >> 3][x >> 3];
                int avy  = g_air_vy[g_air_buf][y >> 3][x >> 3];
                int pa   = abs(ap);

                if (view == VIEW_FIRE) {
                    int pm = pa > 255 ? 42 : (pa >> 3);
                    if (et == 0) { r = clamp_i(r + br_g + (ap>0?pm:0),0,255); g = clamp_i(g + bg_g,0,255); b = clamp_i(b + bb_g + (ap<0?pm:0),0,255); }
                    else         { r = clamp_i(r + (br_g>>1),0,255); g = clamp_i(g + (bg_g>>1),0,255); b = clamp_i(b + (bb_g>>1),0,255); }
                    px = (r<<16)|(g<<8)|b;
                } else if (view == VIEW_STANDARD) {
                    px = (r<<16)|(g<<8)|b;
                } else if (view == VIEW_HEAT) {
                    px = et ? heat_col((uint8_t)etp) : g_canvas_rgb;
                } else if (view == VIEW_PRESSURE) {
                    int pm = pa > 255 ? 240 : pa;
                    px = (clamp_i(r + (ap>=0?(et?pm>>1:pm):0),0,255)<<16) | (g<<8) | clamp_i(b + (ap<0?(et?pm>>1:pm):0),0,255);
                } else {
                    int vxm = clamp_i(abs(avx)<<1, 0, 250), vym = clamp_i(abs(avy)<<1, 0, 250);
                    px = (clamp_i(r+(et?vxm>>1:vxm),0,255)<<16) | (clamp_i(g+(et?vym>>1:vym),0,255)<<8) | b;
                }

                if (cur_e) {
                    int dx = abs((x >> 1) - g_cur_x), dy = abs((y >> 1) - g_cur_y);
                    bool on = false;
                    if (br == 0) on = (dx==0 && dy==0) || (dx==2 && dy==0) || (dx==0 && dy==2);
                    else if (bshp == 1) on = (dx==br && dy<=br) || (dy==br && dx<=br);
                    else { int d2=dx*dx+dy*dy; on = (d2 <= (br+1)*(br+1) && d2 >= (br-1)*(br-1)) || (dx==0&&dy==0); }
                    if (on) px = (~px & 0xFFFFFFu) | 0x404040u;
                }
            }

            {
                int col = x >> 3, subx = x & 7;
                int row = y / 12, suby = y % 12;
                uint16_t ov = g_ovl[row][col];
                uint8_t ch = ov & 0x7Fu, solid = (ov >> 7) & 1u, fgi = (ov >> 8) & 15u, bgi = (ov >> 12) & 15u;
                if (bgi) {
                    uint32_t bg = ui_col(bgi);
                    if (solid) px = bg;
                    else {
                        int pr=(px>>16)&255, pg=(px>>8)&255, pb=px&255;
                        int br2=(bg>>16)&255, bg2=(bg>>8)&255, bb2=bg&255;
                        px = (((pr>>2)+br2-(br2>>2))<<16) | (((pg>>2)+bg2-(bg2>>2))<<8) | ((pb>>2)+bb2-(bb2>>2));
                    }
                }
                if (ch && ((FONT10X12[ch][suby] >> (7 - subx)) & 1))
                    px = ui_col(fgi);
            }
            g_fb[y * VID_W + x] = 0xFF000000u | px;
        }
    }
}

static void save_ptw(const char *path) {
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fwrite(g_cells, sizeof(uint32_t), SIM_H * 256, f);
    fclose(f);
    printf("Saved %s (%zu bytes)\n", path, sizeof(g_cells));
}

static void load_ptw(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return;
    size_t n = fread(g_cells, sizeof(uint32_t), SIM_H * 256, f);
    fclose(f);
    memset(g_air_p, 0, sizeof(g_air_p));
    memset(g_air_vx, 0, sizeof(g_air_vx));
    memset(g_air_vy, 0, sizeof(g_air_vy));
    memset(g_blm_r, 0, sizeof(g_blm_r));
    memset(g_blm_g, 0, sizeof(g_blm_g));
    memset(g_blm_b, 0, sizeof(g_blm_b));
    g_pending_evt |= 0x40u; // trigger world_loaded metadata restore!
    printf("Loaded %s (%zu cells)\n", path, n);
}

static void save_ppm(const char *path) {
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", VID_W, VID_H);
    for (int i = 0; i < VID_W * VID_H; i++) {
        uint8_t rgb[3] = { (uint8_t)(g_fb[i]>>16), (uint8_t)(g_fb[i]>>8), (uint8_t)g_fb[i] };
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}

extern "C" {
uint32_t hw_read_ctrl(void) { return g_ctrl; }
void     hw_write_ctrl(uint32_t v) { g_ctrl = v; }
void     hw_write_cmd(uint32_t v) {
    if (v & 1u) sim_step();
    if (v & 2u) {
        for (int y = 0; y < SIM_H; y++)
            for (int x = 0; x < SIM_W; x++)
                g_cells[y][x] = 0;
        memset(g_blm_r, 0, sizeof(g_blm_r));
        memset(g_blm_g, 0, sizeof(g_blm_g));
        memset(g_blm_b, 0, sizeof(g_blm_b));
    }
    if (v & 4u) {
        memset(g_air_p, 0, sizeof(g_air_p));
        memset(g_air_vx, 0, sizeof(g_air_vx));
        memset(g_air_vy, 0, sizeof(g_air_vy));
        memset(g_aheat, TEMP_ROOM, sizeof(g_aheat));
        memset(g_gpot, 0, sizeof(g_gpot));
    }
}
void     hw_write_cursor(uint8_t x, uint8_t y) { g_cur_x = x; g_cur_y = y; }
void     hw_write_canvas_rgb(uint32_t rgb) { g_canvas_rgb = rgb & 0xFFFFFFu; }
uint32_t hw_read_canvas_rgb(void) { return g_canvas_rgb; }
uint32_t hw_read_pad(void) { return g_pad; }
uint32_t hw_read_joy(void) { return g_joy; }
uint32_t hw_read_frame(void) { return g_frame; }
uint32_t hw_read_interact_evt(void) { uint32_t e = g_pending_evt; g_pending_evt = 0; return e; }
uint32_t hw_read_interact_cfg(void) { return g_interact_cfg; }
uint32_t hw_read_air(uint8_t ax, uint8_t ay) {
    ax &= 63; if (ay >= AIR_H) ay = AIR_H - 1;
    return pack_air_inj(g_air_p[g_air_buf][ay][ax], g_air_vx[g_air_buf][ay][ax], g_air_vy[g_air_buf][ay][ax]);
}
void hw_inject_air(uint8_t ax, uint8_t ay, int dp, int dvx, int dvy) {
    ax &= 63; if (ay >= AIR_H) ay = AIR_H - 1;
    g_air_p[g_air_buf][ay][ax]  = (int16_t)clamp_i(g_air_p[g_air_buf][ay][ax]  + dp,  -2040, 2040);
    g_air_vx[g_air_buf][ay][ax] = (int16_t)clamp_i(g_air_vx[g_air_buf][ay][ax] + dvx, -508,  508);
    g_air_vy[g_air_buf][ay][ax] = (int16_t)clamp_i(g_air_vy[g_air_buf][ay][ax] + dvy, -508,  508);
}
uint32_t hw_read_rng(void) { return next_rng(); }
void     hw_set_ovl(int col, int row, uint16_t val) {
    if ((unsigned)col < OVL_COLS && (unsigned)row < OVL_ROWS) g_ovl[row][col] = val;
}
uint32_t hw_get_cell(int x, int y) {
    if ((unsigned)x >= SIM_W || (unsigned)y >= SIM_H) return 0;
    return g_cells[y][x];
}
void     hw_set_cell(int x, int y, uint32_t val) {
    if ((unsigned)x >= SIM_W || (unsigned)y >= SIM_H) return;
    g_cells[y][x] = val;
}
uint32_t hw_get_cell_raw(int x, int y) {
    if ((unsigned)x >= 256u || (unsigned)y >= SIM_H) return 0;
    return g_cells[y][x];
}
void     hw_set_cell_raw(int x, int y, uint32_t val) {
    if ((unsigned)x >= 256u || (unsigned)y >= SIM_H) return;
    g_cells[y][x] = val;
}
uint8_t  hw_get_wall(int x, int y) {
    if ((unsigned)x >= SIM_W || (unsigned)y >= SIM_H) return 0;
    return g_walls[y][x];
}
void     hw_set_wall(int x, int y, uint8_t wt) {
    if ((unsigned)x >= SIM_W || (unsigned)y >= SIM_H) return;
    g_walls[y][x] = wt & 0xFu;
}
int hw_poll_host_key(void) {
    if (g_hk_rd == g_hk_wr) return 0;
    int k = g_host_keys[g_hk_rd];
    g_hk_rd = (g_hk_rd + 1) & 31;
    return k;
}

static void push_hk(int ch) {
    int nxt = (g_hk_wr + 1) & 31;
    if (nxt != g_hk_rd) { g_host_keys[g_hk_wr] = ch; g_hk_wr = nxt; }
}

int hw_wait_vblank(void) {
    if (!(g_ctrl & 1u)) {
        if ((g_ctrl & 2u) || (g_ctrl & (1u<<16)) || (g_ctrl & (1u<<17))) air_step();
        sim_step();
    }
    g_frame++;
    render_video();

    if (g_headless) {
        // Automated visual verification of ALL v2.1 features!
        if (g_frame == 12) save_ppm("sim/verify_play.ppm");
        else if (g_frame == 15) g_pad = BTN_X;               // X opens Element Menu!
        else if (g_frame == 17) g_pad = 0;
        else if (g_frame == 20) g_pad = BTN_R;               // POWDR -> SOLD
        else if (g_frame == 22) g_pad = 0;
        else if (g_frame == 24) g_pad = BTN_R;               // SOLD -> RADI
        else if (g_frame == 26) g_pad = 0;
        else if (g_frame == 28) g_pad = BTN_R;               // RADI -> SPEC (Special!)
        else if (g_frame == 30) g_pad = 0;
        else if (g_frame == 32) g_pad = BTN_A | BTN_X;       // A+X pins FIGH to Favorites WITHOUT closing!
        else if (g_frame == 34) g_pad = 0;
        else if (g_frame == 36) save_ppm("sim/verify_menu.ppm"); // Shows SPEC + FIGH starred + toast!
        else if (g_frame == 38) g_pad = BTN_START;           // START opens Canvas Color Wheel!
        else if (g_frame == 40) g_pad = 0;
        else if (g_frame == 42) g_pad = BTN_DOWN;            // Jump to DEEP ring
        else if (g_frame == 44) g_pad = 0;
        else if (g_frame == 46) g_pad = BTN_DOWN;            // Jump to VIVID ring
        else if (g_frame == 48) g_pad = 0;
        else if (g_frame == 50) save_ppm("sim/verify_color.ppm"); // Shows distinct Purple IND vs Pink MAG!
        else if (g_frame == 52) g_pad = BTN_A;               // Confirm & back to play
        else if (g_frame == 54) g_pad = 0;
        else if (g_frame == 58) g_pad = BTN_SELECT;          // SELECT opens Console & OSK!
        else if (g_frame == 60) g_pad = 0;
        else if (g_frame == 64) { const char *s = "!bg black\n"; while (*s) push_hk(*s++); }
        else if (g_frame == 70) { const char *s = "!boom\n";     while (*s) push_hk(*s++); }
        else if (g_frame == 80 && g_dump_ppm) save_ppm(g_dump_ppm);
        if (g_max_frames && (int)g_frame >= g_max_frames) return 0;
        return 1;
    }

    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) return 0;
        if (e.type == SDL_TEXTINPUT) {
            for (int i = 0; e.text.text[i]; i++) push_hk((unsigned char)e.text.text[i]);
        }
        if (e.type == SDL_KEYDOWN) {
            SDL_Keycode k = e.key.keysym.sym;
            if (k == SDLK_ESCAPE)    push_hk(27);
            if (k == SDLK_BACKSPACE) push_hk(8);
            if (k == SDLK_RETURN)    push_hk('\n');
            if (k == SDLK_TAB)       push_hk('\t');
            if (k == SDLK_F5)        save_ptw("pkg/Assets/powdertoy/common/world.ptw");
            if (k == SDLK_F9)        load_ptw("pkg/Assets/powdertoy/common/world.ptw");
            if (k == SDLK_F12)       { save_ppm("powdertoy_shot.ppm"); printf("Saved powdertoy_shot.ppm\n"); }
        }
    }

    const Uint8 *ks = SDL_GetKeyboardState(nullptr);
    g_pad = 0;
    if (ks[SDL_SCANCODE_UP]    || ks[SDL_SCANCODE_W]) g_pad |= BTN_UP;
    if (ks[SDL_SCANCODE_DOWN]  || ks[SDL_SCANCODE_S]) g_pad |= BTN_DOWN;
    if (ks[SDL_SCANCODE_LEFT]  || ks[SDL_SCANCODE_A]) g_pad |= BTN_LEFT;
    if (ks[SDL_SCANCODE_RIGHT] || ks[SDL_SCANCODE_D]) g_pad |= BTN_RIGHT;
    if (ks[SDL_SCANCODE_Z]     || ks[SDL_SCANCODE_SPACE]) g_pad |= BTN_A;
    if (ks[SDL_SCANCODE_X]) g_pad |= BTN_B;
    if (ks[SDL_SCANCODE_E]) g_pad |= BTN_X;
    if (ks[SDL_SCANCODE_LSHIFT] || ks[SDL_SCANCODE_RSHIFT]) g_pad |= BTN_Y;
    if (ks[SDL_SCANCODE_Q] || ks[SDL_SCANCODE_LEFTBRACKET])  g_pad |= BTN_L;
    if (ks[SDL_SCANCODE_R] || ks[SDL_SCANCODE_RIGHTBRACKET]) g_pad |= BTN_R;
    if (ks[SDL_SCANCODE_C]) g_pad |= BTN_SELECT;
    if (ks[SDL_SCANCODE_RETURN]) g_pad |= BTN_START;

    int mx, my;
    Uint32 mb = SDL_GetMouseState(&mx, &my);
    int win_w, win_h;
    SDL_GetWindowSize(g_win, &win_w, &win_h);
    if (win_w > 0 && win_h > 0 && (mb & (SDL_BUTTON_LMASK | SDL_BUTTON_RMASK | SDL_BUTTON_MMASK))) {
        int sx = (mx * VID_W / win_w) >> 1;
        int sy = (my * VID_H / win_h) >> 1;
        if (sx >= 0 && sx < SIM_W && sy >= 0 && sy < SIM_H) {
            g_cur_x = (uint8_t)sx;
            g_cur_y = (uint8_t)sy;
            if (mb & SDL_BUTTON_LMASK) g_pad |= BTN_A;
            if (mb & SDL_BUTTON_RMASK) g_pad |= BTN_B;
            if (mb & SDL_BUTTON_MMASK) g_pad |= BTN_Y;
        }
    }

    SDL_UpdateTexture(g_tex, nullptr, g_fb, VID_W * 4);
    SDL_RenderClear(g_ren);
    SDL_RenderCopy(g_ren, g_tex, nullptr, nullptr);
    SDL_RenderPresent(g_ren);
    SDL_Delay(16);
    return 1;
}
} // extern "C"

int main(int argc, char **argv) {
    init_elem_rom();
    memset(g_aheat, TEMP_ROOM, sizeof(g_aheat));
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--headless") == 0) g_headless = 1;
        else if (strcmp(argv[i], "--frames") == 0 && i + 1 < argc) g_max_frames = atoi(argv[++i]);
        else if (strcmp(argv[i], "--ppm") == 0 && i + 1 < argc) g_dump_ppm = argv[++i];
    }

    if (!g_headless) {
        if (SDL_Init(SDL_INIT_VIDEO) != 0) {
            fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
            return 1;
        }
        g_win = SDL_CreateWindow("openfpga-PowderToy v2.0 (400x360 60FPS Co-Sim)",
                                 SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                 VID_W * 2, VID_H * 2, SDL_WINDOW_RESIZABLE);
        g_ren = SDL_CreateRenderer(g_win, -1, SDL_RENDERER_ACCELERATED);
        g_tex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, VID_W, VID_H);
        SDL_StartTextInput();
    }

    pt_firmware_main();

    if (g_headless) {
        int total = 0, sand = 0, glas = 0, watr = 0, sprk = 0, fire = 0, plsm = 0, walls = 0, max_p = 0;
        for (int y = 0; y < SIM_H; y++)
            for (int x = 0; x < SIM_W; x++) {
                int t = cell_type(g_cells[y][x]);
                if (t) total++;
                if (t == PT_SAND) sand++;
                if (t == PT_GLAS) glas++;
                if (t == PT_WATR) watr++;
                if (t == PT_SPRK) sprk++;
                if (t == PT_FIRE) fire++;
                if (t == PT_PLSM) plsm++;
            }
        for (int y = 0; y < SIM_H; y++)
            for (int x = 0; x < SIM_W; x++)
                if (g_walls[y][x]) walls++;
        for (int y = 0; y < AIR_H; y++)
            for (int x = 0; x < AIR_W; x++) {
                int ap = abs(g_air_p[g_air_buf][y][x]);
                if (ap > max_p) max_p = ap;
            }
        printf("[VERIFY] frames=%u total=%d sand=%d glas=%d watr=%d sprk=%d fire=%d plsm=%d walls=%d bg=#%06X max_air_p=%d\n",
               g_frame, total, sand, glas, watr, sprk, fire, plsm, walls, g_canvas_rgb, max_p);
    } else {
        SDL_DestroyTexture(g_tex);
        SDL_DestroyRenderer(g_ren);
        SDL_DestroyWindow(g_win);
        SDL_Quit();
    }
    return 0;
}
