/* zombie_scene.h -- a man where zombies have no way to him, and the horde
 *
 * The horde as the server makes it (catalog/libs/horde): bots of the
 * tree zombie, no round in the gun or beside it, no grenade, no block
 * (the server's doing, kept here each tick), the mode's `zombie_dig` told
 * to the tree, each zombie's routes told theirs (`edit`), and where the man
 * is known to all (`knows`). He is a person who stands where he is and does
 * nothing. What he stands on is one of the SCENES: what players make, or
 * find, to be out of reach.
 *
 * Used by zombie_tower_test.c (some of them, bounded) and by
 * tools/hordegames.c (all of them, many seeds, as a table). */
#ifndef ZOMBIE_SCENE_H
#define ZOMBIE_SCENE_H

#include "brain_sim.h"

enum { ZS_G = 40, ZS_MAN = 0, ZS_HORDE = 20, ZS_MAX = 30, ZS_X = 300, ZS_Y = 256 };

typedef struct zs_scene { const char *name; int h; void (*lay)(bs_sim *s, int h); } zs_scene;

/* solid from the ground up to h over it, n voxels on x by m on y, the man's
 * column the middle (or just short of it) */
static inline void zs_block(bs_sim *s, int n, int m, int h)
{
	int x0 = ZS_X - (n - 1) / 2, y0 = ZS_Y - (m - 1) / 2;

	bs_box(s, x0, y0, ZS_G - h, x0 + n - 1, y0 + m - 1, ZS_G - 1, 1);
}

static inline void zs_ground(bs_sim *s, int h) { (void)s; (void)h; }
static inline void zs_pillar(bs_sim *s, int h) { zs_block(s, 1, 1, h); }
static inline void zs_tower2(bs_sim *s, int h) { zs_block(s, 2, 2, h); }
static inline void zs_tower3(bs_sim *s, int h) { zs_block(s, 3, 3, h); }
static inline void zs_wall3(bs_sim *s, int h) { zs_block(s, 3, 15, h); }

/* a pillar with a platform of 3x3 on it */
static inline void zs_platform(bs_sim *s, int h)
{
	zs_block(s, 1, 1, h);
	bs_box(s, ZS_X - 1, ZS_Y - 1, ZS_G - h, ZS_X + 1, ZS_Y + 1, ZS_G - h, 1);
}

/* a house of 9x9, walls one thick, a flat roof, a door two wide: the man in
 * the middle of the roof */
static inline void zs_house(bs_sim *s, int h)
{
	zs_block(s, 9, 9, h);
	bs_box(s, ZS_X - 3, ZS_Y - 3, ZS_G - h + 1, ZS_X + 3, ZS_Y + 3, ZS_G - 1, 0);
	bs_box(s, ZS_X + 4, ZS_Y, ZS_G - 3, ZS_X + 4, ZS_Y + 1, ZS_G - 1, 0);
}

/* a plateau with sheer sides, the man five voxels in from its edge */
static inline void zs_ledge(bs_sim *s, int h)
{
	bs_box(s, ZS_X - 40, ZS_Y - 25, ZS_G - h, ZS_X + 5, ZS_Y + 25, ZS_G - 1, 1);
}

/* a floor of 11x11 on four legs: the man in its middle is seen from nowhere
 * near, and the fewest blocks that hold him are four */
static inline void zs_deck(bs_sim *s, int h)
{
	int k;

	bs_box(s, ZS_X - 5, ZS_Y - 5, ZS_G - h, ZS_X + 5, ZS_Y + 5, ZS_G - h, 1);
	for (k = 0; k < 4; k++) {
		int x = ZS_X + (k & 1 ? 4 : -4), y = ZS_Y + (k & 2 ? 4 : -4);

		bs_box(s, x, y, ZS_G - h, x, y, ZS_G - 1, 1);
	}
}

static const zs_scene ZS_SCENES[] = {
	{ "on the ground", 0, zs_ground },
	{ "pillar 3 high", 3, zs_pillar }, { "pillar 4 high", 4, zs_pillar }, { "pillar 5 high", 5, zs_pillar },
	{ "pillar 6 high", 6, zs_pillar }, { "pillar 7 high", 7, zs_pillar }, { "pillar 8 high", 8, zs_pillar },
	{ "pillar 20 high", 20, zs_pillar }, { "platform 10 high", 10, zs_platform },
	{ "tower 2x2, 4 high", 4, zs_tower2 }, { "tower 2x2, 6 high", 6, zs_tower2 }, { "tower 2x2, 10 high", 10, zs_tower2 },
	{ "tower 3x3, 4 high", 4, zs_tower3 }, { "tower 3x3, 6 high", 6, zs_tower3 }, { "tower 3x3, 10 high", 10, zs_tower3 },
	{ "house roof, 5 high", 5, zs_house }, { "house roof, 8 high", 8, zs_house },
	{ "deck, 8 high", 8, zs_deck }, { "deck, 14 high", 14, zs_deck },
	{ "wall 3x15, 6 high", 6, zs_wall3 }, { "wall 3x15, 10 high", 10, zs_wall3 },
	{ "plateau, 4 high", 4, zs_ledge }, { "plateau, 6 high", 6, zs_ledge }, { "plateau, 12 high", 12, zs_ledge },
};
enum { ZS_SCENES_N = (int)(sizeof ZS_SCENES / sizeof ZS_SCENES[0]) };

/* `n` zombies on the ground 32 to 60 voxels off all round, as the mode
 * puts them. */
static inline void zs_horde(bs_sim *s, int n, int dig, uint32_t seed)
{
	bc_rng r;
	int i;

	bc_rng_seed(&r, seed, 3);
	for (i = 1; i <= n; i++) {
		float x, y;

		do {
			float a = bc_rng_range(&r, -3.14159f, 3.14159f), d = bc_rng_range(&r, 32.0f, 60.0f);

			x = (float)ZS_X + 0.5f + d * cosf(a);
			y = (float)ZS_Y + 0.5f + d * sinf(a);
		} while (bc_map_solid(s->truth, (int)x, (int)y, ZS_G - 1));

		bs_add(s, i, 1, 2, 10, BL_GUN_RIFLE, seed * 1000u + (uint32_t)i, x, y, -1, 0);
		bs_set(s, i, "tree=zombie");
		bs_set(s, i, "knows=1");
		bs_set(s, i, dig ? "edit=dig" : "edit=none");
	}
	bs_set(s, BL_NO_PLAYER, dig ? "zombie_dig=on" : "zombie_dig=off");
}

static inline void zs_man(bs_sim *s)
{
	bs_add(s, ZS_MAN, 0, 1, 5, BL_GUN_RIFLE, 1, (float)ZS_X + 0.5f, (float)ZS_Y + 0.5f, 1, 0);
}

/* The scene laid, the man in it, the horde round him. */
static inline bs_sim *zs_new(const zs_scene *sc, int n, int dig, uint32_t seed)
{
	bs_sim *s = bs_new(ZS_G, ZS_MAX + 2);

	sc->lay(s, sc->h);
	bs_start(s);
	zs_man(s);
	zs_horde(s, n, dig, seed);
	return s;
}

/* a tick, the horde kept weaponless (the server's doing) */
static inline void zs_step(bs_sim *s)
{
	int i;

	for (i = 1; i <= ZS_MAX; i++) {
		s->p[i].mag = s->p[i].reserve = 0;
		s->p[i].grenades = 0;
		s->p[i].blocks = 0;
	}
	bs_step(s);
}

/* What became of him in `secs`: when he was first brought down (two voxels
 * or more) or hit, and when he died; -1 for what did not happen. */
typedef struct zs_result { double down, dead; int edits, refused, gone; } zs_result;

static inline int zs_solid(const bs_sim *s)
{
	int x, y, z, n = 0;

	for (z = 0; z < ZS_G; z++)
		for (y = ZS_Y - 30; y <= ZS_Y + 30; y++)
			for (x = ZS_X - 45; x <= ZS_X + 45; x++)
				n += bc_map_solid(s->truth, x, y, z);
	return n;
}

static inline zs_result zs_play(bs_sim *s, double secs)
{
	zs_result r = { -1.0, -1.0, 0, 0, 0 };
	float top = s->p[ZS_MAN].body.pos.z;
	int solid = zs_solid(s), i;

	for (i = 0; i < (int)(60.0 * secs) && r.dead < 0.0; i++) {
		zs_step(s);
		if (r.down < 0.0 && (s->p[ZS_MAN].hp < 100 || s->p[ZS_MAN].body.pos.z > top + 2.0f)) r.down = s->time;
		if (!s->p[ZS_MAN].alive) r.dead = s->time;
	}
	r.edits = s->edits;
	r.refused = s->refused;
	r.gone = solid - zs_solid(s);
	return r;
}

/* --- THE RUN (the game of waves) -------------------------------------------
 *
 * One wave of zombie_sanctuary.lua: the people in their sanctuary, the crate (team
 * 2's intel) so far off, the horde. The mode's rules, kept here:
 *
 *   the sanctuary   a disc of ZS_R round the tent: nothing hurts a man in
 *                   it, a zombie in it burns, 25 health a second. It is told
 *                   to the engine as the mode tells it, boxes of `noentry`
 *   the clearing    ZS_CLEAR round it, where no zombie edits: water all
 *                   round out to ZS_WET, acid (ZS_ACID health a second), then
 *                   a dry shore, and over the water a bridge on each side, a
 *                   deck with a block of air under it, its ends on the land.
 *                   All at the foot of the map, ZS_FOOT;
 *   the bridges     closed: only their ends are there. One of the people on
 *                   one opens it, a block a tick from the end he is at; it
 *                   closes ZS_KEEP s after the last of them has left it, a
 *                   block a tick back to that end (lib_sanctuary.lua). The
 *                   engine is told they are open, and never of a block of
 *                   theirs (lib_botlink's botlink_stands): told of each, no
 *                   bot fetched the crate home in 144 games
 *                   in a PIT the land lies ZS_DEEP over that, and the ways go
 *                   on up to it
 *   the horde       10 alive in the first wave and 3 more in each, of level
 *                   `level`; a dead one is back after 3 s. Every other one
 *                   is a guard as long as the crate lies: told to hold it
 *                   (`place.held`), it comes up 32 from it at most and from
 *                   anybody at least. The others, and all once it is carried,
 *                   32 to 60 from somebody who is out (from the sanctuary,
 *                   with nobody out). With nobody to go for they wait at the
 *                   ways out, told to their tree (`@gate1`...). No round, no
 *                   grenade, no block
 *   the crate       ZS_RUN off in the first wave, ZS_GROWTH more in each
 *   won             it is carried into the sanctuary
 *   lost            the people are all dead (who dies stays dead), or
 *                   ZS_WAVE s are up
 *
 * The people are bots of the tree survivor, or men who stand where they are. */
enum { ZS_R = 8, ZS_WET = 14, ZS_CLEAR = 16, ZS_FOOT = 62, ZS_DEEP = 10, ZS_WAVE = 240, ZS_PEOPLE = 8, ZS_ACID = 20, ZS_RUN = 160, ZS_GROWTH = 16, ZS_KEEP = 5 };

/* who guards the crate */
enum { ZS_BY_MODE, ZS_BY_CRATE, ZS_BY_MEN };    /* as the mode has it; all of them; nobody: to compare */

typedef struct zs_run {
	int people, bots;       /* how many of them; do they play, or stand */
	int wave, level;
	int pit;
	int night;              /* the horde knows only who shows himself */
	int away;               /* the crate so far off; 0: as the mode has it */
	int rise;               /* ZS_BY_* */
} zs_run;

/* A bridge's span, of ZS_SPAN blocks: so many of them are there, in order from
 * the sanctuary's end or the shore's; it is open until then. */
enum { ZS_ROWS = ZS_WET - ZS_R, ZS_SPAN = ZS_ROWS * 5 };
typedef struct zs_bridge { int laid, shore; double until; } zs_bridge;

/* what the mode keeps of a wave: its dice, its bridges */
typedef struct zs_mode { bc_rng dice; zs_bridge bridge[4]; } zs_mode;

static inline int zs_in(bl_vec3 p, int r)
{
	float dx = floorf(p.x) + 0.5f - (float)ZS_X, dy = floorf(p.y) + 0.5f - (float)ZS_Y;

	return dx * dx + dy * dy <= (float)(r * r);
}

static inline bl_vec3 zs_at(const bs_sim *s, int pid)
{
	const bc_v3 p = s->p[pid].body.pos;

	return (bl_vec3){ p.x, p.y, p.z };
}

static inline int zs_run_may(bs_sim *s, int by, int x, int y, int z, int action)
{
	(void)z; (void)action;
	return s->p[by].team != 2 || !zs_in((bl_vec3){ (float)x, (float)y, 0.0f }, ZS_CLEAR);
}

static inline int zs_run_hurts(bs_sim *s, int pid)
{
	return s->p[pid].team != 1 || !zs_in(zs_at(s, pid), ZS_R);
}

/* The sanctuary as boxes, one for each run of columns as deep: what
 * zombie_sanctuary.lua's tell_sanctuary says */
static inline void zs_tell(bs_sim *s)
{
	char zone[600] = "zone=";
	int a, deep = 0;

	for (a = ZS_R; a >= 1; a--) {
		int b = (int)(sqrtf((float)(ZS_R * ZS_R) - ((float)a - 0.5f) * ((float)a - 0.5f)) + 0.5f);
		size_t at = strlen(zone);

		if (b <= deep) continue;
		deep = b;
		snprintf(zone + at, sizeof zone - at, "%s%d %d %d %d noentry team 2", a < ZS_R ? "; " : "",
		         ZS_X - a, ZS_Y - b, ZS_X + a - 1, ZS_Y + b - 1);
	}
	bs_set(s, BL_NO_PLAYER, zone);
}

/* the ways out, where the zombies wait with nobody to go for: eight past the
 * clearing, as zombie_sanctuary.lua's tell_gates says */
static inline void zs_tell_gates(bs_sim *s)
{
	enum { OUT = ZS_CLEAR + 7 };
	static const int AT[4][2] = { { OUT, 0 }, { -OUT - 1, 0 }, { 0, OUT }, { 0, -OUT - 1 } };
	int k;

	for (k = 0; k < 4; k++) {
		int x = ZS_X + AT[k][0], y = ZS_Y + AT[k][1], z = 0;
		char gate[64];

		while (z < ZS_FOOT && !bc_map_solid(s->truth, x, y, z)) z++;
		snprintf(gate, sizeof gate, "place.gate%d=%.2f %.2f %.2f", k + 1, (float)x + 0.5f, (float)y + 0.5f, (float)z - 2.25f);
		bs_set(s, BL_NO_PLAYER, gate);
	}
}

/* the clearing, its bridges and its ways out, in land whose floor is `g` */
static inline void zs_lay(bs_sim *s, int g)
{
	int x, y, z, k;

	for (y = ZS_Y - ZS_CLEAR; y < ZS_Y + ZS_CLEAR; y++)
		for (x = ZS_X - ZS_CLEAR; x < ZS_X + ZS_CLEAR; x++) {
			bl_vec3 at = { (float)x, (float)y, 0.0f };
			int wet = zs_in(at, ZS_WET) && !zs_in(at, ZS_R);
			int floor = wet ? BC_MAP_WATER_Z : ZS_FOOT;

			for (z = g; z < floor && zs_in(at, ZS_CLEAR); z++) bc_map_set(s->truth, x, y, z, 0);
		}
	bs_box(s, ZS_X + ZS_R - 1, ZS_Y - 2, ZS_FOOT - 1, ZS_X + ZS_WET, ZS_Y + 2, ZS_FOOT - 1, 1);
	bs_box(s, ZS_X - ZS_WET - 1, ZS_Y - 2, ZS_FOOT - 1, ZS_X - ZS_R, ZS_Y + 2, ZS_FOOT - 1, 1);
	bs_box(s, ZS_X - 2, ZS_Y + ZS_R - 1, ZS_FOOT - 1, ZS_X + 2, ZS_Y + ZS_WET, ZS_FOOT - 1, 1);
	bs_box(s, ZS_X - 2, ZS_Y - ZS_WET - 1, ZS_FOOT - 1, ZS_X + 2, ZS_Y - ZS_R, ZS_FOOT - 1, 1);
	for (k = 1; k < ZS_FOOT - g; k++) {
		int floor = ZS_FOOT - k, out = ZS_CLEAR + k;

		bs_box(s, ZS_X + out - 1, ZS_Y - 2, g, ZS_X + out - 1, ZS_Y + 2, floor - 1, 0);
		bs_box(s, ZS_X - out, ZS_Y - 2, g, ZS_X - out, ZS_Y + 2, floor - 1, 0);
		bs_box(s, ZS_X - 2, ZS_Y + out - 1, g, ZS_X + 2, ZS_Y + out - 1, floor - 1, 0);
		bs_box(s, ZS_X - 2, ZS_Y - out, g, ZS_X + 2, ZS_Y - out, floor - 1, 0);
	}
}

static inline int zs_outside(bl_vec3 at)
{
	return zs_in(at, ZS_CLEAR + ZS_DEEP) || at.x < 4.0f || at.y < 4.0f || at.x > 508.0f || at.y > 508.0f;
}

static inline bl_vec3 zs_off(bc_rng *r, bl_vec3 by, float lo, float hi)
{
	float a = bc_rng_range(r, -3.14159f, 3.14159f), d = bc_rng_range(r, lo, hi);

	return (bl_vec3){ floorf(by.x + d * cosf(a)) + 0.5f, floorf(by.y + d * sinf(a)) + 0.5f, 0.0f };
}

/* does it hold the crate now, as lib_horde deals it */
static inline int zs_guards(const bs_sim *s, int pid, int rise)
{
	return s->intel_holder[1] < 0 && (rise == ZS_BY_CRATE || (rise == ZS_BY_MODE && (pid - ZS_PEOPLE) % 2 == 0));
}

static inline void zs_tell_held(bs_sim *s, int pid, int rise)
{
	char held[64] = "place.held=";

	if (zs_guards(s, pid, rise))
		snprintf(held, sizeof held, "place.held=%.2f %.2f %.2f", s->intel[1].x, s->intel[1].y, s->intel[1].z - 2.25f);
	bs_set(s, pid, held);
}

/* where a zombie comes up: a guard round the crate, another round somebody
 * who is out (the sanctuary, if nobody is); where there is no room round the
 * crate for one 32 from everybody, round them too */
static inline void zs_rise(bs_sim *s, bc_rng *r, int pid, int rise)
{
	bl_vec3 by = { (float)ZS_X, (float)ZS_Y, 0.0f }, at;
	int i, k, n = 0;

	if (zs_guards(s, pid, rise))
		for (k = 0; k < 32; k++) {
			int near = 0;

			at = zs_off(r, s->intel[1], 0.0f, 32.0f);
			for (i = 0; i < ZS_PEOPLE; i++)
				near |= s->p[i].used && s->p[i].alive && hypotf(zs_at(s, i).x - at.x, zs_at(s, i).y - at.y) < 32.0f;
			if (!near && !zs_outside(at)) {
				s->p[pid].spawn = at;
				return;
			}
		}
	for (i = 0; i < ZS_PEOPLE; i++)
		if (s->p[i].used && s->p[i].alive && !zs_in(zs_at(s, i), ZS_CLEAR) && bc_rng_below(r, (uint32_t)++n) == 0)
			by = zs_at(s, i);
	do at = zs_off(r, by, 32.0f, 60.0f);
	while (zs_outside(at));
	s->p[pid].spawn = at;
}

/* the block of a bridge `row` rows out from the sanctuary's end (row 0; the
 * shore's is ZS_ROWS + 1), `side` -2 to 2 */
static inline void zs_plank(int way, int row, int side, int *x, int *y)
{
	int out = ZS_R + row, along = way & 1 ? -out : out - 1;

	*x = ZS_X + (way < 2 ? along : side);
	*y = ZS_Y + (way < 2 ? side : along);
}

static inline bs_sim *zs_wave(const zs_run *g, uint32_t seed, zs_mode *m)
{
	static const int guns[3] = { BL_GUN_RIFLE, BL_GUN_SMG, BL_GUN_SHOTGUN };
	int i, land = ZS_FOOT - (g->pit ? ZS_DEEP : 0), horde = 10 + 3 * (g->wave - 1);
	bs_sim *s = bs_new(land, ZS_PEOPLE + ZS_MAX + 2);
	float a, d = (float)(g->away ? g->away : ZS_RUN + ZS_GROWTH * (g->wave - 1));
	char acid[24];
	bc_rng *r = &m->dice;

	if (horde > ZS_MAX) horde = ZS_MAX;
	memset(m, 0, sizeof *m);
	bc_rng_seed(r, seed, 5);
	zs_lay(s, land);
	bs_start(s);
	for (i = 0; i < 4 * ZS_SPAN; i++) {             /* the bridges closed; the engine has them open */
		int x, y;

		zs_plank(i / ZS_SPAN, 1 + i % ZS_SPAN / 5, i % 5 - 2, &x, &y);
		bc_map_set(s->truth, x, y, ZS_FOOT - 1, 0);
	}
	s->have_tents = 1;
	s->tent[0] = (bl_vec3){ (float)ZS_X, (float)ZS_Y, (float)ZS_FOOT };
	s->tent[1] = (bl_vec3){ 60.0f, 60.0f, (float)land };
	s->ctf = 1;
	s->intel_holder[0] = s->intel_holder[1] = -1;
	s->intel[0] = (bl_vec3){ INFINITY, INFINITY, INFINITY };        /* the mode puts it out of the map */
	do {
		a = bc_rng_range(r, -3.14159f, 3.14159f);
		s->intel[1].x = floorf((float)ZS_X + d * cosf(a)) + 0.5f;
		s->intel[1].y = floorf((float)ZS_Y + d * sinf(a)) + 0.5f;
	} while (zs_outside(s->intel[1]));
	s->intel[1].z = (float)land;
	s->may_edit = zs_run_may;
	s->hurts = zs_run_hurts;
	zs_tell(s);
	zs_tell_gates(s);
	s->water_dps = ZS_ACID;
	bs_set(s, BL_NO_PLAYER, "water=lethal");        /* as lib_botlink says it of water that hurts */
	snprintf(acid, sizeof acid, "water.damage=%d", (int)ZS_ACID);
	bs_set(s, BL_NO_PLAYER, acid);
	for (i = 0; i < g->people; i++) {
		float w = 6.2831853f * (float)i / (float)g->people;

		bs_add(s, i, g->bots, 1, 10, guns[i % 3], seed * 1000u + 500u + (uint32_t)i,
		       (float)ZS_X + 0.5f + 5.0f * cosf(w), (float)ZS_Y + 0.5f + 5.0f * sinf(w), 1, 0);
		if (g->bots) bs_set(s, i, "tree=survivor");
	}
	for (i = ZS_PEOPLE; i < ZS_PEOPLE + horde; i++) {
		zs_rise(s, r, i, g->rise);
		bs_add(s, i, 1, 2, g->level, BL_GUN_RIFLE, seed * 1000u + (uint32_t)i, s->p[i].spawn.x, s->p[i].spawn.y, -1, 0);
		bs_set(s, i, "tree=zombie");
		bs_set(s, i, g->night ? "knows=shown" : "knows=1");
		bs_set(s, i, "edit=dig");
		zs_tell_held(s, i, g->rise);
	}
	bs_set(s, BL_NO_PLAYER, "zombie_dig=on");
	return s;
}

/* is he over that column, his feet so high over the bridges' floor at most and
 * no lower than that */
static inline int zs_over(const bs_sim *s, int pid, int x, int y, float above, float below)
{
	bl_vec3 p = zs_at(s, pid);
	float feet = p.z + (s->p[pid].body.keys & BC_K_CROUCH ? 1.35f : 2.25f) - (float)(ZS_FOOT - 1);

	return p.x + 0.45f > (float)x && p.x - 0.45f < (float)x + 1.0f &&
	       p.y + 0.45f > (float)y && p.y - 0.45f < (float)y + 1.0f && feet >= -above && feet <= below;
}

static inline int zs_over_any(const bs_sim *s, int x, int y, float above, float below)
{
	int i;

	for (i = 0; i < BL_MAX_PLAYERS; i++)
		if (s->p[i].used && s->p[i].alive && zs_over(s, i, x, y, above, below)) return 1;
	return 0;
}

/* may that block of a bridge be taken: nobody on it, nor the crate */
static inline int zs_bare(const bs_sim *s, int x, int y)
{
	return !zs_over_any(s, x, y, 3.0f, 0.5f) &&
	       (s->intel_holder[1] >= 0 || (int)s->intel[1].x != x || (int)s->intel[1].y != y);
}

/* the bridges' tick (lib_sanctuary.lua), on the server's map alone */
static inline void zs_bridges(bs_sim *s, zs_mode *m)
{
	int k, i, row, side, x, y;

	for (k = 0; k < 4; k++) {
		zs_bridge *b = &m->bridge[k];
		int open;

		for (i = 0; i < ZS_PEOPLE; i++) {
			if (!s->p[i].used || !s->p[i].alive) continue;
			for (row = 0; row <= ZS_ROWS + 1; row++)
				for (side = -2; side <= 2; side++) {
					zs_plank(k, row, side, &x, &y);
					if (!zs_over(s, i, x, y, 3.0f, 0.5f)) continue;
					if (!b->laid) b->shore = row > ZS_ROWS / 2;
					b->until = s->time + ZS_KEEP;
				}
		}
		open = s->time < b->until;
		if (open ? b->laid == ZS_SPAN : b->laid == 0) continue;
		i = open ? b->laid : b->laid - 1;
		row = b->shore ? ZS_ROWS - i / 5 : 1 + i / 5;
		zs_plank(k, row, i % 5 - 2, &x, &y);
		if (open ? zs_over_any(s, x, y, -0.05f, 3.5f) : !zs_bare(s, x, y)) continue;
		bc_map_set(s->truth, x, y, ZS_FOOT - 1, open);
		b->laid += open ? 1 : -1;
	}
}

/* a tick of it, by the mode's rules */
static inline void zs_wave_step(bs_sim *s, zs_mode *m, int rise)
{
	int i;

	for (i = 0; i < BL_MAX_PLAYERS; i++) {
		bs_player *p = &s->p[i];

		if (!p->used || p->team != 2) continue;
		if (s->tick % 60 == 0) zs_tell_held(s, i, rise);
		if (p->alive) {
			p->mag = p->reserve = p->grenades = p->blocks = 0;
			if (s->tick % 60 == 0 && zs_in(zs_at(s, i), ZS_R))
				bs_hurt(s, i, 25, i, zs_at(s, i), 4);
		} else if (s->time >= p->respawn_at + 4.0) {
			zs_rise(s, &m->dice, i, rise);
			bs_spawn(s, i);
		}
	}
	zs_bridges(s, m);
	bs_step(s);
}

static inline int zs_living(const bs_sim *s, int team)
{
	int i, n = 0;

	for (i = 0; i < BL_MAX_PLAYERS; i++) n += s->p[i].used && s->p[i].alive && s->p[i].team == team;
	return n;
}

/* how it went: won at (-1: not), first in somebody's hands, over at; the
 * people dead, the zombies dead of them and burnt, zombie-seconds in the
 * sanctuary, the mean distance of a guard from the crate while nobody had
 * it, and of the others from the sanctuary's middle (from the 30th second
 * on). (bs_kill's respawn_at is a second early: s->respawn is -1, nobody is
 * sent back but by zs_wave_step) */
typedef struct zs_tale { double won, taken, over, in, off, press; int dead, killed, burnt, drops; } zs_tale;

static inline zs_tale zs_tell_wave(bs_sim *s, zs_mode *mode, int rise, double secs)
{
	zs_tale t = { -1.0, -1.0, 0.0, 0.0, 0.0, 0.0, 0, 0, 0, 0 };
	int start = zs_living(s, 1), i;
	long n = 0, m = 0;

	while (s->time < secs && t.won < 0.0 && zs_living(s, 1)) {
		int h = s->intel_holder[1];

		zs_wave_step(s, mode, rise);
		if (h >= 0 && t.taken < 0.0) t.taken = s->time;
		if (h >= 0 && s->p[h].alive && zs_in(zs_at(s, h), ZS_R)) t.won = s->time;
		for (i = 0; i < BL_MAX_PLAYERS; i++) {
			const bs_player *p = &s->p[i];

			if (!p->used || !p->alive || p->team != 2) continue;
			t.in += zs_in(zs_at(s, i), ZS_R) / 60.0;
			if (h >= 0 || s->time <= 30.0) continue;
			if (!zs_guards(s, i, rise)) {
				t.press += hypotf(p->body.pos.x - (float)ZS_X, p->body.pos.y - (float)ZS_Y);
				m++;
			} else {
				t.off += hypotf(p->body.pos.x - s->intel[1].x, p->body.pos.y - s->intel[1].y);
				n++;
			}
		}
	}
	if (n) t.off /= (double)n;
	if (m) t.press /= (double)m;
	t.over = s->time;
	t.dead = start - zs_living(s, 1);
	t.killed = s->kills[1];
	t.drops = s->drops;
	for (i = ZS_PEOPLE; i < BL_MAX_PLAYERS; i++) t.burnt += s->p[i].deaths;
	t.burnt -= t.killed;
	return t;
}

#endif /* ZOMBIE_SCENE_H */
