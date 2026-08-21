/* Post-FX frame wrapper: offscreen scene target + bloom + composite grade.
 *
 * Owns the frame boundaries for md_render_frame:
 *   md_post_frame_begin(clear)   replaces BeginDrawing + ClearBackground
 *   (world + world-veils render here)
 *   md_post_present(reduce01)    ends the scene target, blooms + grades it
 *   (UI renders here — crisp, on top of the graded frame)
 *   md_post_frame_finish()       replaces EndDrawing
 *
 * When GPU resources are unavailable the wrapper degrades to the direct
 * immediate-mode path (begin/present/finish pass straight through), so
 * callers never branch on availability.
 */

#ifndef MIRROR_DUEL_RENDER_POST_H
#define MIRROR_DUEL_RENDER_POST_H

#include "raylib.h"

#include <stdbool.h>

/* Load shaders + allocate targets for w x h. Returns false (and stays
 * inactive -> direct-mode fallback) when GLSL compilation fails. */
bool md_post_init(int w, int h);

void md_post_shutdown(void);

/* Track window size; recreates targets when it changed. Call once per frame
 * before frame_begin. Safe no-op while inactive. */
void md_post_sync_size(int w, int h);

void md_post_frame_begin(Color clear);

/* Ends the scene target, runs bloom + composite onto the backbuffer. UI drawn
 * after this lands crisp on top of the graded frame. */
void md_post_present(float reduce01);

/* Impact-reactive grade pulse: adds amount01 (clamped 0..1) to an internal
 * pulse that decays exponentially (~6/s). While up, bloom strength and
 * chromatic aberration rise in md_post_present; at 0 the frame is untouched.
 * Call on impacts (hits, parries, splats). */
void md_post_impulse(float amount01);

/* Grade scales multiplied into the composite constants (defaults 1,1,1).
 * Values < 0 clamp to 0. Call after init or whenever the mood shifts. */
void md_post_set_grade(float grain01, float ca01, float vign01);

/* Closes the frame (EndDrawing). */
void md_post_frame_finish(void);

#endif /* MIRROR_DUEL_RENDER_POST_H */
