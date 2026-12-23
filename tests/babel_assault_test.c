/* babel_assault_test.c -- babel.bt's assault: our stair down and theirs up
 * and in use, the most of the team takes theirs down from the ground (the
 * owner: "destroy their tower ... a majority of bots tries to destroy the
 * enemy tower from the ground if no tower. behaviours happens if our tower
 * is destroyed and ennemi keeps capturing / controls the platform for too
 * long").
 *
 * The world: babel_world.h's hills and stairs, ten bots of team 1 on the
 * shipped babel tree, nothing of their stair built; team 2's first stair
 * whole, built by a man of team 2 (the engine's record of who built what)
 * who stands far off and plays no part. What his team did comes first, 45
 * s of it before our men come (our raiders would cut their stair before).
 * Scenes:
 *   - they scored (a capture): of the ten, six -- three in five, rounded up
 *     (`share assault 0.6`) -- and never any other go at their stair with
 *     `destroy`; their climb is cut; and once it is, within 12 s nobody is
 *     at it any more;
 *   - no capture, but their man has held the intel 45 s when our men come
 *     (`they_carried 120 >= 40`): the same;
 *   - nothing scored, nothing held: nobody goes;
 *   - they scored, but our stair is whole: nobody goes. */
#include "babel_world.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("  FAILED %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

enum { MEN = 10, THEM = MEN, SHARE = 6, SECS = 150, BEFORE_SECS = 45 };

/* is it running babel_assault's destroy? */
static int on_assault(const bs_sim *s, int pid)
{
	const bc_bot *b = bc_engine_bot(s->e, pid);
	int id[64], k = b && b->forest && b->bt ? bt_state_running(b->forest, b->bt, b->tree, id, 64) : 0;
	bt_node nd;

	return k > 0 && bt_forest_node(b->forest, id[k - 1], &nd) && strstr(nd.text, "destroy @breach") != NULL;
}

enum { SCORED, HELD, NOTHING, OURS_UP };

/* blocks of their stair taken by a man on it */
static int taken_on_it;

static void on_take(bs_sim *s, int by, int x, int y, int z, int action)
{
	(void)action;
	taken_on_it += by >= 0 && by < MEN && bs_block_team(s, x, y, z) == 2 && on_assault(s, by);
}

typedef struct {
	int men;            /* distinct men that ran it */
	int most;           /* the most at once */
	double cut_at;      /* their climb no longer whole (-1: never) */
	int after_cut;      /* men on it 12 s or more after the cut, the most */
	int taken;          /* blocks of theirs men on it took */
	double first;       /* the first second one was on it, after our men came (-1: never) */
} outcome;

static outcome play(int scene, uint32_t seed)
{
	bs_sim *s = bs_new(BW_G, MEN + 1);
	bw_stairs st;
	uint32_t ran = 0;
	outcome o;
	int i, k;

	memset(&o, 0, sizeof o);
	o.cut_at = o.first = -1.0;
	bw_hills(s);
	bw_lay(s, 0, &st);
	if (scene == OURS_UP)
		for (k = 0; k < st.ncell[0][0]; k++)
			bs_box(s, st.cell[0][0][k][0], st.cell[0][0][k][1], st.cell[0][0][k][2], st.cell[0][0][k][0], st.cell[0][0][k][1], st.cell[0][0][k][2], 1);
	bs_start(s);
	bw_settings(s, &st);
	s->respawn = 5.0;
	bs_add(s, THEM, 0, 2, 5, BL_GUN_RIFLE, 99, 480.5f, 480.5f, -1.0f, 0.0f);
	bs_step(s);                                 /* (the engine knows him and his team) */
	/* their stair, as their man builds it: from the ground up */
	for (k = 0; k < st.ncell[1][0]; k++) {
		const int16_t *c = st.cell[1][0][k];

		bs_built(s, c[0], c[1], c[2], 2);
		bs_block(s, THEM, c[0], c[1], c[2], BL_B_BUILD);
	}
	/* what they did before our men came: a capture, or the intel held
	 * BEFORE_SECS (our raiders would cut their stair before 40 s of it) */
	if (scene == SCORED || scene == OURS_UP)
		s->caps[2]++;
	for (k = 0; k < 60 * BEFORE_SECS; k++) {
		if (scene == HELD) s->intel_holder[0] = THEM;
		if (k % 60 == 0) bw_tell(s, &st);
		bs_step(s);
	}
	taken_on_it = 0;
	s->on_take = on_take;
	for (i = 0; i < MEN; i++)
		bs_add(s, i, 1, 1, 10, i % 2 ? BL_GUN_SMG : BL_GUN_RIFLE, seed * 1000u + (uint32_t)i, 150.5f + (float)(i % 5) * 3.0f,
		       240.5f + (float)(i / 5) * 8.0f, 1.0f, 0.0f);
	for (k = 0; k < 60 * SECS; k++) {
		double now = k / 60.0;

		for (i = 0; i < MEN; i++) s->p[i].blocks = 50;
		if (scene == HELD) s->intel_holder[0] = THEM;  /* he has it still, far off */
		if (k % 60 == 0) bw_tell(s, &st);
		bs_step(s);
		if (k % 30 != 0) continue;
		{
			int on = 0;

			for (i = 0; i < MEN; i++)
				if (s->p[i].alive && on_assault(s, i)) {
					on++;
					ran |= 1u << i;
				}
			if (on > o.most) o.most = on;
			if (on && o.first < 0.0) o.first = now;
			if (o.cut_at < 0.0 && !bw_whole(s, 2, 0, &st)) o.cut_at = now;
			if (o.cut_at >= 0.0 && now - o.cut_at >= 12.0 && on > o.after_cut) o.after_cut = on;
		}
	}
	for (i = 0; i < MEN; i++) o.men += (int)(ran >> i & 1);
	o.taken = taken_on_it;
	bs_free(s);
	return o;
}

int main(void)
{
	static const char *const NAME[] = { "they scored", "they hold the intel", "nothing scored or held", "they scored, our stair whole" };
	int scene;

	printf("babel: our stair down, theirs whole and in use -- %d of %d go for it\n", SHARE, MEN);
	for (scene = SCORED; scene <= OURS_UP; scene++) {
		outcome o = play(scene, 7u);

		printf("  %s: %d distinct men on it, %d at once at most, the first at %.0f s; their climb cut at %.0f s, %d on it 12 s after; %d blocks of it taken by them\n",
		       NAME[scene], o.men, o.most, o.first, o.cut_at, o.after_cut, o.taken);
		if (scene == SCORED || scene == HELD) {
			CHECK(o.men == SHARE);              /* the share, and the same men: never another */
			CHECK(o.most >= SHARE / 2);         /* a crowd at it, not one */
			CHECK(o.cut_at >= 0.0);             /* their climb came down */
			CHECK(o.taken > 0);                 /* and they took it down */
			CHECK(o.cut_at < 0.0 || o.after_cut == 0);     /* and they left it then */
		} else {
			CHECK(o.men == 0);
		}
	}
	printf("%d checks, %d failed\n", checks, failed);
	return failed != 0;
}
