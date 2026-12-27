/* skill_part.c -- Building a blueprint, a part at a time (build_part)
 * Copyright (C) 2026 Fran6nd. GPL-3.0-or-later; see LICENSE.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "build_int.h"

/* --- build_part <blueprint> -------------------------------------------------
 *
 * Builds a blueprint (blueprint.h) with the rest of its team, a PART at a
 * time: the first voxel of the list not yet solid that can be put now (a
 * solid face to go against, and no earlier part still to come under it in
 * its column: the list is in the order things rest on one another), with
 * nobody in it, nobody else's, not marked; it goes there and, within
 * reach of it, CLAIMS it (bc_claim: a part is a duty for one), builds it
 * (part_start says how) and takes the next. A part it could not make is
 * marked for everybody for 30 s (as the team's no-way memory keeps a
 * goal). RUNNING while it works; FAILURE when there is nothing for it to
 * build -- the blueprint whole, or no part free for it (all built,
 * claimed, waiting or marked) -- or no such blueprint, no block. Never
 * SUCCESS: nothing to build is no thing done. */

static const double PART_MARK = 30.0;

static void part_name(const bc_blueprint *bp, int i, char *out, size_t n)
{
	snprintf(out, n, "%s#%d", bp->name, i);
}

static int face_neighbour(const bc_map *m, int x, int y, int z)
{
	return bc_map_solid(m, x + 1, y, z) || bc_map_solid(m, x - 1, y, z) || bc_map_solid(m, x, y + 1, z) ||
	       bc_map_solid(m, x, y - 1, z) || bc_map_solid(m, x, y, z + 1) || (z > 0 && bc_map_solid(m, x, y, z - 1));
}

/* an earlier part of the list, not built yet, under this one in its
 * column: the list's order is what rests on what, and a block put over
 * one that is still to come would cover it from every eye (a riser under
 * a step already laid) */
static int waits_on_below(const bc_engine *e, const bc_blueprint *bp, int i)
{
	const bc_bp_cell *c = &bp->cells[i];
	int j;

	for (j = 0; j < i; j++) {
		const bc_bp_cell *u = &bp->cells[j];

		if (u->x == c->x && u->y == c->y && u->z > c->z && !bc_map_solid(e->map, u->x, u->y, u->z))
			return 1;
	}
	return 0;
}

/* AN EARLIER FLOOR OF THE STRUCTURE, not laid yet, within the server's
 * reach (5) of this part: the part is put from that floor, as the
 * structure is climbed, and waits for it. Its other stands are no stand
 * for it: a builder sent there before the structure reaches it builds his
 * own way up (build_test's corridor: its last walls, before its last
 * floors, were seen only from the platform's edge, and three builders
 * climbed to it by a step and a pillar in the corridor's head room). Of a
 * blueprint that says its floors; one nobody could make (bad_until) is
 * not waited for. */
static int waits_on_floor(const bc_engine *e, const bc_blueprint *bp, int i)
{
	const bc_bp_cell *c = &bp->cells[i];
	int j;

	if (!bp->floors)
		return 0;
	for (j = 0; j < i; j++) {
		const bc_bp_cell *u = &bp->cells[j];
		float dx = (float)(u->x - c->x), dy = (float)(u->y - c->y), dz = (float)u->z - 2.25f - ((float)c->z + 0.5f);

		if (u->floor && dx * dx + dy * dy + dz * dz <= 5.0f * 5.0f && e->now >= u->bad_until &&
		    !bc_map_solid(e->map, u->x, u->y, u->z))
			return 1;
	}
	return 0;
}

/* the part of bp this bot works at -- holds, or is on its way to (named
 * in its slot, not claimed yet: slot.since kept fresh, slot.at not) --,
 * or -1 */
int bc_held_part(const bc_bot *b, const bc_blueprint *bp)
{
	size_t l = strlen(bp->name);

	if ((b->e->now - b->slot.at > 2.0 && b->e->now - b->slot.since > 2.0) || strncmp(b->slot.name, bp->name, l) ||
	    b->slot.name[l] != '#')
		return -1;
	return atoi(b->slot.name + l + 1);
}

/* within the server's reach of it (5 of the eye to the voxel's middle:
 * bc_nav_sees_edit's): where a part is claimed. On the way it is not --
 * a builder held up on the way, or gone a long way round, keeps it from
 * nobody: whoever gets there first makes it, the others the next */
static int part_near(const bc_bot *b, const bc_bp_cell *c)
{
	const bl_player *me = bc_me(b);
	float dx = (float)c->x + 0.5f - me->pos.x, dy = (float)c->y + 0.5f - me->pos.y, dz = (float)c->z + 0.5f - me->pos.z;

	return dx * dx + dy * dy + dz * dz <= 5.0f * 5.0f;
}

static void part_let_go(bc_bot *b)
{
	b->slot.name[0] = 0;
	b->bld.started = 0;
}

/* a body's box (bc_body_overlaps, as bc_body_in has it) standing at
 * (x, y) with its eye at ez in a part still to come */
static int box_in_parts(const bc_engine *e, const bc_blueprint *bp, float x, float y, float ez)
{
	bc_body body;
	int i;

	memset(&body, 0, sizeof body);
	body.pos.x = x; body.pos.y = y; body.pos.z = ez;
	for (i = 0; i < bp->n; i++) {
		const bc_bp_cell *c = &bp->cells[i];

		if (bc_body_overlaps(&body, c->x, c->y, c->z) && !bc_map_solid(e->map, c->x, c->y, c->z))
			return 1;
	}
	return 0;
}

/* NO PART FOR IT, and standing where one goes: off it, to the nearest
 * floor round it that is in no part's way (a builder with nothing to put
 * does not stand where another would put: two waiting in one part kept
 * it from each other for good). 1 on its way, 0 not in the way (or
 * nowhere better). */
static int step_off_parts(bc_bot *b, const bc_blueprint *bp)
{
	bc_engine *e = b->e;
	const bl_player *me = bc_me(b);
	bc_nav_node best;
	float bd = 1e30f;
	int sx, sy, mv, x0 = (int)floorf(me->pos.x), y0 = (int)floorf(me->pos.y);
	bl_vec3 p;

	if (!box_in_parts(e, bp, me->pos.x, me->pos.y, me->pos.z))
		return 0;
	memset(&best, 0, sizeof best);  /* set by the scan below before it is read */
	for (sy = y0 - 2; sy <= y0 + 2; sy++)
		for (sx = x0 - 2; sx <= x0 + 2; sx++) {
			uint64_t st = bc_map_stand_bits(bc_map_col(e->map, sx, sy));

			for (; st; st &= st - 1) {
				bc_nav_node n;
				float dx, dy, dz, d;

				n.x = (int16_t)sx; n.y = (int16_t)sy; n.z = (int16_t)bc_ctz64(st);
				if (n.z >= BC_MAP_WATER_Z || box_in_parts(e, bp, (float)sx + 0.5f, (float)sy + 0.5f, (float)n.z - 2.25f))
					continue;
				dx = (float)sx + 0.5f - me->pos.x; dy = (float)sy + 0.5f - me->pos.y;
				dz = (float)n.z - 2.25f - me->pos.z;
				d = dx * dx + dy * dy + dz * dz;
				if (d < bd) { bd = d; best = n; }
			}
		}
	if (bd > 1e29f)
		return 0;
	p.x = (float)best.x + 0.5f; p.y = (float)best.y + 0.5f; p.z = (float)best.z - 2.25f;
	mv = bc_move_to_raw(b, p, 0.0f);
	if (mv == BC_MV_ARRIVED) {
		/* on that floor, and the box still in a part (a floor is reached
		 * within 0.75 of its middle, a part beside it within 0.05): the
		 * rest of the way to its middle, as bc_edit_voxel to its stand (two
		 * idle a quarter of a voxel into the corridor's next step kept it
		 * from each other for good: build_test, corridor) */
		float dx = p.x - me->pos.x, dy = p.y - me->pos.y, l = sqrtf(dx * dx + dy * dy);

		if (l < 1e-3f)
			return 0;
		b->wish.move = BC_MOVE_FREE;
		b->wish.mx = dx / l; b->wish.my = dy / l;      /* (a way, not a distance: bc_keys_toward) */
		return 1;
	}
	return mv == BC_MV_PLANNING || mv == BC_MV_FOLLOWING;
}

/* THE PART AS A SEGMENT: from part i, the parts of the list that carry on
 * straight from it along one axis -- not solid, free (nobody else's, not
 * left alone) -- as far as one whose far side touches something solid
 * already: the server's block line takes its end only where a block
 * could go (lib_botlink do_line: a neighbour at each end), so a segment
 * runs between two anchors -- a prop from the ground up to its step, a
 * link from a pillar to a stair. As many as the blocks in hand. One line
 * from one stand instead of a block at a time. 1 and its end, or 0 (a
 * block alone). */
static int part_run(const bc_bot *b, const bc_blueprint *bp, int i, bc_nav_node *end)
{
	static const int D[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
	const bc_engine *e = b->e;
	const bc_bp_cell *c = &bp->cells[i];
	uint64_t on[6] = { 0 };             /* bit k: a free part k along that axis */
	int j, d, best = 0, most = bc_me(b)->blocks;

	for (j = 0; j < bp->n; j++) {
		const bc_bp_cell *o = &bp->cells[j];
		int dx = o->x - c->x, dy = o->y - c->y, dz = o->z - c->z, k;
		char name[BC_CLAIM_NAME];

		if (j == i || (!!dx + !!dy + !!dz) != 1 || o->rgb != c->rgb || bc_map_solid(e->map, o->x, o->y, o->z) ||
		    e->now < o->bad_until || bc_body_in(e, NULL, o->x, o->y, o->z))
			continue;           /* (a line is one colour, the start's; and goes through nobody: not its own builder either) */
		k = abs(dx + dy + dz);
		/* (one beside it with a part still to come under it would cover
		 * that part; one over it in its own column covers only the run) */
		if (k >= 64 || ((o->x != c->x || o->y != c->y) && waits_on_below(e, bp, j)))
			continue;
		part_name(bp, j, name, sizeof name);
		if (!bc_claim((bc_bot *)b, name, 1, 0))
			continue;
		d = dx ? (dx > 0 ? 0 : 1) : dy ? (dy > 0 ? 2 : 3) : (dz > 0 ? 4 : 5);
		on[d] |= (uint64_t)1 << k;
	}
	for (d = 0; d < 6; d++) {
		int k;

		for (k = 1; k < 64 && k < most && (on[d] >> k & 1u); k++) {
			int x = c->x + D[d][0] * k, y = c->y + D[d][1] * k, z = c->z + D[d][2] * k, f, anchored = 0;

			for (f = 0; f < 6; f++)
				anchored |= bc_map_solid(e->map, x + D[f][0], y + D[f][1], z + D[f][2]);
			if (anchored && k > best) {
				best = k;
				end->x = (int16_t)x; end->y = (int16_t)y; end->z = (int16_t)z;
			}
		}
	}
	return best > 0;
}

/* Can the part be made as a floor stood on with one block: air for a body
 * over it, and a floor beside it level with it or one lower, from where
 * the route lays it and steps on? (With none, the route would pillar up
 * to it through what is under it -- other parts, out of their order and
 * in this one's colour.) */
static int laid_from_beside(const bc_map *m, const bc_bp_cell *c)
{
	static const int D[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
	int k;

	if (bc_map_solid(m, c->x, c->y, c->z - 1) || bc_map_solid(m, c->x, c->y, c->z - 2))
		return 0;
	for (k = 0; k < 4; k++) {
		uint64_t st = bc_map_stand_mask(m, c->x + D[k][0], c->y + D[k][1]);

		if ((st >> c->z & 1u) || (c->z + 1 < 64 && (st >> (c->z + 1) & 1u)))
			return 1;
	}
	return 0;
}

/* Start part i. The FIRST part left that is stood on (bc_stood_on) -- the
 * structure's edge, the climb's next floor or riser, that nothing before
 * it will make a floor for -- when it can be a floor laid
 * with one block from a floor beside it (laid_from_beside) is made as
 * build_at makes one: stood on, the route building it as it climbs, the
 * quickest way up a stair. A part no body stands on (a corridor's wall)
 * is no edge, even first in the list: the climb goes on past it, and it
 * is put from the floors behind (build_test, corridor climb: with the
 * edge the list's first part, a step's walls before the next step, the
 * next riser waited on its walls and was laid from a stand that saw its
 * face, 28 of 114 looks; the steps on the platform at 134 s with two
 * builders, at 101 s by the climb). Any other part
 * is put from a floor that sees a face for it (bc_edit_stand); the first too
 * when it cannot be a floor, or the way onto it was not found last time.
 * A later part no floor sees waits for the parts before it (not looked at
 * again till the map changes); the first that cannot be made either way
 * is marked. 1 started (b->bld), 0 not. */
static int part_start(bc_bot *b, bc_blueprint *bp, int i, int first)
{
	bc_engine *e = b->e;
	bc_bp_cell *c = &bp->cells[i];

	b->bld.until = e->now + EDIT_SECS;
	if (first && !c->climb_failed && laid_from_beside(e->map, c)) {
		b->bld.started = 2;
		return 1;
	}
	if (c->unseen == e->map->rev + 1u && !first)
		return 0;
	if (bc_edit_stand(b, bp, c->x, c->y, c->z, 1)) {
		c->unseen = 0;
		b->bld.started = 1;
		return 1;
	}
	c->unseen = e->map->rev + 1u;
	if (first) {
		c->climb_failed = 0;
		bc_engine_log(e, 1, "bot #%d: %s part %d %d %d: no floor sees it, none to stand on: left %.0f s",
		              b->pid, bp->name, c->x, c->y, c->z, PART_MARK);
		c->bad_until = e->now + PART_MARK;
	}
	return 0;
}

static bt_status build_part_tick(bc_bot *b, const bt_args *a, float dt);

bt_status bc_do_build_part(void *bot, const bt_args *a, float dt)
{
	return bc_hold_block(bot, build_part_tick(bot, a, dt));
}

static bt_status build_part_tick(bc_bot *b, const bt_args *a, float dt)
{
	bc_engine *e = b->e;
	bc_blueprint *bp;
	char name[BC_CLAIM_NAME];
	int i, k, cur, first = -1, from, edge, climb, pre, left = 0, can = 0;

	(void)dt;
	if (a->count < 1 || !(bp = bc_blueprint_for(b, a->text[0])) || !e->have_map ||
	    bc_me(b)->blocks == 0)
		return BT_FAILURE;
	cur = bc_held_part(b, bp);
	if (cur >= bp->n || (cur >= 0 && (bc_map_solid(e->map, bp->cells[cur].x, bp->cells[cur].y, bp->cells[cur].z) ||
	                                  e->now < bp->cells[cur].bad_until || !b->bld.started))) {
		part_let_go(b);
		cur = -1;
	}
	if (cur < 0) {
		b->bld.started = 0;
		/* THE CLIMB'S EDGE FIRST: the parts left, in the list's order, from
		 * just after the floor the climb stands on to the first part left
		 * that a body stands on (the next step) are tried before the rest,
		 * then the rest in order. A corridor's list puts each step's walls
		 * before the next step: taken in order, the walls of the steps
		 * below were named by men far below while the climb's next step
		 * stood free (babel, corridor, 32 rifle games: its edge free 27% of
		 * the time, and the stair's builders meanwhile 5456 man-seconds on
		 * their way to a wall below it, named from farther than 10). The
		 * next step alone first left the walls behind: the corridor a comb
		 * of 1-wide ridges, walked on their tops and jumped across (falls
		 * 39 -> 130, 38 of them off a wall's top, 17 off a step with no
		 * wall); the walls of the step stood on come with it.
		 * The climb is the list from its first floor on: what the list puts
		 * before that floor is no part of a climb, and goes before it, in
		 * its order (babel's widen list: the widening cells, then the band
		 * between the two stairs, its steps floors -- the band's steps
		 * pulled ahead of the widening, falls 85 -> 108 on the straight
		 * stair). A list with nothing between its floors (a straight
		 * stair's) is taken in its order as before. */
		for (i = 0; i < bp->n && first < 0; i++) {
			const bc_bp_cell *c = &bp->cells[i];

			if (!bc_map_solid(e->map, c->x, c->y, c->z) && e->now >= c->bad_until && bc_stood_on(bp, c->x, c->y, c->z))
				first = i;
		}
		for (climb = 0; climb < bp->n && !bp->cells[climb].floor; climb++) { }
		for (from = first < 0 ? 0 : first; from > 0 && !bp->cells[from - 1].floor; from--) { }
		edge = first < 0 ? 0 : first - from + 1;
		pre = from < climb ? from : climb;
		/* the parts before the climb, the climb's edge, then the rest */
		for (k = 0; k < pre + edge + bp->n; k++) {
			const bc_bp_cell *c;

			i = k < pre ? k : k < pre + edge ? from + k - pre : k - pre - edge;
			c = &bp->cells[i];
			if (bc_map_solid(e->map, c->x, c->y, c->z))
				continue;
			if (k >= pre + edge) {
				left++;
				can += face_neighbour(e->map, c->x, c->y, c->z);
				if (i < pre || (i >= from && i < from + edge))
					continue;               /* tried first */
			}
			if (cur >= 0 || e->now < c->bad_until)
				continue;
			if (e->now < c->noway_until && (c->noway[b->pid >> 6] >> (b->pid & 63) & 1u))
				continue;
			if (!face_neighbour(e->map, c->x, c->y, c->z) || bc_zoned(b, c->x, c->y, c->z, 0) ||
			    bc_body_in(e, b, c->x, c->y, c->z) || waits_on_below(e, bp, i) || waits_on_floor(e, bp, i))
				continue;
			part_name(bp, i, name, sizeof name);
			if (bc_claim(b, name, 1, 0) && part_start(b, bp, i, i == first))
				cur = i;
		}
		if (cur < 0 && !can && !strncmp(bp->name, "order", 5)) {
			char err[64];

			/* a leader's order, built whole -- or all that is left of it
			 * would float (what held it was no part of it: in a zone,
			 * dug): forgotten, his next is a new one */
			bc_engine_log(e, 1, "%s: %s", bp->name, left ? "the rest would float: left" : "built whole");
			bc_blueprint_set(e->blueprints, bp->name, "", err, sizeof err);
			return BT_FAILURE;      /* nothing left to build (see below) */
		}
		if (cur < 0)
			/* NOTHING TO BUILD is no thing done: FAILURE, whole or not --
			 * a tree's next choice is asked at once (live, babel,
			 * 2026-12-01: `select / build_part stair / ... widen / brace /
			 * guard` answered SUCCESS at once with the stair whole, and the
			 * pick over it did nothing that tick, every tick: a bot
			 * standing idle, its widen, links and post never reached) */
			return left && step_off_parts(b, bp) ? BT_RUNNING : BT_FAILURE;
	}
	part_name(bp, cur, name, sizeof name);
	{
		const bc_bp_cell *c = &bp->cells[cur];
		int claimed = !strcmp(b->slot.name, name) && e->now - b->slot.at <= 2.0;
		bt_status r;

		/* claimed there (and kept); on the way, only named -- and let go
		 * as soon as somebody there has claimed it */
		if (!bc_claim(b, name, 1, claimed || part_near(b, c))) {
			part_let_go(b);
			return BT_RUNNING;
		}
		if (!claimed && !part_near(b, c)) {
			/* named, not claimed: the claim of the part it held before
			 * (laid a moment ago, its slot.at fresh) is no claim of this
			 * one (babel, corridor: men on the ground who had just put a
			 * wall held the climb's next step from below, outside its
			 * walls, 1934 of 2918 s it was held, while the man on the top
			 * step had nothing to take; build_test, corridor edge far) */
			snprintf(b->slot.name, sizeof b->slot.name, "%s", name);
			b->slot.since = e->now;
			b->slot.at = e->now - 1e9;
		}

		/* somebody else standing in it: another part meanwhile, this one
		 * not marked */
		if (bc_body_in(e, b, c->x, c->y, c->z)) {
			part_let_go(b);
			return BT_RUNNING;
		}
		/* in the part's own colour (a prefab's), asked once */
		if ((c->rgb & BC_BP_RGB) && b->rgb != c->rgb) {
			uint32_t col = c->rgb & 0xFFFFFFu;

			if (e->host.action)
				e->host.action(e->host.ctx, BL_AC_COLOR, b->pid, &col, sizeof col);
			b->rgb = c->rgb;
		}
		if (b->bld.started == 1) {
			b->bld.line = (uint8_t)part_run(b, bp, cur, &b->bld.line_to);
			r = bc_edit_voxel(b, bp, c->x, c->y, c->z, 1, EDIT_SECS);
			b->bld.line = 0;
		} else {
			bl_vec3 eye;
			int st;

			eye.x = (float)c->x + 0.5f; eye.y = (float)c->y + 0.5f; eye.z = (float)c->z - 2.25f;
			st = bc_move_onto(b, eye);
			bc_fire_at_will(b);
			r = st == BC_MV_ARRIVED || bc_map_solid(e->map, c->x, c->y, c->z) ? BT_SUCCESS
			  : st == BC_MV_FAILED ? BT_FAILURE : BT_RUNNING;
		}
		if (r == BT_FAILURE && b->bld.started == 2) {
			bp->cells[cur].climb_failed = 1;        /* no way onto it: put from beside it, next */
		} else if (r == BT_FAILURE && e->now < b->bld.until) {
			/* no way to that stand: another that sees the part, the next
			 * nearest (a raised walkway's own floor, not the ground's
			 * under it), kept at; none left: no way to any of its stands
			 * FROM HERE -- left by this one, for the others to try (the
			 * structure's first part marked for everybody held the whole
			 * of it up 30 s) */
			bc_bp_cell *m = &bp->cells[cur];

			bc_no_way_noted(b, b->bld.from);
			if (bc_edit_stand(b, bp, c->x, c->y, c->z, 1)) {
				b->bld.until = e->now + EDIT_SECS;
				return BT_RUNNING;
			}
			if (e->now >= m->noway_until)
				memset(m->noway, 0, sizeof m->noway);
			m->noway[b->pid >> 6] |= (uint64_t)1 << (b->pid & 63);
			m->noway_until = e->now + PART_MARK;
			bc_engine_log(e, 1, "bot #%d: %s part %d %d %d: no way to where it is put from: left by it %.0f s",
			              b->pid, bp->name, c->x, c->y, c->z, PART_MARK);
		} else if (r == BT_FAILURE) {
			bc_engine_log(e, 1, "bot #%d: %s part %d %d %d: not put in %.0f s at its stand: left %.0f s", b->pid,
			              bp->name, c->x, c->y, c->z, EDIT_SECS, PART_MARK);
			bp->cells[cur].bad_until = e->now + PART_MARK;
			bp->cells[cur].climb_failed = 0;
		}
		if (r != BT_RUNNING)
			part_let_go(b);         /* the next, at the next tick */
		return BT_RUNNING;
	}
}
