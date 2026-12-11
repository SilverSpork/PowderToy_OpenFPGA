#pragma once
#include <stdint.h>

// Desktop Wall Types (4-bit, matches fpga/rtl/pt_pkg.sv — 1-particle precision!)
enum {
    WL_NONE   = 0,
    WL_WALL   = 1,
    WL_CNDTW  = 2,
    WL_EWALL  = 3,
    WL_DTECT  = 4,
    WL_FAN    = 5,
    WL_LIQD   = 6,
    WL_ABSRB  = 7,
    WL_AIR    = 8,
    WL_POWDR  = 9,
    WL_CNDTR  = 10,
    WL_GAS    = 11,
    WL_GRVTY  = 12,
    WL_ENRGY  = 13,
    WL_NOAIR  = 14,
    WL_STASIS = 15
};

// Element IDs matching fpga/rtl/pt_pkg.sv (93 desktop elements!)
enum {
    PT_NONE = 0,
    // Solids (1..16)
    PT_WALL = 1,  PT_STNE = 2,  PT_WOOD = 3,  PT_GLAS = 4,  PT_METL = 5,
    PT_BRMT = 6,  PT_ICE  = 7,  PT_INSL = 8,  PT_CLNE = 9,  PT_VOID = 10,
    PT_DMND = 11, PT_TTAN = 12, PT_COAL = 13, PT_WAX  = 14, PT_SPNG = 15,
    PT_SHLD = 16,
    // Powders (17..26)
    PT_DUST = 17, PT_SAND = 18, PT_GUNP = 19, PT_SALT = 20, PT_SNOW = 21,
    PT_BCOL = 22, PT_THRM = 23, PT_PLNT = 24, PT_YEST = 25, PT_CLST = 26,
    // Liquids (27..38)
    PT_WATR = 27, PT_OIL  = 28, PT_LAVA = 29, PT_ACID = 30, PT_NITR = 31,
    PT_DESL = 32, PT_LN2  = 33, PT_SLTW = 34, PT_MWAX = 35, PT_DEUT = 36,
    PT_GLOW = 37, PT_MERC = 38,
    // Gases & Energy (39..48)
    PT_FIRE = 39, PT_SMKE = 40, PT_WTRV = 41, PT_GAS  = 42, PT_HYGN = 43,
    PT_OXYG = 44, PT_CO2  = 45, PT_PLSM = 46, PT_NBLE = 47, PT_FWRK = 48,
    // Explosives (49..53)
    PT_C4   = 49, PT_FUSE = 50, PT_BOMB = 51, PT_TNT  = 52, PT_RBMB = 53,
    // Electronics (54..61)
    PT_SPRK = 54, PT_PSCN = 55, PT_NSCN = 56, PT_INST = 57, PT_SWCH = 58,
    PT_BTRY = 59, PT_WIRE = 60, PT_INWR = 61,
    // Powered Materials (62..68)
    PT_HEAC = 62, PT_COOL = 63, PT_LCRY = 64, PT_FRAY = 65, PT_PCLN = 66,
    PT_PVOD = 67, PT_HSWC = 68,
    // Sensors (69..71)
    PT_DTEC = 69, PT_TSNS = 70, PT_PSNS = 71,
    // Force (72..75)
    PT_BHOL = 72, PT_WHOL = 73, PT_GRAV = 74, PT_PUMP = 75,
    // Radioactive (76..79)
    PT_URAN = 76, PT_PLUT = 77, PT_NEUT = 78, PT_PHOT = 79,
    // Life & Special (80..92)
    PT_GOL  = 80, PT_VIRS = 81, PT_SOAP = 82, PT_PRTI = 83,
    PT_PRTO = 84, PT_BCLN = 85, PT_CONV = 86, PT_VENT = 87,
    PT_VACU = 88, PT_TRON = 89, PT_STKM = 90, PT_STK2 = 91,
    PT_FIGH = 92,
    PT_NUM  = 93,

    // Textured Wall Brushes (128..143 -> WL_NONE..WL_STASIS)
    TOOL_WALL_BASE = 128,
    TOOL_WL_ERASE  = 128 + WL_NONE,
    TOOL_WL_WALL   = 128 + WL_WALL,
    TOOL_WL_CNDTW  = 128 + WL_CNDTW,
    TOOL_WL_EWALL  = 128 + WL_EWALL,
    TOOL_WL_DTECT  = 128 + WL_DTECT,
    TOOL_WL_FAN    = 128 + WL_FAN,
    TOOL_WL_LIQD   = 128 + WL_LIQD,
    TOOL_WL_ABSRB  = 128 + WL_ABSRB,
    TOOL_WL_AIR    = 128 + WL_AIR,
    TOOL_WL_POWDR  = 128 + WL_POWDR,
    TOOL_WL_CNDTR  = 128 + WL_CNDTR,
    TOOL_WL_GAS    = 128 + WL_GAS,
    TOOL_WL_GRVTY  = 128 + WL_GRVTY,
    TOOL_WL_ENRGY  = 128 + WL_ENRGY,
    TOOL_WL_NOAIR  = 128 + WL_NOAIR,
    TOOL_WL_STASIS = 128 + WL_STASIS,

    // Software brush tools (>= 160)
    TOOL_HEAT = 160,
    TOOL_COOL = 161,
    TOOL_AIRP = 162,
    TOOL_AIRN = 163,
    TOOL_VAC  = 164,
    TOOL_MIX  = 165,

    // Decoration Paint Brushes (170..177 -> deco 0..7)
    TOOL_DECO_BASE = 170,
    TOOL_DECO_CLR  = 170,
    TOOL_DECO_RED  = 171,
    TOOL_DECO_ORG  = 172,
    TOOL_DECO_YEL  = 173,
    TOOL_DECO_GRN  = 174,
    TOOL_DECO_CYN  = 175,
    TOOL_DECO_BLU  = 176,
    TOOL_DECO_MAG  = 177,

    // Interactive Canvas Color Picker trigger in Element Menu
    TOOL_BGCOL = 180
};

typedef struct {
    uint8_t     id;
    uint8_t     ui_col;   // 4-bit HUD color index
    uint8_t     def_temp; // 7-bit default temperature (14 = 24 C)
    uint8_t     def_life; // 5-bit default life (0..31)
    const char *name;     // Classic 4-letter desktop TPT code (matches Terminal!)
    const char *desc;     // Full English name + concise description
} ElemInfo;

static const ElemInfo ELEM_DB[] = {
    { PT_NONE, 4,  14,  0, "NONE", "Empty Space - Eraser" },
    // Solids
    { PT_WALL, 4,  14,  0, "BLCK", "Solid Block - Indestructible" },
    { PT_STNE, 4,  14,  0, "STNE", "Stone - Heavy solid, melts to lava" },
    { PT_WOOD, 13, 14,  0, "WOOD", "Wood - Flammable solid timber" },
    { PT_GLAS, 10, 14,  0, "GLAS", "Glass - Acid-proof, shatters" },
    { PT_METL, 4,  14,  0, "METL", "Metal - Conductive solid metal" },
    { PT_BRMT, 4,  14,  0, "BRMT", "Broken Metal - Shatters on blast" },
    { PT_ICE,  10, 10,  0, "ICE",  "Ice - Frozen water, melts >0C" },
    { PT_INSL, 13, 14,  0, "INSL", "Insulator - Blocks heat transfer" },
    { PT_CLNE, 6,  14,  0, "CLNE", "Clone - Clones touching elements" },
    { PT_VOID, 12, 14,  0, "VOID", "Void - Deletes touching particles" },
    { PT_DMND, 10, 14,  0, "DMND", "Diamond - Indestructible crystal" },
    { PT_TTAN, 4,  14,  0, "TTAN", "Titanium - Strong conductor" },
    { PT_COAL, 4,  14,  0, "COAL", "Coal - Slow hot-burning fuel" },
    { PT_WAX,  6,  14,  0, "WAX",  "Wax - Melts at low temperature" },
    { PT_SPNG, 6,  14,  0, "SPNG", "Sponge - Absorbs water" },
    { PT_SHLD, 11, 14,  0, "SHLD", "Shield - Grows when sparked" },
    // Powders
    { PT_DUST, 13, 14,  0, "DUST", "Dust - Light flammable powder" },
    { PT_SAND, 13, 14,  0, "SAND", "Sand - Granular, melts to glass" },
    { PT_GUNP, 5,  14,  0, "GUNP", "Gunpowder - Explosive powder" },
    { PT_SALT, 15, 14,  0, "SALT", "Salt - Dissolves in water" },
    { PT_SNOW, 10, 10,  0, "SNOW", "Snow - Falling snow, melts >0C" },
    { PT_BCOL, 4,  14,  0, "BCOL", "Broken Coal - Powdered coal" },
    { PT_THRM, 7,  14,  0, "THRM", "Thermite - Burns hot, melts metal" },
    { PT_PLNT, 9,  14,  0, "PLNT", "Plant - Grows in water, burns" },
    { PT_YEST, 13, 14,  0, "YEST", "Yeast - Grows when warm" },
    { PT_CLST, 13, 14,  0, "CLST", "Clay Dust - Melts into lava" },
    // Liquids
    { PT_WATR, 8,  14,  0, "WATR", "Water - Freezes, boils, conducts" },
    { PT_OIL,  13, 14,  0, "OIL",  "Oil - Flammable light liquid" },
    { PT_LAVA, 7,  100, 0, "LAVA", "Lava - Molten rock, cools solid" },
    { PT_ACID, 11, 14,  0, "ACID", "Acid - Dissolves most materials" },
    { PT_NITR, 9,  14,  0, "NITR", "Nitroglycerin - Shock explosive" },
    { PT_DESL, 13, 14,  0, "DESL", "Diesel - Explosive liquid fuel" },
    { PT_LN2,  10, 1,   0, "LN2",  "Liquid Nitrogen - Freezes (-184C)" },
    { PT_SLTW, 8,  14,  0, "SLTW", "Salt Water - Conductive brine" },
    { PT_MWAX, 6,  19,  0, "MWAX", "Molten Wax - Hardens when cool" },
    { PT_DEUT, 8,  14,  0, "DEUT", "Deuterium - Nuclear fusion liquid" },
    { PT_GLOW, 9,  14,  0, "GLOW", "Glow - Luminous glowing liquid" },
    { PT_MERC, 5,  14,  0, "MERC", "Mercury - Conductive heavy liquid" },
    // Gases & Energy
    { PT_FIRE, 7,  68,  26,"FIRE", "Fire - Hot rising flames" },
    { PT_SMKE, 4,  28,  24,"SMKE", "Smoke - Rising combustion soot" },
    { PT_WTRV, 10, 24,  0, "WTRV", "Water Vapor - Condenses to water" },
    { PT_GAS,  6,  14,  0, "GAS",  "Natural Gas - Flammable vapor" },
    { PT_HYGN, 8,  14,  0, "HYGN", "Hydrogen - Explosive light gas" },
    { PT_OXYG, 10, 14,  0, "OXYG", "Oxygen - Supercharges flames" },
    { PT_CO2,  4,  14,  0, "CO2",  "Carbon Dioxide - Kills fires" },
    { PT_PLSM, 11, 125, 25,"PLSM", "Plasma - Ultra-hot ionized gas" },
    { PT_NBLE, 7,  14,  0, "NBLE", "Noble Gas - Ionizes on spark" },
    { PT_FWRK, 11, 70,  26,"FWRK", "Firework - Rising burst rocket" },
    // Explosives
    { PT_C4,   11, 14,  0, "C4",   "C4 - Solid plastic explosive" },
    { PT_FUSE, 9,  14,  0, "FUSE", "Fuse - Slow-burning igniter" },
    { PT_BOMB, 6,  14,  0, "BOMB", "Bomb - Detonates on impact" },
    { PT_TNT,  12, 14,  0, "TNT",  "TNT - Volatile solid explosive" },
    { PT_RBMB, 5,  14,  0, "RBMB", "Rubidium - Explodes on water" },
    // Electronics
    { PT_SPRK, 6,  16,  4, "SPRK", "Spark - Electric current pulse" },
    { PT_PSCN, 12, 14,  0, "PSCN", "P-Silicon - Turns devices ON" },
    { PT_NSCN, 8,  14,  0, "NSCN", "N-Silicon - Turns devices OFF" },
    { PT_INST, 15, 14,  0, "INST", "Instant Conductor - Fast wire" },
    { PT_SWCH, 9,  14,  0, "SWCH", "Switch - PSCN=on, NSCN=off" },
    { PT_BTRY, 13, 14,  0, "BTRY", "Battery - Infinite spark source" },
    { PT_WIRE, 7,  14,  0, "WIRE", "WireWorld - Logic wire" },
    { PT_INWR, 4,  14,  0, "INWR", "Insulated Wire - Cross-safe wire" },
    // Powered Materials
    { PT_HEAC, 7,  14,  0, "HEAC", "Heater - Powered heat emitter" },
    { PT_COOL, 10, 14,  0, "COOL", "Cooler - Powered freezer" },
    { PT_LCRY, 10, 14,  0, "LCRY", "Liquid Crystal Display" },
    { PT_FRAY, 10, 14,  0, "FRAY", "Force Ray - Sparked air blower" },
    { PT_PCLN, 6,  14,  0, "PCLN", "Powered Clone - PSCN/NSCN" },
    { PT_PVOD, 12, 14,  0, "PVOD", "Powered Void - PSCN/NSCN" },
    { PT_HSWC, 7,  14,  0, "HSWC", "Heat Switch - Conducts when ON" },
    // Sensors
    { PT_DTEC, 6,  14,  0, "DTEC", "Detector - Sparks on touch" },
    { PT_TSNS, 7,  14,  0, "TSNS", "Temperature Sensor - Hot spark" },
    { PT_PSNS, 10, 14,  0, "PSNS", "Pressure Sensor - Pres spark" },
    // Force
    { PT_BHOL, 11, 14,  0, "BHOL", "Black Hole - Pulls & eats matter" },
    { PT_WHOL, 15, 14,  0, "WHOL", "White Hole - Repels matter" },
    { PT_GRAV, 11, 14,  0, "GRAV", "Graviton Dust - Gravity powder" },
    { PT_PUMP, 8,  14,  0, "PUMP", "Pressure Pump - Blows air" },
    // Radioactive
    { PT_URAN, 9,  14,  0, "URAN", "Uranium - Heats under pressure" },
    { PT_PLUT, 9,  14,  0, "PLUT", "Plutonium - Fissions neutrons" },
    { PT_NEUT, 10, 20,  28,"NEUT", "Neutron - Radioactive beam" },
    { PT_PHOT, 15, 14,  30,"PHOT", "Photon - High-speed light beam" },
    // Life & Special
    { PT_GOL,  9,  14,  0, "GOL",  "Game of Life - Cellular automata" },
    { PT_VIRS, 11, 14,  0, "VIRS", "Virus - Infects and spreads" },
    { PT_SOAP, 15, 14,  0, "SOAP", "Soap - Foamy iridescent liquid" },
    { PT_PRTI, 7,  14,  0, "PRTI", "Portal In - Teleports to PRTO" },
    { PT_PRTO, 8,  14,  0, "PRTO", "Portal Out - Emits from PRTI" },
    { PT_BCLN, 6,  14,  0, "BCLN", "Breakable Clone - Shatters" },
    { PT_CONV, 10, 14,  0, "CONV", "Converter - Transforms elements" },
    { PT_VENT, 10, 14,  0, "VENT", "Air Vent - Positive pressure" },
    { PT_VACU, 14, 14,  0, "VACU", "Vacuum - Negative suction" },
    { PT_TRON, 10, 14,  0, "TRON", "Smart Particles - Lightcycle" },
    { PT_STKM, 13, 14,  0, "STKM", "Stickman - D-Pad playable!" },
    { PT_STK2, 9,  14,  0, "STK2", "Second Stickman - D-Pad playable!" },
    { PT_FIGH, 12, 14,  0, "FIGH", "Fighter - AI Stickman fighter" },

    // Textured Desktop Walls (4-letter codes, 1-particle resolution!)
    { TOOL_WL_WALL,   4,  0, 0, "WALL", "Basic Wall - Blocks all + air" },
    { TOOL_WL_CNDTW,  6,  0, 0, "CNDW", "Conductive Wall - Solid + spark" },
    { TOOL_WL_EWALL,  9,  0, 0, "EWAL", "E-Wall - Opens when sparked" },
    { TOOL_WL_DTECT,  7,  0, 0, "DTCT", "Detector Wall - Sparks on pass" },
    { TOOL_WL_FAN,    10, 0, 0, "FAN",  "Fan Wall - Accelerates air" },
    { TOOL_WL_LIQD,   8,  0, 0, "LIQD", "Liquid Wall - Liquids only" },
    { TOOL_WL_ABSRB,  12, 0, 0, "ABSB", "Absorb Wall - Deletes particles" },
    { TOOL_WL_AIR,    5,  0, 0, "AIRW", "Air Wall - Passes air only" },
    { TOOL_WL_POWDR,  13, 0, 0, "PWDR", "Powder Wall - Powders only" },
    { TOOL_WL_CNDTR,  6,  0, 0, "CNDR", "Conductor Wall - Passes + spark" },
    { TOOL_WL_GAS,    9,  0, 0, "GASW", "Gas Wall - Allows gases only" },
    { TOOL_WL_GRVTY,  11, 0, 0, "GRVW", "Gravity Wall - Blocks gravity" },
    { TOOL_WL_ENRGY,  11, 0, 0, "ENRG", "Energy Wall - Energy only" },
    { TOOL_WL_NOAIR,  4,  0, 0, "NOAR", "Airblock Wall - Blocks air only" },
    { TOOL_WL_STASIS, 10, 0, 0, "STAS", "Stasis Wall - Freezes particles" },
    { TOOL_WL_ERASE,  12, 0, 0, "WERA", "Erase Wall - Removes walls" },

    // Tools, Deco & Canvas Color
    { TOOL_BGCOL,    10, 0, 0, "BGCL", "Canvas Color Wheel - Set BG" },
    { TOOL_HEAT,     7,  0, 0, "HEAT", "Heat Tool - Raise temperature" },
    { TOOL_COOL,     10, 0, 0, "TCOL", "Cool Tool - Lower temperature" },
    { TOOL_AIRP,     7,  0, 0, "AIR+", "Air+ Tool - Positive pressure" },
    { TOOL_AIRN,     8,  0, 0, "AIR-", "Air- Tool - Negative suction" },
    { TOOL_VAC,      4,  0, 0, "VAC",  "Vacuum Tool - Zero air field" },
    { TOOL_MIX,      6,  0, 0, "MIX",  "Mix Tool - Stir particles" },
    { TOOL_DECO_RED, 12, 0, 0, "DRED", "Deco Red - Paint red tint" },
    { TOOL_DECO_ORG, 7,  0, 0, "DORG", "Deco Orange - Paint orange tint" },
    { TOOL_DECO_YEL, 6,  0, 0, "DYEL", "Deco Yellow - Paint yellow tint" },
    { TOOL_DECO_GRN, 9,  0, 0, "DGRN", "Deco Green - Paint green tint" },
    { TOOL_DECO_CYN, 10, 0, 0, "DCYN", "Deco Cyan - Paint cyan tint" },
    { TOOL_DECO_BLU, 8,  0, 0, "DBLU", "Deco Blue - Paint blue tint" },
    { TOOL_DECO_MAG, 11, 0, 0, "DMAG", "Deco Magenta - Paint pink tint" },
    { TOOL_DECO_CLR, 5,  0, 0, "DCLR", "Deco Clear - Remove tint" },
};

#define ELEM_DB_COUNT (int)(sizeof(ELEM_DB) / sizeof(ELEM_DB[0]))

typedef struct {
    const char *name;      // Tab label (<= 5 chars)
    const char *full_name; // Full English Category Name shown in description!
    uint8_t     color;
    uint8_t     count;
    uint8_t     items[16];
} Category;

// All 15 Desktop Powder Toy Categories — Favorites (FAV) FIRST!
static const Category CATEGORIES[] = {
    { "FAV",   "Favorites (A+X pins/unpins)",  6,  0,  { 0 } }, // Dynamic g_fav_items[]!
    { "WALL",  "Walls (Textured Halftone)",    4,  16, { TOOL_WL_WALL, TOOL_WL_CNDTW, TOOL_WL_EWALL, TOOL_WL_DTECT,
                                                         TOOL_WL_FAN,  TOOL_WL_LIQD,  TOOL_WL_ABSRB, TOOL_WL_AIR,
                                                         TOOL_WL_POWDR,TOOL_WL_CNDTR, TOOL_WL_GAS,   TOOL_WL_GRVTY,
                                                         TOOL_WL_ENRGY,TOOL_WL_NOAIR, TOOL_WL_STASIS,TOOL_WL_ERASE } },
    { "ELEC",  "Electronics",                  6,  12, { PT_SPRK, PT_METL, PT_PSCN, PT_NSCN, PT_INST, PT_SWCH,
                                                         PT_BTRY, PT_WIRE, PT_INWR, PT_BRMT, PT_TTAN, PT_SHLD } },
    { "PWRD",  "Powered Materials",            10, 9,  { PT_HEAC, PT_COOL, PT_LCRY, PT_FRAY, PT_PCLN, PT_PVOD,
                                                         PT_HSWC, PT_SWCH, PT_BTRY } },
    { "SENS",  "Sensors",                      7,  6,  { PT_DTEC, PT_TSNS, PT_PSNS, PT_INST, PT_PSCN, PT_NSCN } },
    { "FORC",  "Force",                        11, 8,  { PT_BHOL, PT_WHOL, PT_GRAV, PT_PUMP, PT_FRAY, PT_VENT,
                                                         PT_VACU, PT_PRTI } },
    { "EXPL",  "Explosives",                   12, 9,  { PT_C4,   PT_TNT,  PT_FUSE, PT_BOMB, PT_RBMB, PT_GUNP,
                                                         PT_NITR, PT_THRM, PT_FWRK } },
    { "GAS",   "Gases",                        7,  10, { PT_FIRE, PT_SMKE, PT_WTRV, PT_GAS,  PT_HYGN, PT_OXYG,
                                                         PT_CO2,  PT_PLSM, PT_NBLE, PT_FWRK } },
    { "LIQD",  "Liquids",                      8,  13, { PT_WATR, PT_OIL,  PT_LAVA, PT_ACID, PT_NITR, PT_DESL,
                                                         PT_LN2,  PT_SLTW, PT_MWAX, PT_DEUT, PT_GLOW, PT_MERC, PT_SOAP } },
    { "POWDR", "Powders",                      13, 11, { PT_DUST, PT_SAND, PT_GUNP, PT_SALT, PT_SNOW, PT_BCOL,
                                                         PT_THRM, PT_PLNT, PT_YEST, PT_CLST, PT_SPNG } },
    { "SOLD",  "Solids",                       4,  15, { PT_STNE, PT_WOOD, PT_GLAS, PT_METL, PT_BRMT, PT_ICE,
                                                         PT_INSL, PT_CLNE, PT_VOID, PT_DMND, PT_TTAN, PT_COAL,
                                                         PT_WAX,  PT_WALL, PT_SHLD } },
    { "RADI",  "Radioactive",                  9,  7,  { PT_URAN, PT_PLUT, PT_NEUT, PT_PHOT, PT_DEUT, PT_GLOW, PT_PLSM } },
    { "SPEC",  "Special",                      6,  15, { PT_FIGH, PT_WHOL, PT_BHOL, PT_TRON, PT_PRTO, PT_PRTI,
                                                         PT_BCLN, PT_CONV, PT_VENT, PT_VACU, PT_DMND, PT_VOID,
                                                         PT_CLNE, PT_STKM, PT_STK2 } },
    { "LIFE",  "Game of Life & Bio",           9,  9,  { PT_GOL,  PT_VIRS, PT_SOAP, PT_PLNT, PT_YEST, PT_SPNG,
                                                         PT_STKM, PT_STK2, PT_FIGH } },
    { "TOOL",  "Tools, Deco & Canvas Color",   10, 16, { TOOL_BGCOL, TOOL_HEAT, TOOL_COOL, TOOL_AIRP,
                                                         TOOL_AIRN,  TOOL_VAC,  TOOL_MIX,  PT_NONE,
                                                         TOOL_DECO_RED, TOOL_DECO_ORG, TOOL_DECO_YEL, TOOL_DECO_GRN,
                                                         TOOL_DECO_CYN, TOOL_DECO_BLU, TOOL_DECO_MAG, TOOL_DECO_CLR } },
};

#define CAT_FAV   0
#define CAT_COUNT (int)(sizeof(CATEGORIES) / sizeof(CATEGORIES[0]))
