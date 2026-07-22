#ifndef MIRROR_DUEL_PALETTE_H
#define MIRROR_DUEL_PALETTE_H

#include "raylib.h"

/*
 * Redline Sector visual spine — low-tech military / dusty fluorescent.
 * Hot trace = dirty amber exhaust (player). Cold copy = gray-green tube light (rival).
 * Do NOT reintroduce arcade cyan / lava-orange neon.
 */

/* Legacy alias names kept so UI files can remap with one block change. */
#define MD_COL_HOT       ((Color){186, 112, 46, 255})   /* dirty amber */
#define MD_COL_HOT_HI    ((Color){204, 152, 68, 255})   /* dull brass */
#define MD_COL_COLD      ((Color){108, 128, 116, 255})  /* gray-green */
#define MD_COL_COLD_HI   ((Color){158, 172, 162, 255})  /* fluorescent wash */
#define MD_COL_OLIVE     ((Color){68, 74, 48, 255})
#define MD_COL_RUST      ((Color){132, 74, 40, 255})
#define MD_COL_STONE     ((Color){40, 38, 34, 255})
#define MD_COL_STONE_DEEP ((Color){22, 20, 18, 255})
#define MD_COL_MUD       ((Color){56, 50, 40, 255})
#define MD_COL_PAPER     ((Color){186, 176, 148, 255})
#define MD_COL_STEEL     ((Color){92, 96, 90, 255})
#define MD_COL_RIM       ((Color){168, 160, 148, 255})

#endif /* MIRROR_DUEL_PALETTE_H */
