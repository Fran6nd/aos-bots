/* skill_order.c -- What a leader orders built: a prefab, or a stair from
 * him to a spot (order_build, a build ping)
 * Copyright (C) 2026 Fran6nd. GPL-3.0-or-later; see LICENSE.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "build_int.h"

/* --- orders: a leader's prefab ---------------------------------------------
 *
 * A LEADER (skill_squad.c: every person, and the bots drawn) may order a
 * structure (a prefab, blueprint.h) built: its voxels set on the map at a
 * point, front turned toward him -- the bunker's door, the mirador's
 * first step on his side, its back to where he looks --, as the
 * blueprint "order<pid>", which his squad builds (`build_part leader`).
 * A new order of his replaces the last; built whole, it is forgotten. */

static void order_name(int leader, char *out, size_t n)
{
	snprintf(out, n, "order%d", leader);
}

/* A STAIR TO HERE (babel's "Build stairs here", a leader's ping on the
 * spot to reach: a platform's edge or underside, a pillar's top, a wall):
 * a stair FROM HIM TO IT, which his squad builds.
 *   - Its top step is CONNECTED to the spot -- the solid voxel the ping
 *     met --, face to face: beside it, at its level, the face he saw first
 *     (then the others, the nearest him first), where there is room to
 *     stand on it; where there is none (the spot inside a mass: a
 *     platform's underside, a hill's top), beside the edge of the floor
 *     over it, at that floor's level, the place nearest the spot. Built
 *     whole, the stair is joined to what he pinged: that is its end.
 *   - Only where nothing may be built at that level beside it (a zone:
 *     babel's platform, nobody builds on its layer or round it) is it a
 *     stair to REACH the floor: its top step a voxel under the floor's
 *     level beside its edge, the step up onto it. Built whole, a body
 *     walks from it onto the floor.
 *   - From the top step it comes down to him, one column and one voxel a
 *     step (each step meets the next face to face and is walked up): to a
 *     foot on the floor he stands on, the nearest him -- straight toward
 *     him where it can, turning where the floor he stands on or what is
 *     in the way asks for it (a narrow walkway: along it, or round over
 *     itself), never through where he stands (a step is never put
 *     through a body). With no way to his floor, to the floor nearest
 *     its level (stair_from).
 *   - Each step and the voxel under it (its riser), as babel's straight
 *     stair is laid (lib_stairs): the next step down meets the riser face
 *     to face. Bottom first: what rests on what. */
enum { STAIR_STEPS_MAX = 63 };      /* the map's height: a stair from its top to its bottom */

int bc_air_at(const bc_map *m, int x, int y, int z)
{
	return z < 0 || !bc_map_solid(m, x, y, z);
}

/* a floor: solid, with room over it to stand */
int bc_floor_at(const bc_map *m, int x, int y, int z)
{
	return bc_map_in(x, y, z) && bc_map_solid(m, x, y, z) && bc_air_at(m, x, y, z - 1) && bc_air_at(m, x, y, z - 2) &&
	       bc_air_at(m, x, y, z - 3);
}

static int top_order(const void *a, const void *b)
{
	const stair_top *p = a, *q = b;

	return (p->d > q->d) - (p->d < q->d);
}

/* THE WAY DOWN from a top step to where he stands: a search over the
 * stairs that can be laid from it, each step one column (side by side)
 * and one voxel down from the last, with room over it to stand and walk
 * (three of air), where his team may build, never in his way (the columns
 * round him, down at his height), and never under one of its own higher
 * steps closer than a body needs (a stair may turn, and come round over
 * itself, as a spiral does). Its FOOT is a step a body walks onto from a
 * floor beside it, level or one lower. The best foot is on the floor he
 * stands on, the nearest him -- a turn counting as eight columns further:
 * straight runs are the easiest built and walked --; with none there, the
 * one at the level nearest his. Breadth first from the top, a step a level: the way to
 * each step is the first found, its own direction kept first, then those
 * toward him -- straight runs, toward him, turning where it must. */
/* (the nearest eight tops are tried; STAIR_SPENT steps looked at in all,
 * over all of them: an order is taken within a round -- a few ms --, not
 * eight full searches of a wide floor: 15 ms on the demo's map, 7 now) */
enum { STAIR_R = 40, STAIR_W = 2 * STAIR_R + 1, STAIR_NODES = 1 << 17, STAIR_TOPS = 8, STAIR_SPENT = 1 << 16 };
enum { STAIR_TURN = 8 };            /* a turn is worth a foot eight columns further from him */

typedef struct { int16_t x, y; int8_t k, dir, turns, pad_; int32_t parent; } stair_node;

/* a prefab's voxels at most (a model's whole volume), over a stair's */
enum { ORDER_CELLS = BC_KV6_SIDE_MAX * BC_KV6_SIDE_MAX * BC_KV6_SIDE_MAX, STAIR_CELLS = 2 * STAIR_STEPS_MAX };

/* what an order is laid out with, the engine's (bc_stairs_size): used
 * within a call, one order at a time (a ping's event, or DECIDE) */
struct bc_stairs {
	/* stair_from: the steps looked at, and which places were */
	stair_node node[STAIR_NODES];
	uint8_t seen[STAIR_W * STAIR_W * STAIR_STEPS_MAX];
	bc_bp_cell run[STAIR_CELLS];
	/* bc_floor_sides: the floor walked over */
	stair_top floor[SIDES_W * SIDES_W];
	uint8_t walked[SIDES_W * SIDES_W];
	/* stair_to: the top steps to try */
	stair_top tops[STAIR_SIDES], rtops[STAIR_SIDES];
	/* bc_order_build: the order's voxels. (Far more than most models have:
	 * the pages none has written to cost nothing) */
	bc_bp_cell cells[ORDER_CELLS];
};

size_t bc_stairs_size(void)
{
	return sizeof(struct bc_stairs);
}

/* step k of the way ending at node i (going back up its parents) is not
 * in column (x, y) within four voxels over z: a body there would knock its
 * head on it */
static int stair_clear(const stair_node *nd, int i, int sz, int x, int y, int z)
{
	for (; i >= 0; i = nd[i].parent)
		if (nd[i].x == x && nd[i].y == y && z - (sz + nd[i].k) <= 4)
			return 0;
	return 1;
}

/* how good a foot step (x, y, z) is: lower is better, -1 none */
static int stair_foot(const bc_map *m, int x, int y, int z, float ax, float ay, int az)
{
	static const int S[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
	int s, best = -1;

	for (s = 0; s < 4; s++) {
		int nx = x + S[s][0], ny = y + S[s][1], lv;

		for (lv = z; lv <= z + 1; lv++)
			if (bc_floor_at(m, nx, ny, lv)) {
				float dx = (float)nx + 0.5f - ax, dy = (float)ny + 0.5f - ay;
				int sc = (lv == az ? 0 : 4096 + 64 * abs(lv - az)) + (int)fminf(sqrtf(dx * dx + dy * dy), 63.0f);

				if (best < 0 || sc < best) best = sc;
			}
	}
	return best;
}

/* the best stair down from one of the n top steps, in their order (a
 * later top only if an earlier gives no foot on his floor), toward him at
 * (ax, ay) on the floor az: its cells, bottom first, into out; how many
 * (0: none) */
static int stair_from(const bc_engine *e, int team, const stair_top *tops, int n, float ax, float ay, int az,
                      bc_bp_cell *out, int max)
{
	static const int S[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
	const bc_map *m = e->map;
	stair_node *nd = e->stairs->node;
	uint8_t *seen = e->stairs->seen;
	bc_bp_cell *run = e->stairs->run;
	int t, got = 0, best = -1, hx = (int)floorf(ax), hy = (int)floorf(ay), spent = 0;

	for (t = 0; t < n && t < STAIR_TOPS && spent < STAIR_SPENT && !(got > 0 && best < 4096); t++) {
		int sx = tops[t].x, sy = tops[t].y, sz = tops[t].z, head = 0, nn = 1, foot = -1, fsc = -1;

		memset(seen, 0, sizeof e->stairs->seen);
		nd[0].x = (int16_t)sx; nd[0].y = (int16_t)sy; nd[0].k = 0; nd[0].dir = -1; nd[0].turns = 0; nd[0].parent = -1;
		seen[STAIR_R * STAIR_W + STAIR_R] = 1;
		while (head < nn) {
			int i = head++, x = nd[i].x, y = nd[i].y, z = sz + nd[i].k, sc, o, order[4], no = 0;

			/* a foot here? */
			sc = stair_foot(m, x, y, z, ax, ay, az);
			if (sc >= 0) {
				sc += STAIR_TURN * nd[i].turns;
				if (fsc < 0 || sc < fsc) {
					fsc = sc;
					foot = i;
				}
			}
			/* on down: its riser, then a step beside it a voxel lower */
			if (nd[i].k + 1 >= STAIR_STEPS_MAX || 2 * (nd[i].k + 2) > max || z + 1 >= BC_MAP_GROUND_Z ||
			    bc_map_solid(m, x, y, z + 1) || bc_zoned_for(e, team, x, y, z + 1, 0) ||
			    (abs(x - hx) <= 1 && abs(y - hy) <= 1 && z + 1 >= az - 4))
				continue;
			if (nd[i].dir >= 0) order[no++] = nd[i].dir;
			for (o = 0; o < 4; o++) {
				int j;

				if (o == nd[i].dir) continue;
				/* toward him first */
				for (j = no; j > (nd[i].dir >= 0) &&
				     (float)S[o][0] * (ax - (float)x) + (float)S[o][1] * (ay - (float)y) >
				     (float)S[order[j - 1]][0] * (ax - (float)x) + (float)S[order[j - 1]][1] * (ay - (float)y); j--)
					order[j] = order[j - 1];
				order[j] = o;
				no++;
			}
			for (o = 0; o < no && nn < STAIR_NODES && spent + nn < STAIR_SPENT; o++) {
				int d = order[o], nx = x + S[d][0], ny = y + S[d][1], nz = z + 1, k = nd[i].k + 1;
				int wx = nx - sx + STAIR_R, wy = ny - sy + STAIR_R;
				uint8_t *v;

				if (wx < 0 || wy < 0 || wx >= STAIR_W || wy >= STAIR_W)
					continue;
				v = &seen[((size_t)k * STAIR_W + (size_t)wy) * STAIR_W + (size_t)wx];
				if (*v || !bc_map_in(nx, ny, nz) || !bc_air_at(m, nx, ny, nz) || !bc_air_at(m, nx, ny, nz - 1) ||
				    !bc_air_at(m, nx, ny, nz - 2) || !bc_air_at(m, nx, ny, nz - 3) || bc_zoned_for(e, team, nx, ny, nz, 0) ||
				    (abs(nx - hx) <= 1 && abs(ny - hy) <= 1 && nz >= az - 4) || !stair_clear(nd, i, sz, nx, ny, nz))
					continue;
				*v = 1;
				nd[nn].x = (int16_t)nx; nd[nn].y = (int16_t)ny; nd[nn].k = (int8_t)k; nd[nn].dir = (int8_t)d;
				nd[nn].turns = (int8_t)(nd[i].turns + (nd[i].dir >= 0 && nd[i].dir != d));
				nd[nn].parent = i;
				nn++;
			}
		}
		spent += nn;
		if (foot >= 0 && (best < 0 || fsc < best)) {
			int i, c = 0;

			best = fsc;
			/* top first: each step, then its riser -- but the foot's only
			 * where nothing is under it */
			for (i = foot; i >= 0; i = nd[i].parent)
				c += 1 + (i != foot || !bc_map_solid(m, nd[i].x, nd[i].y, sz + nd[i].k + 1));
			got = c;
			for (i = foot; i >= 0; i = nd[i].parent) {
				int z = sz + nd[i].k;

				if (i != foot || !bc_map_solid(m, nd[i].x, nd[i].y, z + 1)) {
					memset(&run[--c], 0, sizeof run[c]);
					run[c].x = nd[i].x; run[c].y = nd[i].y; run[c].z = (int16_t)(z + 1);
				}
				memset(&run[--c], 0, sizeof run[c]);
				run[c].x = nd[i].x; run[c].y = nd[i].y; run[c].z = (int16_t)z;
			}
		}
	}
	/* bottom first: the last laid out is the lowest; a step's riser before it */
	for (t = 0; t < got; t++)
		out[t] = run[got - 1 - t];
	return got;
}

/* a top step at (x, y, z): air, with room over it to stand, where his
 * team may build */
static int top_room(const bc_engine *e, int team, int x, int y, int z)
{
	const bc_map *m = e->map;

	return bc_map_in(x, y, z) && z < BC_MAP_GROUND_Z && bc_air_at(m, x, y, z) && bc_air_at(m, x, y, z - 1) &&
	       bc_air_at(m, x, y, z - 2) && bc_air_at(m, x, y, z - 3) && !bc_zoned_for(e, team, x, y, z, 0);
}

static void top_add(stair_top *t, int *n, int x, int y, int z, int d, float ax, float ay)
{
	float dx = (float)x + 0.5f - ax, dy = (float)y + 0.5f - ay;

	t[*n].x = (int16_t)x; t[*n].y = (int16_t)y; t[*n].z = (int16_t)z;
	t[*n].d = d * 1024 + (int)fminf(sqrtf(dx * dx + dy * dy), 1023.0f);
	(*n)++;
}

/* THE SIDES OF A FLOOR: the floor at (hx, hy, tz) walked over from there
 * (side by side, the same level, STAIR_REACH far at most); beside each of
 * its places, open air: a step there, at the floor's level, into tops --
 * or, where the team may not build that (a zone on its layer), one a voxel
 * under it, the step up onto it, into rtops. Each with how far from the
 * first place its floor voxel is, then how far from (ax, ay) (top_add);
 * STAIR_SIDES of each at most. */
void bc_floor_sides(const bc_engine *e, int team, int hx, int hy, int tz, float ax, float ay,
                    stair_top *tops, int *ntops, stair_top *rtops, int *nr)
{
	static const int S[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
	const bc_map *m = e->map;
	uint8_t *seen = e->stairs->walked;
	stair_top *q = e->stairs->floor;
	int head = 0, nq = 0, s;

	memset(seen, 0, sizeof e->stairs->walked);
	q[nq].x = (int16_t)hx; q[nq].y = (int16_t)hy; q[nq].z = (int16_t)tz; q[nq].d = 0; nq++;
	seen[STAIR_REACH * SIDES_W + STAIR_REACH] = 1;
	while (head < nq) {
		stair_top f = q[head++];

		for (s = 0; s < 4; s++) {
			int nx = f.x + S[s][0], ny = f.y + S[s][1], wx = nx - hx + STAIR_REACH, wy = ny - hy + STAIR_REACH;

			if (wx < 0 || wy < 0 || wx >= SIDES_W || wy >= SIDES_W || !bc_map_in(nx, ny, tz))
				continue;
			if (bc_floor_at(m, nx, ny, tz)) {
				if (!seen[wy * SIDES_W + wx]) {
					seen[wy * SIDES_W + wx] = 1;
					q[nq].x = (int16_t)nx; q[nq].y = (int16_t)ny; q[nq].z = (int16_t)tz; q[nq].d = f.d + 1;
					nq++;
				}
			} else if (top_room(e, team, nx, ny, tz)) {
				top_add(tops, ntops, nx, ny, tz, f.d, ax, ay);
			} else if (bc_air_at(m, nx, ny, tz) && top_room(e, team, nx, ny, tz + 1)) {
				top_add(rtops, nr, nx, ny, tz + 1, f.d, ax, ay);
			}
		}
	}
}

/* The stair from him -- at (ax, ay), on the floor az -- to the spot (hx,
 * hy, hz), whose side (fx, fy) (a unit step from it) is the one toward
 * him: its cells, bottom first, into out; how many (0: none can be laid).
 * Its top step, the first of these a way down to him is found from
 * (stair_from):
 *   1. CONNECTED TO THE SPOT: beside it, at its level -- the face he saw
 *      first, then the others, the nearest him first;
 *   2. CONNECTED TO THE FLOOR OVER IT (the spot is inside a mass: a
 *      platform's underside, a hill's top): beside that floor's edge, at
 *      its level -- the place on the floor nearest the spot first; as
 *      near, the one nearest him;
 *   3. only where neither may be built (a zone round the floor's level:
 *      babel's platform), TO REACH IT: a voxel under the floor's level
 *      beside its edge, the step up onto it.
 * *joined: the voxel the top step meets face to face (1, 2), or the
 * floor's edge it is a step under (3); *reach: 1 for 3. At most max cells,
 * STAIR_CELLS or fewer. */
static int stair_to(const bc_engine *e, int team, int hx, int hy, int hz, int fx, int fy, float ax, float ay, int az,
                    bc_bp_cell *out, int max, int *reach, bc_nav_node *joined)
{
	static const int S[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
	const bc_map *m = e->map;
	stair_top *tops = e->stairs->tops, *rtops = e->stairs->rtops;
	int ntops = 0, nr = 0, n = 0, s, tz = hz;

	*reach = 0;
	joined->x = (int16_t)hx; joined->y = (int16_t)hy; joined->z = (int16_t)hz;
	/* 1. beside the spot */
	for (s = 0; s < 4; s++)
		if (top_room(e, team, hx + S[s][0], hy + S[s][1], hz))
			top_add(tops, &ntops, hx + S[s][0], hy + S[s][1], hz, S[s][0] == fx && S[s][1] == fy ? 0 : 1, ax, ay);
	qsort(tops, (size_t)ntops, sizeof *tops, top_order);
	if ((n = stair_from(e, team, tops, ntops, ax, ay, az, out, max)) > 0)
		return n;
	/* the floor over the spot: beside each of its places, open air: a top
	 * step there (2), else one a voxel under it (3) */
	ntops = 0;
	while (tz > 0 && bc_map_solid(m, hx, hy, tz - 1))
		tz--;
	bc_floor_sides(e, team, hx, hy, tz, ax, ay, tops, &ntops, rtops, &nr);
	qsort(tops, (size_t)ntops, sizeof *tops, top_order);
	qsort(rtops, (size_t)nr, sizeof *rtops, top_order);
	if ((n = stair_from(e, team, tops, ntops, ax, ay, az, out, max)) <= 0) {
		n = stair_from(e, team, rtops, nr, ax, ay, az, out, max);
		*reach = n > 0;
	}
	if (n > 0) {
		/* the floor voxel the top step (the last cell) is beside */
		const bc_bp_cell *t = &out[n - 1];

		for (s = 0; s < 4; s++)
			if (bc_floor_at(m, t->x + S[s][0], t->y + S[s][1], tz) || bc_map_solid(m, t->x + S[s][0], t->y + S[s][1], tz)) {
				joined->x = (int16_t)(t->x + S[s][0]); joined->y = (int16_t)(t->y + S[s][1]); joined->z = (int16_t)tz;
				break;
			}
	}
	return n;
}

/* the way from the leader to the spot, flat (the side he is on is the
 * other end of it); where he stands on it, the way he looks */
static bl_vec3 toward(bl_vec3 from, bl_vec3 to, bl_vec3 ori)
{
	bl_vec3 d = to;

	d.x -= from.x; d.y -= from.y; d.z = 0.0f;
	return d.x * d.x + d.y * d.y > 1.0f ? d : ori;
}

/* the solid voxel a ping touches. A ping is where the pinger's aim met
 * the map: on a face of it (or an edge, a corner), so the point's voxel
 * may be the air before the face. Of the voxels the point touches, the
 * solid one farthest from his eye: the face he saw is its near side. */
static int touched(const bc_map *m, bl_vec3 at, bl_vec3 eye, int *ox, int *oy, int *oz)
{
	const float EDGE = 0.01f;
	float c[3] = { at.x, at.y, at.z }, e3[3] = { eye.x, eye.y, eye.z }, best = -1.0f;
	int cand[3][2], nc[3], i, j, k, a;

	*ox = *oy = *oz = -1;
	for (a = 0; a < 3; a++) {
		float f = floorf(c[a]);

		cand[a][0] = (int)f;
		nc[a] = 1;
		if (c[a] - f < EDGE) cand[a][nc[a]++] = (int)f - 1;
		else if (f + 1.0f - c[a] < EDGE) cand[a][nc[a]++] = (int)f + 1;
	}
	for (i = 0; i < nc[0]; i++)
		for (j = 0; j < nc[1]; j++)
			for (k = 0; k < nc[2]; k++) {
				int x = cand[0][i], y = cand[1][j], z = cand[2][k];
				float d = 0.0f;
				int v[3] = { x, y, z };

				if (!bc_map_in(x, y, z) || !bc_map_solid(m, x, y, z))
					continue;
				for (a = 0; a < 3; a++)
					d += ((float)v[a] + 0.5f - e3[a]) * ((float)v[a] + 0.5f - e3[a]);
				if (d > best) { best = d; *ox = x; *oy = y; *oz = z; }
			}
	return best >= 0.0f;
}

/* the face of the solid voxel (x, y, z) a ping at `at` lies on, as the
 * way from the pinger into it: a unit step along x or y. Of the side
 * faces the point is on, one with air before it, toward his eye; on none
 * (a top, an underside, a corner inside a mass), the way from him to the
 * point. */
static bl_vec3 face_into(const bc_map *m, bl_vec3 at, bl_vec3 eye, bl_vec3 ori, int x, int y, int z)
{
	const float EDGE = 0.01f;
	float c[2] = { at.x, at.y }, e2[2] = { eye.x, eye.y }, bd = 0.0f;
	int v[2] = { x, y }, a;
	bl_vec3 r = toward(eye, at, ori);

	for (a = 0; a < 2; a++) {
		int side = fabsf(c[a] - (float)v[a]) < EDGE ? -1 : fabsf(c[a] - (float)(v[a] + 1)) < EDGE ? 1 : 0;
		float lean = (e2[a] - ((float)v[a] + 0.5f)) * (float)side;

		if (!side || lean <= bd ||
		    bc_map_solid(m, x + (a == 0 ? side : 0), y + (a == 1 ? side : 0), z))
			continue;
		bd = lean;
		r.x = a == 0 ? (float)-side : 0.0f;
		r.y = a == 1 ? (float)-side : 0.0f;
		r.z = 0.0f;
	}
	return r;
}

/* the floor under a point: its column's first solid voxel at or below it */
int bc_floor_under(const bc_map *m, bl_vec3 p, int *x, int *y, int *z)
{
	*x = (int)floorf(p.x); *y = (int)floorf(p.y); *z = 64;
	if (!bc_map_in(*x, *y, 0))
		return 0;
	*z = bc_map_floor_at_or_below(m, *x, *y, p.z < 0.0f ? 0 : (int)floorf(p.z));
	return *z < 64;
}

int bc_order_build(bc_engine *e, int leader, const char *structure, int x, int y, int z, bl_vec3 look)
{
	bc_bp_cell *cells = e->stairs->cells;
	const bc_kv6 *m = e->structures ? bc_structure_get(e->structures, structure) : NULL;
	const bl_player *p = &e->w.players[leader];
	char name[32], err[96];
	int stairs = !strcmp(structure, "stairs"), quarter, n, k, kept, reach = 0;
	bc_nav_node joined = { 0, 0, 0 };

	if ((!m && !stairs) || !e->have_map || !e->blueprints || !bc_is_leader(e, leader) || !bc_map_in(x, y, z))
		return 0;
	if (stairs) {
		/* the floor he stands on: below the spot, or nothing to climb */
		int feet = bc_map_floor_at_or_below(e->map, (int)floorf(p->pos.x), (int)floorf(p->pos.y),
		                                    (int)floorf(p->pos.z) < 0 ? 0 : (int)floorf(p->pos.z));
		/* the spot's side toward him (look: the way from him to it) */
		int fx = fabsf(look.x) >= fabsf(look.y) ? (look.x > 0.0f ? -1 : 1) : 0;
		int fy = fabsf(look.x) >= fabsf(look.y) ? 0 : (look.y > 0.0f ? -1 : 1);

		if (feet <= z) {
			bc_engine_log(e, 1, "order of #%d: stairs to %d %d %d: nothing to climb, he stands as high", leader, x, y, z);
			return 0;
		}
		n = stair_to(e, p->team, x, y, z, fx, fy, p->pos.x, p->pos.y, feet, cells, STAIR_CELLS, &reach, &joined);
	} else {
		/* his side: the quarter nearest the way back to him (against his look) */
		quarter = fabsf(look.x) > fabsf(look.y) ? (look.x > 0.0f ? 1 : 3) : (look.y > 0.0f ? 2 : 0);
		n = bc_structure_cells(m, x, y, z, quarter, cells, ORDER_CELLS);
	}
	/* what the server would refuse him is no part of it: where his team
	 * may not build (the zones a script set: the filter's), and what is
	 * solid already (the ground under an uneven footprint) */
	for (k = 0, kept = 0; k < n; k++)
		if (!bc_zoned_for(e, p->team, cells[k].x, cells[k].y, cells[k].z, 0) && !bc_map_solid(e->map, cells[k].x, cells[k].y, cells[k].z))
			cells[kept++] = cells[k];
	n = kept;
	order_name(leader, name, sizeof name);
	if (n <= 0 || !bc_blueprint_put(e->blueprints, name, cells, n, err, sizeof err)) {
		bc_engine_log(e, 1, "order of #%d: %s to %d %d %d: %s", leader, structure, x, y, z,
		              n > 0 ? err : stairs ? "no room for a stair up to it from his side" : "none of it may be built there");
		return 0;
	}
	if (stairs)
		bc_engine_log(e, 1, "order of #%d: stairs to %d %d %d, %s %d %d %d, top %d %d %d, foot %d %d %d, %d voxels", leader,
		              x, y, z, reach ? "reaching the floor at" : "connected to", joined.x, joined.y, joined.z,
		              cells[n - 1].x, cells[n - 1].y, cells[n - 1].z, cells[0].x, cells[0].y, cells[0].z, n);
	else
		bc_engine_log(e, 1, "order of #%d: %s at %d %d %d, %d voxels", leader, structure, x, y, z, n);
	return 1;
}

int bc_order_from_ping(bc_engine *e, int by, const char *reason, bl_vec3 at)
{
	char word[BC_BLUEPRINT_NAME];
	size_t i;

	/* "Build <structure> [here]", as the pie's build wedges say it */
	if (strncmp(reason, "Build ", 6) && strncmp(reason, "build ", 6))
		return 0;
	for (i = 0; reason[6 + i] && reason[6 + i] != ' ' && i + 1 < sizeof word; i++)
		word[i] = (char)(reason[6 + i] >= 'A' && reason[6 + i] <= 'Z' ? reason[6 + i] - 'A' + 'a' : reason[6 + i]);
	word[i] = 0;
	if (strcmp(word, "stairs") && (!e->structures || !bc_structure_get(e->structures, word)))
		return 0;           /* "Build here" (babel's): a place, as any ping */
	if (by < 0 || by >= BL_MAX_PLAYERS || !bc_is_leader(e, by)) {
		bc_engine_log(e, 0, "build ping of #%d (%s) ignored: not a leader", by, word);
		return 1;           /* a build call, not a place to go: nobody answers it */
	}
	{
		const bl_player *p = &e->w.players[by];
		int x, y, z;

		/* a stair leads onto the voxel his aim met; a structure stands on
		 * the floor under the spot */
		if (!strcmp(word, "stairs") ? !touched(e->map, at, p->pos, &x, &y, &z) : !bc_floor_under(e->map, at, &x, &y, &z)) {
			bc_engine_log(e, 1, "order of #%d: %s at %.2f %.2f %.2f: nothing solid there", by, word, at.x, at.y, at.z);
			return 1;
		}
		/* a stair's top step goes before the face he pinged */
		bc_order_build(e, by, word, x, y, z,
		               !strcmp(word, "stairs") ? face_into(e->map, at, p->pos, p->ori, x, y, z) : toward(p->pos, at, p->ori));
	}
	return 1;
}

/* --- order_build <structure> [place] ------------------------------------- */

bt_status bc_do_order_build(void *bot, const bt_args *a, float dt)
{
	bc_bot *b = bot;
	bl_vec3 p;
	int x, y, z;

	(void)dt;
	if (a->count < 1 || !bc_place_of(b, a->count > 1 ? a->text[1] : "self", &p))
		return BT_FAILURE;
	/* a place is where an eye would be: the floor under it */
	if (!bc_floor_under(b->e->map, p, &x, &y, &z))
		return BT_FAILURE;
	return bc_order_build(b->e, b->pid, a->text[0], x, y, z, toward(bc_me(b)->pos, p, bc_me(b)->ori)) ? BT_SUCCESS : BT_FAILURE;
}
