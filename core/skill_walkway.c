/* skill_walkway.c -- Walkways: from a height to a floor (bridge_to), from a
 * structure to another (join)
 * Copyright (C) 2026 Fran6nd. GPL-3.0-or-later; see LICENSE.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "build_int.h"

/* --- bridge_to <place> -----------------------------------------------------
 *
 * A bot up on a height with no way down or on (a cliff, a slab: `stranded`)
 * and a floor to go to in the air near it (babel's platform): a WALKWAY
 * from the height that LANDS on that floor. build_perch's runs on along
 * one axis, level, whatever lies there: aimed at a base beyond the
 * platform it went by beside it, or under it (babel, a cliff 35 off: 153
 * blocks past the platform's side to x 254, 231 ended in the air under its
 * edge, eight men on the cliff to the game's end). So the walkway is LAID
 * OUT WHOLE before its first block, as a stair is:
 *   - from the floors the bot can walk to where it is (flooded, a step up
 *     or down at a time; WAY_FLOORS of them and it is on the land, on no
 *     height: a walkway from there is a stair of a hundred blocks, the
 *     team's to lay, not one man's), and to a side of the floor
 *     under the place (bc_floor_sides: at its level, or, where a zone forbids
 *     that, a voxel under it, the step up onto it), the pair with the
 *     fewest blocks between;
 *   - along one axis, then the other, a column at a time, each step a floor
 *     with room over it to walk; level, but for as many steps up as the
 *     floor is higher, a voxel each, at its end or at its start (a floor
 *     lower, by a safe drop at most, is dropped onto from its end: a stair
 *     down cannot be put from over it, no face to put it against is seen;
 *     and where nothing may be put beside that floor, one column short of
 *     it, a hop): the first of these shapes with nothing in its way, nowhere the team
 *     may not build, in no part of its structures nor in the room they are
 *     climbed through; WAY_MOST columns at most;
 *   - what rests on what first: a step up goes on the voxel under it, as a
 *     stair's on its riser.
 * It is the team's blueprint "<place>.way", built as any (build_part), so
 * whoever is up there goes on with it when its builder falls. One at a
 * time to a place: another is laid only when nobody is at the last.
 * Once there is a way on foot (its walkway whole, or a team-mate's) it GOES
 * OVER: the men left behind were sent by their tree to three places with no
 * way from up there and were stranded again, the walkway beside them (babel,
 * a cliff in the tower area: one of eight crossed).
 * SUCCESS on the floor; RUNNING while it builds or goes; FAILURE no such
 * place, no block, no walkway can be laid, another is at the one there is
 * (its next step is one man's to put), or it stands on that floor
 * already: stranded there, no walkway to it is the way out. */
enum { WAY_FLOORS = BC_LAND_FLOORS, WAY_MOST = 96, WAY_PAIRS = 64 };
enum { WAY_WALKED = 3 };        /* bld.started: on its way over (build_part has 1 and 2) */
static const double WAY_AGAIN = 5.0;     /* none could be laid: not looked at again before */
static const double WAY_FAILED = 45.0;   /* the way on foot not walked, or the walkway laid not built: no other before */

typedef struct { bc_nav_node a, b; int cost; } way_pair;      /* cost: its blocks, columns and risers */

static int way_order(const void *p, const void *q)
{
	const way_pair *a = p, *b = q;

	if (a->cost != b->cost) return (a->cost > b->cost) - (a->cost < b->cost);
	if (a->a.x != b->a.x) return a->a.x - b->a.x;       /* (the same on every machine) */
	if (a->a.y != b->a.y) return a->a.y - b->a.y;
	return a->a.z - b->a.z;
}

/* the floors gone to on foot from the first n of out, nearest first, into
 * out (those first): how many; into away, if given, how many steps each is
 * from them; into slot (WAY_HASH), where each is in out (way_find); *there when the floor (hx, hy, hz) is one of them. A step up or down at a
 * time, a safe drop, a hop over one column; or, level_only, over the floors
 * level with it and side by side. None of them a voxel of `off`, if given. */
enum { WAY_HASH = 4 * WAY_FLOORS };

/* what the walkways are found with, the engine's (bc_ways_size; zeroed):
 * two floods and what is chosen from them, used within a call and by one
 * bot at a time (DECIDE), and way_lay's sides of a floor, its pairs and the
 * walkway laid; and of each blueprint, by its place among them,
 * when it is next looked at for something to join it to (a new one in a
 * place left waits out the last one's) */
typedef struct { bc_nav_node from, to; int cost, known; } join_pair;
enum { JOIN_PAIRS = 128 };
struct bc_ways {
	bc_nav_node floors[WAY_FLOORS], round[WAY_FLOORS];
	uint16_t away[WAY_FLOORS];
	int16_t slot[WAY_HASH], rslot[WAY_HASH];
	join_pair pair[JOIN_PAIRS];
	stair_top tops[STAIR_SIDES], rtops[STAIR_SIDES];
	way_pair lay[WAY_FLOORS];
	bc_bp_cell cells[2 * WAY_MOST];
	double join_at[BC_BLUEPRINTS_MAX];
};

size_t bc_ways_size(void)
{
	return sizeof(struct bc_ways);
}

/* where the floor (x, y, z) is in out by its table: the slot that holds it,
 * or the free one it goes in */
static uint32_t way_find(const int16_t *slot, const bc_nav_node *out, int x, int y, int z)
{
	uint32_t h = ((uint32_t)x * 73856093u ^ (uint32_t)y * 19349663u ^ (uint32_t)z * 83492791u) % WAY_HASH;

	while (slot[h] >= 0 && (out[slot[h]].x != x || out[slot[h]].y != y || out[slot[h]].z != z))
		h = (h + 1) % WAY_HASH;
	return h;
}

static int floors_from(const bc_map *m, int n, int hx, int hy, int hz, int level_only, const bc_blueprint *off,
                       bc_nav_node *out, uint16_t *away, int16_t *slot, int max, int *there)
{
	static const int S[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
	int head, k;

	*there = 0;
	for (k = 0; k < WAY_HASH; k++) slot[k] = -1;
	for (k = 0; k < n; k++) {
		slot[way_find(slot, out, out[k].x, out[k].y, out[k].z)] = (int16_t)k;
		if (away) away[k] = 0;
	}
	for (head = 0; head < n; head++) {
		bc_nav_node f = out[head];
		int s;

		*there |= f.x == hx && f.y == hy && f.z == hz;
		for (s = 0; s < 4; s++) {
			int far, open = 1;

			for (far = 1; far <= (level_only ? 1 : 2) && open; far++) {
				int x = f.x + S[s][0] * far, y = f.y + S[s][1] * far, z, lo = f.z - (far == 1 && !level_only);
				int hi = level_only ? f.z : f.z + BC_NAV_DZ_MAX;

				open = bc_map_in(x, y, f.z) && bc_air_at(m, x, y, f.z) && bc_air_at(m, x, y, f.z - 1) &&
				       bc_air_at(m, x, y, f.z - 2) && bc_air_at(m, x, y, f.z - 3);
				/* the first floor from a step up down to a safe drop */
				for (z = lo; z <= hi && !bc_floor_at(m, x, y, z); z++)
					if (z >= f.z && bc_map_in(x, y, z) && bc_map_solid(m, x, y, z)) z = hi;
				if (z <= hi && n < max) {
					uint32_t h;

					for (k = 0; off && k < off->n && (off->cells[k].x != x || off->cells[k].y != y || off->cells[k].z != z); k++) ;
					if (off && k < off->n)
						continue;
					h = way_find(slot, out, x, y, z);
					if (slot[h] < 0) {
						slot[h] = (int16_t)n;
						if (away) away[n] = (uint16_t)(away[head] + far);
						out[n].x = (int16_t)x; out[n].y = (int16_t)y; out[n].z = (int16_t)z;
						n++;
					}
				}
			}
		}
	}
	return n;
}

/* the same from one floor */
static int floors_walked(const bc_engine *e, bc_nav_node at, int hx, int hy, int hz, int level_only, const bc_blueprint *off,
                         bc_nav_node *out, int max, int *there)
{
	out[0] = at;
	return floors_from(e->map, 1, hx, hy, hz, level_only, off, out, NULL, e->ways->slot, max, there);
}

/* THE FLOORS ROUND ONE, THERE AND BACK (build_int.h): a step at a time, up
 * or down as much as a man climbs, so that whoever walks to one of them walks
 * back; no drop, no hop. Nearest first; the first of them is `at`. */
enum { BACK_FLOORS = 2048, BACK_CLIMB = 2 };

int bc_floors_back(const bc_engine *e, bc_nav_node at, const bc_nav_node **out)
{
	static const int S[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
	const bc_map *m = e->map;
	bc_nav_node *floors = e->ways->floors;
	int16_t *slot = e->ways->slot;
	int n = 1, head, k, s, z;

	for (k = 0; k < WAY_HASH; k++) slot[k] = -1;
	floors[0] = at;
	slot[way_find(slot, floors, at.x, at.y, at.z)] = 0;
	for (head = 0; head < n; head++) {
		const bc_nav_node f = floors[head];

		for (s = 0; s < 4; s++)
			for (z = f.z - BACK_CLIMB; z <= f.z + BACK_CLIMB && n < BACK_FLOORS; z++) {
				int x = f.x + S[s][0], y = f.y + S[s][1], low = z > f.z ? z : f.z, high = z > f.z ? f.z : z, room = 1;
				uint32_t h;

				if (!bc_floor_at(m, x, y, z))
					continue;
				/* over the lower one: the climber's head */
				for (k = high - 3; k < low - 3; k++)
					room &= z > f.z ? bc_air_at(m, x, y, k) : bc_air_at(m, f.x, f.y, k);
				h = way_find(slot, floors, x, y, z);
				if (!room || slot[h] >= 0)
					continue;
				slot[h] = (int16_t)n;
				floors[n].x = (int16_t)x; floors[n].y = (int16_t)y; floors[n].z = (int16_t)z;
				n++;
			}
	}
	*out = floors;
	return n;
}

/* on the LAND: more floors to walk to from where it stands (WAY_FLOORS)
 * than any height or room has. In the air: from the floor under it. With
 * no floor of its own (no room to stand, a notch) it is not. */
int bc_on_the_land(const bc_bot *b)
{
	const bc_engine *e = b->e;
	bc_nav_node at;
	bc_body body;
	int there;

	bc_body_of(bc_me(b), &body);
	if (!bc_nav_node_of_body(e->map, &body, &at))
		return 0;
	return floors_walked(e, at, -1, -1, -1, 0, NULL, e->ways->floors, WAY_FLOORS, &there) == WAY_FLOORS;
}

/* a said floor of one of the team's structures, not built yet: put before
 * its turn, it is built as it is drawn */
static int floor_to_come(const bc_engine *e, int team, int x, int y, int z)
{
	int i, k;

	for (i = 0; i < BC_BLUEPRINTS_MAX; i++) {
		const bc_blueprint *bp = &e->blueprints->bp[i];
		const char *at = strrchr(bp->name, '@');

		if (!bp->name[0] || !bp->floors || (at && atoi(at + 1) != team))
			continue;
		for (k = 0; k < bp->n; k++)
			if (bp->cells[k].floor && bp->cells[k].x == x && bp->cells[k].y == y && bp->cells[k].z == z)
				return 1;
	}
	return 0;
}

/* one voxel of a walkway: where the team may build, in none of its
 * structures (early: but a floor of one) nor over one */
static int way_cell(const bc_bot *b, bc_bp_cell *c, int *n, int x, int y, int z, int floor, int early)
{
	bc_engine *e = b->e;
	int team = bc_me(b)->team, k;
	const bc_nav_protect *parts = bc_parts_for(e, team);

	if (!bc_map_in(x, y, z) || z >= BC_MAP_GROUND_Z)
		return 0;
	for (k = 1; floor && k <= 3; k++)
		if (!bc_air_at(e->map, x, y, z - k) || (parts && bc_nav_protect_has(parts, x, y, z - k)))
			return 0;               /* (nor under what of them is still to come, or cut) */
	if (bc_map_solid(e->map, x, y, z))
		return 1;                       /* there already */
	if (bc_zoned(b, x, y, z, 0) || bc_in_climb_room(e, team, x, y, z) ||
	    (parts && bc_nav_protect_has(parts, x, y, z) && !(floor && early && floor_to_come(e, team, x, y, z))))
		return 0;
	bc_link_cell(&c[*n], x, y, z);
	c[(*n)++].floor = (uint8_t)floor;
	return 1;
}

/* the walkway from the floor a to the step `to` beside a floor at hz, in the
 * shape `how` (bit 0: along y first; bit 1: its rise at the start; bit 2:
 * over floors of the team's structures still to come too): its cells, or 0 */
static int way_laid(const bc_bot *b, bc_nav_node a, bc_nav_node to, int hz, int how, bc_bp_cell *out)
{
	int dx = abs(to.x - a.x), dy = abs(to.y - a.y), sx = to.x > a.x ? 1 : -1, sy = to.y > a.y ? 1 : -1;
	int early = how & 4, len = dx + dy, rise = to.z < a.z ? a.z - to.z : 0, n = 0, k, x = a.x, y = a.y, z = a.z;

	if (len == 0 || rise > len || hz - a.z > BC_NAV_DZ_MAX)
		return 0;
	for (k = 0; k < len; k++) {
		int px = x, py = y, n0 = n, up = how & 2 ? k < rise : k >= len - rise;

		if (how & 1 ? k < dy : k >= dx) y += sy;
		else x += sx;
		if (up && !way_cell(b, out, &n, x, y, z--, 0, early))
			return 0;                   /* its riser, level with the last */
		if (!way_cell(b, out, &n, x, y, z, 1, early)) {
			n = n0;
			/* nothing may be put beside it: hopped over */
			return k == len - 1 && !up && bc_floor_at(b->e->map, x + (x - px), y + (y - py), hz) ? n : 0;
		}
	}
	return n;
}

/* somebody of its team is at a part of bp */
static int way_worked(const bc_bot *b, const bc_blueprint *bp)
{
	const bc_engine *e = b->e;
	int i;

	for (i = 0; i < e->max_bots; i++) {
		const bc_bot *o = &e->bots[i];

		if (o->used && o != b && e->w.players[o->pid].team == e->w.players[b->pid].team && bc_held_part(o, bp) >= 0)
			return 1;
	}
	return 0;
}

/* a walkway for b, standing at `at`, to the floor (hx, hy, hz), posted as
 * `name`: 1; -1 when there is a way there on foot already; 0 none, or it
 * stands on that floor */
static int way_lay(bc_bot *b, bc_nav_node at, int hx, int hy, int hz, const char *name)
{
	bc_engine *e = b->e;
	const bl_player *me = bc_me(b);
	bc_nav_node *walked = e->ways->floors;
	stair_top *tops = e->ways->tops, *rtops = e->ways->rtops;
	way_pair *pair = e->ways->lay;
	bc_bp_cell *cells = e->ways->cells;
	int n, ntops = 0, nr = 0, npair = 0, there = 0, i, k, how, got = 0;
	char err[96];

	/* on that very floor (its walkway is no part of it) */
	if (at.z == hz) {
		floors_walked(e, at, hx, hy, hz, 1, bc_blueprint_get(e->blueprints, name), walked, WAY_FLOORS, &there);
		if (there)
			return 0;
	}
	n = floors_walked(e, at, hx, hy, hz, 0, NULL, walked, WAY_FLOORS, &there);
	if (there)
		return -1;
	if (n == WAY_FLOORS)
		return 0;               /* the land */
	/* the last one laid there is not this one's to keep clear of */
	bc_blueprint_set(e->blueprints, name, "", err, sizeof err);
	bc_floor_sides(e, me->team, hx, hy, hz, me->pos.x, me->pos.y, tops, &ntops, rtops, &nr);
	/* of each floor it can walk to, the side nearest it that is far enough
	 * for the rise */
	for (i = 0; i < n; i++) {
		way_pair p;

		p.a = walked[i];
		p.cost = 1 << 30;
		for (k = 0; k < ntops + nr; k++) {
			const stair_top *t = k < ntops ? &tops[k] : &rtops[k - ntops];
			int len = abs(t->x - p.a.x) + abs(t->y - p.a.y), rise = p.a.z > t->z ? p.a.z - t->z : 0;

			if (len >= 1 && len <= WAY_MOST && len >= rise && len + rise < p.cost) {
				p.cost = len + rise;
				p.b.x = t->x; p.b.y = t->y; p.b.z = t->z;
			}
		}
		if (p.cost < 1 << 30)
			pair[npair++] = p;
	}
	qsort(pair, (size_t)npair, sizeof *pair, way_order);
	for (i = 0; i < npair && i < WAY_PAIRS && got <= 0; i++)
		for (how = 0; how < 4 && got <= 0; how++) {
			/* its longer way first */
			int turn = how ^ (abs(pair[i].b.y - pair[i].a.y) > abs(pair[i].b.x - pair[i].a.x));

			if ((got = way_laid(b, pair[i].a, pair[i].b, hz, turn, cells)) > 0) {
				if (!bc_blueprint_put(e->blueprints, name, cells, got, err, sizeof err)) {
					bc_engine_log(e, 1, "bot #%d: %s: %s", b->pid, name, err);
					return 0;
				}
				bc_engine_log(e, 1, "bot #%d: %s: a walkway of %d from %d %d %d to %d %d %d", b->pid, name, got,
				              pair[i].a.x, pair[i].a.y, pair[i].a.z, pair[i].b.x, pair[i].b.y, pair[i].b.z);
			}
		}
	return got > 0;
}

bt_status bc_do_bridge_to(void *bot, const bt_args *a, float dt)
{
	bc_bot *b = bot;
	bc_engine *e = b->e;
	const char *place = a->count > 0 ? a->text[0] : "";
	char wname[BC_BLUEPRINT_NAME], full[BC_BLUEPRINT_NAME + 4];
	bc_blueprint *way;
	bc_nav_node at;
	bc_body body;
	bl_vec3 p;
	bt_args sub;
	int team = bc_me(b)->team, x, y, z, i, laid;

	if (!bc_place_of(b, place, &p) || !e->have_map || !e->blueprints || bc_me(b)->blocks == 0 || !bc_floor_under(e->map, p, &x, &y, &z))
		return BT_FAILURE;
	if (snprintf(wname, sizeof wname, "%s.way", place + (place[0] == '@')) >= (int)sizeof wname - 2)
		return BT_FAILURE;
	sub = *a;
	sub.text[0] = wname;
	if ((way = bc_blueprint_for(b, wname)) != NULL) {
		for (i = 0; i < way->n && bc_map_solid(e->map, way->cells[i].x, way->cells[i].y, way->cells[i].z); i++) ;
		if (i < way->n && b->bld.started != WAY_WALKED) {
			/* (its next step is where it goes, however many places it was
			 * found no way to before; a part it cannot get to is marked) */
			bc_move_unshut(b);
			if (bc_do_build_part(bot, &sub, dt) == BT_RUNNING) {
				bc_move_still_stranded(b);
				return BT_RUNNING;
			}
			if (way_worked(b, way))
				return BT_FAILURE;
		} else if (b->bld.started == 1 || b->bld.started == 2) {
			b->bld.way_at = 0.0;    /* it has just put the last of it: over it, now */
		}
	}
	if (b->bld.started == WAY_WALKED) {
		int st = bc_move_to(b, p, 3.0f);

		bc_fire_at_will(b);
		if (st != BC_MV_ARRIVED && st != BC_MV_FAILED) {
			bc_move_still_stranded(b);
			return BT_RUNNING;
		}
		b->bld.started = 0;
		if (st == BC_MV_ARRIVED)
			return BT_SUCCESS;
		b->bld.way_at = e->now + WAY_FAILED;
		return BT_FAILURE;
	}
	if (e->now < b->bld.way_at)
		return BT_FAILURE;
	bc_body_of(bc_me(b), &body);
	if (!bc_nav_node_of_body(e->map, &body, &at))
		return BT_RUNNING;      /* in the air: where it lands decides */
	if (team == 1 || team == 2)
		snprintf(full, sizeof full, "%s@%d", wname, team);
	else
		snprintf(full, sizeof full, "%s", wname);
	b->bld.started = 0;
	laid = way_lay(b, at, x, y, z, full);
	if (laid < 0) {
		b->bld.started = WAY_WALKED;
		bc_move_unshut(b);
		return BT_RUNNING;
	}
	b->bld.way_at = e->now + (laid ? WAY_FAILED : WAY_AGAIN);
	return laid ? bc_hold_block(b, BT_RUNNING) : BT_FAILURE;
}

/* --- join <blueprint> [reach] ----------------------------------------------
 *
 * STRUCTURES JOINED (the owner: "consolidating should bridge as well
 * existing stairs with bridges"). brace holds a structure up by a line of
 * blocks; this is a WALKWAY, held at both its ends and gone over: from a
 * floor built of the blueprint to a floor of something else -- its team's
 * other stair, a cliff's top, a bridge somebody laid. So a cut under it
 * drops nothing, and who is on the one crosses to the other. Which
 * two floors:
 *   - level with each other, within `reach` columns (a climb has a floor
 *     at every height: the one level with the cliff's top is the one);
 *   - a way across that is not there: on foot from the structure it is
 *     JOIN_ROUND times the walkway, and JOIN_MORE steps, or more (one
 *     flood from all its floors; where that ended nearer, one from the
 *     other side: a height none leaves on foot, the structure not on it) --
 *     the second row beside it, the ground at its foot, are joined
 *     already;
 *   - somewhere to go to: JOIN_PLACE floors at least there (not a tree's
 *     top, a column's);
 *   - of these the fewest blocks and, of the structure's floors, the
 *     fewest left over it, that still hang by their foot alone. No more
 *     blocks than the structure has up to there.
 * Laid as bridge_to's is (way_laid), but it may take a floor of the team's
 * own structures still to come (the band between two stairs), posted as
 * "<name>.join" (its team's if the structure is), built as any
 * (build_part), again where it was cut. One, and one of the team's at a
 * time (two stairs side by side each laid the same way to one cliff);
 * another, higher, once more of
 * the structure stands over it than under it. RUNNING while it is built;
 * FAILURE no such blueprint, no block, joined, nothing to join it to
 * (looked at again after JOIN_AGAIN). */
enum { JOIN_REACH = 32, JOIN_ROUND = 3, JOIN_MORE = 8, JOIN_PLACE = 16, JOIN_FLOODS = 4 };
static const double JOIN_AGAIN = 10.0;

/* the pair in its place among the JOIN_PAIRS best, the first of two alike
 * the first found */
static void join_put(join_pair *p, int *n, bc_nav_node from, bc_nav_node to, int cost, int known)
{
	int k;

	if (*n == JOIN_PAIRS && cost >= p[*n - 1].cost)
		return;
	for (k = *n < JOIN_PAIRS ? (*n)++ : *n - 1; k > 0 && p[k - 1].cost > cost; k--)
		p[k] = p[k - 1];
	p[k].from = from; p[k].to = to; p[k].cost = cost; p[k].known = known;
}

/* the walkway that joins bp, over the height `under` (a floor's z), into
 * cells: how many, 0 none */
static int join_lay(bc_bot *b, const bc_blueprint *bp, int reach, int under, bc_bp_cell *cells)
{
	bc_engine *e = b->e;
	const bc_map *m = e->map;
	bc_nav_node *f = e->ways->floors, *round = e->ways->round;
	uint16_t *away = e->ways->away;
	int16_t *slot = e->ways->slot, *rslot = e->ways->rslot;
	join_pair *pair = e->ways->pair;
	int nf = 0, n, npair = 0, nr = 0, floods = 0, apart = 0, i, k, x, y, there, got = 0, total[64] = { 0 }, floors[64] = { 0 };

	/* its floors built, and how much of it is at each height */
	for (i = 0; i < bp->n; i++) {
		const bc_bp_cell *c = &bp->cells[i];

		if (!bc_map_solid(m, c->x, c->y, c->z))
			continue;
		total[c->z]++;
		if ((c->floor || !bp->floors) && nf < WAY_FLOORS / 2 && bc_floor_at(m, c->x, c->y, c->z)) {
			f[nf].x = c->x; f[nf].y = c->y; f[nf++].z = c->z;
			floors[c->z]++;
		}
	}
	if (nf == 0)
		return 0;
	for (k = 1; k < 64; k++) floors[k] += floors[k - 1];            /* at z or over it */
	for (k = 62; k >= 0; k--) total[k] += total[k + 1];             /* at z or under it */
	n = floors_from(m, nf, -1, -1, -1, 0, NULL, f, away, slot, WAY_FLOORS, &there);
	for (i = 0; i < nf; i++) {
		bc_nav_node a = f[i];
		int over = a.z > 0 ? floors[a.z - 1] : 0;

		if (a.z >= under)
			continue;
		for (y = a.y - reach; y <= a.y + reach; y++) {
			int wide = reach - abs(y - a.y);

			for (x = a.x - wide; x <= a.x + wide; x++) {
				int len = abs(x - a.x) + abs(y - a.y) - 1, k0;
				bc_nav_node h;

				if (len < 1 || len > total[a.z] || !bc_map_in(x, y, a.z) || a.z >= BC_MAP_WATER_Z ||
				    !(bc_map_stand_mask(m, x, y) >> a.z & 1u) || (npair == JOIN_PAIRS && len + over >= pair[npair - 1].cost))
					continue;
				k0 = slot[way_find(slot, f, x, y, a.z)];
				if (k0 >= 0 && away[k0] < JOIN_ROUND * len + JOIN_MORE)
					continue;               /* joined already */
				h.x = (int16_t)x; h.y = (int16_t)y; h.z = a.z;
				join_put(pair, &npair, a, h, len + over, k0 >= 0 || n < WAY_FLOORS || away[n - 1] >= JOIN_ROUND * len + JOIN_MORE);
			}
		}
	}
	for (i = 0; i < npair && !got; i++) {
		bc_nav_node from = pair[i].from, to = pair[i].to;
		int how, side;

		/* the floors round the other side: how many, and, where it is not
		 * known, whether they are a place apart. One flood a place. */
		if (nr == 0 || rslot[way_find(rslot, round, to.x, to.y, to.z)] < 0) {
			if (floods++ == JOIN_FLOODS)
				break;
			round[0] = to;
			nr = floors_from(m, 1, from.x, from.y, from.z, 0, NULL, round, NULL, rslot, WAY_FLOORS, &there);
			apart = nr < WAY_FLOORS && !there;
		}
		if (nr < JOIN_PLACE || !(pair[i].known || apart))
			continue;
		for (side = 0; side < 2 && !got; side++) {
			bc_nav_node beside = to;

			/* the side of it toward the structure */
			if (side ? from.y == to.y : from.x == to.x)
				continue;
			if (side) beside.y = (int16_t)(to.y + (from.y > to.y ? 1 : -1));
			else beside.x = (int16_t)(to.x + (from.x > to.x ? 1 : -1));
			for (how = 0; how < 2 && !got; how++)
				got = way_laid(b, from, beside, to.z, how | 4, cells);
		}
	}
	return got;
}

/* another of the team's walkways is being built (or is cut): what it will
 * join is not known before it stands */
static int join_open(const bc_engine *e, int team, const bc_blueprint *but)
{
	int i, k;

	for (i = 0; i < BC_BLUEPRINTS_MAX; i++) {
		const bc_blueprint *bp = &e->blueprints->bp[i];
		const char *dot = strstr(bp->name, ".join"), *at = strrchr(bp->name, '@');

		if (!bp->name[0] || !dot || bp == but || (at && atoi(at + 1) != team))
			continue;
		for (k = 0; k < bp->n && bc_map_solid(e->map, bp->cells[k].x, bp->cells[k].y, bp->cells[k].z); k++) ;
		if (k < bp->n)
			return 1;
	}
	return 0;
}

bt_status bc_do_join(void *bot, const bt_args *a, float dt)
{
	bc_bot *b = bot;
	bc_engine *e = b->e;
	bc_blueprint *src, *way;
	bc_bp_cell cells[2 * WAY_MOST];
	char jname[BC_BLUEPRINT_NAME], full[BC_BLUEPRINT_NAME + 4], err[96];
	int team = bc_me(b)->team, reach = a->count > 1 && a->num[1] > 0.0f ? (int)(a->num[1] + 0.5f) : JOIN_REACH, i, n, under = 64;
	bt_args sub;
	double *again;

	if (a->count < 1 || !(src = bc_blueprint_for(b, a->text[0])) || !e->have_map || bc_me(b)->blocks == 0)
		return BT_FAILURE;
	again = &e->ways->join_at[src - e->blueprints->bp];
	if (snprintf(jname, sizeof jname, "%s.join", a->text[0]) >= (int)sizeof jname - 2)
		return BT_FAILURE;
	if (reach > WAY_MOST)
		reach = WAY_MOST;
	if ((way = bc_blueprint_for(b, jname)) != NULL) {
		int over = 0, below = 0, top = 64;

		/* the one there is: on with it */
		for (i = 0; i < way->n && bc_map_solid(e->map, way->cells[i].x, way->cells[i].y, way->cells[i].z); i++) ;
		if (i < way->n) {
			sub = *a;
			sub.count = 1;
			sub.text[0] = jname;
			return bc_do_build_part(bot, &sub, dt);
		}
		for (i = 0; i < way->n; i++)
			if (way->cells[i].z < top) top = way->cells[i].z;
		for (i = 0; i < src->n; i++)
			if (bc_map_solid(e->map, src->cells[i].x, src->cells[i].y, src->cells[i].z)) {
				over += src->cells[i].z < top;
				below += src->cells[i].z >= top;
			}
		if (over <= below)
			return BT_FAILURE;      /* joined */
		under = top;
	}
	if (e->now < *again || join_open(e, team, way))
		return BT_FAILURE;
	*again = e->now + JOIN_AGAIN;
	if ((n = join_lay(b, src, reach, under, cells)) == 0)
		return BT_FAILURE;
	if (strchr(src->name, '@') && (team == 1 || team == 2))
		snprintf(full, sizeof full, "%s@%d", jname, team);
	else
		snprintf(full, sizeof full, "%s", jname);
	if (!bc_blueprint_put(e->blueprints, full, cells, n, err, sizeof err)) {
		bc_engine_log(e, 1, "bot #%d: %s: %s", b->pid, full, err);
		return BT_FAILURE;
	}
	bc_engine_log(e, 1, "bot #%d: %s: a walkway of %d from %d %d %d to %d %d %d", b->pid, full, n, cells[0].x, cells[0].y, cells[0].z,
	              cells[n - 1].x, cells[n - 1].y, cells[n - 1].z);
	return bc_hold_block(b, BT_RUNNING);
}
