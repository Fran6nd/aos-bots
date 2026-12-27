/* script_test.c -- the bridge (core/script.h): the names a script gives,
 * whose they are, what is refused. (Through a tree, on the simulated
 * server: engine_test.c, "the bridge".) */
#include <stdio.h>
#include <string.h>

#include "brain.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("  FAILED %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static int said;
static char last[400];

static void on_log(void *ctx, int level, const char *line)
{
	(void)ctx;
	if (level != 2) return;
	said++;
	snprintf(last, sizeof last, "%s", line);
}

static void add(bc_engine *e, int pid, int team)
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
	e->w.players[pid].team = (uint8_t)team;
	e->w.players[pid].state = BL_ALIVE;
}

/* the fact as the bot reads it; -99: none of that name */
static float fact(const bc_bot *b, const char *name)
{
	float v;

	return bc_fact_get(b, name, &v) ? v : -99.0f;
}

/* the x of the place as the bot reads it; -99: none */
static float place(const bc_bot *b, const char *name)
{
	bl_vec3 at;

	return bc_splace_get(b, name, &at) ? at.x : -99.0f;
}

int main(void)
{
	bc_engine_host h;
	bc_engine *e;
	bc_bot *a, *b, *c;
	char name[16];
	int i;

	memset(&h, 0, sizeof h);
	h.log = on_log;
	e = bc_engine_new(&h, 4);
	add(e, 1, 1); add(e, 2, 2); add(e, 3, 0);
	a = bc_engine_bot(e, 1); b = bc_engine_bot(e, 2); c = bc_engine_bot(e, 3);
	said = 0;

	printf("whose a name is: the bot's own, its team's, the world's\n");
	bc_script_fact(e, NULL, "x", "1");
	CHECK(fact(a, "x") == 1.0f && fact(b, "x") == 1.0f && fact(c, "x") == 1.0f);
	bc_script_fact(e, NULL, "x@1", "2");
	CHECK(fact(a, "x") == 2.0f && fact(b, "x") == 1.0f && fact(c, "x") == 1.0f);
	bc_script_fact(e, a, "x", "3");
	CHECK(fact(a, "x") == 3.0f && fact(b, "x") == 1.0f);
	bc_script_fact(e, a, "x", "");                  /* forgotten: its team's again */
	bc_script_fact(e, NULL, "x", "");
	CHECK(fact(a, "x") == 2.0f && fact(b, "x") == -99.0f);
	bc_script_place(e, NULL, "p", "10 20 30");
	bc_script_place(e, NULL, "p@2", "40 20 30");
	bc_script_place(e, a, "p", "50 20 30");
	CHECK(place(a, "p") == 50.0f && place(b, "p") == 40.0f && place(c, "p") == 10.0f);
	bc_script_place(e, a, "p", "");
	CHECK(place(a, "p") == 10.0f && place(a, "q") == -99.0f && said == 0);

	printf("a place that is a player\n");
	e->w.players[2].pos.x = 77.0f;
	bc_script_place(e, NULL, "him", "pid 2");
	CHECK(place(a, "him") == 77.0f);
	e->w.players[2].state = BL_DEAD;
	CHECK(place(a, "him") == -99.0f);
	bc_script_place(e, NULL, "him", "1 2 3");       /* a point again */
	CHECK(place(a, "him") == 1.0f && said == 0);

	printf("what is refused, each said, and changes nothing\n");
	bc_script_fact(e, a, "x@1", "1");               /* a bot's own has no team */
	bc_script_fact(e, NULL, "x@3", "1");
	bc_script_fact(e, NULL, "", "1");
	bc_script_fact(e, NULL, "a_name_of_24_characters_", "1");
	CHECK(said == 4 && strstr(last, "not a name"));
	bc_script_fact(e, NULL, "x@1", "nan");
	bc_script_fact(e, NULL, "x@1", "high");
	CHECK(said == 6 && strstr(last, "not a number") && fact(a, "x") == 2.0f);
	bc_script_place(e, NULL, "p", "pid 300");
	bc_script_place(e, NULL, "p", "1 2");
	CHECK(said == 8 && strstr(last, "neither") && place(a, "p") == 10.0f);
	for (i = 0; i <= BC_BOT_FACTS_MAX; i++) {
		snprintf(name, sizeof name, "f%d", i);
		bc_script_fact(e, a, name, "1");
	}
	CHECK(said == 9 && strstr(last, "no room") && fact(a, "f7") == 1.0f && fact(a, "f8") == -99.0f);
	bc_script_fact(e, a, "f0", "");                 /* a name forgotten makes room */
	bc_script_fact(e, a, "f8", "1");
	CHECK(said == 9 && fact(a, "f8") == 1.0f && fact(a, "f0") == -99.0f);

	printf("a blueprint\n");
	bc_script_blueprint(e, "hut@1", "5 6 7; 5 6 8");
	CHECK(said == 9 && bc_blueprint_get(e->blueprints, "hut@1") != NULL);
	bc_script_blueprint(e, "shed", "nothing");
	CHECK(said == 10 && !strncmp(last, "blueprint.shed: ", 16) && bc_blueprint_get(e->blueprints, "shed") == NULL);
	bc_engine_free(e);
	printf("%d checks, %d failed\n", checks, failed);
	return failed != 0;
}
