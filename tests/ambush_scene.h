/* ambush_scene.h -- walls round a spawn, for the shotgun's ambush
 * (skill_ambush.c)
 *
 * Walls 8 high, a voxel thick, stood on the ground wherever it is (`ground`
 * gives the floor of a column, NULL: flat at `g`):
 *
 *   as_compound   a square yard round the spawn, `half` from it each way,
 *                 its one gate on the west (`toward` -1) or the east (+1)
 *                 -- toward the other base --, `gate` either side of the
 *                 spawn's row: the spawn among walls, close quarters
 *   as_alley      the spawn at the closed east end of an alley `len` long
 *                 and 7 wide that runs west: close quarters too, but his
 *                 way out runs straight down it and sees all of it
 *
 * Used by ambush_test.c, tools/ambushscan.c and tools/modegames.c (-y). */
#ifndef AMBUSH_SCENE_H
#define AMBUSH_SCENE_H

#include "brain_sim.h"

enum { AS_WALL_H = 8 };

typedef int (*as_ground_fn)(int x, int y);

static inline void as_wall(bs_sim *s, as_ground_fn ground, int g, int x0, int y0, int x1, int y1)
{
	int x, y;

	for (y = y0; y <= y1; y++)
		for (x = x0; x <= x1; x++) {
			int f = ground ? ground(x, y) : g;

			bs_box(s, x, y, f - AS_WALL_H, x, y, f - 1, 1);
		}
}

static inline void as_compound(bs_sim *s, as_ground_fn ground, int g, int cx, int cy, int half, int gate, int toward)
{
	int gx = cx + toward * half, bx = cx - toward * half;

	as_wall(s, ground, g, cx - half, cy - half, cx + half, cy - half);         /* north */
	as_wall(s, ground, g, cx - half, cy + half, cx + half, cy + half);         /* south */
	as_wall(s, ground, g, bx, cy - half, bx, cy + half);                       /* the back */
	as_wall(s, ground, g, gx, cy - half, gx, cy - gate - 1);                   /* the front, the gate between */
	as_wall(s, ground, g, gx, cy + gate + 1, gx, cy + half);
}

static inline void as_alley(bs_sim *s, as_ground_fn ground, int g, int cx, int cy, int len)
{
	as_wall(s, ground, g, cx - len, cy - 4, cx + 4, cy - 4);
	as_wall(s, ground, g, cx - len, cy + 4, cx + 4, cy + 4);
	as_wall(s, ground, g, cx + 4, cy - 4, cx + 4, cy + 4);
}

#endif
