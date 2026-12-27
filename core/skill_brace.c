/* skill_brace.c -- A structure held by a line of blocks (brace)
 * Copyright (C) 2026 Fran6nd. GPL-3.0-or-later; see LICENSE.
 */
#include <stdio.h>
#include <string.h>

#include "build_int.h"

/* --- brace <blueprint> -------------------------------------------------------
 *
 * LINKS (the owner: "tie a stair to the ground, to a pillar, or to another
 * stair ... so a single cut cannot drop it"). Of the blueprint's voxels
 * built, the one whose cut would drop the most (bc_cull_would_drop: the
 * server's own flood); the mass that would drop (link_mass); in it, the
 * voxel halfway along its longest stretch from the cut -- held there, the
 * worst cut left drops half; from beside that voxel, face to face, the
 * shortest line of air to something solid that does not fall with it:
 * down, a column to the ground or a pillar; or level, across to the side
 * of another stair, a pillar, a wall. None of its blocks a part of the
 * team's structures, in the room one of them is climbed through
 * (bc_in_climb_room: a column stood on a step, a line across over one --
 * live3, links a block high on a stair's lower steps, braced while it went
 * up: nobody climbed it to build on), or where it may not build: a LINK, one block line between two anchors.
 * Posted
 * as the blueprint "<name>.link" (its team's if the structure is) and
 * built as any (build_part: the line from the bottom, from a stand that
 * sees where it starts). Worth it while that cut drops more than the
 * link costs in blocks. RUNNING while one is built; FAILURE no such
 * blueprint, nothing worth a link, no line for one. */

enum { LINK_MASS_MAX = 4096 };      /* a structure's mass looked at: more is "held" */

/* what the mass is flooded into, the engine's (bc_brace_size): used within
 * a call, by one bot at a time (DECIDE) */
struct bc_brace {
	bc_nav_node mass[LINK_MASS_MAX];
	uint16_t depth[LINK_MASS_MAX];
};

size_t bc_brace_size(void)
{
	return sizeof(struct bc_brace);
}

/* the voxels that would fall if (cx, cy, cz) were dug -- the masses
 * round it, each flooded through faces on its own, that do not reach the
 * ground (one that does, or that is more than `limit`, is held) -- in
 * flood order from the cut (depth[k]: steps from it). How many. `limit`
 * is what the cull said the cut drops, all its masses together: a mass
 * flooded past it is one that holds, and is let go there (2026-12-02: a
 * stair standing on a hill flooded 4096 voxels of the hill, each looked
 * for among all before it, to learn it held: 30 to 100 ms, one think). */
static int link_mass(const bc_map *m, int cx, int cy, int cz, int limit, bc_nav_node *out, uint16_t *depth)
{
	static const int F[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
	int n = 0, s, f, k;

	for (s = 0; s < 6; s++) {
		int sx = cx + F[s][0], sy = cy + F[s][1], sz = cz + F[s][2], n0 = n, head = n, held = 0, seen = 0;

		if (!bc_map_in(sx, sy, sz) || !bc_map_solid(m, sx, sy, sz))
			continue;
		for (k = 0; k < n && !seen; k++)
			seen = out[k].x == sx && out[k].y == sy && out[k].z == sz;
		if (seen)
			continue;               /* in a mass already found */
		out[n].x = (int16_t)sx; out[n].y = (int16_t)sy; out[n].z = (int16_t)sz;
		depth[n++] = 1;
		while (head < n && !held) {
			bc_nav_node v = out[head];

			if (v.z >= BC_MAP_GROUND_Z) {
				held = 1;           /* it reaches the ground */
				break;
			}
			for (f = 0; f < 6 && !held; f++) {
				int x = v.x + F[f][0], y = v.y + F[f][1], z = v.z + F[f][2];

				if ((x == cx && y == cy && z == cz) || !bc_map_in(x, y, z) || !bc_map_solid(m, x, y, z))
					continue;
				for (k = n0, seen = 0; k < n && !seen; k++)
					seen = out[k].x == x && out[k].y == y && out[k].z == z;
				if (seen)
					continue;
				if (n - n0 >= limit || n == LINK_MASS_MAX) {
					held = 1;       /* more than falls: it holds */
					break;
				}
				out[n].x = (int16_t)x; out[n].y = (int16_t)y; out[n].z = (int16_t)z;
				depth[n++] = (uint16_t)(depth[head] + 1);
			}
			head++;
		}
		if (held)
			n = n0;
	}
	return n;
}

static int in_mass(const bc_nav_node *mass, int n, int x, int y, int z)
{
	int k;

	for (k = 0; k < n; k++)
		if (mass[k].x == x && mass[k].y == y && mass[k].z == z)
			return 1;
	return 0;
}

/* the line of a link, len blocks from (x, y, z) one step (dx, dy, dz) at a
 * time: none a part of the team's structures, in the room one of them is
 * climbed through, or where it may not build */
static int link_free(bc_bot *b, int team, int x, int y, int z, int dx, int dy, int dz, int len)
{
	const bc_nav_protect *parts = bc_parts_for(b->e, team);
	int k;

	for (k = 0; k < len; k++, x += dx, y += dy, z += dz)
		if ((parts && bc_nav_protect_has(parts, x, y, z)) || bc_in_climb_room(b->e, team, x, y, z) || bc_zoned(b, x, y, z, 0))
			return 0;
	return 1;
}

void bc_link_cell(bc_bp_cell *c, int x, int y, int z)
{
	memset(c, 0, sizeof *c);
	c->x = (int16_t)x; c->y = (int16_t)y; c->z = (int16_t)z;
}

bt_status bc_do_brace(void *bot, const bt_args *a, float dt)
{
	static const int S[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
	bc_bot *b = bot;
	bc_engine *e = b->e;
	bc_blueprint *src, *link;
	char lname[BC_BLUEPRINT_NAME], full[BC_BLUEPRINT_NAME + 4], err[96];
	bc_nav_node *mass = e->brace->mass, cut, w;
	uint16_t *depth = e->brace->depth;
	bc_bp_cell cells[64];
	int i, k, worst = 0, n, deepest = 0, best_len = 64, team = bc_me(b)->team, ncells = 0;
	bt_args sub;

	(void)dt;
	memset(&cut, 0, sizeof cut);
	if (a->count < 1 || !(src = bc_blueprint_for(b, a->text[0])) || !e->have_map)
		return BT_FAILURE;
	if (snprintf(lname, sizeof lname, "%s.link", a->text[0]) >= (int)sizeof lname)
		return BT_FAILURE;
	/* the link being built: on with it */
	if ((link = bc_blueprint_for(b, lname)) != NULL) {
		for (i = 0; i < link->n && bc_map_solid(e->map, link->cells[i].x, link->cells[i].y, link->cells[i].z); i++) ;
		if (i < link->n) {
			sub = *a;
			sub.text[0] = lname;
			return bc_do_build_part(bot, &sub, dt);
		}
	}
	/* the worst cut */
	for (i = 0; i < src->n; i++) {
		const bc_bp_cell *c = &src->cells[i];

		if (!bc_map_solid(e->map, c->x, c->y, c->z))
			continue;
		n = bc_cull_would_drop(e->map, e->cull, c->x, c->y, c->z, -1, -1, -1);
		if (n > worst) {
			worst = n;
			cut.x = c->x; cut.y = c->y; cut.z = c->z;
		}
	}
	if (worst <= 1)
		return BT_FAILURE;
	n = link_mass(e->map, cut.x, cut.y, cut.z, worst, mass, depth);
	for (k = 0; k < n; k++)
		if (depth[k] > deepest) deepest = depth[k];
	/* halfway along the longest stretch: of the voxels at that depth, the
	 * one with the shortest line beside it */
	for (k = 0; k < n; k++) {
		int sd;

		if (depth[k] != (deepest + 1) / 2)
			continue;
		w = mass[k];
		for (sd = 0; sd < 4; sd++) {
			int px = w.x + S[sd][0], py = w.y + S[sd][1], g, z, len;

			if (!bc_map_in(px, py, w.z) || bc_map_solid(e->map, px, py, w.z))
				continue;
			/* down: to the floor under it, held (no part of what would
			 * fall), the column from the bottom -- what rests on what */
			g = bc_map_floor_at_or_below(e->map, px, py, w.z + 1);
			if (g < 64 && g - w.z < best_len && g - w.z <= bc_me(b)->blocks && !in_mass(mass, n, px, py, g) &&
			    link_free(b, team, px, py, w.z, 0, 0, 1, g - w.z)) {
				best_len = g - w.z;
				for (ncells = 0, z = g - 1; z >= w.z; z--)
					bc_link_cell(&cells[ncells++], px, py, z);
			}
			/* level: across to the first solid on that side, held, from
			 * the face of w out */
			for (len = 1; len < best_len && len <= bc_me(b)->blocks; len++) {
				int ax = w.x + S[sd][0] * (len + 1), ay = w.y + S[sd][1] * (len + 1);

				if (!bc_map_in(ax, ay, w.z))
					break;
				if (!bc_map_solid(e->map, ax, ay, w.z))
					continue;
				if (!in_mass(mass, n, ax, ay, w.z) && link_free(b, team, px, py, w.z, S[sd][0], S[sd][1], 0, len)) {
					best_len = len;
					for (ncells = 0, z = 0; z < len; z++)
						bc_link_cell(&cells[ncells++], px + S[sd][0] * z, py + S[sd][1] * z, w.z);
				}
				break;
			}
		}
	}
	if (!ncells || worst <= ncells)
		return BT_FAILURE;          /* no line for one, or not worth its blocks */
	if (strchr(src->name, '@') && (team == 1 || team == 2))
		snprintf(full, sizeof full, "%s@%d", lname, team);
	else
		snprintf(full, sizeof full, "%s", lname);
	if (!bc_blueprint_put(e->blueprints, full, cells, ncells, err, sizeof err)) {
		bc_engine_log(e, 1, "bot #%d: brace %s: %s", b->pid, src->name, err);
		return BT_FAILURE;
	}
	bc_engine_log(e, 0, "bot #%d: brace %s: a cut at %d %d %d drops %d: a link of %d up to %d %d %d", b->pid, src->name,
	              cut.x, cut.y, cut.z, worst, ncells, cells[ncells - 1].x, cells[ncells - 1].y, cells[ncells - 1].z);
	return bc_hold_block(b, BT_RUNNING);
}
