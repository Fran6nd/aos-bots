/* levels.h -- WHO IS ON A LEVEL OF ITS OWN: men cut off from their stair
 * Copyright (C) 2026 Fran6nd. GPL-3.0-or-later; see LICENSE.
 *
 * On a map of cliffs the men of a team stand on levels with no walk between
 * them. Once a second lv_look puts every living man of a team, off its
 * stairs and the platform, in one of these, by the truth's map:
 *   level    within a harmless drop (9) of the foot of its better stair
 *   over     higher than that, and a walk leads to the stair: steps and
 *            jumps up two at most, drops that do not hurt
 *   over, cut off     higher, and none does
 *   under    lower than that, a walk or none (`under, cut off`)
 * apart while no stair of the team is whole and while one is, with what the
 * men over and cut off ran (lv_ran; the table prints it). The walk is a flood
 * back from the stair's floors and its foot, made again every LV_EVERY s: it
 * neither digs nor builds, and says nothing of how far it is. */
#ifndef LEVELS_H
#define LEVELS_H
#include "babel_world.h"

enum { LV_XY = 512, LV_EVERY = 5, LV_DROP = 9, LV_CLIMB = 2, LV_LEVEL = 0, LV_OVER, LV_OVER_CUT, LV_UNDER, LV_UNDER_CUT, LV_STATES };
static const char *const LV_NAME[LV_STATES] = { "level with its foot", "over it", "over it, cut off", "under it", "under it, cut off" };
static double lv_s[2][LV_STATES], lv_all[2];        /* [a stair whole] */
static double lv_game[2][2];                /* a game's: [team][over; cut off, over or under], while a stair of theirs is whole */
static uint64_t lv_way[2][LV_XY * LV_XY];   /* the floors a walk to the team's stairs starts from */

static void lv_flood(const bs_sim *s, const bw_stairs *st, int team)
{
	static int32_t q[LV_XY * LV_XY * 4];
	static const int D[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
	uint64_t *way = lv_way[team - 1];
	int n = 0, i = 0, w, d;

	memset(way, 0, sizeof lv_way[0]);
#define LV_PUSH(X, Y, Z) do { \
		if (!(way[(Y) * LV_XY + (X)] >> (Z) & 1u) && n < (int)(sizeof q / sizeof q[0])) { \
			way[(Y) * LV_XY + (X)] |= (uint64_t)1 << (Z); q[n++] = ((Z) * LV_XY + (Y)) * LV_XY + (X); } } while (0)
	for (w = 0; w < 2; w++) {
		if (!st->n[team - 1][w]) continue;
		LV_PUSH(st->foot[team - 1][w][0], st->foot[team - 1][w][1], st->foot[team - 1][w][2]);
	}
	while (i < n) {
		int v = q[i++], x = v % LV_XY, y = v / LV_XY % LV_XY, z = v / (LV_XY * LV_XY);
		uint64_t here = bc_map_col(s->truth, x, y);

		for (d = 0; d < 4; d++) {
			int ax = x + D[d][0], ay = y + D[d][1];
			uint64_t from;

			if (!bc_map_in(ax, ay, 0)) continue;
			for (from = bc_map_stand_bits(bc_map_col(s->truth, ax, ay)); from; from &= from - 1) {
				/* from a floor at az over there onto this one */
				int az = bc_ctz64(from), fall = (z == 63 ? 64 : z) - (az == 63 ? 64 : az), top = (az < z ? az : z) - 3, c;

				if (fall > LV_DROP || fall < -LV_CLIMB) continue;
				for (c = top < 0 ? 0 : top; c < z && !(here >> c & 1u); c++) { }
				if (c < z) continue;
				for (c = top < 0 ? 0 : top; c < az && !(bc_map_col(s->truth, ax, ay) >> c & 1u); c++) { }
				if (c < az) continue;
				LV_PUSH(ax, ay, az);
			}
		}
	}
#undef LV_PUSH
}

/* where a man is, as above; -1: on a stair of his team, on the platform, in the air */
static int lv_where(const bs_sim *s, const bw_stairs *st, int i)
{
	const bs_player *p = &s->p[i];
	int t = p->team - 1, w = bw_best(s, p->team, st), x = (int)floorf(p->body.pos.x), y = (int)floorf(p->body.pos.y), k, foot;
	int z = (int)floorf(bc_body_feet(&p->body) + 0.5f), cut = 1, up;

	if (p->body.airborne || z < 2) return -1;
	for (up = 0; up < 2; up++)
		for (k = 0; k < st->n[t][up]; k++) {
			const int16_t *c = bw_step(st, p->team, up, k);

			if (c[0] == x && abs(c[1] - y) <= 1 && abs(c[2] - z) <= 1) return -1;
		}
	/* (a floor under any part of him: he may stand on its edge) */
	for (k = 0; k < 9 && cut; k++)
		for (up = -1; up <= 1; up++) {
			int fx = x + k % 3 - 1, fy = y + k / 3 - 1;

			if (z + up >= 0 && z + up < 64 && bc_map_in(fx, fy, z + up) && (lv_way[t][fy * LV_XY + fx] >> (z + up) & 1u)) cut = 0;
		}
	foot = st->foot[t][w][2];
	return z < foot - LV_DROP ? LV_OVER + cut : z > foot + LV_DROP ? LV_UNDER + cut : LV_LEVEL;
}

/* a second (`now` whole seconds): `ran` is told each man over his stair or
 * cut off from it, whether one is whole, and which (LV_NAME) */
static void lv_look(const bs_sim *s, const bw_stairs *st, int men, int now, void (*ran)(int man, int whole, int at))
{
	int i, t, whole[2];

	for (t = 0; t < 2; t++) {
		whole[t] = bw_whole(s, t + 1, 0, st) || bw_whole(s, t + 1, 1, st);
		if (now % LV_EVERY == 0) lv_flood(s, st, t + 1);
	}
	for (i = 0; i < men; i++) {
		int at;

		if (!s->p[i].alive) continue;
		t = s->p[i].team - 1;
		lv_all[whole[t]] += 1.0;
		if ((at = lv_where(s, st, i)) < 0) continue;
		lv_s[whole[t]][at] += 1.0;
		if (whole[t] && at != LV_LEVEL && at != LV_UNDER) lv_game[t][at != LV_OVER] += 1.0;
		if (at != LV_LEVEL && at != LV_UNDER) ran(i, whole[t], at);
	}
}

/* a game over (-v): its line, and the next game's count from nothing */
static void lv_print_game(uint32_t seed, int print)
{
	if (print)
		printf("seed %u levels: with a whole stair of theirs, over it and a walk to it %.0f / %.0f man-seconds, cut off from it %.0f / %.0f\n",
		       seed, lv_game[0][0], lv_game[1][0], lv_game[0][1], lv_game[1][1]);
	memset(lv_game, 0, sizeof lv_game);
}

static void lv_print(void)
{
	int h, k;

	for (h = 0; h < 2; h++) {
		if (lv_all[h] <= 0) continue;
		printf("levels, while %s stair of theirs is whole (%.0f man-seconds): ", h ? "a" : "no", lv_all[h]);
		for (k = 0; k < LV_STATES; k++) printf("%s %.1f%%, ", LV_NAME[k], 100 * lv_s[h][k] / lv_all[h]);
		printf("the rest on the stair or up\n");
	}
}

#endif
