#!/usr/bin/env python3
"""
openfpga-PowderToy Save Converter (by silverspork)
Bidirectional converter between Analogue Pocket (.ptw / .sta) and Desktop/Online Powder Toy (.cps).

Zero external dependencies (Python 3 standard library only).

Usage:
  # Convert a Pocket Memories (.sta / .ptw) save to a Desktop/Online Powder Toy (.cps) save:
  python3 tools/pt_convert.py my_pocket_save.sta my_desktop_save.cps

  # Convert a Desktop/Online Powder Toy (.cps) save to an Analogue Pocket (.ptw) save:
  python3 tools/pt_convert.py downloaded_save.cps pocket_world.ptw

  # Optional flags:
  #   --scale 1|2   Upscale factor when exporting .ptw -> .cps (default: 2 -> 400x336)
  #   --bg RRGGBB   Custom canvas hex background color when importing .cps -> .ptw (default: 000000)
"""

import argparse
import bz2
import os
import struct
import sys

SIM_W = 200
SIM_H = 168
PTW_WORDS = SIM_H * 256
PTW_BYTES = PTW_WORDS * 4  # 172,032 bytes = 0x2A000

META_MAGIC_BG  = 0x2A
META_MAGIC_CFG = 0x2B
META_MAGIC_FAV = 0x2C

# ============================================================================
# Pocket Core Element IDs (0..92, matches fpga/rtl/pt_pkg.sv)
# ============================================================================
POCKET_ELEMS = {
    "NONE": 0,
    "WALL": 1, "STNE": 2, "WOOD": 3, "GLAS": 4, "METL": 5, "BRMT": 6, "ICE": 7,
    "INSL": 8, "CLNE": 9, "VOID": 10, "DMND": 11, "TTAN": 12, "COAL": 13, "WAX": 14,
    "SPNG": 15, "SHLD": 16,
    "DUST": 17, "SAND": 18, "GUNP": 19, "SALT": 20, "SNOW": 21, "BCOL": 22, "THRM": 23,
    "PLNT": 24, "YEST": 25, "CLST": 26,
    "WATR": 27, "OIL": 28, "LAVA": 29, "ACID": 30, "NITR": 31, "DESL": 32, "LN2": 33,
    "SLTW": 34, "MWAX": 35, "DEUT": 36, "GLOW": 37, "MERC": 38,
    "FIRE": 39, "SMKE": 40, "WTRV": 41, "GAS": 42, "HYGN": 43, "OXYG": 44, "CO2": 45,
    "PLSM": 46, "NBLE": 47, "FWRK": 48,
    "C4": 49, "FUSE": 50, "BOMB": 51, "TNT": 52, "RBMB": 53,
    "SPRK": 54, "PSCN": 55, "NSCN": 56, "INST": 57, "SWCH": 58, "BTRY": 59, "WIRE": 60,
    "INWR": 61,
    "HEAC": 62, "COOL": 63, "LCRY": 64, "FRAY": 65, "PCLN": 66, "PVOD": 67, "HSWC": 68,
    "DTEC": 69, "TSNS": 70, "PSNS": 71,
    "BHOL": 72, "WHOL": 73, "GRAV": 74, "PUMP": 75,
    "URAN": 76, "PLUT": 77, "NEUT": 78, "PHOT": 79,
    "GOL": 80, "VIRS": 81, "SOAP": 82, "PRTI": 83, "PRTO": 84, "BCLN": 85, "CONV": 86,
    "VENT": 87, "VACU": 88, "TRON": 89, "STKM": 90, "STK2": 91, "FIGH": 92,
}

# Desktop Powder Toy element IDs (matches upstream src/simulation/elements/meson.build)
DESKTOP_NAMES = [
    "NONE", "DUST", "WATR", "OIL", "FIRE", "STNE", "LAVA", "GUNP", "NITR", "CLNE",
    "GAS", "PLEX", "GOO", "ICEI", "METL", "SPRK", "SNOW", "WOOD", "NEUT", "PLUT",
    "PLNT", "ACID", "VOID", "WTRV", "CNCT", "DSTW", "SALT", "SLTW", "DMND", "BMTL",
    "BRMT", "PHOT", "URAN", "WAX", "MWAX", "PSCN", "NSCN", "LNTG", "INSL", "BHOL",
    "WHOL", "RBDM", "LRBD", "NTCT", "SAND", "GLAS", "PTCT", "BGLA", "THDR", "PLSM",
    "ETRD", "NICE", "NBLE", "BTRY", "LCRY", "STKM", "SWCH", "SMKE", "DESL", "COAL",
    "LO2", "O2", "INWR", "YEST", "DYST", "THRM", "GLOW", "BRCK", "CFLM", "FIRW",
    "FUSE", "FSEP", "AMTR", "BCOL", "PCLN", "HSWC", "IRON", "MORT", "LIFE", "DLAY",
    "CO2", "DRIC", "CBNW", "STOR", "PVOD", "CONV", "CAUS", "LIGH", "TESC", "DEST",
    "SPNG", "RIME", "FOG", "BCLN", "LOVE", "DEUT", "WARP", "PUMP", "FWRK", "PIPE",
    "FRZZ", "FRZW", "GRAV", "BIZR", "BIZRG", "BIZRS", "INST", "ISOZ", "ISZS", "PRTI",
    "PRTO", "PSTE", "PSTS", "ANAR", "VINE", "INVIS", "E116", "SPAWN2", "SPAWN", "SHLD1",
    "SHLD2", "SHLD3", "SHLD4", "LOLZ", "WIFI", "FILT", "ARAY", "BRAY", "STKM2", "BOMB",
    "C5", "SING", "QRTZ", "PQRT", "EMP", "BREC", "ELEC", "ACEL", "DCEL", "BANG",
    "IGNT", "BOYL", "GEL", "TRON", "TTAN", "EXOT", None, "EMBR", "H2", "SOAP",
    "NBHL", "NWHL", "MERC", "PBCN", "GPMP", "CLST", "WIRE", "GBMB", "FIGH", "FRAY",
    "RPEL", "PPIP", "DTEC", "DMG", "TSNS", "VIBR", "BVBR", "CRAY", "PSTN", "FRME",
    "GOLD", "TUNG", "PSNS", "PROT", "VIRS", "VRSS", "VRSG", "GRVT", "DRAY", "CRMC",
    "HEAC", "SAWD", "POLO", "RFRG", "RFGL", "LSNS", "LDTC", "SLCN", "PTNM", "VSNS",
    "ROCK", "LITH", "RSST", "RSSS", "BASE", "SEED",
]
DESKTOP_NAME_TO_ID = {n: i for i, n in enumerate(DESKTOP_NAMES) if n is not None}

# Pocket -> Desktop canonical name mapping
POCKET_TO_DESKTOP_NAME = {
    "NONE": "NONE", "WALL": "DMND", "STNE": "STNE", "WOOD": "WOOD", "GLAS": "GLAS",
    "METL": "METL", "BRMT": "BRMT", "ICE": "ICEI", "INSL": "INSL", "CLNE": "CLNE",
    "VOID": "VOID", "DMND": "DMND", "TTAN": "TTAN", "COAL": "COAL", "WAX": "WAX",
    "SPNG": "SPNG", "SHLD": "SHLD1",
    "DUST": "DUST", "SAND": "SAND", "GUNP": "GUNP", "SALT": "SALT", "SNOW": "SNOW",
    "BCOL": "BCOL", "THRM": "THRM", "PLNT": "PLNT", "YEST": "YEST", "CLST": "CLST",
    "WATR": "WATR", "OIL": "OIL", "LAVA": "LAVA", "ACID": "ACID", "NITR": "NITR",
    "DESL": "DESL", "LN2": "LNTG", "SLTW": "SLTW", "MWAX": "MWAX", "DEUT": "DEUT",
    "GLOW": "GLOW", "MERC": "MERC",
    "FIRE": "FIRE", "SMKE": "SMKE", "WTRV": "WTRV", "GAS": "GAS", "HYGN": "H2",
    "OXYG": "O2", "CO2": "CO2", "PLSM": "PLSM", "NBLE": "NBLE", "FWRK": "FWRK",
    "C4": "PLEX", "FUSE": "FUSE", "BOMB": "BOMB", "TNT": "BANG", "RBMB": "RBDM",
    "SPRK": "SPRK", "PSCN": "PSCN", "NSCN": "NSCN", "INST": "INST", "SWCH": "SWCH",
    "BTRY": "BTRY", "WIRE": "WIRE", "INWR": "INWR",
    "HEAC": "HEAC", "COOL": "FRZZ", "LCRY": "LCRY", "FRAY": "FRAY", "PCLN": "PCLN",
    "PVOD": "PVOD", "HSWC": "HSWC",
    "DTEC": "DTEC", "TSNS": "TSNS", "PSNS": "PSNS",
    "BHOL": "BHOL", "WHOL": "WHOL", "GRAV": "GRAV", "PUMP": "PUMP",
    "URAN": "URAN", "PLUT": "PLUT", "NEUT": "NEUT", "PHOT": "PHOT",
    "GOL": "LIFE", "VIRS": "VIRS", "SOAP": "SOAP", "PRTI": "PRTI", "PRTO": "PRTO",
    "BCLN": "BCLN", "CONV": "CONV", "VENT": "PUMP", "VACU": "GPMP", "TRON": "TRON",
    "STKM": "STKM", "STK2": "STKM2", "FIGH": "FIGH",
}

# Desktop name -> Pocket name (including smart fallbacks for desktop-only elements!)
DESKTOP_TO_POCKET_NAME = {
    "NONE": "NONE", "DUST": "DUST", "WATR": "WATR", "OIL": "OIL", "FIRE": "FIRE",
    "STNE": "STNE", "LAVA": "LAVA", "GUNP": "GUNP", "NITR": "NITR", "CLNE": "CLNE",
    "GAS": "GAS", "PLEX": "C4", "GOO": "WAX", "ICEI": "ICE", "METL": "METL",
    "SPRK": "SPRK", "SNOW": "SNOW", "WOOD": "WOOD", "NEUT": "NEUT", "PLUT": "PLUT",
    "PLNT": "PLNT", "ACID": "ACID", "VOID": "VOID", "WTRV": "WTRV", "CNCT": "STNE",
    "DSTW": "WATR", "SALT": "SALT", "SLTW": "SLTW", "DMND": "DMND", "BMTL": "BRMT",
    "BRMT": "BRMT", "PHOT": "PHOT", "URAN": "URAN", "WAX": "WAX", "MWAX": "MWAX",
    "PSCN": "PSCN", "NSCN": "NSCN", "LNTG": "LN2", "INSL": "INSL", "BHOL": "BHOL",
    "WHOL": "WHOL", "RBDM": "RBMB", "LRBD": "RBMB", "NTCT": "NSCN", "SAND": "SAND",
    "GLAS": "GLAS", "PTCT": "PSCN", "BGLA": "SAND", "THDR": "PLSM", "PLSM": "PLSM",
    "ETRD": "METL", "NICE": "LN2", "NBLE": "NBLE", "BTRY": "BTRY", "LCRY": "LCRY",
    "STKM": "STKM", "SWCH": "SWCH", "SMKE": "SMKE", "DESL": "DESL", "COAL": "COAL",
    "LO2": "OXYG", "O2": "OXYG", "INWR": "INWR", "YEST": "YEST", "DYST": "DUST",
    "THRM": "THRM", "GLOW": "GLOW", "BRCK": "STNE", "CFLM": "FIRE", "FIRW": "FWRK",
    "FUSE": "FUSE", "FSEP": "C4", "AMTR": "VOID", "BCOL": "BCOL", "PCLN": "PCLN",
    "HSWC": "HSWC", "IRON": "METL", "MORT": "FWRK", "LIFE": "GOL", "DLAY": "INST",
    "CO2": "CO2", "DRIC": "ICE", "CBNW": "WATR", "STOR": "CLNE", "PVOD": "PVOD",
    "CONV": "CONV", "CAUS": "ACID", "LIGH": "PLSM", "TESC": "BTRY", "DEST": "BOMB",
    "SPNG": "SPNG", "RIME": "ICE", "FOG": "WTRV", "BCLN": "BCLN", "LOVE": "GLOW",
    "DEUT": "DEUT", "WARP": "PRTI", "PUMP": "PUMP", "FWRK": "FWRK", "PIPE": "TTAN",
    "FRZZ": "COOL", "FRZW": "ICE", "GRAV": "GRAV", "BIZR": "GLOW", "BIZRG": "GLOW",
    "BIZRS": "GLOW", "INST": "INST", "ISOZ": "URAN", "ISZS": "URAN", "PRTI": "PRTI",
    "PRTO": "PRTO", "PSTE": "WAX", "PSTS": "WAX", "ANAR": "DUST", "VINE": "PLNT",
    "INVIS": "GLAS", "SPAWN2": "STK2", "SPAWN": "STKM",
    "SHLD1": "SHLD", "SHLD2": "SHLD", "SHLD3": "SHLD", "SHLD4": "SHLD",
    "WIFI": "INST", "FILT": "GLAS", "ARAY": "INST", "BRAY": "PHOT", "STKM2": "STK2",
    "BOMB": "BOMB", "C5": "LN2", "SING": "BHOL", "QRTZ": "GLAS", "PQRT": "SAND",
    "EMP": "SPRK", "BREC": "BRMT", "ELEC": "SPRK", "ACEL": "FRAY", "DCEL": "FRAY",
    "BANG": "TNT", "IGNT": "FUSE", "BOYL": "GAS", "GEL": "SPNG", "TRON": "TRON",
    "TTAN": "TTAN", "EXOT": "GLOW", "EMBR": "FIRE", "H2": "HYGN", "SOAP": "SOAP",
    "NBHL": "BHOL", "NWHL": "WHOL", "MERC": "MERC", "PBCN": "BCLN", "GPMP": "PUMP",
    "CLST": "CLST", "WIRE": "WIRE", "GBMB": "BOMB", "FIGH": "FIGH", "FRAY": "FRAY",
    "RPEL": "WHOL", "PPIP": "TTAN", "DTEC": "DTEC", "DMG": "BOMB", "TSNS": "TSNS",
    "VIBR": "C4", "BVBR": "C4", "CRAY": "CLNE", "PSTN": "TTAN", "FRME": "TTAN",
    "GOLD": "METL", "TUNG": "TTAN", "PSNS": "PSNS", "PROT": "NEUT",
    "VIRS": "VIRS", "VRSS": "VIRS", "VRSG": "VIRS", "GRVT": "GRAV", "DRAY": "INST",
    "CRMC": "CLST", "HEAC": "HEAC", "SAWD": "DUST", "POLO": "PLUT",
    "RFRG": "LN2", "RFGL": "LN2", "LSNS": "DTEC", "LDTC": "DTEC", "SLCN": "METL",
    "PTNM": "METL", "VSNS": "PSNS", "ROCK": "STNE", "LITH": "RBMB",
    "RSST": "OIL", "RSSS": "WAX", "BASE": "ACID", "SEED": "PLNT",
}

POCKET_ID_TO_DESKTOP_ID = {
    pid: DESKTOP_NAME_TO_ID[POCKET_TO_DESKTOP_NAME[pname]]
    for pname, pid in POCKET_ELEMS.items()
}
POCKET_ID_TO_DESKTOP_IDENT = {
    pid: "DEFAULT_PT_" + POCKET_TO_DESKTOP_NAME[pname]
    for pname, pid in POCKET_ELEMS.items()
}
DESKTOP_ID_TO_POCKET_ID = {
    did: POCKET_ELEMS[DESKTOP_TO_POCKET_NAME.get(dname, "NONE")]
    for dname, did in DESKTOP_NAME_TO_ID.items()
}

# Wall ID mappings (Pocket 0..15 <-> Desktop SimulationData.h 0..18 + legacy O_WL_*)
POCKET_WALL_TO_DESKTOP = {
    0: 0,   # WL_NONE -> WL_ERASE
    1: 8,   # WL_WALL -> WL_WALL
    2: 1,   # WL_CNDTW -> WL_WALLELEC
    3: 2,   # WL_EWALL -> WL_EWALL
    4: 3,   # WL_DTECT -> WL_DETECT
    5: 5,   # WL_FAN -> WL_FAN
    6: 6,   # WL_LIQD -> WL_ALLOWLIQUID
    7: 7,   # WL_ABSRB -> WL_DESTROYALL
    8: 9,   # WL_AIR -> WL_ALLOWAIR
    9: 10,  # WL_POWDR -> WL_ALLOWPOWDER
    10: 11, # WL_CNDTR -> WL_ALLOWALLELEC
    11: 13, # WL_GAS -> WL_ALLOWGAS
    12: 14, # WL_GRVTY -> WL_GRAV
    13: 15, # WL_ENRGY -> WL_ALLOWENERGY
    14: 16, # WL_NOAIR -> WL_BLOCKAIR
    15: 18, # WL_STASIS -> WL_STASIS
}
DESKTOP_WALL_TO_POCKET = {v: k for k, v in POCKET_WALL_TO_DESKTOP.items()}
# Also handle legacy OPS1 O_WL_* IDs (122..145)
DESKTOP_WALL_TO_POCKET.update({
    122: 2, 123: 3, 124: 4, 127: 5, 255: 5, 128: 6, 129: 7, 130: 0,
    131: 1, 132: 8, 133: 9, 134: 10, 140: 11, 142: 12, 145: 13,
})

# 3-bit Pocket Decoration palette <-> 32-bit Desktop ARGB dcolour
POCKET_DECO_ARGB = [
    0x00000000, # 0: none
    0xFFFF3030, # 1: Red
    0xFFFF9020, # 2: Orange
    0xFFFFE830, # 3: Yellow
    0xFF30E850, # 4: Green
    0xFF30E8FF, # 5: Cyan
    0xFF4070FF, # 6: Blue
    0xFFF040FF, # 7: Magenta
]


def argb_to_pocket_deco(dcol: int) -> int:
    a = (dcol >> 24) & 0xFF
    if a < 64:
        return 0
    r, g, b = (dcol >> 16) & 0xFF, (dcol >> 8) & 0xFF, dcol & 0xFF
    best_i, best_d = 1, 10**9
    for i in range(1, 8):
        pr, pg, pb = (POCKET_DECO_ARGB[i] >> 16) & 0xFF, (POCKET_DECO_ARGB[i] >> 8) & 0xFF, POCKET_DECO_ARGB[i] & 0xFF
        d = (r - pr) ** 2 + (g - pg) ** 2 + (b - pb) ** 2
        if d < best_d:
            best_d, best_i = d, i
    return best_i


# ============================================================================
# Minimal Pure-Python BSON Encoder & Decoder (OPS1 / Powder Toy compatible!)
# ============================================================================
def bson_encode(doc: dict) -> bytes:
    out = bytearray()
    for key, val in doc.items():
        kb = key.encode("utf-8") + b"\x00"
        if isinstance(val, bool):
            out.append(0x08)
            out.extend(kb)
            out.append(1 if val else 0)
        elif isinstance(val, int):
            if -2147483648 <= val <= 2147483647:
                out.append(0x10)
                out.extend(kb)
                out.extend(struct.pack("<i", val))
            else:
                out.append(0x12)
                out.extend(kb)
                out.extend(struct.pack("<q", val))
        elif isinstance(val, float):
            out.append(0x01)
            out.extend(kb)
            out.extend(struct.pack("<d", val))
        elif isinstance(val, str):
            sb = val.encode("utf-8") + b"\x00"
            out.append(0x02)
            out.extend(kb)
            out.extend(struct.pack("<i", len(sb)))
            out.extend(sb)
        elif isinstance(val, (bytes, bytearray)):
            # Desktop Powder Toy REQUIRES BSON binary subtype 128 (0x80 = User Defined)!
            out.append(0x05)
            out.extend(kb)
            out.extend(struct.pack("<i", len(val)))
            out.append(0x80)
            out.extend(val)
        elif isinstance(val, dict):
            sub = bson_encode(val)
            out.append(0x03)
            out.extend(kb)
            out.extend(sub)
        elif isinstance(val, list):
            sub = bson_encode({str(i): v for i, v in enumerate(val)})
            out.append(0x04)
            out.extend(kb)
            out.extend(sub)
        else:
            raise TypeError(f"Unsupported BSON type for key '{key}': {type(val)}")
    out.append(0x00)
    return struct.pack("<i", len(out) + 4) + bytes(out)


def bson_decode(data: bytes, offset: int = 0) -> tuple[dict, int]:
    doc_len = struct.unpack_from("<i", data, offset)[0]
    end = offset + doc_len - 1
    pos = offset + 4
    res = {}
    while pos < end:
        etype = data[pos]
        pos += 1
        if etype == 0:
            break
        z = data.index(0, pos)
        key = data[pos:z].decode("utf-8", errors="replace")
        pos = z + 1
        if etype == 0x01:  # double
            val = struct.unpack_from("<d", data, pos)[0]
            pos += 8
        elif etype == 0x02:  # string
            slen = struct.unpack_from("<i", data, pos)[0]
            pos += 4
            val = data[pos:pos + slen - 1].decode("utf-8", errors="replace")
            pos += slen
        elif etype == 0x03:  # embedded doc
            val, pos = bson_decode(data, pos)
        elif etype == 0x04:  # array
            arr_doc, pos = bson_decode(data, pos)
            val = [arr_doc[k] for k in sorted(arr_doc.keys(), key=lambda s: int(s))]
        elif etype == 0x05:  # binary
            blen = struct.unpack_from("<i", data, pos)[0]
            pos += 4
            subtype = data[pos]
            pos += 1
            if subtype == 2:
                blen = struct.unpack_from("<i", data, pos)[0]
                pos += 4
            val = data[pos:pos + blen]
            pos += blen
        elif etype == 0x08:  # bool
            val = bool(data[pos])
            pos += 1
        elif etype == 0x0A:  # null
            val = None
        elif etype == 0x10:  # int32
            val = struct.unpack_from("<i", data, pos)[0]
            pos += 4
        elif etype in (0x11, 0x12):  # uint64 / int64
            val = struct.unpack_from("<q", data, pos)[0]
            pos += 8
        else:
            raise ValueError(f"Unsupported BSON element type 0x{etype:02x} at offset {pos}")
        res[key] = val
    return res, offset + doc_len


# ============================================================================
# Pocket (.ptw / .sta) <-> Desktop (.cps) Converters
# ============================================================================
def ptw_to_cps(in_path: str, out_path: str, scale: int = 2) -> None:
    raw = open(in_path, "rb").read()
    if len(raw) < PTW_BYTES:
        raise ValueError(f"{in_path} is {len(raw)} bytes; expected {PTW_BYTES} bytes (0x2A000) Pocket save.")
    words = struct.unpack_from(f"<{PTW_WORDS}I", raw, 0)

    # Read saved flags (row 0, x=251)
    air_en, amb_heat, newt_grav, grav_mode = 1, 0, 0, 0
    w_cfg = words[251]
    if ((w_cfg >> 24) & 0x3F) == META_MAGIC_CFG:
        air_en    = (w_cfg >> 0) & 1
        amb_heat  = (w_cfg >> 2) & 1
        newt_grav = (w_cfg >> 3) & 1
        grav_mode = (w_cfg >> 10) & 3

    # Unpack 200x168 1-particle walls from padding x=200..228
    pocket_walls = [[0] * SIM_W for _ in range(SIM_H)]
    for y in range(SIM_H):
        x = 0
        for g in range(29):
            w = words[y * 256 + 200 + g]
            for k in range(7):
                if x < SIM_W:
                    pocket_walls[y][x] = (w >> (k * 4)) & 0xF
                    x += 1

    scale = 2 if scale >= 2 else 1
    part_w = SIM_W * scale
    part_h = SIM_H * scale
    blk_w = part_w // 4
    blk_h = part_h // 4

    # Build desktop wallMap (blk_w x blk_h) + fanMap
    wall_map = bytearray(blk_w * blk_h)
    fan_map = bytearray()
    has_walls = False
    for by in range(blk_h):
        for bx in range(blk_w):
            # Sample center of block in Pocket coords
            px = min(SIM_W - 1, (bx * 4 + 2) // scale)
            py = min(SIM_H - 1, (by * 4 + 2) // scale)
            pw = pocket_walls[py][px]
            dw = POCKET_WALL_TO_DESKTOP.get(pw, 0)
            wall_map[by * blk_w + bx] = dw
            if dw:
                has_walls = True
            if dw == 5:  # WL_FAN
                fan_map.extend([192, 127])  # gentle +X blow

    # Build partsPos (3 bytes per pixel, big-endian count) & partsData
    parts_pos = bytearray(part_w * part_h * 3)
    parts_data = bytearray()
    palette_ids = set()
    pcount = 0

    for y in range(part_h):
        sy = y // scale
        row_off = sy * 256
        for x in range(part_w):
            sx = x // scale
            cell = words[row_off + sx]
            pt = cell & 0x7F
            if pt == 0 or pt >= len(POCKET_ELEMS):
                continue

            dt = POCKET_ID_TO_DESKTOP_ID.get(pt, 0)
            if dt == 0:
                continue

            # Only emit 1 particle for STKM/STK2/FIGH per character cluster to avoid duplicates
            if pt in (90, 91, 92) and ((x % scale) != 0 or (y % scale) != 0):
                continue

            palette_ids.add((POCKET_ID_TO_DESKTOP_IDENT[pt], dt))
            pcount += 1

            pos_idx = (y * part_w + x) * 3
            parts_pos[pos_idx]     = 0
            parts_pos[pos_idx + 1] = 0
            parts_pos[pos_idx + 2] = 1

            pct = (cell >> 7) & 0x7F
            ptp = (cell >> 14) & 0x7F
            plf = (cell >> 21) & 0x1F
            pdc = (cell >> 26) & 0x07

            degc = ptp * 16 - 200
            temp_k = max(0, min(65535, int(round(degc + 273.15))))
            dct = POCKET_ID_TO_DESKTOP_ID.get(pct, 0) if pct else 0
            if dct:
                palette_ids.add((POCKET_ID_TO_DESKTOP_IDENT[pct], dct))

            # Build OPS1 particle entry
            fdesc = 0
            extra = bytearray()

            # Temperature: 1-byte room offset if within [-126, 126], else 2-byte Kelvin
            toff = temp_k - 294
            if -126 <= toff <= 126:
                extra.append(toff & 0xFF)
            else:
                fdesc |= 0x01
                extra.extend(struct.pack("<H", temp_k))

            # Life
            if plf:
                fdesc |= 0x02
                extra.append(min(255, plf * 2))

            # ctype
            if dct:
                fdesc |= 0x20
                extra.append(dct & 0xFF)

            # Decoration color
            if pdc:
                fdesc |= 0x40
                dargb = POCKET_DECO_ARGB[pdc]
                extra.extend([
                    (dargb >> 24) & 0xFF,
                    (dargb >> 16) & 0xFF,
                    (dargb >> 8) & 0xFF,
                    dargb & 0xFF,
                ])

            parts_data.append(dt & 0xFF)
            parts_data.extend(struct.pack("<H", fdesc))
            parts_data.extend(extra)

    doc = {
        "origin": {
            "majorVersion": 97,
            "minorVersion": 0,
            "buildNum": 0,
            "snapshotId": 0,
            "releaseType": "R",
            "platform": "Analogue Pocket (silverspork)",
        },
        "minimumVersion": {"major": 94, "minor": 0},
        "waterEEnabled": False,
        "legacyEnable": False,
        "gravityEnable": bool(newt_grav),
        "aheat_enable": bool(amb_heat),
        "paused": False,
        "gravityMode": 0 if grav_mode == 0 else (2 if grav_mode == 1 else 0),
        "airMode": 0 if air_en else 4,
        "convectionMode": 0,
        "edgeMode": 0,
        "pmapbits": 8,
    }
    if pcount > 0:
        doc["parts"] = bytes(parts_data)
        doc["partsPos"] = bytes(parts_pos)
        doc["palette"] = {ident: did for ident, did in sorted(palette_ids, key=lambda x: x[1])}
    if has_walls:
        doc["wallMap"] = bytes(wall_map)
        if fan_map:
            doc["fanMap"] = bytes(fan_map)

    bson_bytes = bson_encode(doc)
    comp = bz2.compress(bson_bytes)
    header = b"OPS1" + bytes([97, 4, blk_w, blk_h]) + struct.pack("<I", len(bson_bytes))
    with open(out_path, "wb") as f:
        f.write(header + comp)

    print(f"[ptw->cps] Wrote {out_path} ({len(header) + len(comp)} bytes): "
          f"{part_w}x{part_h}, {pcount} particles, walls={'yes' if has_walls else 'no'}")


def cps_to_ptw(in_path: str, out_path: str, bg_hex: str = "000000") -> None:
    raw = open(in_path, "rb").read()
    if len(raw) < 16 or raw[:4] != b"OPS1":
        raise ValueError(f"{in_path} is not a valid OPS1 .cps Powder Toy save (magic={raw[:4]!r}).")

    cell_sz = raw[5]
    blk_w, blk_h = raw[6], raw[7]
    uncomp_len = struct.unpack_from("<I", raw, 8)[0]
    bson_bytes = bz2.decompress(raw[12:])
    if len(bson_bytes) < uncomp_len:
        print(f"Warning: decompressed {len(bson_bytes)} bytes (header said {uncomp_len})")

    doc, _ = bson_decode(bson_bytes, 0)
    part_w = blk_w * cell_sz
    part_h = blk_h * cell_sz

    # Build palette map (saved numeric ID -> Pocket element ID)
    id_map = dict(DESKTOP_ID_TO_POCKET_ID)
    if "palette" in doc and isinstance(doc["palette"], dict):
        for ident, num in doc["palette"].items():
            short = ident.replace("DEFAULT_PT_", "")
            if short in DESKTOP_TO_POCKET_NAME:
                id_map[int(num)] = POCKET_ELEMS[DESKTOP_TO_POCKET_NAME[short]]

    # Prepare Pocket cell grid (256-stride x 168 rows) + 200x168 walls
    words = [0] * PTW_WORDS
    pocket_walls = [[0] * SIM_W for _ in range(SIM_H)]

    # Decode walls (scale blk_w x blk_h -> 200x168)
    wall_count = 0
    if "wallMap" in doc and isinstance(doc["wallMap"], (bytes, bytearray)):
        wm = doc["wallMap"]
        for py in range(SIM_H):
            by = min(blk_h - 1, (py * blk_h) // SIM_H)
            for px in range(SIM_W):
                bx = min(blk_w - 1, (px * blk_w) // SIM_W)
                idx = by * blk_w + bx
                if idx < len(wm) and wm[idx]:
                    pw = DESKTOP_WALL_TO_POCKET.get(wm[idx], 1)
                    pocket_walls[py][px] = pw
                    if pw:
                        wall_count += 1

    # Decode particles & map coordinates part_w x part_h -> 200x168
    pcount = 0
    if "parts" in doc and "partsPos" in doc:
        pdata = doc["parts"]
        ppos = doc["partsPos"]
        p_idx = 0
        pos_idx = 0
        plen = len(pdata)

        for y in range(part_h):
            dy = min(SIM_H - 1, (y * SIM_H) // part_h)
            for x in range(part_w):
                if pos_idx + 3 > len(ppos):
                    break
                cnt = (ppos[pos_idx] << 16) | (ppos[pos_idx + 1] << 8) | ppos[pos_idx + 2]
                pos_idx += 3
                dx = min(SIM_W - 1, (x * SIM_W) // part_w)

                for _ in range(cnt):
                    if p_idx + 3 >= plen:
                        break
                    dtype = pdata[p_idx]
                    fdesc = pdata[p_idx + 1] | (pdata[p_idx + 2] << 8)
                    p_idx += 3

                    if fdesc & 0x4000:
                        dtype |= (pdata[p_idx] << 8)
                        p_idx += 1

                    # Temperature
                    if fdesc & 0x01:
                        temp_k = pdata[p_idx] | (pdata[p_idx + 1] << 8)
                        p_idx += 2
                    else:
                        off = pdata[p_idx]
                        p_idx += 1
                        if off >= 0x80:
                            off -= 0x100
                        temp_k = off + 294.15

                    if fdesc & 0x8000:
                        fdesc |= (pdata[p_idx] << 16)
                        p_idx += 1

                    # Life
                    life = 0
                    if fdesc & 0x02:
                        life = pdata[p_idx]
                        p_idx += 1
                        if fdesc & 0x04:
                            life |= (pdata[p_idx] << 8)
                            p_idx += 1

                    # tmp (skip)
                    if fdesc & 0x08:
                        p_idx += 1
                        if fdesc & 0x10:
                            p_idx += 1
                            if fdesc & 0x1000:
                                p_idx += 2

                    # ctype
                    ctype = 0
                    if fdesc & 0x20:
                        ctype = pdata[p_idx]
                        p_idx += 1
                        if fdesc & 0x200:
                            ctype |= (pdata[p_idx] << 24) | (pdata[p_idx + 1] << 16) | (pdata[p_idx + 2] << 8)
                            p_idx += 3

                    # dcolour
                    dcol = 0
                    if fdesc & 0x40:
                        dcol = (pdata[p_idx] << 24) | (pdata[p_idx + 1] << 16) | (pdata[p_idx + 2] << 8) | pdata[p_idx + 3]
                        p_idx += 4

                    if fdesc & 0x80:
                        p_idx += 1  # vx
                    if fdesc & 0x100:
                        p_idx += 1  # vy
                    if fdesc & 0x400:
                        p_idx += 2 if (fdesc & 0x800) else 1  # tmp2
                    if fdesc & 0x2000:
                        p_idx += 8 if (fdesc & 0x10000) else 4  # tmp3/tmp4

                    ptype = id_map.get(dtype, 0)
                    if ptype == 0:
                        continue

                    pctype = id_map.get(ctype & 0xFF, 0) if ctype else 0
                    degc = temp_k - 273.15
                    ptemp = max(0, min(127, int(round((degc + 200.0) / 16.0))))
                    plife = max(0, min(31, life >> 1 if life > 31 else life))
                    pdeco = argb_to_pocket_deco(dcol)

                    cell = (ptype & 0x7F) | ((pctype & 0x7F) << 7) | ((ptemp & 0x7F) << 14) | ((plife & 0x1F) << 21) | ((pdeco & 0x7) << 26)
                    words[dy * 256 + dx] = cell
                    pcount += 1

    # Pack 200x168 walls into cell_ram padding x=200..228 (7 x 4-bit per 30-bit word)
    for y in range(SIM_H):
        for g in range(29):
            w = 0
            for k in range(7):
                x = g * 7 + k
                if x < SIM_W:
                    w |= (pocket_walls[y][x] & 0xF) << (k * 4)
            words[y * 256 + 200 + g] = w

    # Write Canvas BG + Settings metadata at row 0, x=250..251
    bg_rgb = int(bg_hex.lstrip("#"), 16) & 0xFFFFFF
    air_en = 0 if doc.get("airMode", 0) == 4 else 1
    amb_heat = 1 if doc.get("aheat_enable", False) else 0
    newt_grav = 1 if doc.get("gravityEnable", False) else 0
    grav_mode = 1 if doc.get("gravityMode", 0) == 2 else 0
    flags = (air_en << 0) | (1 << 1) | (amb_heat << 2) | (newt_grav << 3) | (1 << 4) | (0 << 5) | (1 << 6) | (0 << 7) | (grav_mode << 10)
    words[250] = (META_MAGIC_BG << 24) | bg_rgb
    words[251] = (META_MAGIC_CFG << 24) | flags

    with open(out_path, "wb") as f:
        f.write(struct.pack(f"<{PTW_WORDS}I", *words))

    print(f"[cps->ptw] Wrote {out_path} ({PTW_BYTES} bytes = 0x2A000): "
          f"scaled {part_w}x{part_h} -> {SIM_W}x{SIM_H}, {pcount} particles, {wall_count} wall px")


def main():
    ap = argparse.ArgumentParser(description="Convert between Analogue Pocket (.ptw/.sta) and Desktop Powder Toy (.cps) saves.")
    ap.add_argument("input", help="Input file (.cps, .ptw, or .sta)")
    ap.add_argument("output", help="Output file (.ptw or .cps)")
    ap.add_argument("--scale", type=int, default=2, choices=[1, 2],
                    help="Upscale factor for .ptw -> .cps export (default: 2 -> 400x336)")
    ap.add_argument("--bg", default="000000", help="Canvas background hex color for .cps -> .ptw (default: 000000)")
    args = ap.parse_args()

    in_ext = os.path.splitext(args.input)[1].lower()
    out_ext = os.path.splitext(args.output)[1].lower()

    if in_ext == ".cps" or out_ext in (".ptw", ".sta"):
        cps_to_ptw(args.input, args.output, bg_hex=args.bg)
    elif out_ext == ".cps" or in_ext in (".ptw", ".sta"):
        ptw_to_cps(args.input, args.output, scale=args.scale)
    else:
        print("Please use .cps and .ptw/.sta file extensions so direction is clear.", file=sys.stderr)
        sys.exit(1)


if __name__ == "__main__":
    main()
