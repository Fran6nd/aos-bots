/* hordegames.c -- how long a man out of reach lasts against the zombies
 *
 *   hordegames [-n seeds] [-s first seed] [-t seconds] [-z zombies]
 *              [-o] [-v] [-m [-d first,growth] [-r crate|men]] [scene]
 *
 *     -n 8     games a scene, each with its own horde (seed, seed + 1, ...)
 *     -s 1     the first game's seed
 *     -t 120   simulated seconds a game, at most (it ends with the man)
 *     -z 20    zombies (30 at most)
 *     -o       zombie_dig off: nobody out of reach may be brought down
 *     -v       every 2 s of each game, what the horde runs
 *     -m       the run instead (the game of waves): a table of its waves,
 *              below; -z and -t do not count there, the mode's rules do
 *     -d 64,24 with -m: the first wave's crate so far off, and so much
 *              farther each wave (without: as the mode has it)
 *     -r crate with -m: all the zombies are the crate's guards while it
 *              lies, or none (men) (without: half of them, as the mode)
 *     scene    only the scenes whose name holds this ("tower 3x3")
 *
 * The scenes are the tests' (sim/zombie_scene.h), the trees those of
 * BC_TREES or ./trees: run it from bot/. For each scene it says how many of
 * the games brought the man down (two voxels, or a hit) and when (median
 * and worst), how many killed him and when, then a game's mean of edits
 * made, actions refused, voxels gone and think time, and the worst think
 * (CPU time, ms). Compare two builds or two trees over the SAME seeds.
 *
 * -m: one wave of the game of waves (zombie_scene.h, THE RUN) by bots of
 * the tree survivor, on flat land and with the sanctuary in a pit: waves 1,
 * 4 and 7 of ten against 1, 3 and 6 of them. How many of the games brought the
 * crate home, when it was first picked up and when it was home (medians),
 * the people dead, the zombies they killed, how often the crate was
 * dropped, how long a zombie was in the sanctuary (all of them together,
 * seconds a game), how many burnt or fell to death, how far from the lying
 * crate a guard of it was on the average (from the 30th second on), and think
 * time as above. */
#include "zombie_scene.h"
#include <unistd.h>

enum { GAMES = 64 };

static int by_time(const void *a, const void *b)
{
	double d = *(const double *)a - *(const double *)b;

	return d < 0 ? -1 : d > 0;
}

/* what the living zombies run: the action under way, how many each */
static void runs(const bs_sim *s)
{
	char name[ZS_MAX][64];
	int count[ZS_MAX], k = 0, i, j;

	for (i = 0; i < s->e->max_bots; i++) {
		const bc_bot *b = &s->e->bots[i];
		int id[64], m;
		bt_node nd;
		char t[64] = "(nothing)";

		if (!b->used || !b->alive) continue;
		m = b->forest && b->bt ? bt_state_running(b->forest, b->bt, b->tree, id, 64) : 0;
		if (m > 0 && bt_forest_node(b->forest, id[m - 1], &nd)) snprintf(t, sizeof t, "%s", nd.text);
		for (j = 0; j < k && strcmp(name[j], t); j++) { }
		if (j == k) {
			memcpy(name[k], t, sizeof t);
			count[k++] = 0;
		}
		count[j]++;
	}
	for (j = 0; j < k; j++) printf("%s%d %s", j ? ", " : "", count[j], name[j]);
}

static zs_result play(bs_sim *s, int secs, int seed, int verbose)
{
	zs_result all = { -1.0, -1.0, 0, 0, 0 };
	float top = s->p[ZS_MAN].body.pos.z;
	int t, gone = 0;

	if (!verbose)
		return zs_play(s, (double)secs);
	for (t = 2; t <= secs && s->p[ZS_MAN].alive; t += 2) {
		zs_result r = zs_play(s, 2.0);

		gone += r.gone;
		if (all.down < 0.0 && (r.dead >= 0.0 || s->p[ZS_MAN].hp < 100 || s->p[ZS_MAN].body.pos.z > top + 2.0f)) all.down = s->time;
		all.dead = r.dead; all.edits = r.edits; all.refused = r.refused; all.gone = gone;
		printf("  seed %d %3d s: man %.0f up, hp %d; %d edits, %d gone: ", seed, t,
		       (double)((float)ZS_G - 2.25f - s->p[ZS_MAN].body.pos.z), s->p[ZS_MAN].hp, s->edits, gone);
		runs(s);
		printf("\n");
	}
	return all;
}

static void when(const double *t, int n, int of)
{
	if (n) printf("%6d/%-2d %5.1f %5.1f", n, of, t[n / 2], t[n - 1]);
	else printf("%6d/%-2d %5s %5s", 0, of, "-", "-");
}

static double median(double *t, int n)
{
	qsort(t, (size_t)n, sizeof *t, by_time);
	return t[(n - 1) / 2];
}

/* first: the first wave's crate so far off, growth more each wave (0: as the
 * mode has it); rise: ZS_BY_* */
static void runs_home(int n, int seed, int verbose, int first, int growth, int rise)
{
	static const int WAVES[] = { 1, 4, 7 }, PEOPLE[] = { 1, 3, 6 };
	int pit, w, m, k;

	printf("%-22s%9s%8s%8s%7s%8s%7s%7s%7s%7s%9s%7s\n", "", "home: of", "taken", "home at", "dead", "killed", "drops", "in", "burnt", "off", "think us", "max ms");
	for (pit = 0; pit < 2; pit++)
		for (w = 0; w < 3; w++)
			for (m = 0; m < 3; m++) {
				zs_run g = { PEOPLE[m], 1, WAVES[w], WAVES[w], pit, 0, first ? first + growth * (WAVES[w] - 1) : 0, rise };
				double taken[GAMES], won[GAMES], in = 0.0, off = 0.0, us = 0.0, worst = 0.0;
				int nt = 0, nw = 0, dead = 0, killed = 0, burnt = 0, drops = 0;

				for (k = 0; k < n; k++) {
					zs_mode r;
					bs_sim *s = zs_wave(&g, (uint32_t)(seed + k), &r);
					zs_tale t;

					if (verbose)
						for (t.over = 5.0; t.over < 60.0 && zs_living(s, 1) ; t.over += 5.0) {
							zs_tell_wave(s, &r, rise, t.over);
							printf("  seed %d %3.0f s: crate %s, %d alive: ", seed + k, s->time, s->intel_holder[1] >= 0 ? "carried" : "lies", zs_living(s, 1));
							runs(s);
							printf("\n");
						}
					t = zs_tell_wave(s, &r, rise, (double)ZS_WAVE);
					if (t.taken >= 0.0) taken[nt++] = t.taken;
					if (t.won >= 0.0) won[nw++] = t.won;
					in += t.in; off += t.off; dead += t.dead; killed += t.killed; burnt += t.burnt; drops += t.drops;
					us += s->think_us / (double)s->thinks;
					if (s->think_max_cpu_us > worst) worst = s->think_max_cpu_us;
					bs_free(s);
				}
				printf("%s wave %d, %d people  %4d/%-3d%8.1f%8.1f%7.1f%8.1f%7.1f%7.1f%7.1f%7.0f%9.0f%7.1f\n", pit ? "pit " : "flat", WAVES[w], PEOPLE[m],
				       nw, n, nt ? median(taken, nt) : -1.0, nw ? median(won, nw) : -1.0, (double)dead / n, (double)killed / n,
				       (double)drops / n, in / n, (double)burnt / n, off / n, us / n, worst / 1000.0);
				fflush(stdout);
			}
}

int main(int argc, char **argv)
{
	int first = 0, growth = 0, rise = ZS_BY_MODE;
	int run = 0, n = 8, seed = 1, secs = 120, horde = ZS_HORDE, dig = 1, verbose = 0, c, i, k;

	while ((c = getopt(argc, argv, "n:s:t:z:ovmd:r:")) != -1)
		switch (c) {
		case 'n': n = atoi(optarg); break;
		case 's': seed = atoi(optarg); break;
		case 't': secs = atoi(optarg); break;
		case 'z': horde = atoi(optarg); break;
		case 'o': dig = 0; break;
		case 'v': verbose = 1; break;
		case 'm': run = 1; break;
		case 'd': sscanf(optarg, "%d,%d", &first, &growth); break;
		case 'r': rise = !strcmp(optarg, "crate") ? ZS_BY_CRATE : !strcmp(optarg, "men") ? ZS_BY_MEN : ZS_BY_MODE; break;
		default:
			fprintf(stderr, "hordegames [-n seeds] [-s first] [-t secs] [-z zombies] [-o] [-v] [-m [-d first,growth] [-r crate|men]] [scene]\n");
			return 2;
		}
	if (n < 1 || n > GAMES || horde < 1 || horde > ZS_MAX) {
		fprintf(stderr, "hordegames: 1 to %d games, 1 to %d zombies\n", GAMES, ZS_MAX);
		return 2;
	}
	if (run) {
		printf("%d games a line, %d s at most\n", n, (int)ZS_WAVE);
		runs_home(n, seed, verbose, first, growth, rise);
		return 0;
	}
	printf("%d games a scene, %d s at most, %d zombies, digging %s\n", n, secs, horde, dig ? "allowed" : "not allowed");
	printf("%-20s%21s%21s%7s%8s%6s%9s%7s\n", "", "down: of   med   max", "dead: of   med   max", "edits", "refused", "gone", "think us", "max ms");
	for (i = 0; i < ZS_SCENES_N; i++) {
		double down[GAMES], dead[GAMES], us = 0.0, worst = 0.0;
		int nd = 0, nk = 0, edits = 0, refused = 0, gone = 0;

		if (optind < argc && !strstr(ZS_SCENES[i].name, argv[optind])) continue;
		for (k = 0; k < n; k++) {
			bs_sim *s = zs_new(&ZS_SCENES[i], horde, dig, (uint32_t)(seed + k));
			zs_result r = play(s, secs, seed + k, verbose);

			if (r.down >= 0.0) down[nd++] = r.down;
			if (r.dead >= 0.0) dead[nk++] = r.dead;
			edits += r.edits; refused += r.refused; gone += r.gone;
			us += s->think_us / (double)s->thinks;
			if (s->think_max_cpu_us > worst) worst = s->think_max_cpu_us;
			bs_free(s);
		}
		qsort(down, (size_t)nd, sizeof *down, by_time);
		qsort(dead, (size_t)nk, sizeof *dead, by_time);
		printf("%-20s", ZS_SCENES[i].name);
		when(down, nd, n);
		when(dead, nk, n);
		printf("%7d%8d%6d%9.0f%7.1f\n", edits / n, refused / n, gone / n, us / n, worst / 1000.0);
		fflush(stdout);
	}
	return 0;
}
