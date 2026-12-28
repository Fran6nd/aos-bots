/* holdfire.h -- enemies in sight who are not shot at, and rounds into what
 * hides a man (for babelgames.c; any tool with living bots can use it)
 *
 * Ten times a second hf_look() asks of each living bot: is there a living
 * enemy in its sight -- in the truth, by the engine's own rule (a clear ray
 * to his head, his chest or his legs: bc_sight_body) -- within its gun's
 * reach? The man it fights if he is, else the nearest such. From the third
 * second of that without a round of its own on (HF_QUIET), the time is
 * HELD, and counted by why the trigger was up, by what of him showed, by
 * gun, by distance and by what the bot ran; and FACED if he had the bot in
 * his sight and each had his head within 30 degrees of the other, and of
 * that WALKED if both moved (the picture the owner gave: "they look to each
 * other and move laterally").
 *
 * The other half: a trigger may be pulled and the round go into the block
 * that hides the rest of him. hf_look() says of every round a bot fired at a
 * man whether the point its aim was on was in the open or behind a block,
 * and how long bots with a man in sight kept their aim on a point of him
 * they could not see. hf_print() says it all. */
#ifndef HOLDFIRE_H
#define HOLDFIRE_H

#include "backforth.h"

enum { HF_MEN = 64, HF_EVERY = 6, HF_KEYS = 160 };
static const double HF_QUIET = 2.0;

typedef struct { char name[100]; double s; } hf_row;
typedef struct { hf_row row[HF_KEYS]; int n; } hf_table;

static struct {
	double since[HF_MEN];           /* in sight and in reach, no round, since; < 0: not */
	int shots[HF_MEN];
	uint32_t life[HF_MEN];
	double sight_s, held_s, faced_s, walked_s, hidden_s, aimed_s;
	int rounds, into, spells;
	hf_table why, shows, gun, far, ran, into_shows;
	hf_table f_why, f_shows, f_ran;     /* of those facing each other */
} hf;

static const char *const HF_GUN[3] = { "rifle", "smg", "shotgun" };

static inline void hf_add(hf_table *t, const char *name, double s)
{
	int i;

	for (i = 0; i < t->n && strcmp(t->row[i].name, name); i++) { }
	if (i == HF_KEYS) return;
	if (i == t->n) snprintf(t->row[t->n++].name, sizeof t->row[0].name, "%.99s", name);
	t->row[i].s += s;
}

static inline bl_vec3 hf_eye(const bs_player *p)
{
	bl_vec3 v;

	v.x = p->body.pos.x; v.y = p->body.pos.y; v.z = p->body.pos.z;
	return v;
}

/* what of `t` shows from `eye`: 1 his head, 2 his chest, 4 his legs, as
 * bc_sight_body looks */
static inline int hf_shows(const bs_sim *s, bl_vec3 eye, const bs_player *t)
{
	int crouched = (t->body.keys & BC_K_CROUCH) != 0, m = 0;
	bl_vec3 p = hf_eye(t), q = p;

	m |= bc_sight_clear(s->truth, eye, q) ? 1 : 0;
	q.z = p.z + (crouched ? 0.6f : 1.2f);
	m |= bc_sight_clear(s->truth, eye, q) ? 2 : 0;
	q.z = p.z + (crouched ? 1.1f : 2.0f);
	m |= bc_sight_clear(s->truth, eye, q) ? 4 : 0;
	return m;
}

static inline const char *hf_shown(int m)
{
	static const char *const w[8] = { "nothing", "his head alone", "his chest alone", "his head and chest", "his legs alone",
	                                  "his head and legs", "his chest and legs", "all of him" };

	return w[m & 7];
}

static inline int hf_faces(const bs_player *a, const bs_player *b)
{
	float dx = b->body.pos.x - a->body.pos.x, dy = b->body.pos.y - a->body.pos.y, l = sqrtf(dx * dx + dy * dy);
	float o = sqrtf(a->ori.x * a->ori.x + a->ori.y * a->ori.y);

	return l > 1e-3f && o > 1e-3f && (dx * a->ori.x + dy * a->ori.y) / (l * o) > 0.866f;
}

/* the reason the trigger is up, in the engine's own order (engine.c: decide,
 * act_look, act_tool; skill_fight.c: bc_would_fire, bc_fight_trigger) */
static inline const char *hf_why(const bs_sim *s, const bc_bot *b, int t)
{
	const bs_player *p = &s->p[b->pid];
	double now = s->e->now;
	float dx = s->p[t].body.pos.x - p->body.pos.x, dy = s->p[t].body.pos.y - p->body.pos.y, dz = s->p[t].body.pos.z - p->body.pos.z;

	if (!b->senses.k[t].visible) return "the bot does not see him (its field of view, its notice)";
	if (b->wish.fire_pid < 0) {
		if (b->wish.hold_fire) return "its errand holds its fire (hold_fire)";
		if (b->wish.tool == BL_TOOL_GRENADE) return "a grenade in hand";
		if (p->mag == 0 && p->reserve == 0) return "no round left";
		if (b->fight.target >= 0 && !bc_would_fire(b)) return "past the range it opens fire at";
		return "no wish to fire (a grenade at its feet, another reason)";
	}
	if (b->wish.tool == BL_TOOL_SPADE) return "at him with the spade";
	if (sqrtf(dx * dx + dy * dy + dz * dz) > bc_fire_range(b)) return "past the range it opens fire at";
	if (p->tool != BL_TOOL_GUN) return "the gun not out (a route's edit, a tool in hand)";
	if (p->mag == 0 || now < b->fight.reloading_until) return "reloading";
	if (b->aim_out.point.x == 0.0f && b->aim_out.point.y == 0.0f) return "the route has the head (a jump, a drop, an edit)";
	if (now < b->fight.ff_until) return "a team-mate in the line";
	if (now < b->fight.fire_block_until) return "the gun coming up from a sprint";
	if (!b->aim_out.on_target) return "the aim not on him";
	return "between two rounds";
}

/* a tick has been stepped (k: its number); a game begins at k == 0 */
static inline void hf_look(const bs_sim *s, int men, int k)
{
	int i, j;

	if (k == 0)
		for (i = 0; i < HF_MEN; i++) { hf.since[i] = -1.0; hf.shots[i] = 0; hf.life[i] = 0; }
	for (i = 0; i < men && i < HF_MEN; i++) {
		const bs_player *p = &s->p[i];
		const bc_bot *b = bc_engine_bot(s->e, i);
		int t = -1, shot = p->shots != hf.shots[i], m = 0;
		float best = 1e30f, reach;
		bl_vec3 eye = hf_eye(p), at;

		hf.shots[i] = p->shots;
		if (!p->alive || !b || hf.life[i] != p->life) {
			hf.life[i] = p->life;
			hf.since[i] = -1.0;
			continue;
		}
		at.x = b->aim_out.point.x; at.y = b->aim_out.point.y; at.z = b->aim_out.point.z;
		if (shot && b->wish.fire_pid >= 0 && s->p[b->wish.fire_pid].alive) {
			hf.rounds++;
			if (!bc_sight_clear(s->truth, eye, at)) {
				hf.into++;
				hf_add(&hf.into_shows, hf_shown(hf_shows(s, eye, &s->p[b->wish.fire_pid])), 1.0);
			}
		}
		if (shot && hf.since[i] >= 0.0) hf.since[i] = s->time;
		if (k % HF_EVERY) continue;
		reach = bc_gun_reach(b);
		for (j = 0; j < men; j++) {
			const bs_player *q = &s->p[j];
			float dx = q->body.pos.x - eye.x, dy = q->body.pos.y - eye.y, d = sqrtf(dx * dx + dy * dy);
			int mm;

			if (!q->alive || q->team == p->team || d > reach || (d >= best && j != b->fight.target)) continue;
			mm = hf_shows(s, eye, q);
			if (!mm) continue;
			t = j; m = mm; best = d;
			if (j == b->fight.target) break;
		}
		if (t < 0) { hf.since[i] = -1.0; continue; }
		hf.sight_s += HF_EVERY / 60.0;
		if (b->wish.fire_pid == t && b->aim_out.point.x != 0.0f) {
			hf.aimed_s += HF_EVERY / 60.0;
			if (!bc_sight_clear(s->truth, eye, at)) hf.hidden_s += HF_EVERY / 60.0;
		}
		if (hf.since[i] < 0.0) hf.since[i] = s->time;
		if (s->time - hf.since[i] < HF_QUIET) continue;
		{
			const bs_player *q = &s->p[t];
			char r[64], l[100];

			hf.spells += s->time - hf.since[i] < HF_QUIET + HF_EVERY / 60.0 - 1e-6;
			hf.held_s += HF_EVERY / 60.0;
			bf_does(b, r, sizeof r);
			snprintf(l, sizeof l, "%-30.30s %.60s", r, hf_why(s, b, t));
			if (hf_shows(s, hf_eye(q), p) && hf_faces(p, q) && hf_faces(q, p)) {
				hf.faced_s += HF_EVERY / 60.0;
				hf_add(&hf.f_why, hf_why(s, b, t), HF_EVERY / 60.0);
				hf_add(&hf.f_shows, hf_shown(m), HF_EVERY / 60.0);
				hf_add(&hf.f_ran, l, HF_EVERY / 60.0);
				if (bc_body_speed(&p->body) > 0.64f && bc_body_speed(&q->body) > 0.64f) hf.walked_s += HF_EVERY / 60.0;
			}
			hf_add(&hf.why, hf_why(s, b, t), HF_EVERY / 60.0);
			hf_add(&hf.shows, hf_shown(m), HF_EVERY / 60.0);
			hf_add(&hf.gun, HF_GUN[p->gun >= 0 && p->gun < 3 ? p->gun : 0], HF_EVERY / 60.0);
			hf_add(&hf.far, best < 10 ? "under 10" : best < 20 ? "10 to 20" : best < 40 ? "20 to 40" : best < 80 ? "40 to 80" : "80 and over", HF_EVERY / 60.0);
			hf_add(&hf.ran, l, HF_EVERY / 60.0);
		}
	}
}

static inline int hf_by_s(const void *a, const void *b)
{
	double d = ((const hf_row *)b)->s - ((const hf_row *)a)->s;

	return d > 0 ? 1 : d < 0 ? -1 : 0;
}

static inline void hf_say(hf_table *t, const char *title, int most)
{
	int i;

	if (!t->n) return;
	qsort(t->row, (size_t)t->n, sizeof t->row[0], hf_by_s);
	printf("%s\n", title);
	for (i = 0; i < t->n && i < most; i++) printf("    %7.0f  %s\n", t->row[i].s, t->row[i].name);
}

static inline void hf_print(void)
{
	printf("held fire: an enemy in sight and in the gun's reach %.0f man-seconds; of them %.0f (%.1f%%) after %.0f s and more without a round, %d spells; the two facing each other %.0f, both walking %.0f\n",
	       hf.sight_s, hf.held_s, hf.sight_s > 0 ? 100.0 * hf.held_s / hf.sight_s : 0.0, HF_QUIET, hf.spells, hf.faced_s, hf.walked_s);
	hf_say(&hf.why, "  why (man-seconds):", 16);
	hf_say(&hf.shows, "  what of him showed:", 8);
	hf_say(&hf.gun, "  by gun:", 3);
	hf_say(&hf.far, "  by distance:", 5);
	hf_say(&hf.ran, "  what it ran, and why:", 20);
	hf_say(&hf.f_why, "  the two facing each other, why:", 12);
	hf_say(&hf.f_shows, "  ... what of him showed:", 8);
	hf_say(&hf.f_ran, "  ... what it ran, and why:", 16);
	printf("  rounds at a man: %d, %d (%.1f%%) with the aim on a point of him behind a block; the aim so %.0f of %.0f man-seconds (%.1f%%)\n",
	       hf.rounds, hf.into, hf.rounds ? 100.0 * hf.into / hf.rounds : 0.0, hf.hidden_s, hf.aimed_s, hf.aimed_s > 0 ? 100.0 * hf.hidden_s / hf.aimed_s : 0.0);
	hf_say(&hf.into_shows, "  those rounds, by what of him showed:", 8);
}

#endif
