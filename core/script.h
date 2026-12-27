/* script.h -- the bridge: what a server's script tells the trees
 * Copyright (C) 2026 Fran6nd. GPL-3.0-or-later; see LICENSE.
 *
 * THE BRIDGE: what a server's script tells the trees, by names of its
 * own choosing. The engine knows none of them -- no gamemode, no item,
 * no script: it carries the names, and the trees ask by name.
 *   fact.<name>=<number>   * a FACT: the condition and the score `fact
 *                            <name>` read it. For everybody, or for one
 *                            bot (its own is read before the world's).
 *                            Empty: forgotten. Names are letters, digits
 *                            and _, 23 at most; 64 for the world, 8 a
 *                            bot: one more is refused and said. Nothing
 *                            is done when a fact changes: a pick sees it
 *                            at its next choice (`every`).
 *   place.<name>=x y z     * a PLACE, written `@<name>` wherever a tree
 *   place.<name>=pid <n>     takes a place: a point, or wherever player n
 *                            is while he lives. The same rules; 32 for
 *                            the world, 4 a bot. While it is not set,
 *                            `knows @name` is false and going there
 *                            fails, as for any place there is none of.
 *   blueprint.<name>=...     a structure the team builds a part each, in the
 *                            world's name or a team's ("name@1"): kept
 *                            and laid out by blueprint.h
 *   (and `do tell <name> ...` goes the other way: skill_misc.c, BL_AC_TELL)
 *
 * A name the world is told may end in a TEAM SCOPE, "@1" or "@2": that
 * team's bots read it under the name before the "@". A bot asks by the
 * plain name and gets its own, else its team's, else the world's.
 *
 * PRIVATE to the engine (brain.h, which holds what is kept: a bot its own,
 * the engine the world's). settings.c calls the setters, for the settings
 * of those names; the words that read them (vocab.c, skill_misc.c) ask.
 */
#ifndef BC_SCRIPT_H
#define BC_SCRIPT_H

#include <stdint.h>

#include "botlink.h"

struct bc_bot;
struct bc_engine;

enum { BC_BRIDGE_NAME = 24, BC_FACTS_MAX = 64, BC_BOT_FACTS_MAX = 8, BC_SPLACES_MAX = 32, BC_BOT_SPLACES_MAX = 4 };

typedef struct bc_fact { char name[BC_BRIDGE_NAME]; float value; } bc_fact;      /* name "": free */
typedef struct bc_splace {
	char name[BC_BRIDGE_NAME];
	uint8_t follows;        /* 1: it is where player `pid` is, while he lives */
	uint8_t pid;
	bl_vec3 pos;
} bc_splace;

/* fact.<name>= and place.<name>=, for a bot or (NULL) for the world; an
 * empty value forgets it. blueprint.<name>= is the world's (or a team's)
 * alone. A name or a value that is none is said and ignored. */
void bc_script_fact(struct bc_engine *e, struct bc_bot *b, const char *name, const char *val);
void bc_script_place(struct bc_engine *e, struct bc_bot *b, const char *name, const char *val);
void bc_script_blueprint(struct bc_engine *e, const char *name, const char *val);

/* A fact's value; a script's place, without its `@`. 0 when there is none
 * of that name (or the player it follows is not alive). */
int bc_fact_get(const struct bc_bot *b, const char *name, float *out);
int bc_splace_get(const struct bc_bot *b, const char *name, bl_vec3 *out);

#endif
