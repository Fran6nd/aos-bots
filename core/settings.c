/* settings.c -- settings.h: the settings, a row each
 * Copyright (C) 2026 Fran6nd. GPL-3.0-or-later; see LICENSE.
 *
 * bc_settings_event cuts the text into a key and a value, finds the key's
 * row (SETTINGS, below the functions the rows name) and does what it says.
 */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "settings.h"

/* ====================================================================== */
/* what was set, kept for a tree's `if setting <key>`                     */

const char *bc_engine_setting(const bc_engine *e, const char *key)
{
	int i;

	for (i = 0; i < e->nsettings; i++)
		if (!strcmp(e->settings[i].key, key))
			return e->settings[i].val;
	return NULL;
}

static void keep_setting(bc_engine *e, const char *key, const char *val)
{
	int i;

	if (strlen(key) >= sizeof e->settings[0].key)
		return;
	for (i = 0; i < e->nsettings && strcmp(e->settings[i].key, key); i++)
		;
	if (i == e->nsettings) {
		if (i == BC_SETTINGS_MAX)
			return;
		e->nsettings++;
		strcpy(e->settings[i].key, key);
	}
	snprintf(e->settings[i].val, sizeof e->settings[i].val, "%s", val);
}

/* ====================================================================== */
/* the settings that are more than a number: a function each              */

/* Each is given the bot it is for (NULL: everybody), the key -- of a key
 * with a name in it ("item.<name>") the part after the dot -- and the
 * value. It returns 1 when the setting is to be kept (keep_setting). */
typedef int (*setter)(bc_engine *e, bc_bot *b, const char *key, const char *val);

/* what had no way to it may have one now */
static void forget_unreach(bc_engine *e) { memset(e->unreach, 0, sizeof e->unreach); }

/* the leaders are looked at again at the next think */
static void leaders_now(bc_engine *e) { e->lead_at = 0.0; }

static int set_item(bc_engine *e, bc_bot *b, const char *name, const char *val)
{
	bc_engine_set_item(e, b, name, val, 0);
	return 0;
}

static int set_extra(bc_engine *e, bc_bot *b, const char *name, const char *val)
{
	bc_engine_set_item(e, b, name, val, 1);
	return 0;
}

static int set_fact(bc_engine *e, bc_bot *b, const char *name, const char *val)
{
	bc_bridge_fact(e, b, name, val);
	return 0;
}

static int set_place(bc_engine *e, bc_bot *b, const char *name, const char *val)
{
	bc_bridge_place(e, b, name, val);
	return 0;
}

/* a structure to build (blueprint.h): the world's, or a team's */
static int set_blueprint(bc_engine *e, bc_bot *b, const char *name, const char *val)
{
	char err[120];

	(void)b;
	if (!e->blueprints || !bc_blueprint_set(e->blueprints, name, val, err, sizeof err))
		bc_engine_log(e, 2, "blueprint.%.30s: %s: ignored", name, e->blueprints ? err : "no memory");
	return 0;
}

static int set_tree(bc_engine *e, bc_bot *b, const char *key, const char *val)
{
	(void)key;
	bc_engine_set_tree(e, b, val);
	return 0;
}

static int set_edit(bc_engine *e, bc_bot *b, const char *key, const char *val)
{
	int v = !strcmp(val, "dig") ? 1 : !strcmp(val, "build") ? 2 : !strcmp(val, "all") ? 3 : 0;

	(void)key;
	if (b) b->edit = (int8_t)v;
	else { e->may_dig = v & 1; e->may_build = (v >> 1) & 1; }
	forget_unreach(e);
	return 0;
}

/* "aggression:2,caution:0.5" into factors (0: not named). Names nobody
 * knows are said and left out. */
static void parse_traits(bc_engine *e, const char *val, float *mul)
{
	const char *q = val;
	int t;

	for (t = 0; t < BC_T_COUNT; t++)
		mul[t] = 0.0f;
	while (*q) {
		char name[32];
		size_t n = 0;
		float f = 1.0f;

		while (*q == ' ' || *q == ',') q++;
		while (*q && *q != ':' && *q != ',' && n + 1 < sizeof name) name[n++] = *q++;
		name[n] = 0;
		while (n && name[n - 1] == ' ') name[--n] = 0;
		if (*q == ':') {
			char *end;

			f = (float)strtod(q + 1, &end);
			q = end;
		}
		while (*q && *q != ',') q++;
		if (!n)
			continue;
		t = bc_trait_by_name(name);
		if (t <= 0 || !(f > 0.0f))
			bc_engine_log(e, 2, "traits=: %s: %s", name, t <= 0 ? "no trait of that name" : "its factor must be over 0");
		else
			mul[t] = f;
	}
}

static int set_traits(bc_engine *e, bc_bot *b, const char *key, const char *val)
{
	int i;

	(void)key;
	parse_traits(e, val, b ? b->trait_mul : e->trait_mul);
	for (i = 0; i < e->max_bots; i++)
		if (e->bots[i].used && (!b || b == &e->bots[i]))
			bc_engine_roll_persona(e, &e->bots[i]);
	return 0;
}

static int set_name(bc_engine *e, bc_bot *b, const char *key, const char *val)
{
	(void)e; (void)key;
	snprintf(b->name, sizeof b->name, "%s", val);
	return 0;
}

/* only the level's numbers are others: aim.h's table is read into the
 * bot's aim when it is made, so it is read again; the rest ask b->level
 * as they go */
static int set_level(bc_engine *e, bc_bot *b, const char *key, const char *val)
{
	int l = atoi(val);

	(void)e; (void)key;
	b->level = (uint8_t)(l < 1 ? 1 : l > 10 ? 10 : l);
	b->persona.level = b->level;
	if (b->aim.init)
		bc_aim_set_level(&b->aim.tune, b->level);
	return 0;
}

static int set_night_vision(bc_engine *e, bc_bot *b, const char *key, const char *val)
{
	int i;

	(void)key;
	for (i = 0; i < e->max_bots; i++)
		if (e->bots[i].used && (!b || b == &e->bots[i]))
			e->bots[i].night_vision = atoi(val) != 0;
	return 0;
}

static int set_knows(bc_engine *e, bc_bot *b, const char *key, const char *val)
{
	int i;

	(void)key;
	for (i = 0; i < e->max_bots; i++)
		if (e->bots[i].used && (!b || b == &e->bots[i]))
			e->bots[i].knows = !strcmp(val, "shown") ? 2 : atoi(val) != 0;
	return 0;
}

static int set_cull(bc_engine *e, bc_bot *b, const char *key, const char *val)
{
	(void)b; (void)key;
	e->cull_personality = !strcmp(val, "voxlap") ? BC_CULL_VOXLAP : BC_CULL_OPENSPADES;
	e->map->cull_personality = e->cull_personality;
	return 1;
}

static int set_archetypes(bc_engine *e, bc_bot *b, const char *key, const char *val)
{
	float w[BC_KINDS_MAX] = { 0 };       /* (only as many as there are kinds are filled) */
	int i;

	(void)b; (void)key;
	if (strlen(val) >= sizeof e->archetypes_text || !bc_kinds_weights(&e->kinds, val, w)) {
		bc_engine_log(e, 2, "archetypes=%s: a name nobody knows", val);
		return 0;
	}
	snprintf(e->archetypes_text, sizeof e->archetypes_text, "%s", val);
	memcpy(e->archetypes, w, sizeof w);
	e->have_archetypes = val[0] != 0;
	for (i = 0; i < e->max_bots; i++)
		if (e->bots[i].used) bc_engine_roll_persona(e, &e->bots[i]);
	return 1;
}

/* the kinds of player as data, from a script: read over the files' */
static int set_archetype_table(bc_engine *e, bc_bot *b, const char *key, const char *val)
{
	bc_kinds t = e->kinds_base;
	char err[160];

	(void)b; (void)key;
	if (!bc_kinds_parse(&t, val, err, sizeof err))
		bc_engine_log(e, 2, "archetype_table: %s: the kinds stay as they were", err);
	else
		bc_engine_use_kinds(e, &t);
	return 1;
}

/* the senses' own numbers, by the key (senses.h) */
static int set_sense(bc_engine *e, bc_bot *b, const char *key, const char *val)
{
	(void)b;
	bc_sense_cfg_set(&e->sense, key, (float)atof(val));
	return 1;
}

/* WHO BUILT WHAT, FOR AN ENGINE THAT CAME LATE (lib_botlink, resync): the
 * blocks standing that players built, as lib_block_filter keeps them,
 * "T:k[.n],k[.n],..." -- team T built the n voxels (1 unsaid) from k on,
 * k = x + 512 y + 262144 z, one after another. Each setting adds to the record
 * (the map clears it); as many as it takes, each one record long. */
static void built_runs(bc_engine *e, const char *val)
{
	char *end;
	long team = strtol(val, &end, 10);
	const char *r = end;

	if ((team != 1 && team != 2) || *r != ':')
		return;
	r++;
	while (*r) {
		long k = strtol(r, &end, 10), n = 1, i;

		if (end == r || k < 0)
			return;
		r = end;
		if (*r == '.') {
			n = strtol(r + 1, &end, 10);
			if (end == r + 1 || n < 1)
				return;
			r = end;
		}
		for (i = 0; i < n; i++) {
			long v = k + i;
			int x = (int)(v % 512), y = (int)(v / 512 % 512), z = (int)(v / 262144);

			if (z < BC_MAP_Z)
				bc_built_set(e->built, x, y, z, (int)team);
		}
		if (*r == ',')
			r++;
		else if (*r)
			return;
	}
}

static int set_built(bc_engine *e, bc_bot *b, const char *key, const char *val)
{
	(void)b; (void)key;
	built_runs(e, val);
	return 1;
}

static int set_zone(bc_engine *e, bc_bot *b, const char *key, const char *val)
{
	/* the whole list, each set: rectangles separated by ";" (one
	 * setting a key: what lib_botlink keeps and sends again to an
	 * engine that comes back is all of it) */
	const char *r = val;

	(void)b; (void)key;
	e->nzones = 0;
	while (r && *r && strcmp(r, "clear")) {
		int x0, y0, x1, y1;
		const char *end = strchr(r, ';');
		char one[96];
		size_t len = end ? (size_t)(end - r) : strlen(r);

		if (len >= sizeof one) len = sizeof one - 1;
		memcpy(one, r, len);
		one[len] = 0;
		if (sscanf(one, "%d %d %d %d", &x0, &y0, &x1, &y1) == 4 && e->nzones < BC_ZONES_MAX) {
			bc_nav_zone *z = &e->zones[e->nzones++];
			int nd = strstr(one, "nodig") != NULL, nb = strstr(one, "nobuild") != NULL, team = 0;
			const char *t = strstr(one, "team ");

			if (t) team = atoi(t + 5);
			memset(z, 0, sizeof *z);
			z->team = (uint8_t)(team == 1 || team == 2 ? team : 0);
			z->x0 = (int16_t)(x0 < x1 ? x0 : x1); z->x1 = (int16_t)(x0 < x1 ? x1 : x0);
			z->y0 = (int16_t)(y0 < y1 ? y0 : y1); z->y1 = (int16_t)(y0 < y1 ? y1 : y0);
			z->z0 = 0; z->z1 = 63;
			{
				const char *zs = strstr(one, " z ");
				int z0, z1;

				if (zs && sscanf(zs + 3, "%d %d", &z0, &z1) == 2) {
					z->z0 = (int8_t)(z0 < z1 ? z0 : z1);
					z->z1 = (int8_t)(z0 < z1 ? z1 : z0);
				}
			}
			z->no_dig = (uint8_t)(nd || !nb);
			z->no_build = (uint8_t)(nb || !nd);
		} else {
			bc_engine_log(e, 2, "zone: \"%.60s\" is not \"x0 y0 x1 y1 [z z0 z1] [nodig] [nobuild] [team N]\" (or no room, %d at most): ignored", one, BC_ZONES_MAX);
		}
		r = end ? end + 1 : NULL;
		while (r && *r == ' ') r++;
	}
	return 1;
}

static int set_protect(bc_engine *e, bc_bot *b, const char *key, const char *val)
{
	int x, y, z;

	(void)b; (void)key;
	if (sscanf(val, "%d %d %d", &x, &y, &z) == 3)
		bc_nav_protect_add(&e->protect, x, y, z);
	return 1;
}

/* ====================================================================== */
/* THE TABLE                                                              */

typedef enum set_as {
	AS_CALL,        /* what `set` makes of it */
	AS_INT,         /* a whole number, an int */
	AS_FLOAT,       /* a number, a float */
	AS_FLOAT_POS,   /* ... and what is not over 0 is 0 */
	AS_ON,          /* a uint8_t: 1 unless the number is 0 */
	AS_OFF,         /* a uint8_t: 1 when the number is 0 */
	AS_WORD         /* a uint8_t: 1 when the value is `word`, else 0 */
} set_as;

typedef struct setting_row {
	const char *key;        /* with "." at its end: the beginning of a key, a name follows */
	uint8_t who;            /* BC_SET_WORLD, _BOT or _EITHER */
	uint8_t as;             /* set_as */
	setter set;             /* AS_CALL */
	size_t at;              /* the others: where in bc_engine (AT) */
	const char *word;       /* AS_WORD */
	void (*then)(bc_engine *e);     /* what else a new value means; or NULL */
} setting_row;

/* a field of bc_engine, which must be of that type */
#define AT(type, field) _Generic(((bc_engine *)0)->field, type: offsetof(bc_engine, field))

/* A row that is a field is kept for `if setting`; one that is a function
 * says so itself. What is not in here is a gamemode's own: kept. */
static const setting_row SETTINGS[] = {
	/* the trees, and what a script brings */
	{ .key = "tree",            .who = BC_SET_EITHER, .set = set_tree },
	{ .key = "item.",           .who = BC_SET_EITHER, .set = set_item },
	{ .key = "extra.",          .who = BC_SET_WORLD,  .set = set_extra },
	{ .key = "fact.",           .who = BC_SET_EITHER, .set = set_fact },
	{ .key = "place.",          .who = BC_SET_EITHER, .set = set_place },
	{ .key = "blueprint.",      .who = BC_SET_WORLD,  .set = set_blueprint },
	/* who the bots are */
	{ .key = "name",            .who = BC_SET_BOT,    .set = set_name },
	{ .key = "level",           .who = BC_SET_BOT,    .set = set_level },
	{ .key = "traits",          .who = BC_SET_EITHER, .set = set_traits },
	{ .key = "archetypes",      .who = BC_SET_WORLD,  .set = set_archetypes },
	{ .key = "archetype_table", .who = BC_SET_WORLD,  .set = set_archetype_table },
	{ .key = "leaders.per",     .who = BC_SET_WORLD,  .as = AS_INT, .at = AT(int, lead_per), .then = leaders_now },
	/* what they know */
	{ .key = "night_vision",    .who = BC_SET_EITHER, .set = set_night_vision },
	{ .key = "knows",           .who = BC_SET_EITHER, .set = set_knows },
	{ .key = "sight",           .who = BC_SET_WORLD,  .set = set_sense },
	{ .key = "fov",             .who = BC_SET_WORLD,  .set = set_sense },
	{ .key = "notice",          .who = BC_SET_WORLD,  .set = set_sense },
	{ .key = "memory",          .who = BC_SET_WORLD,  .set = set_sense },
	{ .key = "relay",           .who = BC_SET_WORLD,  .set = set_sense },
	{ .key = "board",           .who = BC_SET_WORLD,  .set = set_sense },
	{ .key = "noise_secs",      .who = BC_SET_WORLD,  .set = set_sense },
	{ .key = "night.sight",     .who = BC_SET_WORLD,  .set = set_sense },
	{ .key = "night.cone",      .who = BC_SET_WORLD,  .set = set_sense },
	{ .key = "night.reach",     .who = BC_SET_WORLD,  .set = set_sense },
	{ .key = "night.far",       .who = BC_SET_WORLD,  .set = set_sense },
	/* the world and its rules */
	{ .key = "cull",            .who = BC_SET_WORLD,  .set = set_cull },
	{ .key = "water",           .who = BC_SET_WORLD,  .as = AS_WORD, .at = AT(uint8_t, water_lethal), .word = "lethal", .then = forget_unreach },
	{ .key = "water.damage",    .who = BC_SET_WORLD,  .as = AS_FLOAT_POS, .at = AT(float, water_damage), .then = forget_unreach },
	{ .key = "fire",            .who = BC_SET_WORLD,  .as = AS_WORD, .at = AT(uint8_t, hold_fire), .word = "hold" },
	{ .key = "edit",            .who = BC_SET_EITHER, .set = set_edit },
	{ .key = "spend",           .who = BC_SET_WORLD,  .as = AS_INT, .at = AT(int, spend) },
	{ .key = "zone",            .who = BC_SET_WORLD,  .set = set_zone },
	{ .key = "protect",         .who = BC_SET_WORLD,  .set = set_protect },
	{ .key = "built",           .who = BC_SET_WORLD,  .set = set_built },
	/* how they go about */
	{ .key = "plan.greed",      .who = BC_SET_WORLD,  .as = AS_FLOAT, .at = AT(float, plan_greed) },
	{ .key = "plan.cap",        .who = BC_SET_WORLD,  .as = AS_INT, .at = AT(int, plan_cap) },
	{ .key = "plan.share",      .who = BC_SET_WORLD,  .as = AS_ON, .at = AT(uint8_t, plan_share) },
	{ .key = "plan.wait",       .who = BC_SET_WORLD,  .as = AS_WORD, .at = AT(uint8_t, plan_stand), .word = "stand" },
	{ .key = "gaze",            .who = BC_SET_WORLD,  .as = AS_OFF, .at = AT(uint8_t, gaze_off) },
	{ .key = "ping_takers",     .who = BC_SET_WORLD,  .as = AS_INT, .at = AT(int, ping_takers) },
	{ .key = "ping_radius",     .who = BC_SET_WORLD,  .as = AS_FLOAT, .at = AT(float, ping_radius) },
};
enum { ROWS = (int)(sizeof SETTINGS / sizeof SETTINGS[0]) };

const char *bc_settings_key(int i, int *who)
{
	if (i < 0 || i >= ROWS)
		return NULL;
	if (who) *who = SETTINGS[i].who;
	return SETTINGS[i].key;
}

/* a key's row, and in *name what the row's function is given of the key */
static const setting_row *row_of(const char *key, const char **name)
{
	int i;

	for (i = 0; i < ROWS; i++) {
		const char *k = SETTINGS[i].key;
		size_t n = strlen(k);

		if (k[n - 1] == '.' ? !strncmp(key, k, n) : !strcmp(key, k)) {
			*name = k[n - 1] == '.' ? key + n : key;
			return &SETTINGS[i];
		}
	}
	return NULL;
}

/* 1: to be kept */
static int apply(bc_engine *e, bc_bot *b, const setting_row *r, const char *name, const char *val)
{
	void *at = (char *)e + r->at;
	float f;

	switch ((set_as)r->as) {
	case AS_CALL:      return r->set(e, b, name, val);
	case AS_INT:       *(int *)at = atoi(val); break;
	case AS_FLOAT:     *(float *)at = (float)atof(val); break;
	case AS_FLOAT_POS: f = (float)atof(val); *(float *)at = f > 0.0f ? f : 0.0f; break;
	case AS_ON:        *(uint8_t *)at = atoi(val) != 0; break;
	case AS_OFF:       *(uint8_t *)at = atoi(val) == 0; break;
	case AS_WORD:      *(uint8_t *)at = !strcmp(val, r->word); break;
	}
	if (r->then) r->then(e);
	return 1;
}

/* ====================================================================== */
/* the event                                                              */

/* A piece of a setting too long for one record (its `+` taken off):
 * "key#total=first piece", "key=next piece" as often as needed, and
 * "key!=last piece". The whole is applied only when its length is the
 * total said: a piece lost, pieces of another setting or for another
 * bot coming in between, an end with no beginning -- refused and said. */
enum { PART_MAX = 1 << 16 };

static void part_add(bc_engine *e, int pid, const char *text)
{
	const char *eq = strchr(text, '='), *mark;
	char key[64];
	size_t n, kn;
	int first, last;

	if (!eq || eq == text)
		return;
	mark = eq;
	while (mark > text && mark[-1] != '#' && mark[-1] != '!' && mark[-1] >= '0' && mark[-1] <= '9') mark--;
	first = mark > text && mark[-1] == '#';
	last = eq[-1] == '!';
	kn = (size_t)((first ? mark : eq) - text) - (size_t)(first || last);
	if (kn == 0 || kn >= sizeof key)
		return;
	memcpy(key, text, kn);
	key[kn] = 0;
	if (!e->part.buf && !(e->part.buf = malloc(PART_MAX + sizeof key + 2)))
		return;
	if (first) {                /* it says how long the whole is */
		if (e->part.active && !e->part.bad)
			bc_engine_log(e, 2, "%s=: a long value was cut short (%d of %d bytes came): ignored", e->part.key,
			              (int)e->part.len, (int)e->part.want);
		e->part.active = 1;
		e->part.bad = 0;
		e->part.pid = pid;
		e->part.len = 0;
		e->part.want = (size_t)strtoul(mark, NULL, 10);
		strcpy(e->part.key, key);
		if (e->part.want > PART_MAX) {
			bc_engine_log(e, 2, "%s=: %d bytes is too long a value (the most is %d): ignored", key, (int)e->part.want, PART_MAX);
			e->part.bad = 1;
		}
	} else if (!e->part.active || e->part.pid != pid || strcmp(e->part.key, key)) {
		if (last)
			bc_engine_log(e, 2, "%s=: the end of a long value came without its beginning: ignored", key);
		return;
	}
	n = strlen(eq + 1);
	if (!e->part.bad && e->part.len + n <= e->part.want) {
		size_t head = strlen(e->part.key) + 1;

		if (e->part.len == 0)
			snprintf(e->part.buf, sizeof key + 2, "%s=", e->part.key);
		memcpy(e->part.buf + head + e->part.len, eq + 1, n + 1);
		e->part.len += n;
	} else if (!e->part.bad) {
		e->part.len += n;       /* more than it said: counted, and refused below */
	}
	if (!last)
		return;
	e->part.active = 0;
	if (e->part.bad)
		return;
	if (e->part.len != e->part.want) {
		bc_engine_log(e, 2, "%s=: a long value was cut short (%d of %d bytes came): ignored", e->part.key,
		              (int)e->part.len, (int)e->part.want);
		return;
	}
	bc_settings_event(e, pid, e->part.buf);
}

void bc_settings_event(bc_engine *e, int pid, const char *text)
{
	char key[64];
	const char *eq, *val, *name;
	bc_bot *b = pid == BL_NO_PLAYER ? NULL : bc_engine_bot(e, pid);
	const setting_row *r;
	size_t n;

	if (text[0] == '+') {
		part_add(e, pid, text + 1);
		return;
	}
	eq = strchr(text, '=');
	if (!eq || eq == text || (size_t)(eq - text) >= sizeof key)
		return;
	if (pid != BL_NO_PLAYER && !b)
		return;
	n = (size_t)(eq - text);
	memcpy(key, text, n);
	key[n] = 0;
	val = eq + 1;
	r = row_of(key, &name);
	if (b ? !r || r->who == BC_SET_WORLD : r && r->who == BC_SET_BOT)
		return;                 /* everybody's, for one bot; or one bot's, for everybody */
	if (r) {
		if (!apply(e, b, r, name, val))
			return;
	} else if (!bc_engine_setting(e, key)) {
		/* not the engine's: a gamemode's own, for its tree to read */
		bc_engine_log(e, 1, "setting %s: not one the engine knows; kept for a tree's `if setting %s`", key, key);
	}
	keep_setting(e, key, val);
}
