/* zombie_scene.h -- a man where zombies have no way to him, and the horde
 *
 * The horde as the server makes it (catalog/gamemodes/zombie): bots of the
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

/* --- THE SANCTUARY (the game of waves) ------------------------------------
 *
 * The square of ZS_CORE voxels round the people's tent, as the mode has it:
 * told to the engine as the place @sanctuary, and in it the server refuses
 * a zombie's dig of the MAP's own blocks, not of what a player built
 * (zombie.lua's may_edit_block), which it says too, as `zone`s of nodig
 * round those blocks alone. The HOMES are what may stand there. */
enum { ZS_CORE = 8, ZS_CX0 = ZS_X - ZS_CORE / 2, ZS_CY0 = ZS_Y - ZS_CORE / 2,
       ZS_CX1 = ZS_CX0 + ZS_CORE - 1, ZS_CY1 = ZS_CY0 + ZS_CORE - 1 };

static inline int zs_in_core(int x, int y)
{
	return x >= ZS_CX0 && x <= ZS_CX1 && y >= ZS_CY0 && y <= ZS_CY1;
}

/* walls four high round a square `out` voxels wider than the core on each
 * side, and a roof on them: a player's (built 1) or the map's (0) */
static inline void zs_room(bs_sim *s, int out, int built)
{
	int x0 = ZS_CX0 - out, y0 = ZS_CY0 - out, x1 = ZS_CX1 + out, y1 = ZS_CY1 + out, x, y, z;

	bs_box(s, x0, y0, ZS_G - 5, x1, y1, ZS_G - 1, 1);
	bs_box(s, x0 + 1, y0 + 1, ZS_G - 4, x1 - 1, y1 - 1, ZS_G - 1, 0);
	if (!built) return;
	for (z = ZS_G - 5; z < ZS_G; z++)
		for (y = y0; y <= y1; y++)
			for (x = x0; x <= x1; x++)
				if (bc_map_solid(s->truth, x, y, z)) bs_built(s, x, y, z, 1);
}

static inline void zs_open(bs_sim *s) { (void)s; }
static inline void zs_walled(bs_sim *s) { zs_room(s, 0, 1); }
static inline void zs_ringed(bs_sim *s) { zs_room(s, 3, 1); }

/* a house of the map's, its door (two wide, three high) stopped up by the
 * players: the one way in a zombie may dig */
static inline void zs_door(bs_sim *s)
{
	int y, z;

	zs_room(s, 0, 0);
	for (z = ZS_G - 3; z < ZS_G; z++)
		for (y = ZS_Y; y <= ZS_Y + 1; y++) bs_built(s, ZS_CX1, y, z, 1);
}

/* the map's blocks in the core as boxes, x0 y0 x1 y1 z0 z1: the ground,
 * and of the house its roof, its three whole walls and the fourth about
 * the door (over it, and each side) */
static const int ZS_GROUND[][6] = { { ZS_CX0, ZS_CY0, ZS_CX1, ZS_CY1, ZS_G, 63 } };
static const int ZS_HOUSE[][6] = {
	{ ZS_CX0, ZS_CY0, ZS_CX1, ZS_CY1, ZS_G, 63 }, { ZS_CX0, ZS_CY0, ZS_CX1, ZS_CY1, ZS_G - 5, ZS_G - 5 },
	{ ZS_CX0, ZS_CY0, ZS_CX0, ZS_CY1, ZS_G - 4, ZS_G - 1 },
	{ ZS_CX0, ZS_CY0, ZS_CX1, ZS_CY0, ZS_G - 4, ZS_G - 1 }, { ZS_CX0, ZS_CY1, ZS_CX1, ZS_CY1, ZS_G - 4, ZS_G - 1 },
	{ ZS_CX1, ZS_CY0, ZS_CX1, ZS_Y - 1, ZS_G - 4, ZS_G - 1 }, { ZS_CX1, ZS_Y + 2, ZS_CX1, ZS_CY1, ZS_G - 4, ZS_G - 1 },
	{ ZS_CX1, ZS_Y, ZS_CX1, ZS_Y + 1, ZS_G - 4, ZS_G - 4 },
};

/* `roof`: a man in it is on its roof, not on its floor */
typedef struct zs_home { const char *name; void (*lay)(bs_sim *s); const int (*kept)[6]; int nkept, roof; } zs_home;
static const zs_home ZS_HOMES[] = {
	{ "open ground", zs_open, ZS_GROUND, 1, 0 }, { "walled in the core", zs_walled, ZS_GROUND, 1, 0 },
	{ "walled outside it", zs_ringed, ZS_GROUND, 1, 0 },
	{ "map's house, door shut", zs_door, ZS_HOUSE, (int)(sizeof ZS_HOUSE / sizeof ZS_HOUSE[0]), 0 },
	{ "map's house, its roof", zs_door, ZS_HOUSE, (int)(sizeof ZS_HOUSE / sizeof ZS_HOUSE[0]), 1 },
};
enum { ZS_HOMES_N = (int)(sizeof ZS_HOMES / sizeof ZS_HOMES[0]) };

static int zs_kept;            /* digs refused for being the map's own, in the core */
static inline int zs_may(bs_sim *s, int by, int x, int y, int z, int action)
{
	(void)by;
	if (action == BL_B_BUILD || !zs_in_core(x, y) ||
	    (s->built && s->built[(size_t)z * BC_MAP_XY + (size_t)y * 512 + (size_t)x]))
		return 1;
	zs_kept++;
	return 0;
}

/* what the mode tells the engine of it: nothing (the classic game), the
 * place, or the place and what cannot be dug there (the game of waves) */
enum { ZS_UNTOLD, ZS_PLACE, ZS_ALL };

/* The home laid, the horde round it; a man in it or nobody at all. */
static inline bs_sim *zs_siege(const zs_home *h, int n, int man, int told, uint32_t seed)
{
	bs_sim *s = bs_new(ZS_G, ZS_MAX + 2);
	char place[64];

	h->lay(s);
	bs_start(s);
	s->have_tents = 1;
	s->tent[0].x = (float)ZS_X; s->tent[0].y = (float)ZS_Y; s->tent[0].z = (float)ZS_G;
	s->tent[1].x = (float)ZS_X + 150.0f; s->tent[1].y = (float)ZS_Y; s->tent[1].z = (float)ZS_G;
	s->may_edit = zs_may;
	zs_kept = 0;
	if (man) {
		zs_man(s);
		if (!h->roof) bc_body_place(&s->p[ZS_MAN].body, s->truth, (float)ZS_X + 0.5f, (float)ZS_Y + 0.5f, ZS_G, 0);
	}
	zs_horde(s, n, 1, seed);
	snprintf(place, sizeof place, "place.sanctuary=%d %d %.2f", ZS_X, ZS_Y, (double)ZS_G - 2.25);
	if (told != ZS_UNTOLD) bs_set(s, BL_NO_PLAYER, place);
	if (told == ZS_ALL) {
		char zone[900] = "zone=";
		int i;

		for (i = 0; i < h->nkept; i++) {
			const int *k = h->kept[i];
			size_t at = strlen(zone);

			snprintf(zone + at, sizeof zone - at, "%s%d %d %d %d z %d %d nodig team 2", i ? "; " : "", k[0], k[1], k[2], k[3], k[4], k[5]);
		}
		bs_set(s, BL_NO_PLAYER, zone);
	}
	return s;
}

static inline int zs_inside(const bs_sim *s)
{
	int i, n = 0;

	for (i = 1; i <= ZS_MAX; i++)
		n += s->p[i].used && s->p[i].alive && zs_in_core((int)s->p[i].body.pos.x, (int)s->p[i].body.pos.y);
	return n;
}

/* `secs` of it: when the first was in, when half the horde was, how many
 * were in on the average from `settled` s on; when the man died; when it
 * was lost (ZS_OVERRUN s on end with more zombies in it than living men,
 * the mode's rule) */
enum { ZS_OVERRUN = 15 };
typedef struct zs_stay { double first, half, mean, dead, lost; int kept, edits; } zs_stay;
static inline zs_stay zs_stand(bs_sim *s, int horde, int settled, int secs)
{
	zs_stay r = { -1.0, -1.0, 0.0, -1.0, -1.0, 0, 0 };
	double since = -1.0;
	int i, n = 0;

	for (i = 0; i < 60 * secs; i++) {
		int in;

		zs_step(s);
		in = zs_inside(s);
		if (r.first < 0.0 && in > 0) r.first = s->time;
		if (r.half < 0.0 && 2 * in >= horde) r.half = s->time;
		if (i >= 60 * settled) { r.mean += in; n++; }
		if (in <= (s->p[ZS_MAN].used && s->p[ZS_MAN].alive)) since = -1.0;
		else if (since < 0.0) since = s->time;
		else if (r.lost < 0.0 && s->time - since >= (double)ZS_OVERRUN) r.lost = s->time;
		if (r.dead < 0.0 && s->p[ZS_MAN].used && !s->p[ZS_MAN].alive) r.dead = s->time;
	}
	if (n) r.mean /= n;
	r.kept = zs_kept;
	r.edits = s->edits;
	return r;
}

#endif /* ZOMBIE_SCENE_H */
