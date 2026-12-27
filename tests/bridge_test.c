/* bridge_test.c -- a walkway from a height lands on the floor it is for
 * (skill_walkway.c, bridge_to).
 *
 * The owner (2026-12-26): "sometimes bots in babel are building bridges in
 * straight line from cliff to babel, but sometimes off the platform". They
 * were build_perch's, aimed at the enemy's base beyond the platform: along
 * one row, at the cliff's level, past the platform's side or under it.
 *
 *   babel   babel's world with a sheer cliff 40 columns from the platform,
 *           eight men of a team on it, both first stairs up or not, the
 *           cliff beside the platform's rows (either side) or level with
 *           them, a little lower than it or much: within BABEL_SECS three
 *           quarters of them are off it -- over their walkway, or down (beside
 *           the tower area they may dig); level with the platform's rows,
 *           where nobody digs, half are on the platform straight from the
 *           cliff --, and the blocks laid in the air are one walkway's, not a
 *           lane a man, and none goes past the platform's side;
 *   slabs   a slab in the sky and another floor, no gamemode: higher, lower,
 *           something in the straight way, a zone on its layer; the walkway
 *           joins it and the man stands on it. Too far: no block is put. On
 *           the land (no height): none either;
 *   joined  babel's tree joins a team's stair by a walkway (`join`) to a
 *           cliff beside it. */
#include "babel_world.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("  FAILED %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

enum { MEN = 8, BABEL_SECS = 180 };
static bw_stairs st;
static int air_blocks, air_beside, air_join;

/* a block in the air off the stairs' blueprints, and of those the ones no
 * way to the platform has: past its near side's column, off its rows */
static void on_air(bs_sim *s, int pid, int x, int y, int z, uint32_t color)
{
	int w, k;

	(void)color;
	for (w = 0; w < 3; w++)
		if (bw_cell(&st, s->p[pid].team, w, x, y, z)) return;
	for (k = 1; k <= 4; k++)
		if (bw_solid(s, x, y, z + k)) return;
	if (z > 16) return;             /* (a link beside the stair) */
	/* (the walkway that joins the stair to the cliff: a structure, `join`'s) */
	for (w = 0; w < 2; w++) {
		char n[24];
		const bc_blueprint *bp;

		snprintf(n, sizeof n, "stair%s.join@%d", w ? "2" : "", s->p[pid].team);
		bp = bc_blueprint_get(s->e->blueprints, n);
		for (k = 0; bp && k < bp->n; k++)
			if (bp->cells[k].x == x && bp->cells[k].y == y && bp->cells[k].z == z) {
				air_join++;
				return;
			}
	}
	air_blocks++;
	air_beside += x > 206 && (y < 239 || y > 272);
}

static void babel(int y0, int top, int up)
{
	bs_sim *s = bs_new(BW_G, MEN);
	int i, k, over = 0, left = MEN, done[MEN] = { 0 };

	bw_hills(s);
	bs_box(s, 150, y0, top, 165, y0 + 15, BW_G, 1);
	bw_lay(s, up, &st);
	bs_start(s);
	s->on_build = on_air;
	air_blocks = air_beside = air_join = 0;
	bw_settings(s, &st);
	bw_tell(s, &st);
	for (i = 0; i < MEN; i++)
		bs_add(s, i, 1, 1, 10, BL_GUN_RIFLE, 777u * (uint32_t)i + 5u, 152.5f + 3.0f * (float)(i % 4), (float)y0 + 3.5f + 6.0f * (float)(i / 4), 1, 0);
	for (k = 0; k < 60 * BABEL_SECS; k++) {
		for (i = 0; i < MEN; i++) s->p[i].blocks = 50;       /* babel's infinite_blocks */
		bs_step(s);
		if (k % 60 == 0) bw_tell(s, &st);
		for (i = 0; i < MEN; i++) {
			const bc_body *b = &s->p[i].body;

			if (done[i] || b->airborne) continue;
			if (bc_body_feet(b) > (float)top + 2.0f) { done[i] = 1; left--; }        /* down off it */
			else if (bc_body_feet(b) < 1.5f && b->pos.x > 205.5f && b->pos.y > 239.5f && b->pos.y < 272.5f) { done[i] = 1; left--; over++; }
		}
	}
	printf("  cliff rows %d..%d, its top at %2d, the stairs %-4s: %d of %d on the platform straight from it, %d never off it; %d blocks in the air, %d past the platform's side; %d joining the stair to the cliff\n",
	       y0, y0 + 15, top, up ? "up" : "down", over, MEN, left, air_blocks, air_beside, air_join);
	CHECK(left <= MEN / 4);         /* over, or down where they could dig their way */
	CHECK(air_beside == 0);
	CHECK(air_blocks <= 90);        /* one walkway: 40 columns, the rows across, its risers */
	/* level with the platform's rows the cliff is in the tower area: nobody
	 * digs down off it, and the walkway is the only way */
	if (y0 >= 240 && y0 <= 256) CHECK(over >= MEN / 2);
	bs_free(s);
}

/* THE TEAM'S STAIR JOINED (the owner: "consolidating should bridge as well
 * existing stairs with bridges"): babel's world and tree, a team's stair up
 * and widened, a cliff beside it: its men who make the stair hold lay a
 * walkway to the cliff, whole within JOIN_SECS. */
enum { JOIN_SECS = 180 };

static void joined(void)
{
	bs_sim *s = bs_new(BW_G, MEN);
	const bc_blueprint *bp = NULL;
	int i, k, c = 0, whole = 0;

	bw_hills(s);
	bs_box(s, 165, 221, 10, 180, 236, BW_G, 1);
	bw_lay(s, 1, &st);
	for (k = 0; k < st.ncell[0][2]; k++) {
		const int16_t *q = st.cell[0][2][k];

		bs_box(s, q[0], q[1], q[2], q[0], q[1], q[2], 1);
	}
	bs_start(s);
	bw_settings(s, &st);
	bw_tell(s, &st);
	for (i = 0; i < MEN; i++)
		bs_add(s, i, 1, 1, 10, BL_GUN_RIFLE, 777u * (uint32_t)i + 5u, 150.5f + (float)i, 256.5f, 1, 0);
	for (k = 0; k < 60 * JOIN_SECS && !whole; k++) {
		for (i = 0; i < MEN; i++) s->p[i].blocks = 50;
		bs_step(s);
		if (k % 60) continue;
		bw_tell(s, &st);
		if (!(bp = bc_blueprint_get(s->e->blueprints, "stair.join@1"))) bp = bc_blueprint_get(s->e->blueprints, "stair2.join@1");
		for (c = 0; bp && c < bp->n && bw_solid(s, bp->cells[c].x, bp->cells[c].y, bp->cells[c].z); c++) { }
		whole = bp && c == bp->n;
	}
	printf("  a walkway to it: %s, %d of %d blocks there after %d s\n", bp ? bp->name : "none laid", c, bp ? bp->n : 0, k / 60);
	CHECK(whole);
	bs_free(s);
}

/* a man on a slab (200..206, 253..259, z 30), `place.there` on another floor */
enum { SLAB_G = 60, FROM_Z = 30 };
typedef struct { const char *what, *zone; int x0, y0, x1, y1, z, wall, land, reached; } slab;

static void slabs(void)
{
	static const slab S[] = {
		{ "level with it, off its row",        NULL, 230, 270, 240, 280, FROM_Z, 0, 0, 1 },
		{ "nine higher",                       NULL, 230, 262, 240, 272, FROM_Z - 9, 0, 0, 1 },
		{ "six lower",                         NULL, 230, 262, 240, 272, FROM_Z + 6, 0, 0, 1 },
		{ "a pillar in the straight way",      NULL, 230, 253, 240, 259, FROM_Z, 1, 0, 1 },
		{ "level, a zone on its layer",        "zone=229 252 241 260 z 30 30 nobuild; 230 253 240 259", 230, 253, 240, 259, FROM_Z, 0, 0, 1 },
		{ "a zone on its layer",               "zone=229 252 241 260 z 25 25 nobuild; 230 253 240 259", 230, 253, 240, 259, 25, 0, 0, 1 },
		{ "too far",                           NULL, 380, 253, 390, 259, FROM_Z, 0, 0, 0 },
		{ "from the land",                     NULL, 230, 253, 240, 259, FROM_Z, 0, 1, 0 },
	};
	size_t c;

	printf("a slab in the sky to another floor\n");
	for (c = 0; c < sizeof S / sizeof S[0]; c++) {
		const slab *q = &S[c];
		bs_sim *s = bs_new(SLAB_G, 2);
		char set[96];
		int k, on = 0, x, y, face = 0;

		bs_box(s, 200, 253, FROM_Z, 206, 259, FROM_Z, 1);
		bs_box(s, q->x0, q->y0, q->z, q->x1, q->y1, q->z, 1);
		if (q->wall) bs_box(s, 216, 254, FROM_Z - 8, 217, 257, SLAB_G, 1);
		bs_start(s);
		if (q->zone) bs_set(s, BL_NO_PLAYER, q->zone);
		snprintf(set, sizeof set, "place.there=%.2f %.2f %.2f", (q->x0 + q->x1) / 2 + 0.5, (q->y0 + q->y1) / 2 + 0.5, q->z - 2.25);
		bs_set(s, BL_NO_PLAYER, set);
		bs_set(s, BL_NO_PLAYER, "leaders.per=0");
		bs_set(s, BL_NO_PLAYER, "tree=tree t:\nselect\n\tdo bridge_to @there\n\tdo hold self 10\n");
		bs_add(s, 0, 1, 1, 8, BL_GUN_RIFLE, 41, 203.5f, 256.5f, 1, 0);
		bc_body_place(&s->p[0].body, s->truth, 203.5f, 256.5f, q->land ? SLAB_G : FROM_Z, 0);
		for (k = 0; k < 60 * 150 && (!on || k < on + 600); k++) {
			const bc_body *b = &s->p[0].body;

			bs_step(s);
			if (!on && !b->airborne && fabsf(bc_body_feet(b) - (float)q->z) < 0.3f && b->pos.x >= (float)q->x0 - 0.45f && b->pos.x < (float)q->x1 + 1.45f &&
			     b->pos.y >= (float)q->y0 - 0.45f && b->pos.y < (float)q->y1 + 1.45f)
				on = k;
		}
		/* joined: a block of his beside the floor, at its level */
		for (y = q->y0 - 1; y <= q->y1 + 1; y++)
			for (x = q->x0 - 1; x <= q->x1 + 1; x++)
				face |= (x < q->x0 || x > q->x1) != (y < q->y0 || y > q->y1) && bw_solid(s, x, y, q->z);
		printf("  %-28s: %s after %3d s, %d blocks\n", q->what, on ? "on it" : "not on it", (on ? on : k) / 60, 50 - s->p[0].blocks);
		CHECK((on > 0) == q->reached);
		if (!q->reached) CHECK(s->p[0].blocks == 50);
		else if (q->z <= FROM_Z) CHECK(face == !q->zone);
		CHECK(s->vis_refused == 0);
		bs_free(s);
	}
}

int main(void)
{
	int up, k;
	static const int AT[4][2] = { { 200, 6 }, { 280, 6 }, { 248, 6 }, { 248, 20 } };

	printf("babel, a cliff 40 columns from the platform, %d men on it, %d s\n", MEN, BABEL_SECS);
	for (up = 0; up < 2; up++)
		for (k = 0; k < 4; k++)
			babel(AT[k][0], AT[k][1], up);
	slabs();
	printf("babel, a cliff beside a team's stair\n");
	joined();
	printf("%d checks, %d failed\n", checks, failed);
	return failed != 0;
}
