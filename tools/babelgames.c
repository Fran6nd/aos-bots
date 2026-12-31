/* babelgames.c -- many games of babel on the simulated server, as a table
 *
 *   babelgames [-n games] [-s first seed] [-t seconds] [-b bots a team]
 *              [-g guns] [-k kind] [-u] [-C] [-R] [-A team] [-m map.vxl] [-S stairs] [-c secs] [-v] [-w word]
 *
 *     -n 16    games, each with its own bots (seed, seed + 1, ...)
 *     -s 11    the first game's seed
 *     -t 300   simulated seconds a game
 *     -b 20    bots a team, level 10
 *     -g rifle the guns they carry: rifle, smg, shotgun, or mix (of each five
 *              of a team, two rifles, two SMGs and a shotgun)
 *     -k straight  the kind of the stairs (babel_stairs): straight, or
 *              corridor (walled on both sides), or spiral (round a pillar,
 *              by the platform's edge)
 *     -C       a sheer cliff on each side, 24 to 56 columns from the platform,
 *              its top 2 to 14 down, on rows beside the platform's (drawn from the seed, the sides mirrored),
 *              and five of each team spawn on it: whether they get to the
 *              platform from up there (the line `cliff`)
 *     -u       each team's first stair is UP when the game starts; without
 *              it they build from nothing
 *     -R       a roof on each side over every row a stair may take, which a
 *              straight one or a corridor runs into halfway up: ground where
 *              only a spiral fits
 *     -A 1     team 1 alone, the other held far off (-A 2: team 2): how long
 *              the building itself takes
 *     -m FILE  a real map (.vxl); without it the tests' generated hills
 *     -S FILE  the stairs as the gamemode itself lays them there, whatever
 *              -k: what dev/babel-stairs.lua --say <kinds> <map.vxl> wrote
 *              (without it a real map's are on the tests' rows, room or not)
 *     -c 20    a person of team 1 at its spawn calls every that many
 *              seconds "Destroy this" on a structure of theirs -- their
 *              stair, as it is (caller.h); -c 0: he stands there and calls
 *              nothing (the table to read a calling one against); without
 *              it there is no such man
 *     -v       a line a game too
 *     -w WORD  the story of every turn back (backforth.h) in which an action
 *              with that in it was run: what he ran, from where to where
 *
 * The world is the tests' (sim/babel_world.h, held to the real scripts by
 * tests/babel_world_test.lua), the trees those of BC_TREES or ./trees: run
 * it from bot/. What babel's bots do is said from this table, over 16 games
 * or more, never from one game: the same change that wins one loses the
 * next. Two builds or two trees are compared over the SAME seeds:
 *
 *   BC_TREES=/tmp/trees build/bin/babelgames -n 32 > b; diff a b
 *
 * What it says, over all the games:
 *   stairs    of the teams, how many had a whole stair -- by its steps --
 *             and when the first was; the steps of the best stair at the
 *             end (a share of it); and how many had one whole to its every
 *             voxel (a corridor's walls too: steps up to the platform with
 *             walls unfinished behind them count in the first, not here);
 *   cliff     (-C) lives begun up on the cliff, how many of those men stood on
 *             the platform without having gone down to the land first, how
 *             many went down, and the blocks laid in the air off every
 *             stair's blueprint (walkways: bridge_to's, a perch's, a route's);
 *   play      captures (and by team), kills, the intel picked up, a team's
 *             first man on the platform;
 *   cuts      stairs cut -- 5 steps or more of a team's gone at once --, by
 *             whom and by what: the other team's raiders (who run
 *             dig_weakest) with the spade or a grenade, anybody else's
 *             grenade, a route's dig, another dig, a round (a bot's rounds
 *             wear blocks: brain_sim.h); or its own team;
 *   shoot_out man-seconds running it (babel.bt's gunner, an SMG), the
 *             blocks its rounds broke and the voxels that fell with them
 *             (the collapse each answered), how many of those were stair
 *             cuts, the men who died running it;
 *   assault   babel.bt's babel_assault (a team's stair down, theirs whole
 *             and in use: the most of the team takes it down): the team-
 *             games and team-seconds of its situation as this tool reads it
 *             (the tree's trigger, its share aside), the men running it --
 *             man-seconds, spells begun, distinct men a team-game, blocks of
 *             theirs taken, their stairs cut, their climb down while one was
 *             on it, deaths on it --, both teams' captures and kills from
 *             the situation's first moment to the game's end, and what its
 *             men (those on it once in the game) ran in the situation when
 *             alive and not on it;
 *   camp      by gun, man-seconds in `camp` and the kills and deaths of
 *             men camping and not (campgun.h);
 *   held fire an enemy in sight and in the gun's reach and no round for 2 s
 *             and more: why, what of him showed, by gun, distance and what
 *             the bot ran; and the rounds fired with the aim on a point of
 *             a man behind a block (holdfire.h);
 *   stranded  man-seconds stranded (`stranded`, or on its way out: get_out)
 *             by gun, and the blocks put off every blueprint (no stair, no
 *             link, no order: what a route builds, a walkway, a cover) by
 *             gun, and how many of those on a way out; then spell by spell:
 *             where each began (the platform, a stair, a tower area, the
 *             ground outside), what they ran and where, what they ran as it
 *             began, how long and how it ended, and the seconds a game.
 *             BG_STRANDED=<secs> prints each of at least that many seconds
 *             on stderr: where, after what, how far it got from there;
 *   joined    the walkways from a team's stairs (`join`: <stair>.join): the
 *             team-games with one whole at some time and when, how many
 *             laid and their blocks, the team-seconds one stood or was
 *             unfinished, and the men on them;
 *   rounds    blocks rounds broke, by who built them: the other team, or
 *             nobody (the map's, the world's) -- never the shooter's own;
 *             and where nobody's were: the platform, the hills (a column
 *             solid down to the bottom), the rest (a laid stair's);
 *   built     the blocks standing at the end that a player built, and
 *             the bytes lib_botlink would tell an engine attaching then
 *             (the settings built=: bs_built_lines);
 *   falls     deaths by falling: whether the floor was still there, or who
 *             took it and by what; of those with the floor still there,
 *             what he ran as he left it and how: by a route's step (which
 *             kind), by the skill's own walk (a fight's dodging, a cover's
 *             last step), a jump, or standing (pushed: a hit, a body); of
 *             those whose floor his own team took, what the man who took it
 *             ran then (its tree and leaf) -- "a route's dig" is any dig of
 *             a man with a route in hand, whatever made it (a spade's
 *             swing in a fight too); and of those with the floor still
 *             there: whether his route was dropped while he was in the air
 *             (as stale: the map changed under the steps ahead), what
 *             killed him (the water; the fall alone, at full health; wounded
 *             by a shot in the 10 s before; wounded otherwise), and whether
 *             the floor he left was gone by his death; a route's jumps:
 *             how many, how many missed (landed 3 or more below the step's
 *             end, or died in the air), how many of those died, and how far
 *             the missed who lived dropped, and what the missed ran as they
 *             took off and how (the same words as a fall's), high up or not; how many were taken off high
 *             up, and the engine's plans and replans. BG_FALLS=1 prints
 *             each of them on stderr: where he left from, the step he was
 *             on and whether its end held a floor (in the truth and in the
 *             engine's map, then and at his death), where he died, where he
 *             stood; and of every fall, where he stood as he left his floor
 *             (stood_where: a stair's step -- its top or under it, the walls
 *             beside it --, a wall's top, the band, the platform, the
 *             ground, a block on no stair; a man beside him or not), off
 *             the side or along the stairs, and whether the floor was gone;
 *   up high   man-minutes 12 voxels or more over the ground, for falls to be
 *             set against: more men up there fall more;
 *   stale     the engine's own count (TREES' stale: engine.c), its mean,
 *             the worst game, the longest stretch and what the bot ran;
 *   back and forth   time spent walking back over one's own ground, on a
 *             stair (3 voxels or more over the ground), on the platform and
 *             on the ground, and what they ran out and back (backforth.h
 *             says what that is and what it misses);
 *   builders  while a team's stair is not whole: its parts free at once,
 *             its men on build_part, and what those are at -- a part claimed
 *             and at hand, on the way to one (named, a route), one named
 *             and no route, none --; and what the stair's builders (the
 *             tree babel_stair_up) run when they hold no part (its guard
 *             at the top: no part they could take); the climb's edge of
 *             its `stair` (its next step: the first part left that a body
 *             stands on, as build_part has it): a second at a time, claimed
 *             by a man within 5 of it or farther, named only, free, or held
 *             back (no face, a body in it, a part under it to come); and
 *             its claims, where the man was as he took it (how far, on
 *             what, in its line or outside its walls, below or level) and
 *             how each ended (laid, he died, let go);
 *   while a team's stair is not whole, what its living men ran: the action
 *             with the tree it is written in;
 *   by team   in the games where one team had a whole stair and the other
 *             not, the one against the other: builders at once (men alive
 *             running build_part or brace), blocks laid on its stairs and
 *             lost from them, its stairs cut, its men dead, its best stair
 *             a minute at a time (-v: each game's two teams);
 *   levels    a second at a time, the men off their stairs by level --
 *             level with their better stair's foot, over it or under it by
 *             more than a harmless drop, with a walk to it or cut off --,
 *             while a stair of theirs is whole and while none is, and what
 *             those over it or cut off ran (levels.h; -v: each game's men over a
 *             whole stair, by team);
 *   first part  when each team had laid the first part of a stair;
 *   raiders   lives of the men who run dig_weakest: how long, how near the
 *             other stair's weakest step they came, how they ended. */
#include "babel_world.h"
#include "backforth.h"
#include "campgun.h"
#include "holdfire.h"
#include "caller.h"
#include "levels.h"
#include <unistd.h>

enum { MEN = 2 * 32, WHAT = 400, GAMES = 256 };

typedef struct { char name[96]; int n; } tally;
static tally what[WHAT];
static int whats, what_all;
static int team_n, all_n, whole_n, up_n, pick_n, caps, caps_by[2], kills, kills_by[2], falls, lives, life_near[3], life_shot, life_fell, part_still;
static double whole_s[GAMES * 2], all_s[GAMES * 2], share, up_s, stale_s[GAMES], longest, life_s, cap_g[GAMES], alive_s, unfinished_s;
static char longest_why[160];
static const char *const kind_name[] = { "straight", "corridor", "spiral" };   /* bw_stairs' kinds */
static int kind;                            /* -k */
static int alone;                           /* -A: this team alone */
static const char *stairs_said;             /* -S: a file of stairs, as dev/babel-stairs.lua --say writes them */
/* -C: the cliff (team 1's: x0, y0, its top z; team 2's mirrored) */
enum { CLIFF_W = 16, CLIFF_MEN = 5 };
static int cliffs, cliff_at[3], cliff_lives, cliff_over, cliff_down, cliff_air;
static struct { uint32_t life; int done; } cliff_man[MEN];
static double high_s, plat_s, lived_s;

/* WHO TOOK A VOXEL, and with what */
enum { H_SPADE, H_NADE, H_OTHER_NADE, H_ROUTE, H_OTHER, H_ROUND, HOWS };
static const char *const HOW[HOWS] = { "a raider's spade", "a raider's grenade", "another's grenade", "a route's dig", "another dig", "a round" };
static int round_breaks[2];                 /* blocks rounds broke: nobody's, the other team's */
/* WHO BUILT WHAT, AT THE END: the blocks standing that a player built (the
 * record lib_block_filter keeps), a game: the sum, the most; and the bytes
 * lib_botlink would tell an engine that attaches then (bs_built_lines) */
static long built_sum, built_bytes, built_bytes_most;
static int built_most;

static void no_line(void *ctx, const char *line) { (void)ctx; (void)line; }
static double so_secs;                      /* shoot_out: man-seconds running it */
static double strand_s[3];                  /* stranded: man-seconds by gun (`stranded`, and on a way out) */
static int off_blocks[3], out_blocks[3];    /* blocks put off every blueprint, by gun; of them on a way out (get_out) */

static float cliff_x(int team, int in) { return team == 1 ? (float)(cliff_at[0] + in) + 0.5f : 511.5f - (float)(cliff_at[0] + in); }

/* the cliffs, before the stairs are laid (beside the rows a stair may take:
 * 241 to 270) */
static void cliff_put(bs_sim *s, uint32_t seed)
{
	static const int ROW[4] = { 205, 221, 274, 290 };
	bc_rng r;
	int x;

	bc_rng_seed(&r, seed, 0x636c6966);       /* "clif" */
	cliff_at[0] = 205 - CLIFF_W - (int)bc_rng_range(&r, 24.0f, 56.99f);
	cliff_at[1] = ROW[(int)bc_rng_range(&r, 0.0f, 3.99f)];
	cliff_at[2] = (int)bc_rng_range(&r, 2.0f, 14.99f);
	for (x = cliff_at[0]; x < cliff_at[0] + CLIFF_W; x++) {
		bs_box(s, x, cliff_at[1], cliff_at[2], x, cliff_at[1] + CLIFF_W - 1, BW_G, 1);
		bs_box(s, 511 - x, cliff_at[1], cliff_at[2], 511 - x, cliff_at[1] + CLIFF_W - 1, BW_G, 1);
	}
	memset(cliff_man, 0, sizeof cliff_man);
}

/* -R: GROUND WHERE NO STRAIGHT STAIR FITS: a roof on four pillars over every
 * row a stair may take, each side, from 186 to 194: the men walk under it,
 * and a stair running out from the platform passes through it halfway up
 * (its own team may break nothing there) */
static int roofs;

static void roof_put(bs_sim *s)
{
	int side, i;

	for (side = 0; side < 2; side++) {
		int x0 = side ? 511 - 194 : 186, x1 = x0 + 8;

		bs_box(s, x0, 236, 16, x1, 275, 17, 1);
		for (i = 0; i < 4; i++)
			bs_box(s, i & 1 ? x1 : x0, i & 2 ? 275 : 236, 18, i & 1 ? x1 : x0, i & 2 ? 275 : 236, BW_G, 1);
	}
}

/* the cliff's men, a tick: a life begun up there ends on the platform, on
 * the land (4 or more under the cliff's top), or neither */
static void cliff_look(const bs_sim *s, int team_size)
{
	int i;

	for (i = 0; i < 2 * team_size; i++) {
		const bs_player *p = &s->p[i];
		float feet = bc_body_feet(&p->body);

		if (i % team_size >= CLIFF_MEN || !p->alive)
			continue;
		if (cliff_man[i].life != p->life) {
			cliff_man[i].life = p->life;
			cliff_man[i].done = 0;
			cliff_lives++;
		}
		if (cliff_man[i].done || p->body.airborne)
			continue;
		if (feet > (float)cliff_at[2] + 4.0f) { cliff_man[i].done = 1; cliff_down++; }
		else if (feet < 1.5f && p->body.pos.x > 205.5f && p->body.pos.x < 306.5f && p->body.pos.y > 239.5f && p->body.pos.y < 272.5f) {
			cliff_man[i].done = 1; cliff_over++;
		}
	}
}

/* a block put in the air (nothing within 4 under it) by a man who was not
 * building a part or a link */
static void cliff_block(const bs_sim *s, int pid, int x, int y, int z)
{
	char d[300];
	int k;

	for (k = 1; k <= 4; k++)
		if (bc_map_in(x, y, z + k) && bc_map_solid(s->truth, x, y, z + k)) return;
	if (!cliffs || !bc_engine_describe(s->e, pid, d, sizeof d) || strstr(d, "build_part") || strstr(d, "brace"))
		return;
	cliff_air++;
}

/* each block a bot puts: off every team's blueprint (no stair, no link, no
 * order), by the putter's gun, and whether he was on a way out */
static void put_off(bs_sim *s, int pid, int x, int y, int z, uint32_t color)
{
	const bc_bot *b = bc_engine_bot(s->e, pid);
	int g = s->p[pid].gun >= 0 && s->p[pid].gun < 3 ? s->p[pid].gun : 0;

	(void)color;
	cliff_block(s, pid, x, y, z);
	if (bc_nav_protect_has(bc_parts_for(s->e, 1), x, y, z) || bc_nav_protect_has(bc_parts_for(s->e, 2), x, y, z))
		return;
	off_blocks[g]++;
	out_blocks[g] += b && b->mv.out;
}
static int so_blocks, so_fell, so_died, so_cuts;     /* ...blocks its rounds broke, the voxels that fell with them, men dead running it */
static int round_where[3];                  /* nobody's of them: the platform, the hills (solid down to the bottom), the rest (a laid stair's) */
typedef struct { double at; int by, how, x, y; char ran[80]; } taken;     /* ran: what the bot that took it ran then */
enum { TAKEN = 16 };
static taken took[TAKEN];                   /* the last ones, a ring */
static int tooks;
static bf_man trail[MEN];
static int threw_raiding[MEN];              /* the last grenade he threw, he threw as a raider */
static int cut_by[2][HOWS], cut_unknown;    /* [0: the other team, 1: its own] */
static int fell_kept, fell_gone[3][HOWS], fell_unknown;     /* [himself, a mate, an enemy] */
static int kept_kind[4];
static int jumps[4];
static int jumps_high;               /* of the route's jumps, those taken off 12 or more above the ground */
static double replans_n, plans_n;    /* the engine's own counts, all games */                /* a route's JUMP or RUNJUMP taken off on: all, landed 3 or more below its end (missed), of them dead in the air, their drop in voxels summed */
static int kept_lost[3];            /* the same falls: a route at take-off lost in the air as stale, lost otherwise, kept (or none) */           /* the same falls: in the water, the fall alone at full health, wounded by a shot in the 10 s before, wounded otherwise */
static int kept_gone[2];            /* the same falls: the floor he left gone by his death [0 still there, 1 gone] */

typedef struct { char name[72][100]; int n[72], count; } tallies;
static tallies left_how;            /* falls with the floor still there: what he ran as he left it, how */
static tallies stood_how;           /* falls: where he stood as he left his floor (stood_where) */
static tallies own_how;             /* falls whose floor his own team took: what that man ran as he took it */
static tallies miss_how;            /* a route's jumps missed (dead in the air or not): what he ran as he took off, how, and whether high up */

static void tally_add(tallies *t, const char *name)
{
	int i;

	for (i = 0; i < t->count && strcmp(t->name[i], name); i++) { }
	if (i == 72) return;
	if (i == t->count) snprintf(t->name[t->count++], sizeof t->name[0], "%.99s", name);
	t->n[i]++;
}

/* the `most` commonest of t, under its title */
static void tally_print(const tallies *t, const char *title, int most)
{
	int order[72], i, j, c;

	for (i = 0; i < t->count; i++) order[i] = i;
	for (i = 1; i < t->count; i++)
		for (j = i; j > 0 && t->n[order[j]] > t->n[order[j - 1]]; j--) { c = order[j]; order[j] = order[j - 1]; order[j - 1] = c; }
	printf("%s\n", title);
	for (i = 0; i < t->count && i < most; i++) printf("    %4d  %s\n", t->n[order[i]], t->name[order[i]]);
}

/* WHERE A MAN STOOD as he left his floor (fx, fy, fz: the voxel under
 * him): the platform; a step of a stair -- his own team's or theirs, its
 * top as it stands (bw_top), under it or over it (a step with a gap under
 * it), and the walls beside it at his feet' height (a corridor's: 0, 1 or
 * 2) --; a stair's wall top (a corridor's wall stood on); the band between
 * a team's two stairs; the ground; else a block on none of these, built
 * (a route's, a pillar, a bridge); and whether a man stood within 1.5 of
 * him then. Into out. */
static void stood_where(const bs_sim *s, const bw_stairs *st, int i, int fx, int fy, int fz, char *out, size_t n)
{
	const bs_player *p = &s->p[i];
	int t, w, j, near = 0;
	char a[80] = "";

	for (j = 0; j < MEN; j++)
		near += j != i && s->p[j].alive && fabsf(s->p[j].body.pos.x - p->body.pos.x) < 1.5f &&
		        fabsf(s->p[j].body.pos.y - p->body.pos.y) < 1.5f && fabsf(bc_body_feet(&s->p[j].body) - bc_body_feet(&p->body)) < 2.5f;
	if (fx >= 206 && fx <= 305 && fy >= 240 && fy <= 271)
		snprintf(a, sizeof a, "the platform");
	for (t = 1; t <= 2 && !a[0]; t++)
		for (w = 0; w < 2 && !a[0]; w++) {
			int k, top = bw_top(s, t, w, st);
			const char *whose = p->team == t ? "own" : "their";

			for (k = 0; k < st->n[t - 1][w] && (bw_step(st, t, w, k)[0] != fx || bw_step(st, t, w, k)[1] != fy || bw_step(st, t, w, k)[2] != fz); k++) ;
			if (k < st->n[t - 1][w])
				snprintf(a, sizeof a, "%s stair %d, a step %s, walls %d", whose, w + 1,
				         top < 0 || k < top ? "over its top" : k == top ? "its top" : k - top <= 2 ? "1-2 under its top" : "3+ under its top",
				         bw_solid(s, fx, fy - 1, fz - 1) + bw_solid(s, fx, fy + 1, fz - 1));
			else if (bw_cell(st, t, w, fx, fy, fz))
				snprintf(a, sizeof a, "%s stair %d, %s", whose, w + 1, st->kind == BW_CORRIDOR ? "a wall's top" : "no step of it");
		}
	if (!a[0])
		snprintf(a, sizeof a, "%s", fz >= bw_ground(s, fx, fy) ? "the ground"
		                           : bw_cell(st, 1, 2, fx, fy, fz) || bw_cell(st, 2, 2, fx, fy, fz) ? "the band" : "a block on no stair");
	snprintf(out, n, "%.70s; %s", a, near ? "a man beside" : "alone");
}

/* STRANDED, SPELL BY SPELL: one begins as `stranded` comes to hold and ends
 * when it has not for a second, at his death or at the game's end. Where he
 * was as it began (the ground by whose tower area it is in), and what he
 * ran the tick before; how long, how far he got from there, how it ended;
 * and what he ran and where, by the second. */
typedef struct { double from, last; float x, y, far; int k; char where[60], before[60]; } sr_spell;
static sr_spell sr_now[MEN];
static tallies sr_ran, sr_before, sr_ended;
static struct { char where[60]; int n; double secs; } sr_len[24];
static int sr_n;
static double sr_game[GAMES];

static void sr_where(const bs_sim *s, const bw_stairs *st, int i, char *out, size_t n)
{
	const bc_body *b = &s->p[i].body;
	int x = (int)floorf(b->pos.x), y = (int)floorf(b->pos.y), z = (int)floorf(bc_body_feet(b) + 0.5f), t, team = s->p[i].team;
	char w[100];

	z = bc_map_floor_at_or_below(s->truth, x, y, z < 0 ? 0 : z);
	stood_where(s, st, i, x, y, z, w, sizeof w);
	w[strcspn(w, ",;")] = 0;
	if (strcmp(w, "the ground")) {
		snprintf(out, n, "%.59s", w);
		return;
	}
	t = y < 240 || y > 271 ? 0 : x >= 128 && x <= 225 ? 1 : x >= 286 && x <= 383 ? 2 : 0;
	snprintf(out, n, "the ground, %s", !t ? "in no tower area" : t == team ? "own tower area" : "their tower area");
}

static void sr_end(int i, const char *how)
{
	sr_spell *q = &sr_now[i];
	char l[100];
	double d = q->last - q->from;
	int k;

	if (q->from < 0.0) return;
	snprintf(l, sizeof l, "%-6s %s", d < 5 ? "< 5 s" : d < 20 ? "5-20" : d < 60 ? "20-60" : "60+", how);
	tally_add(&sr_ended, l);
	for (k = 0; k < sr_n && strcmp(sr_len[k].where, q->where); k++) { }
	if (k < 24) {
		if (k == sr_n) snprintf(sr_len[sr_n++].where, sizeof sr_len[0].where, "%s", q->where);
		sr_len[k].n++;
		sr_len[k].secs += d;
	}
	if (getenv("BG_STRANDED") && d >= atof(getenv("BG_STRANDED")))
		fprintf(stderr, "stranded #%d %.0f s from %.0f s at %.0f %.0f, %s, after %s: got %.0f away, %s\n", i, d, q->from, (double)q->x, (double)q->y,
		        q->where, q->before, (double)q->far, how);
	q->from = -1.0;
}

static int by_time(const void *a, const void *b) { double d = *(const double *)a - *(const double *)b; return d < 0 ? -1 : d > 0; }
static int by_count(const void *a, const void *b) { return ((const tally *)b)->n - ((const tally *)a)->n; }

/* the tree a line of the trees' text is written in: the last "tree <name>:"
 * at or over it (in the forest every tree is opened in place in the root) */
static void tree_at(int line, char *out, size_t n)
{
	static char *text;
	const char *p;
	int l = 1;

	if (!text) text = bs_trees();
	snprintf(out, n, "?");
	for (p = text; p && l <= line; l++) {
		if (!strncmp(p, "tree ", 5)) snprintf(out, n, "%.*s", (int)strcspn(p + 5, ":\n"), p + 5);
		p = strchr(p, '\n');
		if (p) p++;
	}
}

/* what a bot runs: the action (or wait) under way, and its tree */
static void runs(const bc_bot *b, char *out, size_t n)
{
	int id[64], k = b->forest && b->bt ? bt_state_running(b->forest, b->bt, b->tree, id, 64) : 0;
	bt_node nd;
	char tree[48];

	snprintf(out, n, "(nothing)");
	if (k > 0 && bt_forest_node(b->forest, id[k - 1], &nd)) {
		tree_at(nd.line, tree, sizeof tree);
		snprintf(out, n, "%-18s %s", tree, nd.text);
	}
}

static void sr_look(const bs_sim *s, const bw_stairs *st, int i, const bc_bot *b, double now)
{
	sr_spell *q = &sr_now[i];
	const bc_v3 *at = &s->p[i].body.pos;
	float dx, dy;
	char r[60], w[60], l[100];

	if (q->from < 0.0) {
		q->from = now; q->x = at->x; q->y = at->y; q->far = 0.0f; q->k = 0;
		sr_where(s, st, i, q->where, sizeof q->where);
		tally_add(&sr_before, q->before);
	}
	q->last = now;
	dx = at->x - q->x; dy = at->y - q->y;
	if (sqrtf(dx * dx + dy * dy) > q->far) q->far = sqrtf(dx * dx + dy * dy);
	if (q->k++ % 60) return;
	runs(b, r, sizeof r);
	sr_where(s, st, i, w, sizeof w);
	snprintf(l, sizeof l, "%-46.46s %.50s", r, w);
	tally_add(&sr_ran, l);
}

static void count(const char *name)
{
	int i;

	what_all++;
	for (i = 0; i < whats && strcmp(what[i].name, name); i++) { }
	if (i == WHAT) return;
	if (i == whats) snprintf(what[whats++].name, sizeof what[0].name, "%s", name);
	what[i].n++;
}

static int raiding(const bc_bot *b)
{
	char r[96];

	if (!b) return 0;
	runs(b, r, sizeof r);
	return strstr(r, "do dig_weakest") != NULL;
}

static int shooting_out(const bc_bot *b)
{
	char r[96];

	if (!b) return 0;
	runs(b, r, sizeof r);
	return strstr(r, "do shoot_out") != NULL;
}

/* THE ASSAULT (babel.bt's babel_assault: a team's stair down, theirs
 * whole and in use, the most of the team at it). The situation, as this
 * tool sees it a second: the team's stair not whole and theirs whole (the
 * truth's), and the other team, as the engine counts it (bc_tally), scored
 * in the last 180 s or held the intel 40 s of the last 120 -- the tree's
 * trigger, its share aside. Team-games it arose in and its team-seconds;
 * the men running the tree babel_assault: man-seconds, spells begun, the
 * distinct men a team-game, the blocks they took, their stairs they cut
 * (5 steps or more at once), the times the other's climb came down while
 * one of them was on it, and their deaths on it; and from the situation's
 * first moment to the game's end, both teams' captures and kills. */
static int as_games, as_cuts, as_blocks, as_died, as_spells, as_downs, as_men_most, as_team_games;
static double as_sit_s, as_man_s, as_men_sum;
static int as_caps[2], as_kills[2];         /* [0: the team in it, 1: the other] */
static tallies as_else;                     /* in the situation, its men (on it once this game) alive and not on it: what they ran, a second */

static int assaulting(const bc_bot *b)
{
	char r[96];

	if (!b) return 0;
	runs(b, r, sizeof r);
	return !strncmp(r, "babel_assault ", 14);
}

static void on_take(bs_sim *s, int by, int x, int y, int z, int action)
{
	const bc_bot *b = by >= 0 && by < MEN ? bc_engine_bot(s->e, by) : NULL;
	taken *t = &took[tooks++ % TAKEN];

	if (s->round_take && shooting_out(b)) {
		/* (before the map has it: what its loss drops) */
		so_blocks++;
		so_fell += bc_cull_would_drop(s->truth, s->cull, x, y, z, -1, -1, -1);
	}

	if (s->round_take && bs_block_team(s, x, y, z) == 0) {
		int zz = z + 1;

		while (zz < BW_G && bw_solid(s, x, y, zz)) zz++;
		round_where[z == 1 && x >= 206 && x <= 305 && y >= 240 && y <= 271 ? 0 : zz >= BW_G ? 1 : 2]++;
	}
	as_blocks += assaulting(b);
	t->at = s->time; t->by = by; t->x = x; t->y = y;
	if (b) runs(b, t->ran, sizeof t->ran);
	else snprintf(t->ran, sizeof t->ran, "(not a bot)");
	if (action == BL_B_GRENADE) t->how = b && threw_raiding[by] ? H_NADE : H_OTHER_NADE;
	else t->how = s->round_take ? H_ROUND : !b ? H_OTHER : b->mv.has_route ? H_ROUTE : raiding(b) ? H_SPADE : H_OTHER;
}

/* the last thing taken within `secs`, the nearest to (x, y) of them; NULL */
static const taken *took_near(double now, double secs, float x, float y)
{
	const taken *best = NULL;
	float bd = 1e30f;
	int i;

	for (i = 0; i < TAKEN && i < tooks; i++) {
		float dx = (float)took[i].x - x, dy = (float)took[i].y - y, d = dx * dx + dy * dy;

		if (now - took[i].at > secs || d >= bd) continue;
		bd = d;
		best = &took[i];
	}
	return best;
}

/* BY TEAM, a game: [team] */
typedef struct { double builders, dead, laid, lost, cuts, kills; double step[6]; } team_game;
enum { TG_ONE_WHOLE, TG_OTHER, TG_SIDES };
static team_game tg_sum[TG_SIDES];          /* the one with a whole stair, the other: one-whole games */
static int tg_games, tg_left_won;

static void tg_add(team_game *a, const team_game *b)
{
	int k;

	a->builders += b->builders; a->dead += b->dead; a->laid += b->laid; a->lost += b->lost; a->cuts += b->cuts; a->kills += b->kills;
	for (k = 0; k < 6; k++) a->step[k] += b->step[k];
}

static void tg_print(const char *who, const team_game *g, double n, double secs)
{
	printf("  %-24s builders at once %.1f; blocks laid %.0f, lost %.0f; stairs cut %.1f; men dead %.1f at once; kills %.0f; best stair at 1..5 min:",
	       who, g->builders / n / secs, g->laid / n, g->lost / n, g->cuts / n, g->dead / n / secs, g->kills / n);
	{
		int k;

		for (k = 1; k <= 5; k++) printf(" %.0f%%", 100 * g->step[k] / n);
	}
	printf("\n");
}

/* BUILDERS AND REPAIRS: while a team's stair is not whole, the parts it
 * could put at once (as build_part asks: not there, a solid face beside
 * it, no part of the stair still to come under it) against its men on
 * build_part; after a cut, its 30 s */
static double bq_free, bq_builders, bq_secs, bq_over;
/* the same seconds: the men on build_part, by what they are at -- a part
 * claimed and at hand, one named and a route to it, one named and no
 * route, none --; and what the stair's builders (its tree, babel_stair_up)
 * run when they hold no part */
static double bq_at[4];
static tallies bq_idle;
static double rp_cuts, rp_back, rp_dist, rp_dist_n, rp_idle, rp_on, rp_secs;

/* a part free now, as build_part asks (skill_part.c): not there, a solid
 * face beside it, and no earlier part of its blueprint still to come under
 * it in its column (waits_on_below) */
/* every voxel of one of a team's stairs there (a corridor's walls too) */
static int every_voxel(const bs_sim *s, const bw_stairs *st, int t, int w)
{
	int j;

	for (j = 0; j < st->ncell[t][w]; j++)
		if (!bw_solid(s, st->cell[t][w][j][0], st->cell[t][w][j][1], st->cell[t][w][j][2])) return 0;
	return st->ncell[t][w] > 0;
}

/* STAIRS JOINED (`join`: "<stair>.join@<team>"): the walkways, by which
 * stair; the team-games with one whole at some time, when, their blocks,
 * the team-seconds one stood, those one laid stood cut or unfinished, and
 * the man-seconds and distinct men (a team-game) on one's floors */
static int jo_team_games, jo_blocks, jo_laid, jo_game = -1;
static double jo_at, jo_whole_s, jo_open_s, jo_man_s, jo_men;
static double jo_first[2];
static uint64_t jo_on[2];
static const bc_blueprint *jo_bp(const bs_sim *s, int t, int w)
{
	char n[24];

	snprintf(n, sizeof n, "stair%s.join@%d", w ? "2" : "", t + 1);
	return s->e->blueprints ? bc_blueprint_get(s->e->blueprints, n) : NULL;
}

/* levels: what the men over their stair, or cut off from it, ran */
static tallies lv_what[2];
static const bs_sim *lv_sim;
static void lv_ran(int man, int whole, int at)
{
	static const char *const NO_ROUTE[] = { "no route: none asked", "no route: planning", "no route", "at its goal", "no way" };
	const bc_bot *b = bc_engine_bot(lv_sim->e, man);
	char r[96], l[160];

	if (!b) return;
	runs(b, r, sizeof r);
	snprintf(l, sizeof l, "%.80s%s%s%s  (%s)", r, b->mv.has_route ? "" : "  (", b->mv.has_route ? "" : NO_ROUTE[b->mv.state],
	         b->mv.has_route ? "" : ")", LV_NAME[at]);
	tally_add(&lv_what[whole], l);
}

static double fp_s;                         /* first part: when, summed, and by how many teams */
static int fp_n;

static void joins_look(const bs_sim *s, int game, double now)
{
	static uint32_t had[2][2];
	int t, w, k;

	if (game != jo_game) {
		jo_game = game;
		memset(had, 0, sizeof had);
		memset(jo_on, 0, sizeof jo_on);
		jo_first[0] = jo_first[1] = -1.0;
	}
	for (t = 0; t < 2; t++) {
		int whole = 0, open = 0;

		for (w = 0; w < 2; w++) {
			const bc_blueprint *bp = jo_bp(s, t, w);

			if (!bp) continue;
			if (had[t][w] != bp->hash) { had[t][w] = bp->hash; jo_laid++; jo_blocks += bp->n; }
			for (k = 0; k < bp->n && bw_solid(s, bp->cells[k].x, bp->cells[k].y, bp->cells[k].z); k++) { }
			if (k == bp->n) whole = 1; else open = 1;
		}
		jo_whole_s += whole; jo_open_s += open;
		if (whole && jo_first[t] < 0.0) { jo_first[t] = now; jo_team_games++; jo_at += now; }
	}
}

static void joins_man(const bs_sim *s, int i)
{
	const bs_player *p = &s->p[i];
	int t = p->team - 1, w, k, x = (int)floorf(p->body.pos.x), y = (int)floorf(p->body.pos.y);

	for (w = 0; w < 2; w++) {
		const bc_blueprint *bp = jo_bp(s, t, w);

		for (k = 0; bp && k < bp->n; k++)
			if (bp->cells[k].floor && bp->cells[k].x == x && bp->cells[k].y == y && fabsf(bc_body_feet(&p->body) - (float)bp->cells[k].z) < 0.5f) {
				jo_man_s += 1.0;
				if (!(jo_on[t] >> i & 1)) { jo_on[t] |= (uint64_t)1 << i; jo_men += 1.0; }
				return;
			}
	}
}

static int bq_part_free(const bs_sim *s, const bw_stairs *st, int team, int w, int i)
{
	static const int F[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
	const int16_t *c = st->cell[team - 1][w][i];
	int d, j, face = 0;

	if (bw_solid(s, c[0], c[1], c[2]))
		return 0;
	for (d = 0; d < 6 && !face; d++)
		face = bw_solid(s, c[0] + F[d][0], c[1] + F[d][1], c[2] + F[d][2]);
	if (!face)
		return 0;
	for (j = 0; j < i; j++) {
		const int16_t *u = st->cell[team - 1][w][j];

		if (u[0] == c[0] && u[1] == c[1] && u[2] > c[2] && !bw_solid(s, u[0], u[1], u[2]))
			return 0;
	}
	return 1;
}

static int bq_free_parts(const bs_sim *s, const bw_stairs *st, int team)
{
	int w, i, n = 0;

	for (w = 0; w < 3; w++)
		for (i = 0; i < st->ncell[team - 1][w]; i++)
			n += bq_part_free(s, st, team, w, i);
	return n;
}


/* THE CLIMB'S EDGE of a team's `stair` blueprint, as the engine has it
 * (its map, its blueprint, its men's slots; skill_part.c's build_part
 * says the same in its own words): the first part left -- not solid, not
 * marked bad -- that a body stands on (a floor or the riser under one: the
 * climb's next step; a corridor's wall is none). Its state a second:
 * claimed (a slot naming it, claimed within 2 s) by a man within 5 of it
 * or farther; named only (a man on his way); free; or held back -- no
 * solid face beside it, a body in it, a part still to come under it in
 * its column. And each claim of it: where the man was when he took it,
 * how it ended. -1 for none. */
enum { ED_NEAR, ED_FAR, ED_NAMED, ED_FREE, ED_NOFACE, ED_BODY, ED_BELOW, ED_STATES };
static double ed_secs[ED_STATES], ed_all;
static tallies ed_claims;
static double ed_held, ed_held_far;
static struct { int edge, holder, close; double t0; char where[64]; } ed_cl[2];

static int ed_stood_on(const bc_blueprint *bp, int x, int y, int z)
{
	int i, part = 0;

	if (!bp->floors)
		return 1;
	for (i = 0; i < bp->n; i++) {
		const bc_bp_cell *c = &bp->cells[i];

		if (c->x != x || c->y != y)
			continue;
		if (c->floor && (c->z == z || c->z == z - 1))
			return 1;
		part |= c->z == z;
	}
	return !part;
}

static int ed_edge(const bs_sim *s, const bc_blueprint *bp)
{
	int i;

	for (i = 0; i < bp->n; i++) {
		const bc_bp_cell *c = &bp->cells[i];

		if (!bc_map_solid(s->e->map, c->x, c->y, c->z) && s->e->now >= c->bad_until && ed_stood_on(bp, c->x, c->y, c->z))
			return i;
	}
	return -1;
}

static float ed_dist(const bs_player *p, const bc_bp_cell *c)
{
	float dx = (float)c->x + 0.5f - p->body.pos.x, dy = (float)c->y + 0.5f - p->body.pos.y, dz = (float)c->z + 0.5f - p->body.pos.z;

	return sqrtf(dx * dx + dy * dy + dz * dz);
}

/* where a man is, against the part: how far, on what, in which line, how high */
static void ed_where(const bs_sim *s, const bs_player *p, const bc_blueprint *bp, const bc_bp_cell *c, char *out, size_t n)
{
	int fx = (int)floorf(p->body.pos.x), fy = (int)floorf(p->body.pos.y), fz = (int)floorf(bc_body_feet(&p->body) + 0.5f);
	int lat = abs(fy - c->y), dz = fz - c->z, i, on = -1;
	float d = ed_dist(p, c);

	for (i = 0; i < bp->n && on < 0; i++)
		if (bp->cells[i].x == fx && bp->cells[i].y == fy && bp->cells[i].z == fz) on = i;
	snprintf(out, n, "%s, %s, %s, %s", d <= 3.0f ? "within 3" : d <= 5.0f ? "3-5" : d <= 10.0f ? "5-10" : "past 10",
	         p->body.airborne ? "in the air" : !bw_solid(s, fx, fy, fz) ? "nothing under" : on < 0 ? "on no part of it"
	         : ed_stood_on(bp, fx, fy, fz) ? "on its step" : "on its wall",
	         lat == 0 ? "in its line" : lat == 1 ? "a wall's line" : "outside its walls", dz > 3 ? "below" : dz < -1 ? "above" : "level");
}

static void ed_end(bs_sim *s, int t, const bc_blueprint *bp)
{
	char r[100];
	const bc_bp_cell *c;
	int h = ed_cl[t].holder;

	if (h < 0)
		return;
	c = &bp->cells[ed_cl[t].edge];
	snprintf(r, sizeof r, "%.50s | %s%s", ed_cl[t].where, ed_cl[t].close ? "" : "never within 3, ",
	         bc_map_solid(s->e->map, c->x, c->y, c->z) ? "laid" : !s->p[h].alive ? "he died" : "let go");
	tally_add(&ed_claims, r);
	ed_cl[t].holder = -1;
}

/* a team's edge, every 10 ticks while its stair is not whole */
static void ed_look(bs_sim *s, int t, int men, int whole)
{
	char bn[16], want[40];
	const bc_blueprint *bp;
	const bc_bp_cell *c;
	int e, i, holder = -1, named = 0, j, below = 0, face = 0;
	float d = 0.0f;
	static const int F[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };

	snprintf(bn, sizeof bn, "stair@%d", t + 1);
	if (!s->e->blueprints || !(bp = bc_blueprint_get(s->e->blueprints, bn)))
		return;
	e = whole ? -1 : ed_edge(s, bp);
	if (e >= 0) {
		snprintf(want, sizeof want, "%s#%d", bn, e);
		for (i = 0; i < men; i++) {
			const bc_bot *b = bc_engine_bot(s->e, i);

			if (!b || !s->p[i].alive || strcmp(b->slot.name, want))
				continue;
			if (s->e->now - b->slot.at <= 2.0)
				holder = i;
			else
				named = 1;
		}
	}
	if (ed_cl[t].holder >= 0 && (ed_cl[t].holder != holder || ed_cl[t].edge != e))
		ed_end(s, t, bp);
	if (e < 0)
		return;
	c = &bp->cells[e];
	if (holder >= 0) {
		d = ed_dist(&s->p[holder], c);
		if (ed_cl[t].holder < 0) {
			ed_cl[t].holder = holder; ed_cl[t].edge = e; ed_cl[t].close = 0; ed_cl[t].t0 = s->time;
			ed_where(s, &s->p[holder], bp, c, ed_cl[t].where, sizeof ed_cl[t].where);
		}
		ed_cl[t].close |= d <= 3.0f;
		ed_held += 10.0 / 60.0;
		ed_held_far += d > 5.0f ? 10.0 / 60.0 : 0.0;
	}
	for (j = 0; j < 6 && !face; j++)
		face = bc_map_solid(s->e->map, c->x + F[j][0], c->y + F[j][1], c->z + F[j][2]);
	for (j = 0; j < e && !below; j++)
		below = bp->cells[j].x == c->x && bp->cells[j].y == c->y && bp->cells[j].z > c->z &&
		        !bc_map_solid(s->e->map, bp->cells[j].x, bp->cells[j].y, bp->cells[j].z);
	ed_secs[holder >= 0 ? (d <= 5.0f ? ED_NEAR : ED_FAR) : named ? ED_NAMED : !face ? ED_NOFACE
	        : bc_body_in(s->e, NULL, c->x, c->y, c->z) ? ED_BODY : below ? ED_BELOW : ED_FREE] += 10.0 / 60.0;
	ed_all += 10.0 / 60.0;
}

/* the guns a team carries, over and over */
static const uint8_t *guns;
static int nguns;

static int pick_guns(const char *name)
{
	static const uint8_t of[5] = { BL_GUN_RIFLE, BL_GUN_SMG, BL_GUN_SHOTGUN, BL_GUN_RIFLE, BL_GUN_SMG };
	static const char *const names[3] = { "rifle", "smg", "shotgun" };
	int i;

	guns = of; nguns = 5;
	if (!strcmp(name, "mix")) return 1;
	for (nguns = 1, i = 0; i < 3; i++)
		if (!strcmp(name, names[i])) { guns = of + i; return 1; }
	return 0;
}

static double call_every = -1.0;   /* no caller; 0 a silent one */

static int play(uint32_t seed, int secs, int team_size, int up, const char *map, int game, int verbose)
{
	bs_sim *s = bs_new(BW_G, 2 * team_size);
	bw_stairs st;
	int cut_k[2] = { -1, -1 }, cut_w[2] = { 0, 0 }, cut_n[2] = { 0, 0 };
	double cut_t[2] = { -1e9, -1e9 };
	int i, k, t, had[2][2] = { { 0, 0 }, { 0, 0 } }, cut = 0, fell = 0, stale = 0, alive = 0, cells[2] = { -1, -1 };
	team_game tg[2];
	int as_in[2] = { 0, 0 }, as_caps0[2][2], as_kills0[2][2], as_theirs[2] = { 0, 0 };
	uint64_t as_mask[2] = { 0, 0 };
	double whole[2] = { -1, -1 }, all[2] = { -1, -1 }, first_up[2] = { -1, -1 }, pick = -1, end[2], lng = 0;
	static struct { char left[100], where[100]; int alive, raider, nades, floor[4][3], floors, high; double from, air, shot_at; int hp0, routed, dropped, so, as; float near, lx, ly, lz; int to[3], tok, tofloor; bc_v3 at; const taken *lost; int kept; taken lost_to; } m[MEN];

	memset(m, 0, sizeof m);
	memset(tg, 0, sizeof tg);
	for (i = 0; i < MEN; i++) bf_lose(&trail[i]);
	memset(threw_raiding, 0, sizeof threw_raiding);
	tooks = 0;
	if (map) {
		char *buf = bs_slurp(map);
		FILE *f = fopen(map, "rb");
		long n = 0;

		if (f) { fseek(f, 0, SEEK_END); n = ftell(f); fclose(f); }
		if (!buf || !bc_map_load_vxl(s->truth, (uint8_t *)buf, (size_t)n)) {
			fprintf(stderr, "babelgames: %s: not a map\n", map);
			return 0;
		}
		free(buf);
	} else {
		bw_hills_seed(s, seed);           /* each game its own ground */
	}
	if (cliffs) cliff_put(s, seed);
	if (roofs) roof_put(s);
	if (stairs_said) {
		FILE *f = fopen(stairs_said, "r");
		int ok = f && bw_lay_from(s, up, kind, f, &st);

		if (f) fclose(f);
		if (!ok) {
			fprintf(stderr, "babelgames: %s: not the stairs dev/babel-stairs.lua --say writes\n", stairs_said);
			return 0;
		}
	} else {
		bw_lay_kind(s, up, kind, &st);
	}
	for (i = 0; i < MEN; i++) sr_now[i].from = -1.0;
	bs_start(s);
	s->on_build = put_off;
	bw_settings(s, &st);
	bw_tell(s, &st);
	s->respawn = 5.0;
	s->on_take = on_take;
	ed_cl[0].holder = ed_cl[1].holder = -1;
	for (i = 0; i < 2 * team_size; i++) {
		int team = i < team_size ? 1 : 2, j = i % team_size;

		if (cliffs && j < CLIFF_MEN) {
			bs_add(s, i, 1, team, 10, guns[j % nguns], seed * 1000u + (uint32_t)i, cliff_x(team, 3 + 2 * j), (float)cliff_at[1] + 4.5f + (float)(j % 2) * 7.0f,
			       team == 1 ? 1.0f : -1.0f, 0.0f);
			continue;
		}
		bs_add(s, i, 1, team, 10, guns[j % nguns], seed * 1000u + (uint32_t)i, team == 1 ? 150.5f + (float)(j % 5) * 3.0f : 361.5f - (float)(j % 5) * 3.0f,
		       240.5f + (float)(j / 5 % 4) * 8.0f, team == 1 ? 1.0f : -1.0f, 0.0f);
	}
	cl_start(s, 2 * team_size, 146.5f, 252.5f, 2 * team_size, 1 << CL_DESTROY, call_every);
	for (k = 0; k < 60 * secs; k++) {
		double now = k / 60.0;

		for (i = 0; i < 2 * team_size; i++) s->p[i].blocks = 50;
		if (k % 60 == 0) bw_tell(s, &st);
		if (alone)                      /* (the other team held out of everybody's way) */
			for (i = alone == 1 ? team_size : 0, t = i + team_size; i < t; i++) {
				s->p[i].body.pos.x = 480.5f + (float)(i % 5);
				s->p[i].body.pos.y = 470.5f + (float)(i % team_size / 5);
				s->p[i].body.pos.z = BW_G - 2.25f;
			}
		if (cliffs) cliff_look(s, team_size);
		for (i = 0; i < 2 * team_size; i++) {
			/* the floor he stands on, as it is before this tick */
			const bs_player *p = &s->p[i];
			int c, fz = (int)floorf(bc_body_feet(&p->body) + 0.5f);

			m[i].nades = p->grenades;
			m[i].hp0 = p->hp;
			if (p->alive && p->hit_by != BL_NO_PLAYER && p->hit_at > m[i].shot_at) m[i].shot_at = p->hit_at;
			if (p->alive && !p->body.airborne && m[i].air >= 0.0 && (m[i].tok == BC_NAV_JUMP || m[i].tok == BC_NAV_RUNJUMP)) {
				/* landed from a route's jump: on its end, or below it */
				float lz = bc_body_feet(&p->body);

				jumps[0]++; jumps_high += m[i].high;
				if (lz >= (float)m[i].to[2] + 2.0f) {
					char how[112];

					jumps[1]++; jumps[3] += (int)(lz - m[i].lz);
					snprintf(how, sizeof how, "%.90s%s", m[i].left, m[i].high ? ", high up" : "");
					tally_add(&miss_how, how);
				}
			}
			if (!p->alive || p->body.airborne) continue;
			m[i].air = -1.0;
			for (m[i].floors = c = 0; c < 4; c++) {
				int x = (int)floorf(p->body.pos.x + (c & 1 ? 0.45f : -0.45f)), y = (int)floorf(p->body.pos.y + (c & 2 ? 0.45f : -0.45f));

				if (!bw_solid(s, x, y, fz)) continue;
				m[i].floor[m[i].floors][0] = x; m[i].floor[m[i].floors][1] = y; m[i].floor[m[i].floors++][2] = fz;
			}
		}
		cg_look(s, 2 * team_size);
		bs_step(s);
		cg_tally(s, 2 * team_size);
		hf_look(s, 2 * team_size, k);
		cl_tick(s);
		for (i = 0; i < 2 * team_size; i++) {
			const bc_bot *b = bc_engine_bot(s->e, i);

			if (s->p[i].alive && b && (s->e->now < b->mv.shut_until || s->e->now < b->mv.stranded_until || bc_move_getting_out(b))) {
				strand_s[s->p[i].gun >= 0 && s->p[i].gun < 3 ? s->p[i].gun : 0] += 1.0 / 60.0;
				sr_look(s, &st, i, b, now);
				sr_game[game] += 1.0 / 60.0;
			} else if (!s->p[i].alive) {
				sr_end(i, "he died");
			} else {
				if (now - sr_now[i].last > 1.0) sr_end(i, "a way found, or no longer asked");
				if (k % 6 == 0 && b) runs(b, sr_now[i].before, sizeof sr_now[i].before);
			}
		}
		stale += (int)s->e->stale_n; alive += (int)s->e->alive_n;
		s->e->stale_n = s->e->alive_n = 0;
		if (pick < 0 && (s->pickups[1] || s->pickups[2])) pick = now;
		for (i = 0; i < 2 * team_size; i++) {
			const bs_player *p = &s->p[i];
			const bc_bot *b = bc_engine_bot(s->e, i);

			if (b && b->stale_since > 0.0 && s->e->now - b->stale_since > lng) {
				lng = s->e->now - b->stale_since;
				if (lng > longest) snprintf(longest_why, sizeof longest_why, "seed %u #%d %s", seed, i, b->stale_why);
			}
			if (p->grenades < m[i].nades) threw_raiding[i] = raiding(b);
			if (p->alive && p->body.airborne && m[i].air < 0.0) {
				/* off his floor: is it still there, or who took it */
				const taken *by = took_near(s->time, 0.5, p->body.pos.x, p->body.pos.y);
				int c, f;

				/* where he stood: the voxel under his middle, else one under a sole */
				for (f = c = 0; c < m[i].floors; c++)
					if (m[i].floor[c][0] == (int)floorf(p->body.pos.x) && m[i].floor[c][1] == (int)floorf(p->body.pos.y)) f = c;
				if (m[i].floors) stood_where(s, &st, i, m[i].floor[f][0], m[i].floor[f][1], m[i].floor[f][2], m[i].where, sizeof m[i].where);
				else snprintf(m[i].where, sizeof m[i].where, "nothing under him");
				m[i].air = now; m[i].routed = b && b->mv.has_route; m[i].dropped = 0; m[i].lx = p->body.pos.x; m[i].ly = p->body.pos.y; m[i].lz = bc_body_feet(&p->body); m[i].tok = -1;
				if (b && b->mv.has_route && b->mv.cmd.step >= 0 && b->mv.cmd.step < b->mv.route.n) {
					const bc_nav_step *st2 = &b->mv.route.steps[b->mv.cmd.step];

					m[i].to[0] = st2->to.x; m[i].to[1] = st2->to.y; m[i].to[2] = st2->to.z; m[i].tok = st2->kind;
					/* the cells z and z + 1 at the step's end: the truth's, then the engine's */
					m[i].tofloor = bw_solid(s, st2->to.x, st2->to.y, st2->to.z) << 3 | bw_solid(s, st2->to.x, st2->to.y, st2->to.z + 1) << 2 |
					               bc_map_solid(s->e->map, st2->to.x, st2->to.y, st2->to.z) << 1 | bc_map_solid(s->e->map, st2->to.x, st2->to.y, st2->to.z + 1);
				}
				if (b) {
					/* how he left it */
					char r[64];
					const char *how = b->wish.move == BC_MOVE_FREE ? "its own walk"
					                : b->mv.has_route && b->mv.cmd.step >= 0 && b->mv.cmd.step < b->mv.route.n
					                  ? bc_nav_kind_name(b->mv.route.steps[b->mv.cmd.step].kind) : b->wish.move == BC_MOVE_NONE ? "standing" : "no route";

					bf_does(b, r, sizeof r);
					snprintf(m[i].left, sizeof m[i].left, "%-28.63s %.12s%s", r, how, s->intents[i].keys & BL_K_JUMP ? ", jumping" : "");
				}
				for (m[i].kept = c = 0; c < m[i].floors; c++) m[i].kept |= bw_solid(s, m[i].floor[c][0], m[i].floor[c][1], m[i].floor[c][2]);
				m[i].lost = by ? &m[i].lost_to : NULL;
				if (by) m[i].lost_to = *by;
			}
			if (p->alive && p->body.airborne && m[i].air >= 0.0 && m[i].routed && !m[i].dropped && b && !b->mv.has_route)
				m[i].dropped = b->mv.last_status == BC_NAV_ROUTE_STALE ? 1 : 2;
			if (p->alive) {
				float feet = bc_body_feet(&p->body);

				if (k % 30 == 0) m[i].high = (float)bw_ground(s, (int)p->body.pos.x, (int)p->body.pos.y) - feet >= 12.0f;
				high_s += m[i].high / 60.0;
				plat_s += (feet < 1.5f) / 60.0;
				lived_s += 1 / 60.0;
			}
			if (!p->alive || s->intel_holder[0] == i) {
				bf_lose(&trail[i]);
			} else if (b && k % (60 / BF_HZ) == 0) {
				float feet = bc_body_feet(&p->body);
				char r[64];

				bf_does(b, r, sizeof r);
				bf_see(&trail[i], i, now, p->body.pos.x, p->body.pos.y, feet,
				       feet < 1.5f ? 1 : (float)bw_ground(s, (int)p->body.pos.x, (int)p->body.pos.y) - feet >= 3.0f ? 0 : 2, r);
			}
			if (p->alive && b) {
				int was = m[i].as;

				m[i].so = shooting_out(b);
				so_secs += m[i].so / 60.0;
				m[i].as = assaulting(b);
				as_man_s += m[i].as / 60.0;
				if (m[i].as && !was) { as_spells++; as_mask[p->team - 1] |= (uint64_t)1 << i; }
			}
			if (m[i].alive && !p->alive) {
				so_died += m[i].so;
				as_died += m[i].as;
				m[i].as = 0;
				if (p->hit_by == BL_NO_PLAYER) {
					const taken *l = m[i].lost;

					fell++;
					if (m[i].air >= 0.0) {
						char wh[128];

						/* off the side: across the stairs' rows (y), or along them */
						snprintf(wh, sizeof wh, "%.80s; %s%s", m[i].where,
						         fabsf(p->body.pos.y - m[i].ly) > fabsf(p->body.pos.x - m[i].lx) ? "off the side" : "along", m[i].kept ? "" : "; the floor gone");
						tally_add(&stood_how, wh);
					} else {
						tally_add(&stood_how, "not in the air");
					}
					if (m[i].air >= 0.0 && (m[i].tok == BC_NAV_JUMP || m[i].tok == BC_NAV_RUNJUMP)) {
						char how[112];

						jumps[0]++; jumps[1]++; jumps[2]++;
						snprintf(how, sizeof how, "%.90s%s, dead", m[i].left, m[i].high ? ", high up" : "");
						tally_add(&miss_how, how);
					}
					if (m[i].kept) {
						fell_kept++; tally_add(&left_how, m[i].left);
						kept_lost[m[i].dropped == 1 ? 0 : m[i].dropped == 2 ? 1 : 2]++;
						kept_kind[p->body.wade ? 0 : m[i].hp0 >= 100 ? 1 : m[i].shot_at > 0.0 && s->time - m[i].shot_at <= 10.0 ? 2 : 3]++;
						{
							int c2, still = 0;

							for (c2 = 0; c2 < m[i].floors; c2++) still |= bw_solid(s, m[i].floor[c2][0], m[i].floor[c2][1], m[i].floor[c2][2]);
							kept_gone[!still]++;
							if (getenv("BG_FALLS"))
								fprintf(stderr, "fall: seed %u t %.2f #%d hp %d left (%.1f %.1f %.1f) at %.2f, step %s to (%d %d %d), (truth z,z+1 %d%d engine %d%d; now truth %d%d) died (%.1f %.1f %.1f)%s; %s; stood on %s\n",
								        seed, s->time, i, m[i].hp0, m[i].lx, m[i].ly, m[i].lz, m[i].air,
								        m[i].tok >= 0 ? bc_nav_kind_name(m[i].tok) : "-", m[i].to[0], m[i].to[1], m[i].to[2],
								        m[i].tofloor >> 3 & 1, m[i].tofloor >> 2 & 1, m[i].tofloor >> 1 & 1, m[i].tofloor & 1,
								        bw_solid(s, m[i].to[0], m[i].to[1], m[i].to[2]), bw_solid(s, m[i].to[0], m[i].to[1], m[i].to[2] + 1),
								        p->body.pos.x, p->body.pos.y, bc_body_feet(&p->body), p->body.wade ? " wading" : "", m[i].left, m[i].where);
						}
					}
					else if (!l) fell_unknown++;
					else {
						int c = l->by == i ? 0 : l->by >= 0 && l->by < MEN && s->p[l->by].team == p->team ? 1 : 2;
						char r[100];

						fell_gone[c][l->how]++;
						if (c < 2) {
							snprintf(r, sizeof r, "%s: %s", c ? "a mate" : "himself", l->ran);
							tally_add(&own_how, r);
						}
					}
				}
				m[i].air = -1.0;           /* (his flight ends with him) */
				if (m[i].raider) { lives++; life_s += now - m[i].from; life_near[0] += m[i].near < 7; life_near[1] += m[i].near < 20; life_near[2] += m[i].near < 60; life_fell += p->hit_by == BL_NO_PLAYER; life_shot += p->hit_by != BL_NO_PLAYER; }
			}
			if (p->alive && !m[i].alive) { m[i].from = now; m[i].near = 1e9f; m[i].raider = 0; }
			m[i].alive = p->alive;
			if (p->alive && first_up[p->team - 1] < 0 && bc_body_feet(&p->body) < 1.5f && p->body.pos.x > 205.0f && p->body.pos.x < 307.0f) first_up[p->team - 1] = now;
		}
		for (t = 0; t < 2; t++) {
			int w;

			for (w = 0; w < 2; w++) {
				int n = bw_built(s, t + 1, w, &st);

				if (had[t][w] - n >= 5) {
					tg[t].cuts++;
					/* the lowest step now missing: where the cut was */
					{
						int kk;

						for (kk = st.n[t][w] - 1; kk >= 0 && bw_step_solid(s, &st, t + 1, w, kk); kk--) ;
						cut_k[t] = kk; cut_w[t] = w; cut_t[t] = now; cut_n[t] = n;
						rp_cuts++;
					}
					const taken *by = took_near(s->time, 0.05, t == 0 ? 180.0f : 331.0f, (float)bw_row(&st, w));

					cut++;
					if (by) {
						cut_by[by->by >= 0 && by->by < MEN && s->p[by->by].team == t + 1][by->how]++;
						so_cuts += by->how == H_ROUND && strstr(by->ran, "do shoot_out") != NULL;
						as_cuts += !strncmp(by->ran, "babel_assault ", 14);
					} else
						cut_unknown++;
				}
				had[t][w] = n;
			}
		}
		if (k % 10 == 0)
			for (t = 0; t < 2; t++)
				ed_look(s, t, 2 * team_size, bw_whole(s, t + 1, 0, &st) || bw_whole(s, t + 1, 1, &st));
		if (k % 60 != 0) continue;
		for (t = 0; t < 2; t++) {
			int whole_now = bw_whole(s, t + 1, 0, &st) || bw_whole(s, t + 1, 1, &st), nb = 0, idle = 0, on = 0;
			double dsum = 0.0;
			int dn = 0;

			for (i = 0; i < 2 * team_size; i++) {
				const bs_player *p = &s->p[i];
				const bc_bot *b = bc_engine_bot(s->e, i);
				char r[96];
				int building, w, kk, onstair = 0;

				if (!p->alive || !b || p->team != t + 1) continue;
				runs(b, r, sizeof r);
				building = strstr(r, "do build_part") != NULL;
				nb += building;
				if (!whole_now && building)
					bq_at[b->slot.name[0] && s->e->now - b->slot.at <= 2.0 ? 0 : b->slot.name[0] && b->mv.has_route ? 1 : b->slot.name[0] ? 2 : 3] += 1.0;
				else if (!whole_now && !strncmp(r, "babel_stair_up ", 15))
					tally_add(&bq_idle, r);
				if (now - cut_t[t] <= 30.0 && cut_k[t] >= 0) {
					const int16_t *c = bw_step(&st, t + 1, cut_w[t], cut_k[t]);
					float dx = p->body.pos.x - (float)c[0] - 0.5f, dy = p->body.pos.y - (float)c[1] - 0.5f;

					if (building) { dsum += sqrtf(dx * dx + dy * dy); dn++; }
					for (w = 0; w < 2 && !onstair; w++)
						for (kk = 0; kk < st.n[t][w] && !onstair; kk++) {
							const int16_t *c = bw_step(&st, t + 1, w, kk);

							onstair = (int)floorf(p->body.pos.x) == c[0] && (int)floorf(p->body.pos.y) == c[1] &&
							          fabsf(bc_body_feet(&p->body) - (float)c[2]) < 0.6f;
						}
					on += onstair;
					idle += onstair && !building;
				}
			}
			if (!whole_now) {
				int f = bq_free_parts(s, &st, t + 1);

				bq_free += f; bq_builders += nb; bq_secs += 1.0; bq_over += nb > f;
			}
			if (now - cut_t[t] <= 30.0 && cut_k[t] >= 0) {
				rp_secs += 1.0; rp_idle += idle; rp_on += on;
				if (dn) { rp_dist += dsum / dn; rp_dist_n += 1.0; }
				if (now - cut_t[t] > 29.0) rp_back += bw_built(s, t + 1, cut_w[t], &st) - cut_n[t];
			}
		}
		/* the assault's situation, a second */
		for (t = 0; t < 2; t++) {
			int ours = bw_whole(s, t + 1, 0, &st) || bw_whole(s, t + 1, 1, &st), theirs = bw_whole(s, 2 - t, 0, &st) || bw_whole(s, 2 - t, 1, &st);
			int on = 0, in;
			const bc_bot *tb = NULL;
			double sc = 0.0, ca = 0.0;

			for (i = 0; i < 2 * team_size; i++) {
				if (s->p[i].team != t + 1) continue;
				if (!tb) tb = bc_engine_bot(s->e, i);
				on += s->p[i].alive && m[i].as;
			}
			in = !ours && theirs && tb && ((bc_they_scored(tb, 180.0, &sc) && sc >= 1.0) || (bc_they_carried(tb, 120.0, &ca) && ca >= 40.0));
			for (i = 0; in && i < 2 * team_size; i++) {
				char r[96];

				if (s->p[i].team != t + 1 || !s->p[i].alive || m[i].as || !(as_mask[t] >> i & 1) || !bc_engine_bot(s->e, i)) continue;
				runs(bc_engine_bot(s->e, i), r, sizeof r);
				tally_add(&as_else, r);
			}
			if (in) {
				as_sit_s += 1.0;
				if (!as_in[t]) {
					as_in[t] = 1; as_games++;
					as_caps0[t][0] = s->caps[t + 1]; as_caps0[t][1] = s->caps[2 - t];
					as_kills0[t][0] = s->kills[t + 1]; as_kills0[t][1] = s->kills[2 - t];
				}
			}
			as_downs += on && as_theirs[t] && !theirs;
			as_theirs[t] = theirs;
		}
		joins_look(s, game, now);
		lv_sim = s;
		lv_look(s, &st, 2 * team_size, k / 60, lv_ran);
		/* by team, each second: the blocks of its stairs (both, the
		 * widening row too), its builders, its dead */
		for (t = 0; t < 2; t++) {
			int w, c = 0, j;

			for (w = 0; w < 3; w++)
				for (j = 0; j < st.ncell[t][w]; j++) c += bw_solid(s, st.cell[t][w][j][0], st.cell[t][w][j][1], st.cell[t][w][j][2]);
			if (cells[t] >= 0 && c > cells[t] && !tg[t].laid) { fp_s += now; fp_n++; }
			if (cells[t] >= 0) { if (c > cells[t]) tg[t].laid += c - cells[t]; else tg[t].lost += cells[t] - c; }
			cells[t] = c;
			if (k % 3600 == 0 && k / 3600 <= 5) tg[t].step[k / 3600] = (double)bw_built(s, t + 1, bw_best(s, t + 1, &st), &st) / st.n[t][bw_best(s, t + 1, &st)];
		}
		for (i = 0; i < 2 * team_size; i++) {
			const bs_player *p = &s->p[i];
			const bc_bot *b = bc_engine_bot(s->e, i);
			char r[96];

			if (!p->alive) { tg[p->team - 1].dead += 1.0; continue; }
			if (!b) continue;
			runs(b, r, sizeof r);
			tg[p->team - 1].builders += strstr(r, "do build_part") || strstr(r, "do brace") || strstr(r, "do join");
			joins_man(s, i);
		}
		for (t = 0; t < 2; t++) {
			if (whole[t] < 0 && (bw_whole(s, t + 1, 0, &st) || bw_whole(s, t + 1, 1, &st))) whole[t] = now;
			if (all[t] < 0 && (every_voxel(s, &st, t, 0) || every_voxel(s, &st, t, 1))) all[t] = now;
		}
		for (i = 0; i < 2 * team_size; i++) {
			const bs_player *p = &s->p[i];
			const bc_bot *b = bc_engine_bot(s->e, i);
			int them = 3 - p->team, w = bw_best(s, them, &st), wk = bw_weakest(s, them, w, &st);
			float dx, dy, dz, d;
			char r[96];

			if (!p->alive || !b) continue;
			runs(b, r, sizeof r);
			if (wk < 0) wk = st.n[them - 1][w] - 1;
			dx = p->body.pos.x - (float)bw_step(&st, them, w, wk)[0]; dy = p->body.pos.y - (float)bw_step(&st, them, w, wk)[1]; dz = p->body.pos.z - (float)bw_step(&st, them, w, wk)[2];
			d = sqrtf(dx * dx + dy * dy + dz * dz);
			if (d < m[i].near) m[i].near = d;
			m[i].raider |= strstr(r, "dig_weakest") != NULL;
			if (!bw_whole(s, p->team, 0, &st) && !bw_whole(s, p->team, 1, &st)) {
				count(r);
				unfinished_s += 1.0;
				dx = p->body.pos.x - m[i].at.x; dy = p->body.pos.y - m[i].at.y; dz = p->body.pos.z - m[i].at.z;
				part_still += strstr(r, "do build_part") && !b->mv.has_route && dx * dx + dy * dy + dz * dz < 0.25f;
			}
			m[i].at = p->body.pos;
			alive_s += 1.0;
		}
	}
	for (t = 0; t < 2; t++) {
		int w = bw_best(s, t + 1, &st);

		end[t] = (double)bw_built(s, t + 1, w, &st) / st.n[t][w];
		share += end[t];
		team_n++;
		if (whole[t] >= 0) whole_s[whole_n++] = whole[t];
		if (all[t] >= 0) all_s[all_n++] = all[t];
		if (first_up[t] >= 0) { up_n++; up_s += first_up[t]; }
	}
	pick_n += pick >= 0;
	tg[0].kills = s->kills[1]; tg[1].kills = s->kills[2];
	if (secs >= 300) for (t = 0; t < 2; t++) tg[t].step[5] = end[t];
	if ((whole[0] >= 0) != (whole[1] >= 0)) {
		int one = whole[0] >= 0 ? 0 : 1;

		tg_add(&tg_sum[TG_ONE_WHOLE], &tg[one]);
		tg_add(&tg_sum[TG_OTHER], &tg[1 - one]);
		tg_games++;
		tg_left_won += one == 0;
	}
	if (verbose)
		for (t = 0; t < 2; t++) {
			printf("seed %u team %d%s:", seed, t + 1, whole[t] >= 0 ? " (whole)" : "");
			tg_print("", &tg[t], 1.0, secs);
		}
	for (t = 0; t < 2; t++) {
		int men = 0;

		for (i = 0; i < MEN; i++) men += (int)(as_mask[t] >> i & 1);
		if (men) { as_team_games++; as_men_sum += men; if (men > as_men_most) as_men_most = men; }
		if (!as_in[t]) continue;
		as_caps[0] += s->caps[t + 1] - as_caps0[t][0]; as_caps[1] += s->caps[2 - t] - as_caps0[t][1];
		as_kills[0] += s->kills[t + 1] - as_kills0[t][0]; as_kills[1] += s->kills[2 - t] - as_kills0[t][1];
	}
	caps_by[0] += s->caps[1]; caps_by[1] += s->caps[2];
	caps += s->caps[1] + s->caps[2]; cap_g[game] = s->caps[1] + s->caps[2];
	kills += s->kills[1] + s->kills[2];
	round_breaks[0] += s->round_breaks[0]; round_breaks[1] += s->round_breaks[1];
	kills_by[0] += s->kills[1]; kills_by[1] += s->kills[2];
	falls += fell;
	stale_s[game] = alive ? 100.0 * stale / alive : 0.0;
	if (lng > longest) longest = lng;
	bf_game();
	if (verbose)
		printf("seed %u: whole stair at %.0f / %.0f s, best %.0f%% / %.0f%% at the end; on the platform %.0f / %.0f s; captures %d %d, kills %d, falls %d, cuts %d; stale %.2f%%, longest %.0f s\n",
		       seed, whole[0], whole[1], 100 * end[0], 100 * end[1], first_up[0], first_up[1], s->caps[1], s->caps[2],
		       s->kills[1] + s->kills[2], fell, cut, stale_s[game], lng);
	lv_print_game(seed, verbose);
	replans_n += s->e->stats.replans; plans_n += s->e->stats.plans;
	for (t = 0; t < 2; t++) {
		char bn[16];
		const bc_blueprint *bp;

		snprintf(bn, sizeof bn, "stair@%d", t + 1);
		if (s->e->blueprints && (bp = bc_blueprint_get(s->e->blueprints, bn)))
			ed_end(s, t, bp);
	}
	{
		int x, y, z, b = 0;

		for (z = 0; z < 64; z++)
			for (y = 0; y < 512; y++)
				for (x = 0; x < 512; x++) b += bs_block_team(s, x, y, z) != 0;
		long bytes = bs_built_lines(s, no_line, NULL);

		built_sum += b;
		if (b > built_most) built_most = b;
		built_bytes += bytes;
		if (bytes > built_bytes_most) built_bytes_most = bytes;
	}
	cl_finish(s);
	for (i = 0; i < 2 * team_size; i++) sr_end(i, "the game's end");
	bs_free(s);
	return 1;
}

int main(int argc, char **argv)
{
	int c, i, n = 16, secs = 300, size = 20, up = 0, verbose = 0;
	uint32_t seed = 11;
	const char *map = NULL, *gun = "rifle";
	double cs = 0, cs2 = 0, ss = 0, sm = 0;

	while ((c = getopt(argc, argv, "n:s:t:b:g:k:uCRA:m:S:c:vw:")) != -1)
		switch (c) {
		case 'n': n = atoi(optarg); break;
		case 's': seed = (uint32_t)strtoul(optarg, NULL, 10); break;
		case 't': secs = atoi(optarg); break;
		case 'b': size = atoi(optarg); break;
		case 'g': gun = optarg; break;
		case 'k':
			for (kind = 0; kind < 3 && strcmp(optarg, kind_name[kind]); kind++) ;
			if (kind == 3) {
				fprintf(stderr, "babelgames: -k straight, corridor or spiral\n");
				return 2;
			}
			break;
		case 'u': up = 1; break;
		case 'C': cliffs = 1; break;
		case 'R': roofs = 1; break;
		case 'A': alone = atoi(optarg); break;
		case 'm': map = optarg; break;
		case 'S': stairs_said = optarg; break;
		case 'c': call_every = atof(optarg); break;
		case 'v': verbose = 1; break;
		case 'w': bf_tell = optarg; break;
		default:
			fprintf(stderr, "usage: babelgames [-n games] [-s seed] [-t seconds] [-b bots a team] [-g rifle|smg|shotgun|mix] [-k straight|corridor|spiral] [-u] [-C] [-R] [-A team] [-m map.vxl] [-S stairs] [-c secs] [-v] [-w word]\n");
			return 2;
		}
	if (!pick_guns(gun)) {
		fprintf(stderr, "babelgames: -g rifle, smg, shotgun or mix\n");
		return 2;
	}
	if (n < 1 || n > GAMES || secs < 10 || size < 1 || size > 32) {
		fprintf(stderr, "babelgames: 1 to %d games, 10 s or more, 1 to 32 bots a team\n", GAMES);
		return 2;
	}
	for (i = 0; i < n; i++)
		if (!play(seed + (uint32_t)i, secs, size, up, map, i, verbose)) return 1;
	for (i = 0; i < n; i++) { cs += cap_g[i]; cs2 += cap_g[i] * cap_g[i]; ss += stale_s[i]; if (stale_s[i] > sm) sm = stale_s[i]; }
	qsort(whole_s, (size_t)whole_n, sizeof whole_s[0], by_time);
	qsort(all_s, (size_t)all_n, sizeof all_s[0], by_time);
	qsort(what, (size_t)whats, sizeof what[0], by_count);
	printf("babel, %d games of %d s, %d bots a team (guns: %s), %s, %s stairs %s\n", n, secs, size, gun, map ? map : roofs ? "generated hills, a roof over every run" : "generated hills",
	       kind_name[kind], up ? "up at the start" : "from nothing");
	printf("stairs: %d of %d teams had a whole one, the median of those at %.0f s; the best stair at the end %.0f%% of its steps\n",
	       whole_n, team_n, whole_n ? whole_s[whole_n / 2] : -1.0, 100 * share / team_n);
	printf("  whole, every voxel of it (a corridor's walls too): %d of %d teams, the median of those at %.0f s\n", all_n, team_n,
	       all_n ? all_s[all_n / 2] : -1.0);
	if (cliffs)
		printf("cliff: %d lives begun up there, %d of those men on the platform straight from it, %d down on the land first; %d blocks laid in the air by no part of a structure or link\n",
		       cliff_lives, cliff_over, cliff_down, cliff_air);
	printf("play: captures %d (%d and %d by team; %.1f a game, sd %.1f), intel picked up in %d games, kills %d (%d and %d by team); on the platform %d of %d teams, the mean of those at %.0f s\n",
	       caps, caps_by[0], caps_by[1], cs / n, sqrt(cs2 / n - cs / n * cs / n), pick_n, kills, kills_by[0], kills_by[1], up_n, team_n, up_n ? up_s / up_n : -1.0);
	for (c = cut_unknown, i = 0; i < HOWS; i++) c += cut_by[0][i] + cut_by[1][i];
	printf("cuts: %d stairs;", c);
	for (i = 0; i < HOWS; i++) printf(" %s %d%s", HOW[i], cut_by[0][i], i + 1 < HOWS ? "," : "");
	for (c = i = 0; i < HOWS; i++) c += cut_by[1][i];
	printf("; by its own team %d\n", c);
	if (cut_unknown) printf("      (%d of them by nobody seen)\n", cut_unknown);
	printf("shoot_out: %.0f man-seconds running it; its rounds broke %d blocks and %d voxels fell with them, %d of them stair cuts; %d died running it\n",
	       so_secs, so_blocks, so_fell, so_cuts, so_died);
	printf("assault: its situation (a team's stair not whole, theirs whole, they scored in the last 180 s or held the intel 40 s of the last 120) in %d team-games of %d, %.0f team-seconds\n",
	       as_games, 2 * n, as_sit_s);
	printf("  men on babel_assault: %.0f man-seconds (%.1f at once in the situation), %d spells begun, in %d team-games, %.1f distinct men in each (the most %d); blocks of theirs taken %d, their stairs cut %d, their climb down while on it %d times; %d died on it\n",
	       as_man_s, as_sit_s > 0 ? as_man_s / as_sit_s : 0.0, as_spells, as_team_games, as_team_games ? as_men_sum / as_team_games : 0.0, as_men_most,
	       as_blocks, as_cuts, as_downs, as_died);
	printf("  from the situation's first moment to the game's end: the team in it captures %d, kills %d; the other captures %d, kills %d\n",
	       as_caps[0], as_kills[0], as_caps[1], as_kills[1]);
	if (as_else.count)
		tally_print(&as_else, "  in the situation, its men (on it once in the game) alive and not on it, what they ran (man-seconds):", 10);
	cg_print();
	hf_print();
	cl_print();
	printf("stranded: man-seconds by gun, rifle %.0f, smg %.0f, shotgun %.0f; blocks put off every blueprint, rifle %d, smg %d, shotgun %d (on a way out %d %d %d)\n",
	       strand_s[0], strand_s[1], strand_s[2], off_blocks[0], off_blocks[1], off_blocks[2], out_blocks[0], out_blocks[1], out_blocks[2]);
	printf("  by where it began: spells, man-seconds\n");
	for (i = 0; i < sr_n; i++) printf("    %4d %7.0f  %s\n", sr_len[i].n, sr_len[i].secs, sr_len[i].where);
	tally_print(&sr_ran, "  what they ran, where they were (man-seconds):", 26);
	tally_print(&sr_before, "  what they ran as it began (spells):", 12);
	tally_print(&sr_ended, "  how long, how it ended (spells):", 12);
	printf("  by game:");
	for (i = 0; i < n; i++) printf(" %.0f", sr_game[i]);
	printf("\n");
	printf("joined: a walkway from a stair whole at some time in %d of %d team-games, the first at %.0f s on average; %d laid, %.1f blocks each; %.0f team-seconds one stood, %.0f one was unfinished or cut; on them %.0f man-seconds, %.1f men a team-game\n",
	       jo_team_games, 2 * n, jo_team_games ? jo_at / jo_team_games : 0.0, jo_laid, jo_laid ? (double)jo_blocks / jo_laid : 0.0, jo_whole_s, jo_open_s, jo_man_s, jo_men / (2 * n));
	printf("rounds: %d blocks broken by rounds -- %d the other team built, %d nobody (the map's, the world's)\n",
	       round_breaks[0] + round_breaks[1], round_breaks[1], round_breaks[0]);
	printf("  nobody's: the platform %d, the hills %d, the rest (a laid stair's) %d\n", round_where[0], round_where[1], round_where[2]);
	printf("built: blocks standing that a player built, at the end of a game: %.0f on average, %d the most; told an engine that attaches then, %.0f bytes on average, %ld the most\n",
	       (double)built_sum / n, built_most, (double)built_bytes / n, built_bytes_most);
	printf("falls: %d; the floor still there %d", falls, fell_kept);
	for (c = 0; c < 3; c++)
		for (i = 0; i < HOWS; i++)
			if (fell_gone[c][i]) printf(", taken by %s with %s %d", c == 0 ? "himself" : c == 1 ? "a mate" : "an enemy", HOW[i], fell_gone[c][i]);
	if (fell_unknown) printf(", gone %d", fell_unknown);
	printf("\n");
	printf("  a route's jumps high up (12 or more over the ground): %d; the engine's plans %.0f, replans %.0f\n", jumps_high, plans_n, replans_n);
	printf("  a route's jumps: %d, missed (landed 3 or more below its end, or dead in the air) %d, dead %d; the missed alive dropped %.1f voxels on average\n",
	       jumps[0], jumps[1], jumps[2], jumps[1] > jumps[2] ? (double)jumps[3] / (jumps[1] - jumps[2]) : 0.0);
	if (miss_how.count)
		tally_print(&miss_how, "  a route's jumps missed, what he ran as he took off and how:", 14);
	if (fell_kept)
		printf("  the floor still there, his route in the air: dropped as stale %d, dropped otherwise %d, kept or none %d\n", kept_lost[0], kept_lost[1], kept_lost[2]);
	if (fell_kept)
		printf("  the floor still there, what killed him: the water %d, the fall alone at full health %d, a fall or the water wounded by a shot in the 10 s before %d, wounded otherwise %d\n",
		       kept_kind[0], kept_kind[1], kept_kind[2], kept_kind[3]);
	if (fell_kept)
		printf("  the floor still there as he left it: gone by his death %d, there still %d\n", kept_gone[1], kept_gone[0]);
	if (fell_kept)
		tally_print(&left_how, "  the floor still there, what he ran as he left it and how:", 14);
	if (own_how.count)
		/* the floor taken by his own team: what the man who took it ran then */
		tally_print(&own_how, "  the floor taken by his own team, what the man who took it ran:", 14);
	if (stood_how.count)
		tally_print(&stood_how, "  falls, where he stood as he left his floor:", 24);
	printf("up high: %.0f man-minutes of %.0f lived (%.0f on the platform), %.2f falls a minute of them\n", high_s / 60, lived_s / 60, plat_s / 60,
	       high_s > 0 ? 60 * falls / high_s : 0.0);
	printf("stale: mean %.2f%%, worst game %.2f%%, longest %.0f s: %s\n", ss / n, sm, longest, longest_why);
	bf_print((const char *const[BF_GROUNDS]){ "the stair", "the platform", "the ground" }, 16);
	printf("raiders: %d lives, mean %.0f s; came within 7 of the stair's weakest step in %d, 20 in %d, 60 in %d; shot %d, fell %d\n",
	       lives, lives ? life_s / lives : 0.0, life_near[0], life_near[1], life_near[2], life_shot, life_fell);
	if (bq_secs > 0) {
		printf("builders: while a stair is not whole (%.0f team-seconds), parts free at once %.1f, men on build_part %.1f -- more men than parts %.0f%% of the time\n",
		       bq_secs, bq_free / bq_secs, bq_builders / bq_secs, 100 * bq_over / bq_secs);
		printf("  the men on build_part at once: at a part %.2f, on the way to one %.2f, one named and no route %.2f, none %.2f\n",
		       bq_at[0] / bq_secs, bq_at[1] / bq_secs, bq_at[2] / bq_secs, bq_at[3] / bq_secs);
		if (bq_idle.count)
			tally_print(&bq_idle, "  the stair's builders holding no part, what they ran (man-seconds):", 8);
		if (ed_all > 0) {
			printf("  the climb's edge of a stair (its next step: the first part left that a body stands on), %.0f team-seconds: claimed by a man within 5 of it %.0f%%, farther %.0f%%; named only %.0f%%; free %.0f%%; no face %.0f%%; a body in it %.0f%%; a part under it to come %.0f%%\n",
			       ed_all, 100 * ed_secs[ED_NEAR] / ed_all, 100 * ed_secs[ED_FAR] / ed_all, 100 * ed_secs[ED_NAMED] / ed_all, 100 * ed_secs[ED_FREE] / ed_all,
			       100 * ed_secs[ED_NOFACE] / ed_all, 100 * ed_secs[ED_BODY] / ed_all, 100 * ed_secs[ED_BELOW] / ed_all);
			printf("  its claims: held %.0f s, %.0f s of it by a man farther than 5\n", ed_held, ed_held_far);
			tally_print(&ed_claims, "  its claims, where the man was as he took it | how it ended:", 10);
		}
		if (rp_cuts > 0)
			printf("repairs: %.0f cuts; in the 30 s after one, steps back %.1f; its builders %.1f from the cut; its men on the stair's steps %.1f, of them not building %.1f\n",
			       rp_cuts, rp_back / rp_cuts, rp_dist_n ? rp_dist / rp_dist_n : -1.0, rp_on / (rp_secs > 0 ? rp_secs : 1), rp_idle / (rp_secs > 0 ? rp_secs : 1));
	}
	printf("first part of a stair laid: by %d of %d teams, the mean of those at %.0f s\n", fp_n, team_n, fp_n ? fp_s / fp_n : -1.0);
	lv_print();
	for (c = 0; c < 2; c++)
		if (lv_what[c].count)
			tally_print(&lv_what[c], c ? "  while one is whole, what those over it or cut off ran (man-seconds):" : "  while none is, what those over it or cut off ran (man-seconds):", 14);
	if (tg_games) {
		printf("by team, in the %d games of %d with one whole stair (the team 1 side in %d of them):\n", tg_games, n, tg_left_won);
		tg_print("the one with it:", &tg_sum[TG_ONE_WHOLE], tg_games, secs);
		tg_print("the other:", &tg_sum[TG_OTHER], tg_games, secs);
	}
	if (what_all) {
		printf("while a team's stair was not whole (%.0f%% of its living men's time), they ran:\n", alive_s > 0 ? 100 * unfinished_s / alive_s : 0.0);
		for (i = 0; i < whats && i < 24; i++) printf("  %5.1f%%  %s\n", 100.0 * what[i].n / what_all, what[i].name);
		printf("  (standing with `build_part` and no route: %.1f%%)\n", 100.0 * part_still / what_all);
	}
	return 0;
}
