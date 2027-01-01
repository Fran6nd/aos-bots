/* zombie_tower_test.c -- the zombies' reach: a man they have no way up to is
 * brought down, or got at (bot/trees/zombie.bt, a zombie gamemode), or
 * stands when the mode does not let them dig.
 *
 * The horde and what the man stands on are zombie_scene.h's: a pillar of 3
 * to 20, towers 2 and 3 wide, a house, a thick wall, a deck on legs he
 * cannot be seen on from below, a plateau. He is a person and does nothing.
 *
 *   dig on    every one of them: down or hit within REACHED s
 *   dig off   nothing is cut: he is up there as long as the test watches
 *   kept      the server keeps what he is on (its filter says no): the
 *             horde finds out, and does not dig at it for ever
 *   ground    a man on the ground is hit as before: dead in a few s
 *   haven     a man in his sanctuary is nobody to them: the horde does not
 *             go in, nor for him: half of it waits round the crate, half
 *             before the ways out, dry. A step out of it, on a bridge, on the
 *             shore or on the land by it he is dead, and still nobody goes in
 *   guarded   the crate's half keeps by it with a man far off, and goes for
 *             one who comes near, or who has it
 *   carrier   at night, in the dark, a man is not known; with the crate in
 *             his hands he is
 *   run       the survivors' bots fetch the crate and bring it home
 *
 * One horde a scene here; many, with how long each took: tools/hordegames.c. */
#include "zombie_scene.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("  FAILED %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

enum { REACHED = 40, WATCHED = 30, RUNNER_LIMIT = 12 };

static void reached(void)
{
	int i;

	printf("digging allowed, %d zombies:\n", ZS_HORDE);
	for (i = 0; i < ZS_SCENES_N; i++) {
		bs_sim *s = zs_new(&ZS_SCENES[i], ZS_HORDE, 1, 1);
		zs_result r = zs_play(s, (double)REACHED);

		printf("  %-20s down or hit at %.1f s, dead at %.1f s, %d voxels gone\n", ZS_SCENES[i].name, r.down, r.dead, r.gone);
		CHECK(r.down >= 0.0 && r.dead >= 0.0);
		CHECK(s->p[ZS_MAN].shots == 0 && s->vis_refused == 0);
		if (ZS_SCENES[i].h == 0) CHECK(r.gone == 0);
		bs_free(s);
	}
}

static const zs_scene *scene(const char *name)
{
	int i;

	for (i = 0; i < ZS_SCENES_N; i++)
		if (!strcmp(ZS_SCENES[i].name, name)) return &ZS_SCENES[i];
	printf("  no scene \"%s\"\n", name);
	exit(1);
}

static void safe(const char *name)
{
	bs_sim *s = zs_new(scene(name), ZS_HORDE, 0, 1);
	zs_result r = zs_play(s, (double)WATCHED);

	printf("digging not allowed, %s: %d voxels gone, %s\n", name, r.gone, r.down < 0.0 ? "he stands" : "he was got at");
	CHECK(r.down < 0.0 && r.gone == 0 && r.edits == 0);
	bs_free(s);
}

/* the tower is the server's to keep, and it says nothing */
static int asked;
static int keeps(bs_sim *s, int by, int x, int y, int z, int action)
{
	(void)s; (void)by; (void)action;
	if (z >= ZS_G || abs(x - ZS_X) > 2 || abs(y - ZS_Y) > 2) return 1;
	asked++;
	return 0;
}

static void kept(void)
{
	bs_sim *s = zs_new(scene("tower 2x2, 10 high"), ZS_HORDE, 1, 1);
	zs_result r;
	int first;

	s->may_edit = keeps;
	zs_play(s, 60.0);
	first = asked;
	asked = 0;
	r = zs_play(s, 60.0);
	printf("a tower the server keeps: asked for %d times in the first minute, %d in the second\n", first, asked);
	CHECK(s->p[ZS_MAN].hp == 100 && r.dead < 0.0);
	CHECK(first > 0 && asked < first / 4);
	bs_free(s);
}

/* a man on the ground, standing or running; the time the horde takes to
 * kill him (-1: not in `limit` s) */
static double ground_kill(int runs, double limit)
{
	bs_sim *s = bs_new(ZS_G, 16);
	double at = -1.0;
	int i;

	bs_start(s);
	bs_add(s, ZS_MAN, 0, 1, 5, BL_GUN_RIFLE, 1, 300.5f, 256.5f, runs ? 1 : -1, 0);
	for (i = 1; i <= 3; i++) {
		bs_add(s, i, 1, 2, 10, BL_GUN_RIFLE, 100u + (unsigned)i, 325.5f, 250.5f + (float)i * 3.0f, -1, 0);
		bs_set(s, i, "tree=zombie");
		bs_set(s, i, "knows=1");
	}
	bs_set(s, BL_NO_PLAYER, "zombie_dig=on");
	for (i = 0; i < (int)(60 * limit) && at < 0.0; i++) {
		/* he runs west for 4 s, then north for 4 s, and stops (an arena's width) */
		if (runs) {
			double t = s->time;

			s->p[ZS_MAN].ori.x = t < 4.0 ? -1.0f : 0.0f;
			s->p[ZS_MAN].ori.y = t < 4.0 ? 0.0f : -1.0f;
			s->p[ZS_MAN].script_keys = t < 8.0 ? BL_K_FORWARD : 0;
		}
		zs_step(s);
		if (!s->p[ZS_MAN].alive) at = s->time;
	}
	CHECK(s->edits == 0 || !runs);
	bs_free(s);
	return at;
}

static void ground(void)
{
	double still = ground_kill(0, 40.0), runner = ground_kill(1, 60.0);

	printf("a man on the ground: standing, dead after %.1f s; running, after %.1f s\n", still, runner);
	CHECK(still > 0.0 && still < 4.5);      /* as before the dig: 3.5 s */
	CHECK(runner > 0.0 && runner < RUNNER_LIMIT);
}

/* one man who stands so far from the sanctuary's middle, flat or
 * in a pit, through half a wave (a wave of six: 25 zombies) */
static void haven(int pit)
{
	enum { INSIDE, OUTSIDE, ACID };
	static const struct { int x, y, where; const char *name; int bridge; } AT[] = {
		{ 0, 0, INSIDE, "in its middle", 0 }, { -ZS_R, 0, INSIDE, "in its last column", 0 },
		{ -ZS_R - 2, 0, OUTSIDE, "on a bridge, two past it", 1 }, { -11, -11, OUTSIDE, "on the shore", 0 },
		{ -20, -20, OUTSIDE, "on the land past the clearing", 0 }, { -ZS_R, -ZS_R, ACID, "in the acid", 0 },
	};
	int k;

	for (k = 0; k < (int)(sizeof AT / sizeof AT[0]); k++) {
		zs_run g = { 1, 0, 6, 10, pit, 0, 0, ZS_BY_MODE };
		zs_mode r;
		bs_sim *s = zs_wave(&g, 1, &r);
		int x = ZS_X + AT[k].x, y = ZS_Y + AT[k].y, z = 0;
		zs_tale t;

		if (AT[k].bridge) {                     /* he opens it, from its end in the sanctuary */
			int i;

			bc_body_place(&s->p[0].body, s->truth, (float)(ZS_X - ZS_R) + 0.5f, (float)y + 0.5f, ZS_FOOT - 1, 0);
			CHECK(!bc_map_solid(s->truth, x, y, ZS_FOOT - 1));
			for (i = 0; i < ZS_SPAN; i++) zs_wave_step(s, &r, ZS_BY_MODE);
			CHECK(r.bridge[1].laid == ZS_SPAN && bc_map_solid(s->truth, x, y, ZS_FOOT - 1));
			CHECK(!r.bridge[0].laid && !r.bridge[2].laid && !r.bridge[3].laid);
		}
		while (z < BC_MAP_WATER_Z && !bc_map_solid(s->truth, x, y, z)) z++;
		bc_body_place(&s->p[0].body, s->truth, (float)x + 0.5f, (float)y + 0.5f, z, 0);
		t = zs_tell_wave(s, &r, ZS_BY_MODE, 100.0);
		printf("the sanctuary%s, a man %s: %s at %.0f s; %.1f zombie-seconds in it; the guards %.0f from the crate, the others %.0f from its middle; %d burnt\n",
		       pit ? " in a pit" : "", AT[k].name, t.dead ? "dead" : "alive", t.over, t.in, t.off, t.press, t.burnt);
		CHECK(t.in < 1.0);
		if (AT[k].where == INSIDE) CHECK(!t.dead && s->p[0].hp == 100 && t.off < 15.0 && t.press < 32.0 && t.burnt == 0);
		else if (AT[k].where == OUTSIDE) CHECK(t.dead && t.over < 60.0);
		else CHECK(t.dead && t.over < 10.0);
		bs_free(s);
	}
}

static int unhurt(bs_sim *s, int pid) { (void)s; return pid != 0; }

/* a man nothing hurts, `away` from the crate for a minute, or with it in his
 * hands: how far from him its guards are on the average, from the 30th second */
static double guards(int away, int carried)
{
	zs_run g = { 1, 0, 4, 4, 0, 0, 0, ZS_BY_MODE };
	zs_mode r;
	bs_sim *s = zs_wave(&g, 1, &r);
	double sum = 0.0;
	int i, n = 0;

	s->hurts = unhurt;
	bc_body_place(&s->p[0].body, s->truth, s->intel[1].x + (s->intel[1].x < 256.0f ? 1.0f : -1.0f) * (float)away, s->intel[1].y, ZS_FOOT, 0);
	if (carried) s->intel_holder[1] = 0;
	while (s->time < 60.0) {
		zs_wave_step(s, &r, ZS_BY_MODE);
		for (i = ZS_PEOPLE; i < BL_MAX_PLAYERS && s->time > 30.0; i += 2) {
			if (!s->p[i].used || !s->p[i].alive) continue;
			sum += hypotf(zs_at(s, i).x - zs_at(s, 0).x, zs_at(s, i).y - zs_at(s, 0).y);
			n++;
		}
	}
	bs_free(s);
	return n ? sum / n : -1.0;
}

static void guarded(void)
{
	double far = guards(90, 0), near = guards(40, 0), gone = guards(90, 1);

	printf("the crate's guards, from a man 90 from it: %.0f; 40 from it: %.0f; from its carrier: %.0f\n", far, near, gone);
	CHECK(far > 75.0);       /* past the 32 they appear in and the 48 they mind */
	CHECK(near >= 0.0 && near < 10.0);
	CHECK(gone >= 0.0 && gone < 10.0);
}

/* a man in the open at night, his lamp out: dead at (-1: not in 60 s) */
static double in_the_dark(int crate)
{
	zs_run g = { 1, 0, 1, 10, 0, 1, 0, ZS_BY_MODE };
	zs_mode r;
	bs_sim *s = zs_wave(&g, 1, &r);
	double at;

	s->night = 1;
	bs_set(s, BL_NO_PLAYER, "night.sight=1");
	/* a good way off, away from where they wait */
	bc_body_place(&s->p[0].body, s->truth, 2.0f * (float)ZS_X - s->intel[1].x, 2.0f * (float)ZS_Y - s->intel[1].y, ZS_FOOT, 0);
	if (crate) s->intel_holder[1] = 0;
	at = zs_tell_wave(s, &r, ZS_BY_MODE, 60.0).dead ? s->time : -1.0;
	bs_free(s);
	return at;
}

static void carrier(void)
{
	double without = in_the_dark(0), with = in_the_dark(1);

	printf("a man in the dark: %s; with the crate, dead at %.0f s\n", without < 0.0 ? "not found" : "found", with);
	CHECK(without < 0.0);
	CHECK(with > 0.0);
}

/* the survivors' bots, six of them, a first wave and a fourth: home most
 * times (tools/hordegames.c -m: over many) */
static void run_home(void)
{
	enum { GAMES = 3 };
	int k, home = 0;

	for (k = 0; k < 2 * GAMES; k++) {
		zs_run g = { 6, 1, k < GAMES ? 1 : 4, k < GAMES ? 1 : 4, k & 1, 0, 0, ZS_BY_MODE };
		zs_mode r;
		bs_sim *s = zs_wave(&g, (uint32_t)(k + 1), &r);
		zs_tale t = zs_tell_wave(s, &r, ZS_BY_MODE, (double)ZS_WAVE);

		printf("wave %d, six bots: the crate taken at %.0f s, home at %.0f s; %d dead, %d zombies killed\n", g.wave, t.taken, t.won, t.dead, t.killed);
		home += t.won >= 0.0;
		CHECK(t.in < 2.0);
		bs_free(s);
	}
	CHECK(home >= 2 * GAMES - 1);
}

int main(void)
{
	reached();
	safe("platform 10 high");
	safe("pillar 6 high");
	safe("house roof, 8 high");
	safe("plateau, 6 high");
	kept();
	ground();
	haven(0);
	haven(1);
	guarded();
	carrier();
	run_home();
	printf("%d checks, %d failed\n", checks, failed);
	return failed ? 1 : 0;
}
