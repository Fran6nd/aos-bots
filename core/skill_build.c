/* skill_build.c -- Building and breaking at a place a tree names
 * Copyright (C) 2026 Fran6nd. GPL-3.0-or-later; see LICENSE.
 *
 * New (2026-11-25), for a mode where what is built IS the game -- a
 * tower to an objective in the sky (babel) -- and for any script that
 * wants a bot to put a block somewhere or take one away. Routes already
 * dig and build on the way to a place (nav.h); these two make a place's
 * very floor, or a voxel's removal, the purpose. The engine knows no
 * tower and no mode: the script names the place (`@<name>`, the bridge).
 *
 * Here is the edit of ONE voxel (where to stand for it, how it is made,
 * what every word that builds or digs goes by) and the words that need no
 * more: these, put_at, build_cover, build_perch. The others, over it
 * (build_int.h is what they share):
 *
 *   skill_cut.c      breaking a structure: dig_weakest, shoot_out,
 *                    destroy, fell
 *   skill_part.c     building a blueprint, a part at a time: build_part
 *   skill_brace.c    a structure held by a line of blocks: brace
 *   skill_order.c    what a leader orders built: a prefab, a stair to a
 *                    spot: order_build
 *   skill_walkway.c  a walkway to a floor, or from a structure to
 *                    another: bridge_to, join
 *
 *  - build_at <place>   stand on the floor under the place: the voxel an
 *                       eye at the place would stand on. Not snapped to
 *                       the nearest floor there is (go_to does that): a
 *                       floor that is not there is BUILT, by the route --
 *                       up a stair and one more step, a bridge: what a
 *                       player could build from where it stands (a face
 *                       it sees; lib_botlink holds a bot to that). Needs
 *                       the setting edit to allow building
 *                       (and digging, where the way needs it). SUCCESS
 *                       standing there; FAILURE no such place, edits not
 *                       allowed, no way (the route's own failure).
 *  - dig_at <place>     the voxel at the place (the block, not a floor:
 *                       a script names a block "x y z") is taken away:
 *                       near enough to reach it (4 of the eye; the
 *                       server allows 5), spade out, the head on it,
 *                       dug at the bot's cadence. SUCCESS when it is gone
 *                       (or was); FAILURE no such place, digging not
 *                       allowed, no way near, or 15 s without it going.
 */
#include <math.h>

#include "build_int.h"

/* a zone the server's rules keep this bot's hands off (the setting zone:
 * everybody's, or its team's) -- what the planner's routes respect too */
int bc_zoned_for(const bc_engine *e, int team, int x, int y, int z, int dig)
{
	return bc_nav_zoned(e->zones, e->nzones, team, x, y, z, dig);
}

int bc_zoned(const bc_bot *b, int x, int y, int z, int dig)
{
	return bc_zoned_for(b->e, bc_me(b)->team, x, y, z, dig);
}

/* THE ROOM TO CLIMB A STRUCTURE THROUGH: is the voxel in what a body needs
 * over a part of a structure the team builds (bc_parts_for) -- the three
 * voxels it stands in, and the one its head rises through as it steps up
 * from there (nav.h, BC_NAV_PARTS_ROOM: the routes build nothing in it
 * either)? A part itself is not: the structure is built as it is drawn. */
int bc_in_climb_room(bc_engine *e, int team, int x, int y, int z)
{
	const bc_nav_protect *parts = bc_parts_for(e, team);
	int k;

	if (!parts || bc_nav_protect_has(parts, x, y, z))
		return 0;
	for (k = 1; k <= BC_NAV_PARTS_ROOM; k++)
		if (bc_nav_protect_has(parts, x, y, z + k))
			return 1;
	return 0;
}

/* BUILDING IS A HELD FOCUS (the owner: "bots switch tool between each
 * block they place. ... when focusing on building, only an enemy
 * running/shooting (heard close) or a grenade should distract them, or an
 * enemy in their field of view"). The wishes are stated anew each tick,
 * the gun by default (engine.c), and a builder walking from one part's
 * stand to the next, or waiting for its next block, used to take the gun
 * out between every two blocks. A skill that builds holds the block out
 * the whole time (bc_hold_block), and only this says when the focus is
 * broken -- the one place:
 *   - an enemy in sight that it would fire at (bc_would_fire: in its gun's
 *     engaging range; sight is the field of view: senses.c). One farther
 *     off is no reason to stand with the gun out: it does not shoot him,
 *     and the tree that has it build with him there meant it to;
 *   - shot at: hurt by somebody, a round close by, a team-mate killed by
 *     it (senses' shot_at, `under_fire`'s), within FOCUS_SECS;
 *   - an enemy heard close, shooting or running (a shot, a step), within
 *     FOCUS_NEAR and FOCUS_SECS;
 *   - a grenade it would be hurt by (as the jolt that wakes every pick,
 *     engine.c: a threat of 25 or more).
 * Then the wishes are the fight's (fire_at_will takes the gun out). */
static const double FOCUS_SECS = 2.0;    /* a moment to look up and place it */
static const float FOCUS_NEAR = 15.0f;   /* close: a sprint of two seconds */

static int focus_broken(bc_bot *b)
{
	const bc_engine *e = b->e;
	const bc_senses *s = &b->senses;
	const bl_player *me = bc_me(b);

	if (bc_would_fire(b) || e->now - s->shot_at < FOCUS_SECS || bc_grenade_threat(b, NULL) >= 25.0f)
		return 1;
	if (s->noise.valid && e->now - s->noise.at < FOCUS_SECS &&
	    (s->noise.kind == BL_S_SHOT || s->noise.kind == BL_S_STEP) &&
	    (s->noise.by == BL_NO_PLAYER || e->w.players[s->noise.by].team != me->team)) {
		float dx = s->noise.pos.x - me->pos.x, dy = s->noise.pos.y - me->pos.y, dz = s->noise.pos.z - me->pos.z;

		if (dx * dx + dy * dy + dz * dz <= FOCUS_NEAR * FOCUS_NEAR)
			return 1;
	}
	return 0;
}

/* a building skill's tick done (r its status): while it goes on, the
 * block in hand -- or, the focus broken, the gun, and what to shoot at
 * (the edit waits: bc_edit_voxel puts nothing but with the block out) */
bt_status bc_hold_block(bc_bot *b, bt_status r)
{
	if (r != BT_RUNNING)
		return r;
	if (focus_broken(b)) {
		b->wish.tool = BL_TOOL_GUN;
		bc_fire_at_will(b);
	} else {
		b->wish.tool = BL_TOOL_BLOCK;
	}
	return r;
}

/* WHAT THE SETTING `edit` IS: what a bot's ROUTES may do to the map on
 * their way somewhere (nav.h, the policy). A word that builds or digs --
 * a structure's part, a cover, a perch's walkway, a cut, a put -- is the
 * tree's decision to edit, as a player's, and goes by the server's rules
 * alone (zones, protected voxels, what the filter refused: the same for
 * a person); `edit` does not turn it off (it did: with the setting empty
 * by default, nothing a tree asked to build was ever built in ctf or
 * tdm). Only build_at, a ROUTE that builds its way to a floor, asks
 * `edit` for building. */
static int route_may_build(const bc_bot *b)
{
	const bc_engine *e = b->e;

	return b->edit >= 0 ? (b->edit >> 1) & 1 : e->may_build;
}

bt_status bc_do_build_at(void *bot, const bt_args *a, float dt)
{
	bc_bot *b = bot;
	bl_vec3 p;
	int st;

	(void)dt;
	if (a->count < 1 || !bc_place_of(b, a->text[0], &p) || !route_may_build(b))
		return BT_FAILURE;
	st = bc_move_to_raw(b, p, 0.0f);
	bc_fire_at_will(b);
	return bc_hold_block(b, st == BC_MV_ARRIVED ? BT_SUCCESS : st == BC_MV_FAILED ? BT_FAILURE : BT_RUNNING);
}

/* a stand it found no way to within the last half minute */
int bc_no_way_to(const bc_bot *b, bc_nav_node n)
{
	int k;

	for (k = 0; k < 4; k++)
		if (b->e->now < b->bld.nostand_until[k] && b->bld.nostand[k].x == n.x && b->bld.nostand[k].y == n.y &&
		    b->bld.nostand[k].z == n.z)
			return 1;
	return 0;
}

void bc_no_way_noted(bc_bot *b, bc_nav_node n)
{
	int k = b->bld.nostand_k++ & 3;

	b->bld.nostand[k] = n;
	b->bld.nostand_until[k] = b->e->now + 30.0;
}

/* A PART OF A STRUCTURE STOOD ON (blueprint.h: a blueprint that says its
 * floors): one of its floors, or the voxel a floor rests on (a step's
 * riser: climbed onto, the step is laid from it, as a stair is climbed).
 * The rest of it -- a corridor's walls -- is no floor, though the map has
 * a floor on every top: a builder that climbed onto a wall's foot stood
 * where the wall's next voxels go and pillared up it, and one sent to
 * stand on a wall's top to put the next column walked the wall's tops;
 * in a corridor of 38 steps, three builders were on its walls 45% of the
 * time and put 339 voxels of 377 in ten minutes; 3% with its floors said
 * (build_test, corridor). A blueprint that says no floor may be stood on
 * anywhere, as before. */
int bc_stood_on(const bc_blueprint *bp, int x, int y, int z)
{
	int i, part = 0;

	if (!bp || !bp->floors)
		return 1;
	for (i = 0; i < bp->n; i++) {
		const bc_bp_cell *c = &bp->cells[i];

		if (c->x != x || c->y != y)
			continue;
		if (c->floor && (c->z == z || c->z == z - 1))
			return 1;
		part |= c->z == z;
	}
	return !part;
}

/* ...and a floor OF the structure: one of its floors, or a step's riser
 * (not the ground beside it, which bc_stood_on lets be stood on too) */
static int on_structure(const bc_blueprint *bp, int x, int y, int z)
{
	int i;

	if (!bp || !bp->floors)
		return 0;
	for (i = 0; i < bp->n; i++) {
		const bc_bp_cell *c = &bp->cells[i];

		if (c->x == x && c->y == y && c->floor && (c->z == z || c->z == z - 1))
			return 1;
	}
	return 0;
}

/* WHERE TO STAND for an edit of (x, y, z): the nearest floor (to the bot)
 * within the server's reach of it from which a player could make it --
 * a build against a solid neighbour's face on the voxel's side, a dig of
 * a face open to the air, in clear sight (bc_nav_sees_edit: lib_botlink's
 * rule) -- and, for a build, not where the body would stand in its way,
 * nor, for a part of bp, on a part of it no body stands on (bc_stood_on).
 * Into b->bld.from; 0 for none. */
int bc_edit_stand(bc_bot *b, const bc_blueprint *bp, int x, int y, int z, int build)
{
	bc_engine *e = b->e;
	const bl_player *me = bc_me(b);
	float best = 1e30f;
	int sx, sy, found = 0;

	/* the columns within the server's reach of 5 (bc_nav_sees_edit says
	 * which of their floors are near enough, and see a face) */
	for (sy = y - 5; sy <= y + 5; sy++)
		for (sx = x - 5; sx <= x + 5; sx++) {
			uint64_t st = bc_map_stand_bits(bc_map_col(e->map, sx, sy));

			for (; st; st &= st - 1) {
				bc_nav_node n;
				float dx, dy, dz, d;

				n.x = (int16_t)sx; n.y = (int16_t)sy; n.z = (int16_t)bc_ctz64(st);
				if (n.z >= BC_MAP_WATER_Z)
					continue;
				/* the body (the three cells over the floor) is not the voxel */
				if (sx == x && sy == y && z < n.z && z >= n.z - 3)
					continue;
				/* nor, for a dig, the floor it stands on */
				if (!build && sx == x && sy == y && z == n.z)
					continue;
				if (!bc_stood_on(bp, sx, sy, n.z) || !bc_nav_sees_edit(e->map, n, x, y, z, build) || bc_no_way_to(b, n))
					continue;
				dx = (float)sx + 0.5f - me->pos.x; dy = (float)sy + 0.5f - me->pos.y;
				dz = (float)n.z - 2.25f - me->pos.z;
				d = dx * dx + dy * dy + dz * dz;
				if (d < best) {
					best = d;
					b->bld.from = n;
					found = 1;
				}
			}
		}
	return found;
}

/* The edit of (x, y, z) made, as a player makes it: to the stand
 * bc_edit_stand chose (b->bld.from) by an exact route, then the tool out, the
 * head on the voxel, and the edit sent when the bot's own eye sees it as
 * the server will judge it. RUNNING till then; SUCCESS when the voxel is
 * as wanted; FAILURE no way to the stand, or past b->bld.until -- `secs`
 * at the stand: on the way there it is pushed on (the way is the route's
 * to fail, as build_at's is; a builder from across the map is no slower
 * a builder). The caller starts b->bld (started, until, from). */
bt_status bc_edit_voxel(bc_bot *b, const bc_blueprint *bp, int x, int y, int z, int build, double secs)
{
	bc_engine *e = b->e;
	const bl_player *me = bc_me(b);
	bl_vec3 stand;
	float eye[3];
	int st;

	if (bc_map_solid(e->map, x, y, z) == build)
		return BT_SUCCESS;
	if (e->now >= b->bld.until)
		return BT_FAILURE;
	/* the stand no floor any more -- a block put on it since, a
	 * team-mate's: the riser of a step laid on it --: another, or none.
	 * One on its way there was sent on to a floor that was gone, for ever
	 * (build_test, corridor: two builders crouched nine minutes under the
	 * stair whose riser they were going to) */
	if (!(bc_map_stand_mask(e->map, b->bld.from.x, b->bld.from.y) >> b->bld.from.z & 1u) &&
	    !bc_edit_stand(b, bp, x, y, z, build))
		return BT_FAILURE;
	stand.x = (float)b->bld.from.x + 0.5f; stand.y = (float)b->bld.from.y + 0.5f;
	stand.z = (float)b->bld.from.z - 2.25f;
	/* A STAND ON THE STRUCTURE ITSELF is reached by the structure, as its
	 * next floor is (bc_move_onto: nothing built on the way, whatever
	 * `edit` allows) -- not by a pillar of the builder's own beside it.
	 * The route's price for a voxel climbed is a pillar's (fill_policy,
	 * ascent_secs), so from under a stair the way round by its foot
	 * looked dearer than straight up: build_test's corridor, a builder 17
	 * columns from its foot pillared 17 blocks up beside it (29.8 s
	 * planned) where the corridor took 10.9 s. A stand off it (the
	 * ground, a hill) is gone to as any place (`edit`). */
	st = on_structure(bp, b->bld.from.x, b->bld.from.y, b->bld.from.z) ? bc_move_onto(b, stand)
	                                                                    : bc_move_to_raw(b, stand, 0.0f);
	bc_fire_at_will(b);
	if (st == BC_MV_FAILED)
		return BT_FAILURE;
	if (st != BC_MV_ARRIVED) {
		b->bld.until = e->now + secs;
		return BT_RUNNING;
	}
	b->wish.move = BC_MOVE_NONE;
	b->wish.tool = build ? BL_TOOL_BLOCK : BL_TOOL_SPADE;
	b->wish.look = BC_LOOK_POINT;
	b->wish.look_at.x = (float)x + 0.5f; b->wish.look_at.y = (float)y + 0.5f; b->wish.look_at.z = (float)z + 0.5f;
	eye[0] = me->pos.x; eye[1] = me->pos.y; eye[2] = me->pos.z;
	if (!bc_nav_sees_edit_from(e->map, b->bld.from, eye, x, y, z, build)) {
		/* not from here. From the stand's middle no more either (a block
		 * put since, a team-mate's, between): another stand, or none;
		 * from its middle still: there, as the follower stands for an
		 * edit (the body is a little off it) */
		float cx = (float)b->bld.from.x + 0.5f - me->pos.x, cy = (float)b->bld.from.y + 0.5f - me->pos.y;

		if (!bc_nav_sees_edit(e->map, b->bld.from, x, y, z, build))
			return bc_edit_stand(b, bp, x, y, z, build) ? BT_RUNNING : BT_FAILURE;
		b->wish.move = BC_MOVE_FREE;
		b->wish.mx = cx; b->wish.my = cy;
		return BT_RUNNING;
	}
	if (build) {
		/* its own body in the cell: back from it, to the far side of the
		 * stand, as a player does whose client shows him no cursor there */
		bc_body body;

		bc_body_of(me, &body);
		if (bc_body_overlaps(&body, x, y, z)) {
			float bx = (float)b->bld.from.x + 0.5f + 0.2f * (float)((b->bld.from.x > x) - (b->bld.from.x < x)) - me->pos.x;
			float by = (float)b->bld.from.y + 0.5f + 0.2f * (float)((b->bld.from.y > y) - (b->bld.from.y < y)) - me->pos.y;
			float l = sqrtf(bx * bx + by * by);

			b->wish.move = BC_MOVE_FREE;
			b->wish.mx = l > 1e-3f ? bx / l : 0.0f;
			b->wish.my = l > 1e-3f ? by / l : 0.0f;
			return BT_RUNNING;
		}
	}
	if (me->tool == (build ? BL_TOOL_BLOCK : BL_TOOL_SPADE) && e->now >= b->bld.edit_at) {
		if (build) {
			/* (a block line from here -- its start the placement a player
			 * makes, where the drag begins -- to the caller's end) */
			bc_nav_node to = b->bld.line_to;

			if (!b->bld.line) {
				to.x = (int16_t)x; to.y = (int16_t)y; to.z = (int16_t)z;
			}
			if (!bc_send_build(b, x, y, z, to.x, to.y, to.z, 0))
				return BT_RUNNING;      /* somebody in it: when he has gone */
		} else if (!bc_send_dig(b, x, y, z, 0, b->bld.fell ? BC_DIG_TAKE_DOWN : BC_DIG_KEEP)) {
			return BT_RUNNING;          /* (it would take down the team's own: held; fell's cut may) */
		}
		b->bld.edit_at = e->now + (build ? 0.5 : 0.4);
	}
	return BT_RUNNING;
}

bt_status bc_do_dig_at(void *bot, const bt_args *a, float dt)
{
	bc_bot *b = bot;
	bc_engine *e = b->e;
	bl_vec3 p;
	bt_status r;
	int x, y, z;

	(void)dt;
	if (a->count < 1 || !bc_place_of(b, a->text[0], &p) || !e->have_map) {
		b->bld.started = 0;
		return BT_FAILURE;
	}
	x = (int)floorf(p.x); y = (int)floorf(p.y); z = (int)floorf(p.z);
	if (!bc_map_in(x, y, z) || !bc_map_solid(e->map, x, y, z)) {
		b->bld.started = 0;
		return BT_SUCCESS;
	}
	if (!b->bld.started) {
		if (bc_zoned(b, x, y, z, 1) || !bc_edit_stand(b, NULL, x, y, z, 0))
			return BT_FAILURE;
		b->bld.started = 1;
		b->bld.until = e->now + EDIT_SECS;
	}
	r = bc_edit_voxel(b, NULL, x, y, z, 0, EDIT_SECS);
	if (r != BT_RUNNING)
		b->bld.started = 0;
	return r;
}

/* --- build_cover -----------------------------------------------------------
 *
 * Shot at with no cover in view: cover made where it stands. A wall two
 * high in the column beside it toward the man who shot it (the trees'
 * `threat`), on the axis nearest the way to him -- enough to hide a
 * crouched body -- the middle first, then a column either side while it
 * has the blocks: one to three wide. Each block as a player puts it: the
 * first on the floor's top face, the second on top of the first, both
 * under its eye, sent when its own eye sees the face (bc_edit_voxel). Not
 * where a zone forbids building, nor into a man beside it, nor in the room
 * a structure of its team's is climbed through (bc_in_climb_room: a wall on a
 * stair's next step shuts the stair to everybody). SUCCESS the middle
 * stands (the sides as far as blocks and sight allow); FAILURE nobody shot
 * at it, no block in hand, building not allowed, in the air, or the middle
 * cannot be made. */

/* where no wall goes */
static int no_cover(const bc_bot *b, int x, int y, int z)
{
	return bc_zoned(b, x, y, z, 0) || bc_body_in(b->e, b, x, y, z) || bc_in_climb_room(b->e, bc_me(b)->team, x, y, z);
}

/* the cells of the wall, middle first: index k -> (x, y, z) */
static void cover_cell(const bc_bot *b, int k, int *x, int *y, int *z)
{
	int w = k / 2 == 0 ? 0 : k / 2 == 1 ? -1 : 1;   /* middle, one side, the other */
	int px = -b->bld.dy, py = b->bld.dx;            /* across the way to him */

	*x = b->bld.from.x + b->bld.dx + w * px;
	*y = b->bld.from.y + b->bld.dy + w * py;
	*z = b->bld.from.z - 1 - (k & 1);               /* on the floor, then on it */
}

bt_status bc_do_build_cover(void *bot, const bt_args *a, float dt)
{
	bc_bot *b = bot;
	bc_engine *e = b->e;
	const bl_player *me = bc_me(b);
	bl_vec3 th;
	int k;

	(void)a; (void)dt;
	if (!e->have_map) {
		b->bld.started = 0;
		return BT_FAILURE;
	}
	if (!b->bld.started) {
		bc_body body;
		bc_nav_node at;
		float dx, dy;

		if (me->blocks < 2 || !bc_place_of(b, "threat", &th))
			return BT_FAILURE;
		bc_body_of(me, &body);
		if (!bc_nav_node_of_body(e->map, &body, &at))
			return BT_FAILURE;
		dx = th.x - me->pos.x; dy = th.y - me->pos.y;
		b->bld.from = at;
		b->bld.dx = (int8_t)(fabsf(dx) >= fabsf(dy) ? (dx > 0.0f ? 1 : -1) : 0);
		b->bld.dy = (int8_t)(fabsf(dx) >= fabsf(dy) ? 0 : (dy > 0.0f ? 1 : -1));
		b->bld.started = 1;
		b->bld.until = e->now + 8.0;
	}
	for (k = 0; k < 6; k++) {
		int x, y, z;
		bt_status r;
		float eye[3];

		cover_cell(b, k, &x, &y, &z);
		if (!bc_map_in(x, y, z) || bc_map_solid(e->map, x, y, z))
			continue;
		/* a side it cannot make (no block left, a zone, out of its own
		 * eye's sight where it stands -- it does not move for a side --,
		 * nothing to put it against, no_cover): the wall is as wide as it
		 * gets */
		eye[0] = me->pos.x; eye[1] = me->pos.y; eye[2] = me->pos.z;
		if (k >= 2 && (me->blocks == 0 || no_cover(b, x, y, z) ||
		               !bc_nav_sees_edit_from(e->map, b->bld.from, eye, x, y, z, 1)))
			continue;
		if (k < 2 && (me->blocks == 0 || no_cover(b, x, y, z) ||
		              !bc_nav_sees_edit(e->map, b->bld.from, x, y, z, 1))) {
			b->bld.started = 0;
			return BT_FAILURE;
		}
		r = bc_edit_voxel(b, NULL, x, y, z, 1, 8.0);
		if (r == BT_FAILURE) {
			if (k < 2) { b->bld.started = 0; return BT_FAILURE; }
			continue;
		}
		if (r == BT_RUNNING) {
			b->wish.crouch = 0;         /* up to put it on: the face under its eye */
			return BT_RUNNING;
		}
	}
	b->bld.started = 0;
	return BT_SUCCESS;
}

/* --- put_at <place> -------------------------------------------------------
 *
 * A block at a voxel a script names ("x y z"), placed as a player places
 * one: against a solid neighbour's face that it sees, within reach
 * (bc_nav_sees_edit, lib_botlink's rule). Where to stand is the nearest
 * floor round the voxel from which the placement is legal -- not in the
 * voxel's way -- gone to by an exact route (one that may build its own
 * way). For what build_at cannot do: a block that is not a floor to stand
 * on (a pillar under a stair, a second row beside one). SUCCESS when the
 * voxel is solid (or was); FAILURE no such place, building not allowed,
 * no block in hand, nowhere it can be placed from, no way there, 15 s. */

bt_status bc_do_put_at(void *bot, const bt_args *a, float dt)
{
	bc_bot *b = bot;
	bc_engine *e = b->e;
	bl_vec3 p;
	bt_status r;
	int x, y, z;

	(void)dt;
	if (a->count < 1 || !bc_place_of(b, a->text[0], &p) || !e->have_map) {
		b->bld.started = 0;
		return BT_FAILURE;
	}
	x = (int)floorf(p.x); y = (int)floorf(p.y); z = (int)floorf(p.z);
	if (!bc_map_in(x, y, z) || bc_map_solid(e->map, x, y, z)) {
		b->bld.started = 0;
		return bc_map_in(x, y, z) ? BT_SUCCESS : BT_FAILURE;
	}
	if (!b->bld.started) {
		if (bc_me(b)->blocks == 0 || bc_zoned(b, x, y, z, 0) || !bc_edit_stand(b, NULL, x, y, z, 1))
			return BT_FAILURE;
		b->bld.started = 1;
		b->bld.until = e->now + EDIT_SECS;
	}
	r = bc_edit_voxel(b, NULL, x, y, z, 1, EDIT_SECS);
	if (r != BT_RUNNING)
		b->bld.started = 0;
	return r;
}

void bc_do_build_stop(void *bot, const bt_args *a)
{
	bc_bot *b = bot;

	(void)a;
	b->e->stats.action_stops++;
	b->bld.started = 0;
	b->bld.fell = 0;
	bc_move_stop(b);
}

/* --- build_perch [place] -------------------------------------------------
 *
 * A bot up where it cannot get down (a roof, a slab at the top of the map:
 * `stranded`) is not useless: its height is a vantage. It builds a LEVEL
 * WALKWAY from where it stands toward the place (default: the enemy's
 * base), along the axis nearest the way to it, at its own floor's height,
 * a block a step -- each step a route of one bridge block (build_at's way:
 * the block against the far face of the last, put in from its edge, as a
 * player would) -- and stops where it first sees the place within its
 * gun's reach, or where its blocks run out (it has what it was spawned
 * with, 50, and one back for each block it digs: nothing is restocked up
 * there), or at what is in the way (a voxel where the body would stand) or
 * the map's edge. SUCCESS there (the tree then camps); FAILURE building not
 * allowed, no block in hand, no such place. */

static int perch_sees(const bc_bot *b, bl_vec3 eye, bl_vec3 place)
{
	float dx = place.x - eye.x, dy = place.y - eye.y, dz = place.z - eye.z;

	return dx * dx + dy * dy + dz * dz <= bc_gun_reach(b) * bc_gun_reach(b) &&
	       bc_sight_clear(b->e->map, eye, place);
}

bt_status bc_do_build_perch(void *bot, const bt_args *a, float dt)
{
	bc_bot *b = bot;
	bc_engine *e = b->e;
	const bl_player *me = bc_me(b);
	bl_vec3 place, eye;
	bc_nav_node at, next;
	bc_body body;
	int st, k;

	(void)dt;
	if (!bc_place_of(b, a->count > 0 ? a->text[0] : "enemy_base", &place) || !e->have_map) {
		b->bld.started = 0;
		return BT_FAILURE;
	}
	bc_body_of(me, &body);
	if (!bc_nav_node_of_body(e->map, &body, &at))
		return BT_RUNNING;      /* in the air: where it lands decides */
	if (!b->bld.started) {
		float dx = place.x - me->pos.x, dy = place.y - me->pos.y;

		if (me->blocks == 0)
			return BT_FAILURE;
		b->bld.started = 1;
		b->bld.from = at;
		b->bld.dx = (int8_t)(fabsf(dx) >= fabsf(dy) ? (dx > 0.0f ? 1 : -1) : 0);
		b->bld.dy = (int8_t)(fabsf(dx) >= fabsf(dy) ? 0 : (dy > 0.0f ? 1 : -1));
	}
	eye.x = (float)at.x + 0.5f; eye.y = (float)at.y + 0.5f; eye.z = (float)at.z - 2.25f;
	/* the next cell of the walkway: the first one along the line from
	 * where it set out that has no floor at that height */
	next = b->bld.from;
	for (k = 1; k < 512; k++) {
		next.x = (int16_t)(b->bld.from.x + k * b->bld.dx);
		next.y = (int16_t)(b->bld.from.y + k * b->bld.dy);
		if (!bc_map_in(next.x, next.y, next.z) || !bc_map_solid(e->map, next.x, next.y, next.z))
			break;
	}
	if (perch_sees(b, eye, place)) {
		b->bld.started = 0;
		return BT_SUCCESS;          /* it sees the place, in reach */
	}
	{
		/* nowhere further: the map's edge, something where the body would
		 * stand, or no block left -- to the walkway's end, and done there */
		int end = next.x < 1 || next.y < 1 || next.x > BC_MAP_X - 2 || next.y > BC_MAP_Y - 2 || me->blocks == 0, z;

		for (z = next.z - 3; z < next.z && !end; z++)
			if (z >= 0 && bc_map_solid(e->map, next.x, next.y, z))
				end = 1;
		if (end) {
			next.x = (int16_t)(next.x - b->bld.dx);
			next.y = (int16_t)(next.y - b->bld.dy);
			if (at.x == next.x && at.y == next.y) {
				b->bld.started = 0;
				return BT_SUCCESS;
			}
		}
	}
	{
		bl_vec3 p;

		p.x = (float)next.x + 0.5f; p.y = (float)next.y + 0.5f; p.z = (float)next.z - 2.25f;
		st = bc_move_onto(b, p);
	}
	bc_fire_at_will(b);
	if (st == BC_MV_FAILED) {
		b->bld.started = 0;
		return BT_FAILURE;
	}
	return BT_RUNNING;
}
