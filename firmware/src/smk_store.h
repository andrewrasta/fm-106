/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Ported to the M-Vave SMK-37 by andrii.tsyhanok (ra5ta). */
/* FM-106 on the SMK-37: where settings, user presets and the data-region owner tag live in flash,
 * and the narrower FL_RANGE_OK the app's RAM flash driver checks. Included before fm1_flash.h
 * (from platform.c when BOARD_SMK37 is 1) and from host tests. */
#pragma once
#include <stdint.h>

#define SETTINGS_AT               0x0009D000u   /* 4 KiB sector at the start of the SMK's VM region */
#define FM106_PRESETS_FLASH_ADDR  0x0009E000u   /* 8 KiB (two 4 KiB sectors) for 128 user patches (U11-U88, B11-B88) */
#define FM106_PRESETS_FLASH_SIZE  0x2000u
#define OWNER_AT                  0x000AF000u   /* 4 KiB sector at the top of the shared Felucca/FM-106 store */
#ifndef SMK_DATA_FAMILY
#define SMK_DATA_FAMILY           "FM106"
#endif

#define FL_RANGE_OK(off, n) (FL_IN(off, n, FL_OTA_LO, FL_OTA_HI) || \
                             FL_IN(off, n, SETTINGS_AT, SETTINGS_AT + 0x1000u) || \
                             FL_IN(off, n, FM106_PRESETS_FLASH_ADDR, FM106_PRESETS_FLASH_ADDR + FM106_PRESETS_FLASH_SIZE) || \
                             FL_IN(off, n, OWNER_AT, OWNER_AT + 0x1000u))

#include "fm1_flash_map.h"

#if !BOARD_SMK37
#error "smk_store.h is the SMK-37 layout (BOARD_SMK37)"
#endif
_Static_assert(FL_IN(SETTINGS_AT, 0x1000u, FL_DATA_LO, FL_DATA_HI), "SMK: SETTINGS_AT outside FL_DATA");
_Static_assert(FL_IN(FM106_PRESETS_FLASH_ADDR, FM106_PRESETS_FLASH_SIZE, FL_DATA_LO, FL_DATA_HI),
               "SMK: FM106_PRESETS outside FL_DATA");
_Static_assert(FL_IN(OWNER_AT, 0x1000u, FL_DATA_LO, FL_DATA_HI), "SMK: OWNER_AT outside FL_DATA");
_Static_assert(SETTINGS_AT + 0x1000u <= FM106_PRESETS_FLASH_ADDR &&
               FM106_PRESETS_FLASH_ADDR + FM106_PRESETS_FLASH_SIZE <= OWNER_AT,
               "SMK: store regions overlap");
_Static_assert(FL_WIN_SAFE(SETTINGS_AT, OWNER_AT + 0x1000u), "SMK store: overlaps a protected range");
_Static_assert(OWNER_AT + 0x1000u <= FL_OTA_LO && FL_OTA_HI <= FL_CAL_LO, "SMK store: below the update area and BTIF");
_Static_assert(OWNER_AT + 0x1000u <= 0xC2000u, "SMK store: never in USRFLASH (the stock mapping)");
_Static_assert(sizeof SMK_DATA_FAMILY - 1u >= 1u && sizeof SMK_DATA_FAMILY - 1u <= 7u, "SMK store: family 1..7 characters");

/* the 16-byte owner tag: "SMK37DATA" + the family, zero padded */
static void smk_owner_tag(uint8_t tag[16])
{
    static const char FAM[] = SMK_DATA_FAMILY;
    uint32_t i;
    for (i = 0; i < 16u; i++)
        tag[i] = i < 9u ? (uint8_t)"SMK37DATA"[i] : i - 9u < sizeof FAM - 1u ? (uint8_t)FAM[i - 9u] : 0u;
}
