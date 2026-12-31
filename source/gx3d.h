/*
 * gx3d.h - REAL Nintendo DS ARM9 GX hardware 3D world renderer
 *          (튀어나와요 피클의 숲 DS+ v1.1.0)
 *
 * Only the ARM9 build links these; the host preview/test harness keeps using
 * the portable C99 software renderer in render.c.
 */
#ifndef PICKLE_GX3D_H
#define PICKLE_GX3D_H

#include "game.h"

void gx3d_enter(void);              /* switch top screen to MODE_0_3D, allocate textures */
void gx3d_leave(void);              /* switch top screen back to the 2D bitmap mode   */
void gx3d_render(const Game *g);    /* draw the 3D world + HUD quad, ends with glFlush */

#endif /* PICKLE_GX3D_H */
