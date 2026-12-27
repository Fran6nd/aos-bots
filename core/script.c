/* script.c -- script.h: the names a server's script gave, kept and looked up
 * Copyright (C) 2026 Fran6nd. GPL-3.0-or-later; see LICENSE.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "brain.h"

/* A name: letters, digits, _. For the world's facts and places it may end
 * in a TEAM SCOPE, "@1" or "@2": the bots of that team read it under the
 * name before the "@" (bc_fact_get, bc_splace_get) -- what a mode with
 * one of a thing for each team (a stair, a base of its own) tells once
 * for the team, not once for every bot (a bot holds few of its own). */
static int name_ok(const char *name, int world)
{
	size_t i, n = strlen(name);

	if (n == 0 || n >= BC_BRIDGE_NAME)
		return 0;
	if (world && n > 2 && name[n - 2] == '@' && (name[n - 1] == '1' || name[n - 1] == '2'))
		n -= 2;
	for (i = 0; i < n; i++) {
		char c = name[i];

		if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'))
			return 0;
	}
	return 1;
}

/* fact.<name>=<number>, for everybody or for one bot; empty: forgotten */
void bc_script_fact(bc_engine *e, bc_bot *b, const char *name, const char *val)
{
	bc_fact *t = b ? b->facts : e->facts, *slot = NULL;
	int n = b ? BC_BOT_FACTS_MAX : BC_FACTS_MAX, i;
	char *end;
	double v;

	if (!name_ok(name, b == NULL)) {
		bc_engine_log(e, 2, "fact.%.40s=: not a name (letters, digits, _, for the world @1 or @2 at the end; %d at most): ignored", name, BC_BRIDGE_NAME - 1);
		return;
	}
	for (i = 0; i < n; i++) {
		if (!strcmp(t[i].name, name)) { slot = &t[i]; break; }
		if (!slot && !t[i].name[0]) slot = &t[i];
	}
	if (!val[0]) {                          /* forgotten */
		if (i < n) memset(&t[i], 0, sizeof t[i]);
		return;
	}
	v = strtod(val, &end);
	if (end == val || !(v == v)) {
		bc_engine_log(e, 2, "fact.%s=%.40s: not a number: ignored", name, val);
		return;
	}
	if (!slot) {
		bc_engine_log(e, 2, "fact.%s=: no room for another fact (%d %s): ignored", name, n, b ? "a bot" : "for the world");
		return;
	}
	strcpy(slot->name, name);
	slot->value = (float)v;
}

/* place.<name>="x y z" or "pid <n>", for everybody or for one bot; empty: forgotten */
void bc_script_place(bc_engine *e, bc_bot *b, const char *name, const char *val)
{
	bc_splace *t = b ? b->places : e->places, *slot = NULL;
	int n = b ? BC_BOT_SPLACES_MAX : BC_SPLACES_MAX, i, pid = -1;
	float x, y, z;

	if (!name_ok(name, b == NULL)) {
		bc_engine_log(e, 2, "place.%.40s=: not a name (letters, digits, _, for the world @1 or @2 at the end; %d at most): ignored", name, BC_BRIDGE_NAME - 1);
		return;
	}
	for (i = 0; i < n; i++) {
		if (!strcmp(t[i].name, name)) { slot = &t[i]; break; }
		if (!slot && !t[i].name[0]) slot = &t[i];
	}
	if (!val[0]) {
		if (i < n) memset(&t[i], 0, sizeof t[i]);
		return;
	}
	if (sscanf(val, "pid %d", &pid) == 1) {
		if (pid < 0 || pid >= BL_MAX_PLAYERS || pid == BL_NO_PLAYER) pid = -2;
	} else if (sscanf(val, "%f %f %f", &x, &y, &z) != 3 || !(x == x) || !(y == y) || !(z == z)) {
		pid = -2;
	}
	if (pid == -2) {
		bc_engine_log(e, 2, "place.%s=%.40s: neither \"x y z\" nor \"pid <n>\": ignored", name, val);
		return;
	}
	if (!slot) {
		bc_engine_log(e, 2, "place.%s=: no room for another place (%d %s): ignored", name, n, b ? "a bot" : "for the world");
		return;
	}
	memset(slot, 0, sizeof *slot);
	strcpy(slot->name, name);
	if (pid >= 0) { slot->follows = 1; slot->pid = (uint8_t)pid; }
	else { slot->pos.x = x; slot->pos.y = y; slot->pos.z = z; }
}

/* "<name>@<its team>": the world's name for a team's own (name_ok) */
static void team_name(const bc_bot *b, const char *name, char out[BC_BRIDGE_NAME + 2])
{
	int team = bc_me(b)->team;

	out[0] = 0;
	if ((team == 1 || team == 2) && strlen(name) + 2 < BC_BRIDGE_NAME)
		snprintf(out, BC_BRIDGE_NAME + 2, "%s@%d", name, team);
}

/* blueprint.<name>="x y z; ...", the world's or ("name@1") a team's */
void bc_script_blueprint(bc_engine *e, const char *name, const char *val)
{
	char err[120];

	if (!e->blueprints || !bc_blueprint_set(e->blueprints, name, val, err, sizeof err))
		bc_engine_log(e, 2, "blueprint.%.30s: %s: ignored", name, e->blueprints ? err : "no memory");
}

/* its own, its team's, the world's */
int bc_fact_get(const bc_bot *b, const char *name, float *out)
{
	const bc_engine *e = b->e;
	char tn[BC_BRIDGE_NAME + 2];
	int i, pass;

	for (i = 0; i < BC_BOT_FACTS_MAX; i++)
		if (b->facts[i].name[0] && !strcmp(b->facts[i].name, name)) { *out = b->facts[i].value; return 1; }
	team_name(b, name, tn);
	for (pass = 0; pass < 2; pass++)
		for (i = 0; i < BC_FACTS_MAX; i++)
			if (e->facts[i].name[0] && !strcmp(e->facts[i].name, pass ? name : tn)) { *out = e->facts[i].value; return 1; }
	return 0;
}

int bc_splace_get(const bc_bot *b, const char *name, bl_vec3 *out)
{
	const bc_engine *e = b->e;
	const bc_splace *p = NULL;
	char tn[BC_BRIDGE_NAME + 2];
	int i, pass;

	for (i = 0; i < BC_BOT_SPLACES_MAX && !p; i++)
		if (b->places[i].name[0] && !strcmp(b->places[i].name, name)) p = &b->places[i];
	team_name(b, name, tn);
	for (pass = 0; pass < 2 && !p; pass++)
		for (i = 0; i < BC_SPLACES_MAX && !p; i++)
			if (e->places[i].name[0] && !strcmp(e->places[i].name, pass ? name : tn)) p = &e->places[i];
	if (!p)
		return 0;
	if (p->follows) {
		if (e->w.players[p->pid].state != BL_ALIVE) return 0;
		*out = e->w.players[p->pid].pos;
	} else {
		*out = p->pos;
	}
	return 1;
}
