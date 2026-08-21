/* Tiny UI text kit — legibility + typography shared by every screen.
 *
 * md_ui_text is a drop-in DrawText replacement: soft dark shadow for
 * legibility, plus the game font (Allerta Stencil for display sizes,
 * IBM Plex Mono for body) baked per requested size from embedded TTFs.
 * md_ui_measure is the matching width probe — always pair it with
 * md_ui_text so centering uses identical metrics.
 */

#ifndef MIRROR_DUEL_RENDER_UI_H
#define MIRROR_DUEL_RENDER_UI_H

#include "raylib.h"

#include <stdbool.h>

/* Shadowed game text, top-left anchored (DrawText signature). */
void md_ui_text(const char *text, int x, int y, int size, Color color);

/* Shadowed game text centered on cx. */
void md_ui_text_center(const char *text, int cx, int y, int size, Color color);

/* Width of text under the same font/size md_ui_text would use. */
int md_ui_measure(const char *text, int size);

/* Bake the common text sizes through the font cache up front so the first
 * draws of each never hitch on atlas generation. Call once after window
 * init, before the first frame. */
void md_ui_warmup(void);

/* Unload cached font atlases. Safe to call without prior loads. */
void md_ui_shutdown(void);

#endif /* MIRROR_DUEL_RENDER_UI_H */
