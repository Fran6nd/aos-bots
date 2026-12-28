/* skill_cut.c -- Breaking a structure: the cut that drops the most, dug,
 * blown or shot out (dig_weakest, shoot_out), a structure taken down whole
 * (destroy), what is under a place cut through (fell)
 * Copyright (C) 2026 Fran6nd. GPL-3.0-or-later; see LICENSE.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "build_int.h"
#include "lsd_core.h"

enum { FELL_MOST = 160 };       /* fell: the voxels of a cut at most */

/* what a cut is looked for with, the engine's (bc_cuts_size): used within a
 * call, by one bot at a time (DECIDE) */
struct bc_cuts {
	int floors[BC_FLOORS_MAX][3];   /* the team's, while cuts are asked what they drop */
	int level[FELL_MOST][3];        /* fell: the voxels to cut at a height */
};

size_t bc_cuts_size(void)
{
	return sizeof(struct bc_cuts);
}

/* --- dig_weakest <place> [voxels] ----------------------------------------
 *
 * Breaking a structure where it falls most. Of the solid voxels within
 * `voxels` of the place that a player could dig (from a floor in reach
 * that sees a face of it open to the air: bc_edit_stand; not the map's
 * ground), the one whose removal the server's cull answers
 * with the most voxels dropped (bc_cull_would_drop: the engine floods its
 * map as the server floods its own). A structure with no such block -- two
 * wide, propped -- is cut a block wide: the voxel and one beside it, the
 * pair that drops the most -- never one that drops a team-mate with it
 * (one standing on what would fall: bc_team_floors). Chosen once, when it
 * starts; a team-mate come onto what it drops meanwhile, it gives that
 * cut up (FAILURE: the tree chooses again). HOW it is cut is
 * the cheapest it has, block by block: the weapon the tree names (an
 * item: `dig_weakest @breach 6 rocket`), a grenade -- both at a block in
 * its sight, the grenade landing on it (the server's 3x3x3) and it clear
 * of the blast: from where it stands, else from a place it can be hit from
 * (far_stand), which it goes to --, else dug as dig_at digs. SUCCESS when the cut is made (or the
 * blocks went otherwise); FAILURE nothing there drops anything (but with
 * a team-mate on it), a team-mate came onto it, digging not allowed, no
 * way near, 15 s on one voxel. */

static int open_face(const bc_map *m, int x, int y, int z)
{
	return !bc_map_solid(m, x + 1, y, z) || !bc_map_solid(m, x - 1, y, z) ||
	       !bc_map_solid(m, x, y + 1, z) || !bc_map_solid(m, x, y - 1, z) ||
	       !bc_map_solid(m, x, y, z + 1) || !bc_map_solid(m, x, y, z - 1);
}

/* CAN IT BE HIT FROM AN EYE THERE, and where to aim: what a weapon that
 * works from afar is asked of a place to stand (far_stand), and of where
 * the bot is now */
typedef int (*hits_from)(const bc_engine *e, bl_vec3 eye, int x, int y, int z, bl_vec3 *mark);

/* a straight line: a face of the voxel open to the air, in clear sight of
 * the eye -- its top first: what a grenade lands on and lies on till it
 * bursts (the spade's own rule, with its reach, is bc_nav_sees_edit) */
static const int8_t FACES[6][3] = { {0,0,-1}, {1,0,0}, {-1,0,0}, {0,1,0}, {0,-1,0}, {0,0,1} };

static int line_hits(const bc_engine *e, bl_vec3 eye, int x, int y, int z, bl_vec3 *mark)
{
	int i;

	for (i = 0; i < 6; i++) {
		bl_vec3 p;

		if (bc_map_solid(e->map, x + FACES[i][0], y + FACES[i][1], z + FACES[i][2]))
			continue;
		p.x = (float)x + 0.5f + 0.55f * (float)FACES[i][0];
		p.y = (float)y + 0.5f + 0.55f * (float)FACES[i][1];
		p.z = (float)z + 0.5f + 0.55f * (float)FACES[i][2];
		if (bc_sight_clear(e->map, eye, p)) {
			if (mark) *mark = p;
			return 1;
		}
	}
	return 0;
}

/* a grenade's arc: at a voxel it sees (a face of it in sight), aimed at an
 * open face -- its top first: what a lob lands on, seen or not from below
 * -- that lands with the voxel in its crater, the thrower clear of it */
static int arc_hits(const bc_engine *e, bl_vec3 eye, int x, int y, int z, bl_vec3 *mark)
{
	bl_vec3 p, vel;
	float flight;
	int i;

	if (!line_hits(e, eye, x, y, z, NULL))
		return 0;
	for (i = 0; i < 6; i++) {
		if (bc_map_solid(e->map, x + FACES[i][0], y + FACES[i][1], z + FACES[i][2]))
			continue;
		p.x = (float)x + 0.5f + 0.55f * (float)FACES[i][0];
		p.y = (float)y + 0.5f + 0.55f * (float)FACES[i][1];
		p.z = (float)z + 0.5f + 0.55f * (float)FACES[i][2];
		if (bc_grenade_lands(e->map, eye, p, x, y, z, &vel, &flight)) {
			if (mark) *mark = p;
			return 1;
		}
	}
	return 0;
}

static int in_sight(const bc_bot *b, int x, int y, int z)
{
	return line_hits(b->e, bc_me(b)->pos, x, y, z, NULL);
}

static int grenade_takes(const bc_bot *b, int x, int y, int z, bl_vec3 *mark)
{
	return arc_hits(b->e, bc_me(b)->pos, x, y, z, mark);
}

/* WHERE TO STAND TO HIT IT FROM AFAR: of the floors within r of the voxel,
 * a column in two, the nearest to the bot it can be hit from (`hits`) --
 * near across the ground, and far rather on its own level than up or down
 * (a platform's edge before the ground under it): the route to it is the
 * mover's to find, and one it found no way to is passed over (bc_no_way_to).
 * Into b->bld.from; 0 for none among the FAR_LOOKS nearest. */
enum { FAR_LOOKS = 160 };

static int far_stand(bc_bot *b, int x, int y, int z, int r, hits_from hits)
{
	const bc_engine *e = b->e;
	const bl_player *me = bc_me(b);
	struct { float d; bc_nav_node n; } c[FAR_LOOKS];
	int sx, sy, i, n = 0;

	for (sy = y - r; sy <= y + r; sy += 2)
		for (sx = x - r; sx <= x + r; sx += 2) {
			uint64_t st;

			if (!bc_map_in(sx, sy, 0) || (sx - x) * (sx - x) + (sy - y) * (sy - y) > r * r)
				continue;
			for (st = bc_map_stand_bits(bc_map_col(e->map, sx, sy)); st; st &= st - 1) {
				bc_nav_node s;
				float dx = (float)sx + 0.5f - me->pos.x, dy = (float)sy + 0.5f - me->pos.y, d;

				s.x = (int16_t)sx; s.y = (int16_t)sy; s.z = (int16_t)bc_ctz64(st);
				if (s.z >= BC_MAP_WATER_Z || bc_no_way_to(b, s))
					continue;
				d = sqrtf(dx * dx + dy * dy) + 3.0f * fabsf((float)s.z - 2.25f - me->pos.z);
				if (n == FAR_LOOKS && d >= c[n - 1].d)
					continue;
				for (i = n < FAR_LOOKS ? n++ : n - 1; i > 0 && c[i - 1].d > d; i--)
					c[i] = c[i - 1];
				c[i].d = d;
				c[i].n = s;
			}
		}
	for (i = 0; i < n; i++) {
		bl_vec3 eye;

		eye.x = (float)c[i].n.x + 0.5f; eye.y = (float)c[i].n.y + 0.5f; eye.z = (float)c[i].n.z - 2.25f;
		if (hits(e, eye, x, y, z, NULL)) {
			b->bld.from = c[i].n;
			return 1;
		}
	}
	return 0;
}

/* a block of a cut it can make, and how dear: 2 from where it stands
 * (with a weapon the tree names, in its sight; with a grenade, one that
 * lands on it from here), 1 from a floor that digs it (walked to), 0 not */
static int cuttable(bc_bot *b, int x, int y, int z, int with_item, int with_grenade)
{
	if ((with_item && in_sight(b, x, y, z)) || (with_grenade && grenade_takes(b, x, y, z, NULL)))
		return 2;
	return bc_edit_stand(b, NULL, x, y, z, 0) ? 1 : 0;
}

/* THE TEAM'S FLOORS: the voxels its living team-mates, itself among
 * them, stand on -- under each corner of a body's soles (a body is held
 * by any of its four: body.h). A cut that drops one of them drops a
 * team-mate with it (2026-12-02, babel: four men gone down the other
 * team's stair fell with it when a team-mate breached it under them). */
int bc_team_floors(const bc_bot *b, int (*on)[3])
{
	const bc_engine *e = b->e;
	int i, k, n = 0, team = bc_me(b)->team;

	for (i = 0; i < BL_MAX_PLAYERS; i++) {
		const bl_player *p = &e->w.players[i];
		bc_body body;
		int fz;

		if (p->state != BL_ALIVE || p->team != team)
			continue;
		bc_body_of(p, &body);
		fz = (int)floorf(bc_body_feet(&body) + 0.5f);
		for (k = 0; k < 4; k++) {
			on[n][0] = (int)floorf(p->pos.x + (k & 1 ? 0.45f : -0.45f));
			on[n][1] = (int)floorf(p->pos.y + (k & 2 ? 0.45f : -0.45f));
			on[n][2] = fz;
			n++;
		}
	}
	return n;
}

/* the cut as chosen, the blocks of it still standing: does it drop a
 * team-mate (bc_team_floors)? */
static int cut_drops_mate(bc_bot *b)
{
	bc_engine *e = b->e;
	int (*on)[3] = e->cuts->floors;
	const bc_nav_node *c = b->bld.cut;
	int n = bc_team_floors(b, on), hit = 0;

	if (b->bld.n_cut == 2 && bc_map_solid(e->map, c[1].x, c[1].y, c[1].z))
		bc_cull_would_drop_on(e->map, e->cull, c[0].x, c[0].y, c[0].z, c[1].x, c[1].y, c[1].z, on, n, &hit);
	else if (bc_map_solid(e->map, c[0].x, c[0].y, c[0].z))
		bc_cull_would_drop_on(e->map, e->cull, c[0].x, c[0].y, c[0].z, -1, -1, -1, on, n, &hit);
	else if (b->bld.n_cut == 2)
		bc_cull_would_drop_on(e->map, e->cull, c[1].x, c[1].y, c[1].z, -1, -1, -1, on, n, &hit);
	return hit;
}

/* THE CUT THAT DROPS THE MOST, for every word that breaks a structure
 * (dig_weakest, shoot_out): of the voxels a word may cut -- its own
 * candidates, given one by one by `next` -- the one whose removal the
 * server's collapse, run on the bot's map, answers with the most voxels
 * dropped, never one that drops a team-mate (bc_team_floors). Of equals,
 * the one cut the cheapest (`how`: 0 it cannot be, the more the cheaper;
 * NULL: all alike), else the first given. A word that cuts two voxels at
 * once (`pair`: may this voxel beside a candidate go with it) is asked for
 * pairs only when no voxel alone drops anything: a voxel and one beside
 * it, the dearer of the two its price. A cut counts that drops at least
 * `least` voxels (0: any voxel it can cut, the most dropping first). Into b->bld.cut and n_cut; returns what it drops, 0 for
 * none. */
typedef struct cut_ask cut_ask;
struct cut_ask {
	int (*next)(bc_bot *b, cut_ask *q, int v[3]);   /* the next candidate: 0 at the end */
	int (*pair)(bc_bot *b, int x, int y, int z);
	int (*how)(bc_bot *b, const cut_ask *q, int x, int y, int z);
	int least;
	int top;                /* the cheapest price there is: an equal of a cut at it is
	                           not priced (0: not known) */
	/* the candidates' own: a ball about a voxel, or a blueprint's cells */
	int ax, ay, az, r, cx, cy, cz;
	const bc_blueprint *bp;
	int k;
	float reach;
	int with_item, with_grenade;
};

static int cut_choose(bc_bot *b, cut_ask *q, void (*restart)(cut_ask *q))
{
	static const int8_t d[6][3] = { {1,0,0}, {-1,0,0}, {0,1,0}, {0,-1,0}, {0,0,1}, {0,0,-1} };
	bc_engine *e = b->e;
	int (*on)[3] = e->cuts->floors;
	int v[3], i, pass, found = 0, best = 0, best_how = 0, n_on = bc_team_floors(b, on);

	b->bld.n_cut = 0;
	for (pass = 0; pass < (q->pair ? 2 : 1) && !found; pass++) {
		restart(q);
		while (q->next(b, q, v)) {
			int x = v[0], y = v[1], z = v[2];

			for (i = pass ? 0 : 5; i < 6; i++) {
				int wx = x + d[i][0], wy = y + d[i][1], wz = z + d[i][2], n, mate, how;

				if (pass && !q->pair(b, wx, wy, wz))
					continue;
				n = pass ? bc_cull_would_drop_on(e->map, e->cull, x, y, z, wx, wy, wz, on, n_on, &mate)
				         : bc_cull_would_drop_on(e->map, e->cull, x, y, z, -1, -1, -1, on, n_on, &mate);
				if (mate || n < q->least || (found && n < best) ||
				    (found && n == best && q->top && best_how >= q->top))
					continue;       /* (a team-mate stands on what would fall) */
				how = q->how ? q->how(b, q, x, y, z) : 1;
				if (how && pass && q->how) {
					int h2 = q->how(b, q, wx, wy, wz);

					how = h2 < how ? h2 : how;
				}
				if (!how || (found && n == best && how <= best_how))
					continue;
				found = 1;
				best_how = how;
				best = n;
				b->bld.cut[0].x = (int16_t)x; b->bld.cut[0].y = (int16_t)y; b->bld.cut[0].z = (int16_t)z;
				b->bld.cut[1].x = (int16_t)wx; b->bld.cut[1].y = (int16_t)wy; b->bld.cut[1].z = (int16_t)wz;
				b->bld.n_cut = (uint8_t)(pass ? 2 : 1);
			}
		}
	}
	return found ? best : 0;
}

/* dig_weakest's candidates: the voxels within r of the place, above the
 * ground the server keeps, with a face open to the air, that no zone
 * keeps its hands off; a voxel beside one may go with it when it is solid
 * and no zone keeps it either; the price, cuttable's */
static void ball_restart(cut_ask *q)
{
	q->cx = q->ax - q->r; q->cy = q->ay - q->r; q->cz = q->az - q->r;
}

static int ball_next(bc_bot *b, cut_ask *q, int v[3])
{
	bc_engine *e = b->e;

	for (; q->cz <= q->az + q->r; q->cz++, q->cy = q->ay - q->r)
		for (; q->cy <= q->ay + q->r; q->cy++, q->cx = q->ax - q->r)
			for (; q->cx <= q->ax + q->r; q->cx++) {
				int x = q->cx, y = q->cy, z = q->cz;

				if ((x - q->ax) * (x - q->ax) + (y - q->ay) * (y - q->ay) + (z - q->az) * (z - q->az) > q->r * q->r ||
				    z < 0 || z >= BC_MAP_GROUND_Z || !bc_map_solid(e->map, x, y, z) ||
				    !open_face(e->map, x, y, z) || bc_zoned(b, x, y, z, 1))
					continue;
				v[0] = x; v[1] = y; v[2] = z;
				q->cx++;
				return 1;
			}
	return 0;
}

static int ball_pair(bc_bot *b, int x, int y, int z)
{
	return z < BC_MAP_GROUND_Z && bc_map_solid(b->e->map, x, y, z) && !bc_zoned(b, x, y, z, 1);
}

static int ball_how(bc_bot *b, const cut_ask *q, int x, int y, int z)
{
	return cuttable(b, x, y, z, q->with_item, q->with_grenade);
}

static int choose_cut(bc_bot *b, bl_vec3 at, int r, int with_item, int with_grenade)
{
	cut_ask q;

	memset(&q, 0, sizeof q);
	q.next = ball_next;
	q.pair = ball_pair;
	q.how = ball_how;
	q.least = 1;
	q.ax = (int)floorf(at.x); q.ay = (int)floorf(at.y); q.az = (int)floorf(at.z);
	q.r = r;
	q.with_item = with_item;
	q.with_grenade = with_grenade;
	return cut_choose(b, &q, ball_restart);
}

/* To a place the voxel can be hit from, and there a moment for the throw
 * (the caller's, tried each tick wherever the bot is). b->bld.afar: 0 none
 * looked for yet, else which try is under way; past FAR_TRIES it is given
 * up, and the spade's turn. RUNNING on the way and there; FAILURE given up. */
enum { FAR_TRIES = 4 };
static const double FAR_SECS = 4.0;         /* there, and it cannot be done after all: another place */

static bt_status from_afar(bc_bot *b, const bc_nav_node *v, bl_vec3 at, int r, hits_from hits)
{
	bc_engine *e = b->e;
	bl_vec3 stand;
	int st;

	if (b->bld.afar == 0) {
		b->bld.dx = -1;                 /* (`from` is this stand's now) */
		if (!far_stand(b, v->x, v->y, v->z, r, hits)) {
			b->bld.afar = FAR_TRIES + 1;
			return BT_FAILURE;
		}
		b->bld.afar = 1;
	}
	stand.x = (float)b->bld.from.x + 0.5f; stand.y = (float)b->bld.from.y + 0.5f;
	stand.z = (float)b->bld.from.z - 2.25f;
	st = bc_move_to_raw(b, stand, 0.0f);
	bc_fire_at_will(b);
	if (st != BC_MV_FAILED && st != BC_MV_ARRIVED) {
		b->bld.until = e->now + EDIT_SECS;
		return BT_RUNNING;
	}
	if (st == BC_MV_ARRIVED && b->bld.until - e->now > EDIT_SECS - FAR_SECS) {
		b->wish.move = BC_MOVE_NONE;
		if (b->wish.fire_pid < 0) {
			b->wish.look = BC_LOOK_POINT;
			b->wish.look_at = at;
		}
		return BT_RUNNING;
	}
	bc_no_way_noted(b, b->bld.from);
	b->bld.until = e->now + EDIT_SECS;
	if (++b->bld.afar > FAR_TRIES || !far_stand(b, v->x, v->y, v->z, r, hits)) {
		b->bld.afar = FAR_TRIES + 1;
		return BT_FAILURE;
	}
	return BT_RUNNING;
}

/* its gun's rounds take the block from where it stands: a face of it in
 * sight (the point to aim at, in *mark), a round to fire, within its gun's
 * reach and as near as its rounds land on the block they are aimed at --
 * the gun's spread within half a block (a rifle's 83, an SMG's 41, a
 * shotgun's 20: past that a shell's pellets go round it) */
static int gun_takes(bc_bot *b, int x, int y, int z, bl_vec3 *mark)
{
	const bl_player *me = bc_me(b);
	float dx = (float)x + 0.5f - me->pos.x, dy = (float)y + 0.5f - me->pos.y, dz = (float)z + 0.5f - me->pos.z;
	float reach = bc_gun_reach(b), lands = 0.5f / bc_gun(me->gun)->spread;

	if (lands < reach)
		reach = lands;

	return (me->mag > 0 || me->reserve > 0) && dx * dx + dy * dy + dz * dz <= reach * reach &&
	       line_hits(b->e, me->pos, x, y, z, mark);
}

/* TAKING OUT THE CUT CHOSEN (bld.cut), block by block, the cheapest way
 * it has: the item named, a grenade -- both from where it stands, at a
 * block in its sight --, its gun's rounds (`gun`: from where it stands, a
 * block in sight in its reach: bc_block_trigger), the item or a grenade
 * from a place that will do, gone to; else the spade from a stand. Within
 * EDIT_SECS of the cut's start or the last blast. RUNNING at it; SUCCESS
 * the cut is down (or a block of it dug); FAILURE out of time, no stand. */
static bt_status cut_out(bc_bot *b, const char *item, int gun)
{
	bc_engine *e = b->e;
	const bl_player *me = bc_me(b);
	bt_status r = BT_SUCCESS;
	int k, with_item;

	for (k = 0; k < b->bld.n_cut; k++) {
		const bc_nav_node *v = &b->bld.cut[k];
		bl_vec3 c, face, mark;

		if (!bc_map_solid(e->map, v->x, v->y, v->z))
			continue;
		if (e->now >= b->bld.until) {
			r = BT_FAILURE;
			break;
		}
		c.x = (float)v->x + 0.5f; c.y = (float)v->y + 0.5f; c.z = (float)v->z + 0.5f;
		/* a blast on its way: it waits for it, watching */
		if (b->bld.blast && e->now < b->bld.edit_at) {
			b->wish.move = BC_MOVE_NONE;
			b->wish.look = BC_LOOK_POINT;
			b->wish.look_at = c;
			return BT_RUNNING;
		}
		b->bld.blast = 0;
		/* HOW, the cheapest it has: the weapon the tree named, a grenade,
		 * then the spade -- the first two from where it stands, at a block
		 * in its sight; or from a place that will do, gone to */
		if (b->nade.phase == 0 && in_sight(b, v->x, v->y, v->z)) {
			if (item && bc_item_use_at(b, item, c)) {
				b->bld.blast = 1;
				b->bld.edit_at = e->now + 3.0;      /* a weapon's flight, and the blast */
				b->bld.until = e->now + EDIT_SECS;
				return BT_RUNNING;
			}
		}
		if (me->grenades > 0 && (b->nade.phase != 0 || grenade_takes(b, v->x, v->y, v->z, &face))) {
			/* at the face it sees (its top first): a grenade lands on a
			 * block, it does not go into one */
			bt_status t = bc_throw_at(b, b->nade.phase != 0 ? c : face, 1);

			if (t == BT_RUNNING)
				return BT_RUNNING;
			if (t == BT_SUCCESS) {
				b->bld.blast = 1;
				b->bld.edit_at = e->now + (double)b->nade.fuse + 0.5;
				b->bld.until = e->now + EDIT_SECS;
				return BT_RUNNING;
			}
		}
		if (gun && k == 0 && b->nade.phase == 0 && gun_takes(b, v->x, v->y, v->z, &mark)) {
			/* rounds, from where it stands (bc_block_trigger: cut[0]) */
			b->wish.move = BC_MOVE_NONE;
			b->wish.tool = BL_TOOL_GUN;
			b->wish.look = BC_LOOK_POINT;
			b->wish.look_at = mark;
			b->wish.hold_fire = 1;
			b->wish.fire_block = 1;
			return BT_RUNNING;
		}
		with_item = item && bc_item_count(b, item) > 0;
		if (b->bld.afar <= FAR_TRIES && (with_item || me->grenades > 0)) {
			bt_status t = from_afar(b, v, c, with_item ? 48 : 36, with_item ? line_hits : arc_hits);

			if (t == BT_RUNNING)
				return t;
		}
		if (b->bld.dx != k) {
			/* this voxel's own stand */
			if (!bc_edit_stand(b, NULL, v->x, v->y, v->z, 0)) {
				r = BT_FAILURE;
				break;
			}
			b->bld.dx = (int8_t)k;
		}
		r = bc_edit_voxel(b, NULL, v->x, v->y, v->z, 0, EDIT_SECS);
		break;
	}
	return r;
}

bt_status bc_do_dig_weakest(void *bot, const bt_args *a, float dt)
{
	bc_bot *b = bot;
	bc_engine *e = b->e;
	const bl_player *me = bc_me(b);
	const char *item = a->count > 2 && a->text[2] && a->text[2][0] ? a->text[2] : NULL;
	bl_vec3 p;
	bt_status r;
	int with_item, with_grenade;

	(void)dt;
	if (a->count < 1 || !bc_place_of(b, a->text[0], &p) || !e->have_map || !e->cull) {
		b->bld.started = 0;
		return BT_FAILURE;
	}
	with_item = item && bc_item_count(b, item) > 0;
	with_grenade = me->grenades > 0;
	if (!b->bld.started) {
		if (choose_cut(b, p, a->count > 1 && a->num[1] > 0.0f ? (int)(a->num[1] + 0.5f) : 6, with_item, with_grenade) == 0)
			return BT_FAILURE;
		b->bld.started = 1;
		b->bld.dx = -1;             /* which voxel of the cut it stands for: none yet */
		b->bld.blast = 0;
		b->bld.afar = 0;
		b->bld.until = e->now + EDIT_SECS;
	} else if (cut_drops_mate(b)) {
		/* a team-mate came onto what it would drop: not this cut, now */
		b->bld.started = 0;
		return BT_FAILURE;
	}
	r = cut_out(b, item, 0);
	if (r == BT_RUNNING)
		return r;
	b->bld.started = 0;
	return r;
}

/* --- shoot_out <blueprint> [reach] ----------------------------------------
 *
 * Breaking a structure of the other team's with the gun, from where the
 * bot stands (item 51; the owner, 15 Dec: "smg is useful to destroy tower:
 * decide where to cut it"). Of the solid blocks of THEIR blueprint `name`
 * (the gamemode's "<name>@<their team>"; none its own team builds too:
 * bc_parts_for) within `reach` (the gun's, else) and in its sight (a face
 * open to the air in clear sight of the eye: line_hits), the one whose
 * loss the server's collapse answers with the most voxels dropped -- run
 * on the bot's map, as dig_weakest's --, never one that drops a team-mate
 * with it. Chosen when it starts, from what it sees: a step hidden behind
 * another is not looked for (item 41's gun, dropped, waited on one such).
 * It stands, the gun on the face it sees, and fires when the round's line
 * meets that block first (bc_block_trigger); a round wears a block as a
 * client's does (lib_bot's bot_round_on_block: 100, healed 10 s after its
 * last hit; a rifle's 50, an SMG's 34, a pellet 22). It fires at no man
 * meanwhile (a few tenths of a second with an SMG). SUCCESS the block is
 * gone; FAILURE nothing of theirs in sight drops anything, it went out of
 * sight, a team-mate came onto what would fall, SHOOT_SECS. */
static const double SHOOT_SECS = 6.0;

/* shoot_out's candidates: the solid cells of their blueprint, none its own
 * team builds too, within reach and in its sight */
static void cells_restart(cut_ask *q)
{
	q->k = 0;
}

static int cells_next(bc_bot *b, cut_ask *q, int v[3])
{
	bc_engine *e = b->e;
	const bl_player *me = bc_me(b);
	const bc_nav_protect *ours = bc_parts_for(e, me->team);

	while (q->k < q->bp->n) {
		const bc_bp_cell *c = &q->bp->cells[q->k++];
		float dx = (float)c->x + 0.5f - me->pos.x, dy = (float)c->y + 0.5f - me->pos.y, dz = (float)c->z + 0.5f - me->pos.z;

		if (!bc_map_solid(e->map, c->x, c->y, c->z) || (ours && bc_nav_protect_has(ours, c->x, c->y, c->z)) ||
		    dx * dx + dy * dy + dz * dz > q->reach * q->reach || !line_hits(e, me->pos, c->x, c->y, c->z, NULL))
			continue;
		v[0] = c->x; v[1] = c->y; v[2] = c->z;
		return 1;
	}
	return 0;
}

static int shoot_choose(bc_bot *b, const char *name, float reach)
{
	bc_engine *e = b->e;
	const bl_player *me = bc_me(b);
	char full[48];
	cut_ask q;

	if (!e->blueprints || (me->team != 1 && me->team != 2))
		return 0;
	memset(&q, 0, sizeof q);
	snprintf(full, sizeof full, "%.40s@%d", name, me->team == 1 ? 2 : 1);
	if (!(q.bp = bc_blueprint_get(e->blueprints, full)))
		return 0;
	q.next = cells_next;
	q.least = 1;
	q.reach = reach;
	return cut_choose(b, &q, cells_restart);
}

/* THE TRIGGER ON A BLOCK: the gun out, loaded, and the round's line along
 * the head (the server's ray: bc_lsd_cast_ray) meeting the block first */
uint8_t bc_block_trigger(bc_bot *b, bl_vec3 ori)
{
	const bc_engine *e = b->e;
	const bl_player *me = bc_me(b);
	const bc_nav_node *v = &b->bld.cut[0];
	float from[3], to[3];
	int hit[3];

	if (b->bld.n_cut < 1 || me->tool != BL_TOOL_GUN || me->mag == 0 || e->now < b->fight.reloading_until ||
	    e->now < b->fight.fire_block_until || !e->have_map)
		return 0;
	from[0] = me->pos.x; from[1] = me->pos.y; from[2] = me->pos.z;
	to[0] = from[0] + ori.x * 128.0f; to[1] = from[1] + ori.y * 128.0f; to[2] = from[2] + ori.z * 128.0f;
	if (!bc_lsd_cast_ray(e->map, from, to, hit))
		return 0;
	return (hit[0] & 511) == v->x && (hit[1] & 511) == v->y && hit[2] == v->z ? BL_M_PRIMARY : 0;
}

bt_status bc_do_shoot_out(void *bot, const bt_args *a, float dt)
{
	bc_bot *b = bot;
	bc_engine *e = b->e;
	const bl_player *me = bc_me(b);
	const bc_nav_node *v = &b->bld.cut[0];
	bl_vec3 mark;

	(void)dt;
	if (a->count < 1 || !a->text[0] || !e->have_map || !e->cull) {
		b->bld.started = 0;
		return BT_FAILURE;
	}
	if (!b->bld.started) {
		if (shoot_choose(b, a->text[0], a->count > 1 && a->num[1] > 0.0f ? a->num[1] : bc_gun_reach(b)) == 0)
			return BT_FAILURE;
		b->bld.started = 1;
		b->bld.until = e->now + SHOOT_SECS;
	} else if (cut_drops_mate(b)) {
		b->bld.started = 0;
		return BT_FAILURE;
	}
	if (!bc_map_solid(e->map, v->x, v->y, v->z)) {
		b->bld.started = 0;
		return BT_SUCCESS;
	}
	if (e->now >= b->bld.until || !line_hits(e, me->pos, v->x, v->y, v->z, &mark)) {
		b->bld.started = 0;
		return BT_FAILURE;
	}
	b->wish.move = BC_MOVE_NONE;
	b->wish.tool = BL_TOOL_GUN;
	b->wish.look = BC_LOOK_POINT;
	b->wish.look_at = mark;
	b->wish.hold_fire = 1;          /* (no man meanwhile: fire_at_will would turn the head) */
	b->wish.fire_block = 1;
	return BT_RUNNING;
}

/* --- destroy <place> [voxels] [item] --------------------------------------
 *
 * Taking down a structure of the other team's (the owner, 17 Dec: "ability
 * to ask team to destroy a structure"), all of it, not one cut. THE
 * STRUCTURE: the blocks the other team built (bc_block_team) within
 * `voxels` of the place (2: a ping is on a surface, the block behind it),
 * and every block of theirs joined to those face to face -- a bunker, a
 * tower, a stair, however it stands --, at most BC_DESTROY_MOST, found
 * when it starts (past that, the rest of it is not this call's: the call
 * ends with its part down, and the next one finds what is left of it
 * about the place). Never a block of its own team's, the map's, or one a
 * zone keeps its hands off. Each block in turn, by the shared chooser
 * (cut_choose): the one whose loss drops the most of it first, then the
 * rest one by one, of equals the cheapest, then the nearest the place;
 * taken out the cheapest way it has (cut_out): the item named, a grenade,
 * its gun's rounds from where it stands, the item or a grenade from a
 * place it goes to, the spade. A block it cannot take out is left. RUNNING
 * at it; SUCCESS none of it stands; FAILURE nothing of theirs there, or
 * what is left it cannot take out. A ping it answers is answered when it
 * ends. */

/* the team a voxel's builder is the other one of: a block of the other
 * team's it may take out */
int bc_theirs_at(const bc_engine *e, int team, int x, int y, int z)
{
	return (team == 1 || team == 2) && bc_block_team(e, x, y, z) == 3 - team && z < BC_MAP_GROUND_Z &&
	       !bc_zoned_for(e, team, x, y, z, 1);
}

int bc_theirs_near(const bc_engine *e, int team, bl_vec3 at, int r)
{
	int ax = (int)floorf(at.x), ay = (int)floorf(at.y), az = (int)floorf(at.z), x, y, z;

	for (z = az - r; z <= az + r; z++)
		for (y = ay - r; y <= ay + r; y++)
			for (x = ax - r; x <= ax + r; x++)
				if ((x - ax) * (x - ax) + (y - ay) * (y - ay) + (z - az) * (z - az) <= r * r &&
				    bc_theirs_at(e, team, x, y, z))
					return 1;
	return 0;
}

static int theirs(const bc_bot *b, int x, int y, int z)
{
	return bc_theirs_at(b->e, bc_me(b)->team, x, y, z);
}

static int part_has(const bc_bot *b, int x, int y, int z)
{
	int i;

	for (i = 0; i < b->dst.n; i++)
		if (b->dst.part[i].x == x && b->dst.part[i].y == y && b->dst.part[i].z == z)
			return 1;
	return 0;
}

static void part_add(bc_bot *b, int x, int y, int z)
{
	if (b->dst.n >= BC_DESTROY_MOST || !theirs(b, x, y, z) || part_has(b, x, y, z))
		return;
	b->dst.part[b->dst.n].x = (int16_t)x; b->dst.part[b->dst.n].y = (int16_t)y; b->dst.part[b->dst.n].z = (int16_t)z;
	b->dst.n++;
}

/* the structure about the place, into b->dst: how many voxels */
static int structure_at(bc_bot *b, bl_vec3 at, int r)
{
	static const int8_t d[6][3] = { {1,0,0}, {-1,0,0}, {0,1,0}, {0,-1,0}, {0,0,1}, {0,0,-1} };
	int ax = (int)floorf(at.x), ay = (int)floorf(at.y), az = (int)floorf(at.z), x, y, z, i, k;

	b->dst.n = 0;
	for (z = az - r; z <= az + r; z++)
		for (y = ay - r; y <= ay + r; y++)
			for (x = ax - r; x <= ax + r; x++)
				if ((x - ax) * (x - ax) + (y - ay) * (y - ay) + (z - az) * (z - az) <= r * r)
					part_add(b, x, y, z);
	for (k = 0; k < b->dst.n && b->dst.n < BC_DESTROY_MOST; k++)
		for (i = 0; i < 6; i++)
			part_add(b, b->dst.part[k].x + d[i][0], b->dst.part[k].y + d[i][1], b->dst.part[k].z + d[i][2]);
	return b->dst.n;
}

static void part_restart(cut_ask *q)
{
	q->k = 0;
}

/* its blocks still standing that it can get at: a face open to the air */
static int part_next(bc_bot *b, cut_ask *q, int v[3])
{
	while (q->k < b->dst.live) {
		const bc_nav_node *c = &b->dst.part[q->k++];

		if (!theirs(b, c->x, c->y, c->z) || !open_face(b->e->map, c->x, c->y, c->z))
			continue;
		v[0] = c->x; v[1] = c->y; v[2] = c->z;
		return 1;
	}
	return 0;
}

/* 2 from where it stands (the item in sight, a grenade that lands on it,
 * its gun's rounds), 1 the spade from a stand, 0 not */
static int part_how(bc_bot *b, const cut_ask *q, int x, int y, int z)
{
	if ((q->with_item && in_sight(b, x, y, z)) || (q->with_grenade && grenade_takes(b, x, y, z, NULL)) ||
	    gun_takes(b, x, y, z, NULL))
		return 2;
	return bc_edit_stand(b, NULL, x, y, z, 0) ? 1 : 0;
}

/* a block of theirs about the place it can take out from where it stands:
 * part_how's first answer, with no item (the tree's, not known here) */
int bc_theirs_from_here(bc_bot *b, bl_vec3 at, int r)
{
	int ax = (int)floorf(at.x), ay = (int)floorf(at.y), az = (int)floorf(at.z), x, y, z;
	int grenades = bc_me(b)->grenades > 0;

	for (z = az - r; z <= az + r; z++)
		for (y = ay - r; y <= ay + r; y++)
			for (x = ax - r; x <= ax + r; x++)
				if ((x - ax) * (x - ax) + (y - ay) * (y - ay) + (z - az) * (z - az) <= r * r &&
				    theirs(b, x, y, z) && open_face(b->e->map, x, y, z) &&
				    ((grenades && grenade_takes(b, x, y, z, NULL)) || gun_takes(b, x, y, z, NULL)))
					return 1;
	return 0;
}

/* a voxel of it given up: not chosen again (to the end of the list, past
 * `live`), still counted as standing */
static void part_drop(bc_bot *b, int x, int y, int z)
{
	int i;

	for (i = 0; i < b->dst.live; i++)
		if (b->dst.part[i].x == x && b->dst.part[i].y == y && b->dst.part[i].z == z) {
			bc_nav_node t = b->dst.part[i];

			b->dst.part[i] = b->dst.part[--b->dst.live];
			b->dst.part[b->dst.live] = t;
			return;
		}
}

static int part_left(const bc_bot *b)
{
	int i, n = 0;

	for (i = 0; i < b->dst.n; i++)
		n += theirs(b, b->dst.part[i].x, b->dst.part[i].y, b->dst.part[i].z);
	return n;
}

bt_status bc_do_destroy(void *bot, const bt_args *a, float dt)
{
	bc_bot *b = bot;
	bc_engine *e = b->e;
	const bl_player *me = bc_me(b);
	const char *place = a->count > 0 ? a->text[0] : NULL;
	const char *item = a->count > 2 && a->text[2] && a->text[2][0] ? a->text[2] : NULL;
	bl_vec3 p;
	bt_status r;

	(void)dt;
	if (!place || !bc_place_of(b, place, &p) || !e->have_map || !e->cull) {
		b->dst.on = 0;
		b->bld.started = 0;
		bc_ping_answered(b, place);
		return BT_FAILURE;
	}
	if (!b->dst.on) {
		/* the structure found for this place before, if it was stopped
		 * at it (the tree entered afresh): what is left of it, not what is
		 * about the place now -- the place may be gone with the rest */
		if (b->dst.n == 0 || fabsf(b->dst.at.x - p.x) > 0.5f || fabsf(b->dst.at.y - p.y) > 0.5f ||
		    fabsf(b->dst.at.z - p.z) > 0.5f || part_left(b) == 0) {
			if (structure_at(b, p, a->count > 1 && a->num[1] > 0.0f ? (int)(a->num[1] + 0.5f) : BC_DESTROY_R) == 0) {
				bc_ping_answered(b, place);
				return BT_FAILURE;
			}
			b->dst.live = b->dst.n;
			b->dst.at = p;
		}
		b->dst.on = 1;
		b->bld.started = 0;
	}
	if (b->bld.started && cut_drops_mate(b))
		b->bld.started = 0;         /* a team-mate came onto what it would drop: another */
	if (!b->bld.started) {
		cut_ask q;

		memset(&q, 0, sizeof q);
		q.next = part_next;
		q.how = part_how;
		q.least = 0;
		q.top = 2;
		q.with_item = item && bc_item_count(b, item) > 0;
		q.with_grenade = me->grenades > 0;
		cut_choose(b, &q, part_restart);
		if (b->bld.n_cut == 0) {
			int left = part_left(b);

			b->dst.on = 0;
			b->dst.n = 0;
			bc_ping_answered(b, place);
			return left ? BT_FAILURE : BT_SUCCESS;
		}
		b->bld.n_cut = 1;
		b->bld.started = 1;
		b->bld.dx = -1;
		b->bld.blast = 0;
		b->bld.afar = 0;
		b->bld.until = e->now + EDIT_SECS;
	}
	r = cut_out(b, item, 1);
	if (r == BT_RUNNING)
		return r;
	b->bld.started = 0;
	if (r == BT_FAILURE)
		part_drop(b, b->bld.cut[0].x, b->bld.cut[0].y, b->bld.cut[0].z);
	return BT_RUNNING;              /* the next block, at its next tick */
}

void bc_do_destroy_stop(void *bot, const bt_args *a)
{
	bc_bot *b = bot;

	b->dst.on = 0;
	bc_do_build_stop(bot, a);
}

/* --- fell <place> ---------------------------------------------------------
 *
 * Bringing down what is under a place -- a man on a tower, a roof, a wall
 * there is no way up -- by cutting it through at one LEVEL, with whoever
 * of the team does the same. dig_weakest is one bot's one cut, a block or
 * two: what is thicker than that drops nothing for it. Here the cut is all
 * the voxels that hold the place up at a height (bc_cull_holding), as many
 * as there are: the height with the fewest, of equals the one nearest to
 * eye level for who stands at it (the only one seen right into). The choice
 * is the map's, not the bot's, so a team comes to the same one, and what one
 * has dug makes that height the cheaper for the rest. Each digs a voxel
 * nobody else is at (with none such, one that somebody is), then the next.
 * Nobody is spared the fall: for a team that minds dropping its own, there
 * is dig_weakest.
 *
 * RUNNING while there is something to cut; SUCCESS when the place is no
 * longer up there; FAILURE when no height can be cut: the land itself
 * (more than FELL_MOST voxels), what a zone or the server keeps, nothing a
 * floor in reach sees. */

enum { FELL_DEEP = 40 };
static const double FELL_SECS = 3.0;    /* at the stand, and it is still there: refused (as long as a route waits) */

/* the solid voxels under the corners of a body whose eye is at p, or (it
 * hops) up to three under its soles */
static int floors_under(const bc_map *m, bl_vec3 p, int (*on)[3])
{
	int fz = (int)floorf(p.z + 2.75f), z, k, n = 0;

	for (z = fz; z <= fz + 3 && n == 0; z++)
		for (k = 0; k < 4; k++) {
			int x = (int)floorf(p.x + (k & 1 ? 0.45f : -0.45f)), y = (int)floorf(p.y + (k & 2 ? 0.45f : -0.45f));

			if (!bc_map_in(x, y, z) || !bc_map_solid(m, x, y, z))
				continue;
			on[n][0] = x; on[n][1] = y; on[n][2] = z;
			n++;
		}
	return n;
}

/* a team-mate is at that voxel of the cut */
static int felled_by_mate(const bc_bot *b, const int v[3])
{
	const bc_engine *e = b->e;
	int i;

	for (i = 0; i < e->max_bots; i++) {
		const bc_bot *o = &e->bots[i];

		if (o != b && o->used && o->alive && o->bld.fell && o->bld.cut[0].x == v[0] && o->bld.cut[0].y == v[1] &&
		    o->bld.cut[0].z == v[2] && e->w.players[o->pid].team == bc_me(b)->team)
			return 1;
	}
	return 0;
}

/* the voxels to cut at a height, all of them its to dig, or 0 */
static int fell_level(bc_bot *b, int (*on)[3], int n_on, int z, int (*v)[3])
{
	bc_engine *e = b->e;
	int n = bc_cull_holding(e->map, e->cull, on, n_on, z, v, FELL_MOST), i;

	for (i = 0; i < n; i++)
		if (bc_zoned(b, v[i][0], v[i][1], v[i][2], 1) || bc_nav_protect_has(&e->protect, v[i][0], v[i][1], v[i][2]))
			return 0;
	return n;
}

/* a floor to dig it from, lower than the place (on what is to fall there is
 * no way) */
static int fell_stand(bc_bot *b, const int v[3], int place_z)
{
	return open_face(b->e->map, v[0], v[1], v[2]) && bc_edit_stand(b, NULL, v[0], v[1], v[2], 0) && b->bld.from.z > place_z;
}

/* its voxel at the height: the nearest it can dig that nobody is at, else
 * the nearest. Into b->bld (cut[0], from); 0 for none */
static int fell_voxel(bc_bot *b, int (*on)[3], int n_on, int z)
{
	int (*v)[3] = b->e->cuts->level;
	const bl_player *me = bc_me(b);
	int n = fell_level(b, on, n_on, z, v), i, best = -1;
	float best_d = 0.0f;
	bc_nav_node from = b->bld.from;

	for (i = 0; i < n; i++) {
		float dx = (float)v[i][0] + 0.5f - me->pos.x, dy = (float)v[i][1] + 0.5f - me->pos.y;
		float d = dx * dx + dy * dy + (felled_by_mate(b, v[i]) ? 1e6f : 0.0f);

		if ((best >= 0 && d >= best_d) || !fell_stand(b, v[i], on[0][2]))
			continue;
		best = i;
		best_d = d;
		from = b->bld.from;
	}
	if (best < 0)
		return 0;
	b->bld.from = from;
	b->bld.cut[0].x = (int16_t)v[best][0]; b->bld.cut[0].y = (int16_t)v[best][1]; b->bld.cut[0].z = (int16_t)z;
	b->bld.until = b->e->now + FELL_SECS;
	return 1;
}

/* the height to cut at; 0 for none */
static int fell_height(bc_bot *b, int (*on)[3], int n_on)
{
	int (*v)[3] = b->e->cuts->level;
	int z, best = 0, best_n = 0, best_off = 0;

	for (z = on[0][2] + 1; z <= on[0][2] + FELL_DEEP && z < BC_MAP_GROUND_Z; z++) {
		int n = fell_level(b, on, n_on, z, v), i, off;

		if (n == 0 || (best && n > best_n))
			continue;
		for (i = 0; i < n && !fell_stand(b, v[i], on[0][2]); i++) { }
		if (i == n)
			continue;
		off = abs(b->bld.from.z - 3 - z);
		if (best && n == best_n && off >= best_off)
			continue;
		best = z;
		best_n = n;
		best_off = off;
	}
	return best;
}

bt_status bc_do_fell(void *bot, const bt_args *a, float dt)
{
	bc_bot *b = bot;
	bc_engine *e = b->e;
	const bc_nav_node *c = &b->bld.cut[0];
	int on[4][3], n_on, z;
	bl_vec3 p;

	(void)dt;
	if (a->count < 1 || !e->have_map || !e->cull || !bc_place_of(b, a->text[0], &p)) {
		b->bld.fell = 0;
		return BT_FAILURE;
	}
	n_on = floors_under(e->map, p, on);
	if (b->bld.fell && (n_on == 0 || on[0][2] > b->bld.fell_from + 1)) {
		b->bld.fell = 0;
		return BT_SUCCESS;              /* it falls, or has */
	}
	if (n_on == 0)
		return BT_FAILURE;
	if (b->bld.fell) {
		bt_status r = bc_edit_voxel(b, NULL, c->x, c->y, c->z, 0, FELL_SECS);

		if (r == BT_RUNNING && !bc_nav_protect_has(&e->protect, c->x, c->y, c->z))
			return r;
		if (r == BT_FAILURE) {
			/* dug at all that while, and it is still there: the server
			 * keeps it (said to everybody, as a route's refused edit).
			 * Else no way to the stand, or it is not seen from there:
			 * another */
			if (e->now >= b->bld.until && e->now - b->bld.edit_at < 1.0)
				bc_nav_protect_add(&e->protect, c->x, c->y, c->z);
			else
				bc_no_way_noted(b, b->bld.from);
		}
		if (fell_voxel(b, on, n_on, c->z))
			return BT_RUNNING;
	}
	b->bld.fell = 0;
	z = fell_height(b, on, n_on);
	if (!z || !fell_voxel(b, on, n_on, z))
		return BT_FAILURE;
	b->bld.fell = 1;
	b->bld.fell_from = (int16_t)on[0][2];
	return BT_RUNNING;
}
