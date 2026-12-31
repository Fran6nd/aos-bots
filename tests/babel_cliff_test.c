/* babel_cliff_test.c -- babel: a stair that stands whole, and men who are
 * not at its foot's level: up on a cliff over it, or on the ground under it.
 *
 * ON TOP: a team up on a cliff, its stair whole on the ground below: down,
 * round and up it.
 *
 * The owner (2026-12-28, HaLongBabel): "some bots are not moving on tops",
 * "sometime stairs are completed but bots are still stuck on top". They
 * had a way, on foot: down the far side of the cliff, a drop at a time,
 * and round to the stair. Their search never came to it. With digging
 * allowed and the platform far above, it tried every dig into the cliff
 * first -- 180 000 to 370 000 expansions there, where the way on foot takes
 * 13 000 to 20 000 -- and stopped at its cap, the long one too: the men
 * stood on top, waiting for a route.
 *
 * The world: flat ground at BW_G, each side's tent on a cliff 50 high (x 60
 * to 140, solid); past its south edge, ledges eight lower each, down to the
 * ground: dropped down, not climbed back. Both first stairs stand whole.
 * MEN of team 1 start round their tent, nobody of team 2 about. Within SECS
 * every one of them has come down to the ground, UP_MIN have stood on the
 * platform (raiders go to the other stair, a guard to his stair's foot);
 * nobody dies on the way; and what they searched stays under EXPANSIONS a
 * man (it was 700 000 in 90 s, and one of the ten got down).
 *
 * AT THE BOTTOM: the foot of team 1's stair is up on a mesa 26 high, sheer
 * all round, and its men are on the ground beside it: no way to the foot on
 * foot. They dig or build themselves one: a search for that foot that fails is
 * not to take the place of the goal's own, nor to be made again by each of
 * them for each new goal. */
#include "babel_world.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("  FAILED %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

enum { MEN = 10, SECS = 75, UP_MIN = 3, EXPANSIONS = 120000, TOP = 6, X0 = 60, X1 = 140, Y0 = 170, Y1 = 300, LEDGE = 6 };

static void cliffs(bs_sim *s)
{
	int side, k;

	for (side = 0; side < 2; side++) {
		int x0 = side ? 511 - X1 : X0, x1 = side ? 511 - X0 : X1;

		bs_box(s, x0, Y0, TOP, x1, Y1, BW_G, 1);
		for (k = 1; TOP + 8 * k < BW_G; k++)
			bs_box(s, x0, Y1 + 1 + LEDGE * (k - 1), TOP + 8 * k, x1, Y1 + LEDGE * k, BW_G, 1);
	}
}

static void on_top(void)
{
	bs_sim *s = bs_new(BW_G, MEN + 1);
	bw_stairs st;
	double up_at[MEN], last = 0.0;
	int i, k, up = 0, down = 0, dead = 0, was_down[MEN];
	char d[300];

	printf("babel: %d bots on a cliff, their stair whole on the ground below\n", MEN);
	cliffs(s);
	bw_lay(s, 1, &st);
	s->tent[0].x = 118.5f; s->tent[0].z = (float)TOP - 2.25f;
	s->tent[1].x = 393.5f; s->tent[1].z = (float)TOP - 2.25f;
	CHECK(bw_whole(s, 1, 0, &st));
	CHECK(st.foot[0][0][2] >= BW_G - 1);                  /* on the ground, not up on the cliff */
	bs_start(s);
	bw_settings(s, &st);
	bw_tell(s, &st);
	for (i = 0; i < MEN; i++) {
		bs_add(s, i, 1, 1, 10, i % 2 ? BL_GUN_SMG : BL_GUN_RIFLE, 8200u + (uint32_t)i * 7u,
		       110.5f + 4.0f * (float)(i % 5), 250.5f + 8.0f * (float)(i / 5), 1.0f, 0.0f);
		up_at[i] = -1.0;
		was_down[i] = 0;
	}
	for (k = 0; k < 60 * SECS; k++) {
		if (k % 60 == 0) bw_tell(s, &st);
		bs_step(s);
		for (i = 0; i < MEN; i++) {
			const bs_player *p = &s->p[i];

			if (p->alive && !p->body.airborne && !was_down[i] && bc_body_feet(&p->body) > (float)BW_G - 2.0f) {
				was_down[i] = 1;
				down++;
			}
			if (p->alive && up_at[i] < 0.0 && bc_body_feet(&p->body) < 1.5f && p->body.pos.x > 205.5f && p->body.pos.x < 306.0f) {
				up_at[i] = s->time;
				last = s->time;
				up++;
			}
		}
	}
	for (i = 0; i < MEN; i++) {
		dead += !s->p[i].alive;
		if (!was_down[i] && bc_engine_describe(s->e, i, d, sizeof d))
			printf("    not down: #%d at %.0f %.0f %.0f, %s\n", i, s->p[i].body.pos.x, s->p[i].body.pos.y, s->p[i].body.pos.z + 2.25f, d);
	}
	printf("  down on the ground %d of %d, up on the platform %d, the last at %.0f s; dead %d; %.0f expansions a man\n",
	       down, MEN, up, last, dead, (double)s->e->stats.expansions / MEN);
	CHECK(down == MEN);
	CHECK(up >= UP_MIN);
	CHECK(dead == 0);
	CHECK((double)s->e->stats.expansions / MEN < EXPANSIONS);
	bs_free(s);
}

enum { MESA = 30, LOW_SECS = 120, LOW_UP_MIN = 3, LOW_WAIT = 25 };

static void at_the_bottom(void)
{
	bs_sim *s = bs_new(BW_G, MEN + 1);
	bw_stairs st;
	double last = 0.0;
	int i, k, side, up = 0, planning = 0, lived = 0, was_up[MEN] = { 0 };

	printf("babel: %d bots on the ground, their stair whole up on a mesa\n", MEN);
	for (side = 0; side < 2; side++)
		bs_box(s, side ? 511 - 185 : 100, 235, MESA, side ? 511 - 100 : 185, 276, BW_G, 1);
	bw_lay(s, 1, &st);
	s->tent[0].x = 150.5f; s->tent[0].z = (float)MESA - 2.25f;
	s->tent[1].x = 361.5f; s->tent[1].z = (float)MESA - 2.25f;
	CHECK(bw_whole(s, 1, 0, &st));
	CHECK(st.foot[0][0][2] <= MESA);
	bs_start(s);
	bw_settings(s, &st);
	bw_tell(s, &st);
	for (i = 0; i < MEN; i++)
		bs_add(s, i, 1, 1, 10, i % 2 ? BL_GUN_SMG : BL_GUN_RIFLE, 8200u + (uint32_t)i * 7u,
		       140.5f + 6.0f * (float)(i % 5), 284.5f + 6.0f * (float)(i / 5), 1.0f, 0.0f);
	for (k = 0; k < 60 * LOW_SECS; k++) {
		if (k % 60 == 0) bw_tell(s, &st);
		bs_step(s);
		for (i = 0; i < MEN; i++) {
			const bs_player *p = &s->p[i];

			lived += p->alive;
			planning += p->alive && s->e->bots[i].mv.state == BC_MV_PLANNING;
			if (p->alive && !was_up[i] && bc_body_feet(&p->body) < 1.5f && p->body.pos.x > 205.5f && p->body.pos.x < 306.0f) {
				was_up[i] = 1;
				last = s->time;
				up++;
			}
		}
	}
	printf("  up on the platform %d of %d, the last at %.0f s; waiting for a route %.0f%% of the time; %.0f expansions a man\n",
	       up, MEN, last, 100.0 * planning / lived, (double)s->e->stats.expansions / MEN);
	CHECK(up >= LOW_UP_MIN);
	CHECK(100.0 * planning / lived < LOW_WAIT);
	bs_free(s);
}

int main(void)
{
	on_top();
	at_the_bottom();
	printf("%d checks, %d failed\n", checks, failed);
	return failed != 0;
}
