/* ambushmen.h -- who waits in ambush, and what it gets him (for
 * modegames.c)
 *
 * A man is in ambush while the action under way in his tree is
 * `do take_ambush` (going to his spot or waiting on it). am_look() before
 * the step and am_tally() after it give each tick's kills and deaths to
 * the man, in ambush or not; am_game() closes a game: the men who were in
 * ambush a second or more are its AMBUSHERS. am_print() says how many,
 * their man-seconds in ambush, their kills and deaths in ambush and in the
 * whole game.
 *
 * THE SAME MEN ELSEWHERE: a game's men are the same men on another build
 * or other trees over the same seeds (the same seed, the same pid, the
 * same gun and character). `-A file` writes the ambushers, a line a man
 * ("seed pid"); `-P file` reads such a list, and am_print() then says
 * what those men did in this run -- on master, where nobody waits in
 * ambush, what the same men did without the role. */
#ifndef AMBUSHMEN_H
#define AMBUSHMEN_H

#include "backforth.h"

enum { AM_MEN = 64, AM_PICKED = 4096 };

static struct {
	int in[AM_MEN], k0[AM_MEN], d0[AM_MEN];
	double secs[AM_MEN];                    /* this game: in ambush */
	int kills[AM_MEN][2], deaths[AM_MEN][2];   /* this game: [man][in ambush] */
	int men, ambushers, picked_men;
	double amb_s;
	int amb_k[2], amb_d[2];                 /* the ambushers: [in ambush], and all game */
	int pk, pd;                             /* the men of -P */
	FILE *out;
	int picked_n;
	uint32_t picked_seed[AM_PICKED];
	int picked_pid[AM_PICKED];
} am;

static inline int am_in(const bc_bot *b)
{
	char r[64];

	bf_does(b, r, sizeof r);
	return !strncmp(r, "do take_ambush", 14) && (r[14] == 0 || r[14] == ' ');
}

/* -A and -P: 0 when a file cannot be had */
static inline int am_files(const char *write, const char *read)
{
	if (write && !(am.out = fopen(write, "w")))
		return 0;
	if (read) {
		FILE *f = fopen(read, "r");
		unsigned long sd;
		int pid;

		if (!f)
			return 0;
		while (am.picked_n < AM_PICKED && fscanf(f, "%lu %d", &sd, &pid) == 2) {
			am.picked_seed[am.picked_n] = (uint32_t)sd;
			am.picked_pid[am.picked_n++] = pid;
		}
		fclose(f);
	}
	return 1;
}

static inline void am_look(const bs_sim *s, int men)
{
	int i;

	am.men = men < AM_MEN ? men : AM_MEN;
	for (i = 0; i < am.men; i++) {
		const bc_bot *b = bc_engine_bot(s->e, i);

		am.in[i] = s->p[i].alive && b && am_in(b);
		am.k0[i] = s->p[i].kills;
		am.d0[i] = s->p[i].deaths;
	}
}

static inline void am_tally(const bs_sim *s)
{
	int i;

	for (i = 0; i < am.men; i++) {
		am.secs[i] += am.in[i] / 60.0;
		am.kills[i][am.in[i]] += s->p[i].kills - am.k0[i];
		am.deaths[i][am.in[i]] += s->p[i].deaths - am.d0[i];
	}
}

static inline void am_game(uint32_t seed)
{
	int i, j;

	for (i = 0; i < am.men; i++) {
		int k = am.kills[i][0] + am.kills[i][1], d = am.deaths[i][0] + am.deaths[i][1];

		if (am.secs[i] >= 1.0) {
			am.ambushers++;
			am.amb_s += am.secs[i];
			am.amb_k[0] += am.kills[i][1]; am.amb_d[0] += am.deaths[i][1];
			am.amb_k[1] += k; am.amb_d[1] += d;
			if (am.out) fprintf(am.out, "%u %d\n", seed, i);
		}
		for (j = 0; j < am.picked_n; j++)
			if (am.picked_seed[j] == seed && am.picked_pid[j] == i) {
				am.picked_men++;
				am.pk += k; am.pd += d;
			}
	}
	memset(am.secs, 0, sizeof am.secs);
	memset(am.kills, 0, sizeof am.kills);
	memset(am.deaths, 0, sizeof am.deaths);
}

static inline void am_print(void)
{
	printf("ambush: %d men in ambush a second or more, %.0f man-seconds; in ambush %d kills %d deaths, all their games %d kills %d deaths\n",
	       am.ambushers, am.amb_s, am.amb_k[0], am.amb_d[0], am.amb_k[1], am.amb_d[1]);
	if (am.picked_n)
		printf("ambush, the men of the list (-P): %d of %d found, all their games %d kills %d deaths\n", am.picked_men, am.picked_n, am.pk, am.pd);
	if (am.out) fclose(am.out);
}

#endif
