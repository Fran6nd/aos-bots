/* build_int.h -- what the building skills share, and nobody else
 * Copyright (C) 2026 Fran6nd. GPL-3.0-or-later; see LICENSE.
 *
 * PRIVATE to skill_build.c, skill_cut.c, skill_part.c, skill_brace.c,
 * skill_order.c and skill_walkway.c (skill_build.c's head says which is
 * which). Each function is documented where it is defined; what the rest
 * of the core calls of them is in brain.h and skills.h.
 */
#ifndef BC_BUILD_INT_H
#define BC_BUILD_INT_H

#include "brain.h"

/* --- skill_build.c: the edit of one voxel ---------------------------- */

static const double EDIT_SECS = 15.0;   /* at the stand, and the edit not made: given up */

/* a zone keeps the team's, the bot's hands off the voxel (dig 1, build 0) */
int bc_zoned_for(const bc_engine *e, int team, int x, int y, int z, int dig);
int bc_zoned(const bc_bot *b, int x, int y, int z, int dig);
/* in the room a structure of the team's is climbed through */
int bc_in_climb_room(bc_engine *e, int team, int x, int y, int z);
/* a building skill's tick done: the block held out, or the gun */
bt_status bc_hold_block(bc_bot *b, bt_status r);
/* the stands it found no way to */
int bc_no_way_to(const bc_bot *b, bc_nav_node n);
void bc_no_way_noted(bc_bot *b, bc_nav_node n);
/* a part of bp a body stands on (bp NULL, or no floors said: any) */
int bc_stood_on(const bc_blueprint *bp, int x, int y, int z);
/* where to stand for an edit (into b->bld.from), and the edit made */
int bc_edit_stand(bc_bot *b, const bc_blueprint *bp, int x, int y, int z, int build);
bt_status bc_edit_voxel(bc_bot *b, const bc_blueprint *bp, int x, int y, int z, int build, double secs);

/* --- skill_part.c ---------------------------------------------------- */

/* the part of bp the bot works at, or -1 */
int bc_held_part(const bc_bot *b, const bc_blueprint *bp);

/* --- skill_brace.c --------------------------------------------------- */

/* a blueprint's cell at (x, y, z), nothing else said of it */
void bc_link_cell(bc_bp_cell *c, int x, int y, int z);

/* --- skill_walkway.c -------------------------------------------------- */

/* the floors a man walks to from `at` and back from, nearest first (some two
 * thousand at most): how many. The engine's own room, until the next call
 * that floods (DECIDE, one bot at a time) */
int bc_floors_back(const bc_engine *e, bc_nav_node at, const bc_nav_node **out);

/* --- skill_order.c: floors, and the sides of one ---------------------- */

int bc_air_at(const bc_map *m, int x, int y, int z);
/* solid, with room over it to stand */
int bc_floor_at(const bc_map *m, int x, int y, int z);
/* the floor under a point */
int bc_floor_under(const bc_map *m, bl_vec3 p, int *x, int *y, int *z);

enum { STAIR_REACH = 48 };          /* how far over the floor a top step is looked for */
enum { SIDES_W = 2 * STAIR_REACH + 1, STAIR_SIDES = SIDES_W * SIDES_W * 4 };

typedef struct { int16_t x, y, z; int32_t d; } stair_top;

/* the steps beside a floor: level with it, a voxel under it */
void bc_floor_sides(const bc_engine *e, int team, int hx, int hy, int tz, float ax, float ay,
                    stair_top *tops, int *ntops, stair_top *rtops, int *nr);

#endif
