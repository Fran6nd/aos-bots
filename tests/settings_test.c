/* settings_test.c -- the table of settings (core/settings.h): every key of
 * it is taken, for whom it may be sent and for nobody else; what is in no
 * row is kept for a tree; what a bad value does, setting by setting */
#include <stdio.h>
#include <string.h>

#include "settings.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("  FAILED %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static int unknown_n, refused_n;        /* "not one the engine knows"; the level-2 lines */

static void on_log(void *ctx, int level, const char *line)
{
	(void)ctx;
	unknown_n += strstr(line, "not one the engine knows") != NULL;
	refused_n += level == 2;
}

/* as the host sends it */
static void set(bc_engine *e, int pid, const char *text)
{
	union { bl_record r; char b[BL_RECORD_MAX + sizeof(bl_record)]; } u;
	size_t n = strlen(text);

	memset(&u, 0, sizeof u);
	u.r.type = BL_EV_SET;
	u.r.pid = (uint8_t)pid;
	u.r.size = (uint16_t)(sizeof u.r + n);
	memcpy(u.b + sizeof u.r, text, n);
	bc_engine_event(e, &u.r);
}

static void add(bc_engine *e, int pid)
{
	union { bl_record r; char b[sizeof(bl_record) + sizeof(bl_ev_bot)]; } u;
	bl_ev_bot ev;

	memset(&u, 0, sizeof u);
	memset(&ev, 0, sizeof ev);
	ev.level = 5;
	ev.seed = 100u + (uint32_t)pid;
	u.r.type = BL_EV_BOT;
	u.r.pid = (uint8_t)pid;
	u.r.size = (uint16_t)sizeof u;
	memcpy(u.b + sizeof u.r, &ev, sizeof ev);
	bc_engine_event(e, &u.r);
}

static bc_engine *fresh(void)
{
	bc_engine_host h;
	bc_engine *e;

	memset(&h, 0, sizeof h);
	h.log = on_log;
	e = bc_engine_new(&h, 4);
	add(e, 3);
	add(e, 7);
	unknown_n = refused_n = 0;
	return e;
}

#define ALL BL_NO_PLAYER

static void test_every_key(void)
{
	bc_engine *e = fresh();
	const char *key, *other;
	int i, j, who = -1, kept = 0;

	printf("every key of the table\n");
	for (i = 0; (key = bc_settings_key(i, &who)) != NULL; i++) {
		char text[80];

		CHECK(key[0] && strlen(key) < sizeof e->settings[0].key);
		CHECK(who == BC_SET_WORLD || who == BC_SET_BOT || who == BC_SET_EITHER);
		for (j = 0; j < i; j++) {               /* one row takes a key, never two */
			size_t n = strlen(other = bc_settings_key(j, NULL)), m = strlen(key);

			CHECK(strcmp(key, other) && !(other[n - 1] == '.' && !strncmp(key, other, n)) &&
			      !(key[m - 1] == '.' && !strncmp(other, key, m)));
		}
		/* a plain key of everybody's is kept; no known key is ever
		 * taken for a gamemode's own */
		snprintf(text, sizeof text, "%s%s=1", key, key[strlen(key) - 1] == '.' ? "thing" : "");
		if (!strcmp(key, "archetypes")) snprintf(text, sizeof text, "archetypes=camper:1");
		set(e, 3, text);
		CHECK(bc_engine_setting(e, key) == NULL);       /* one bot's is not */
		set(e, ALL, text);
		CHECK(unknown_n == 0);
		CHECK((bc_engine_setting(e, key) != NULL) == (who == BC_SET_WORLD && key[strlen(key) - 1] != '.'));
		kept += bc_engine_setting(e, key) != NULL;
	}
	printf("  %d keys, %d of them kept for a tree's `if setting`\n", i, kept);
	CHECK(i > 40 && kept == e->nsettings);
	CHECK(bc_settings_key(i, &who) == NULL && bc_settings_key(-1, &who) == NULL);
	/* the senses' rows are the senses' own keys */
	for (i = 0; (key = bc_settings_key(i, NULL)) != NULL; i++)
		if (!strncmp(key, "night.", 6) || !strcmp(key, "sight") || !strcmp(key, "fov") || !strcmp(key, "notice") ||
		    !strcmp(key, "memory") || !strcmp(key, "relay") || !strcmp(key, "board") || !strcmp(key, "noise_secs")) {
			bc_sense_cfg c = e->sense;

			CHECK(bc_sense_cfg_set(&c, key, 1.0f));
		}
	bc_engine_free(e);
}

static void test_unknown(void)
{
	bc_engine *e = fresh();
	char text[128];

	printf("a key of no row, and what is no setting\n");
	set(e, ALL, "intel=fetch");
	CHECK(unknown_n == 1 && !strcmp(bc_engine_setting(e, "intel"), "fetch"));
	set(e, ALL, "intel=guard");                     /* said once */
	CHECK(unknown_n == 1 && !strcmp(bc_engine_setting(e, "intel"), "guard"));
	set(e, 3, "tents=defend");                      /* for one bot: nothing */
	CHECK(unknown_n == 1 && bc_engine_setting(e, "tents") == NULL);
	set(e, ALL, "sights=5");                        /* longer or shorter than a key is another key */
	set(e, ALL, "sigh=5");
	set(e, ALL, "item=5");
	CHECK(unknown_n == 4 && e->sense.sight == 128.0f);
	set(e, ALL, "spend");
	set(e, ALL, "=5");
	set(e, 9, "spend=5");                           /* there is no bot 9 */
	snprintf(text, sizeof text, "%070d=1", 0);      /* a key too long */
	set(e, ALL, text);
	CHECK(unknown_n == 4 && refused_n == 0 && e->nsettings == 4 && e->spend == 50);
	bc_engine_free(e);
}

static void test_for_whom(void)
{
	bc_engine *e = fresh();
	bc_bot *a = bc_engine_bot(e, 3), *b = bc_engine_bot(e, 7);

	printf("for everybody, for one bot\n");
	set(e, 3, "spend=9"); set(e, 3, "water=lethal"); set(e, 3, "zone=1 1 2 2"); set(e, 3, "sight=9");
	CHECK(e->spend == 50 && !e->water_lethal && e->nzones == 0 && e->sense.sight == 128.0f);
	set(e, ALL, "level=9"); set(e, ALL, "name=Bob");
	CHECK(a->level == 5 && b->level == 5 && !a->name[0]);
	set(e, 3, "level=9"); set(e, 3, "name=Bob");
	CHECK(a->level == 9 && a->persona.level == 9 && b->level == 5 && !strcmp(a->name, "Bob") && !b->name[0]);
	set(e, 7, "knows=1"); set(e, 7, "night_vision=1");
	CHECK(!a->knows && b->knows == 1 && !a->night_vision && b->night_vision);
	set(e, 3, "knows=shown");                       /* 0, 1 or who shows himself; any other word is 0 */
	CHECK(a->knows == 2 && b->knows == 1);
	set(e, 3, "knows=show");
	CHECK(a->knows == 0);
	set(e, ALL, "knows=shown");
	CHECK(a->knows == 2 && b->knows == 2);
	set(e, ALL, "knows=1"); set(e, ALL, "night_vision=0");
	CHECK(a->knows && b->knows && !a->night_vision && !b->night_vision);
	set(e, 7, "edit=all");
	CHECK(a->edit == -1 && b->edit == 3 && !e->may_dig && !e->may_build);
	set(e, ALL, "edit=dig");
	CHECK(b->edit == 3 && e->may_dig && !e->may_build);
	set(e, 3, "fact.x=2");
	CHECK(!strcmp(a->facts[0].name, "x") && !b->facts[0].name[0] && !e->facts[0].name[0]);
	bc_engine_free(e);
}

static void test_values(void)
{
	bc_engine *e = fresh();
	bc_bot *a = bc_engine_bot(e, 3);

	printf("values, good and bad\n");
	CHECK(e->spend == 50 && e->lead_per == 5 && e->plan_greed == 1.5f && e->plan_cap == 8000 && e->plan_share == 1 &&
	      e->ping_takers == 2 && e->ping_radius == 40.0f && !e->gaze_off && !e->plan_stand && !e->hold_fire);
	/* numbers: read as atoi and atof read them, so no number is 0 */
	set(e, ALL, "spend=12"); set(e, ALL, "plan.cap=300"); set(e, ALL, "ping_takers=4");
	set(e, ALL, "plan.greed=1.25"); set(e, ALL, "ping_radius=20.5");
	CHECK(e->spend == 12 && e->plan_cap == 300 && e->ping_takers == 4 && e->plan_greed == 1.25f && e->ping_radius == 20.5f);
	set(e, ALL, "spend=many"); set(e, ALL, "ping_radius="); set(e, ALL, "ping_takers=-3");
	CHECK(e->spend == 0 && e->ping_radius == 0.0f && e->ping_takers == -3);
	CHECK(!strcmp(bc_engine_setting(e, "spend"), "many"));
	e->lead_at = 5.0;
	set(e, ALL, "leaders.per=3");
	CHECK(e->lead_per == 3 && e->lead_at == 0.0);
	/* on, off and words: any other word is the other */
	set(e, ALL, "plan.share=0"); set(e, ALL, "gaze=0"); set(e, ALL, "plan.wait=stand"); set(e, ALL, "fire=hold");
	CHECK(!e->plan_share && e->gaze_off == 1 && e->plan_stand == 1 && e->hold_fire == 1);
	set(e, ALL, "plan.share=7"); set(e, ALL, "gaze=2"); set(e, ALL, "plan.wait=run"); set(e, ALL, "fire=hol");
	CHECK(e->plan_share == 1 && !e->gaze_off && !e->plan_stand && !e->hold_fire);
	/* the water: what had no way to it is asked again */
	e->unreach[1][2].until = 9.0;
	set(e, ALL, "water=lethal");
	CHECK(e->water_lethal == 1 && e->unreach[1][2].until == 0.0);
	e->unreach[1][2].until = 9.0;
	set(e, ALL, "water.damage=2.5");
	CHECK(e->water_damage == 2.5f && e->unreach[1][2].until == 0.0);
	set(e, ALL, "water.damage=-4");
	CHECK(e->water_damage == 0.0f);
	set(e, ALL, "water.damage=nan");
	CHECK(e->water_damage == 0.0f);
	set(e, ALL, "night.sight=1"); set(e, ALL, "fov=90");
	CHECK(e->sense.night_sight == 1 && e->sense.fov_deg == 90.0f);
	set(e, 3, "level=0");
	CHECK(a->level == 1);
	/* refused, said, and nothing changed */
	CHECK(refused_n == 0);
	set(e, ALL, "archetypes=nobody:1");
	CHECK(refused_n == 1 && !e->have_archetypes && bc_engine_setting(e, "archetypes") == NULL);
	{
		/* the mix: a weight for each kind there is, and nothing left in
		 * the room for more -- as set, and read again over a new table */
		char err[160];
		int i, junk = 0;

		set(e, ALL, "archetypes=camper:2");
		CHECK(e->have_archetypes && e->archetypes[BC_A_CAMPER] == 2.0f);
		for (i = e->kinds.n; i < BC_KINDS_MAX; i++) junk += e->archetypes[i] != 0.0f;
		memset(e->archetypes, 1, sizeof e->archetypes);
		CHECK(bc_engine_kinds(e, "", err, sizeof err) && e->archetypes[BC_A_CAMPER] == 2.0f);
		for (i = e->kinds.n; i < BC_KINDS_MAX; i++) junk += e->archetypes[i] != 0.0f;
		CHECK(e->kinds.n < BC_KINDS_MAX && junk == 0);
	}
	set(e, ALL, "zone=10 10 20 20 nodig; here");
	CHECK(refused_n == 2 && e->nzones == 1 && e->zones[0].no_dig && !e->zones[0].no_build);
	set(e, ALL, "zone=clear");
	CHECK(refused_n == 2 && e->nzones == 0);
	set(e, ALL, "traits=no_such:2");
	set(e, ALL, "blueprint.x=nothing");
	set(e, ALL, "fact.x=high");
	CHECK(refused_n == 5);
	set(e, ALL, "protect=here"); set(e, ALL, "built=9:1");
	CHECK(refused_n == 5 && unknown_n == 0);
	bc_engine_free(e);
}

int main(void)
{
	test_every_key();
	test_unknown();
	test_for_whom();
	test_values();
	printf("%d checks, %d failed\n", checks, failed);
	return failed != 0;
}
