/* settings.h -- what the server sets, by "key=value" (BL_EV_SET)
 * Copyright (C) 2026 Fran6nd. GPL-3.0-or-later; see LICENSE.
 *
 * PRIVATE to the engine (brain.h): the host pushes the event, engine.c
 * hands its text here. EVERY KEY IS A ROW of the table in settings.c, and
 * a new setting is a new row: its key, whom it may be sent for, and either
 * the field of bc_engine it is a number of or the function that takes it.
 *
 * THE SETTINGS (for everybody, or one bot where marked *):
 *   tree=<name>            * the tree to run ("default" when unset). A
 *                            value of several lines is the TEXT of trees
 *                            (bt.h), compiled on its own (with the items
 *                            and extras: it cannot refer to the built-in
 *                            files' trees) and kept beside them; the
 *                            first tree in it is the one run. FOR ONE
 *                            BOT the text is that bot's own (a gamemode's
 *                            NPC with a role of its own): compiled and
 *                            kept for it alone, replaced by its next
 *                            tree=, freed with the bot; an empty value
 *                            gives it back the world's tree. A text that
 *                            does not compile changes nothing and is said
 *                            with its line. Changing a tree in play stops
 *                            whatever action was RUNNING, once.
 *   traits=<trait>:<f>,... * every named trait's weight (persona.h) is
 *                            MULTIPLIED by f, on top of what each bot
 *                            rolled, within persona's range (0.2 to 3):
 *                            the bots keep their differences, the lot
 *                            leans. For everybody and for one bot the two
 *                            multiply. Empty clears. A name nobody knows
 *                            is said and left out.
 *   cull=voxlap|openspades   the server's floating-block personality
 *   archetypes=camper:2,pusher:3,...   the mix characters are drawn from
 *   archetype_table=<text>   the kinds of player as data (trees/
 *                            archetypes.txt, persona.h), over the built-in
 *   sight, fov, notice, memory, relay, board, noise_secs   the senses
 *   night.sight=0|1          the three rows of night sight (senses.h) hold
 *                            (0: a night world is seen as by day)
 *   night.cone=<degrees>     a lamp's cone, the whole angle (90)
 *   night.reach=<voxels>     and how far it lights (60)
 *   night.far=<voxels>       how far night vision sees a lit lamp (192)
 *   night_vision=0|1       * the bot sees by night as by day (senses.h)
 *   knows=0|1|shown        * the bot knows where every living enemy is, by
 *                            no eyes of its own; shown: only where those
 *                            are who show themselves, a lamp lit or a gun
 *                            firing (senses.h)
 *   level=<1-10>           * how good this bot is, changed in its life:
 *                            it stays who and where it is (a BOT event
 *                            with another level makes it anew)
 *   name=<text>            * what the server calls this bot: only for a
 *                            person reading a view of it (debug.c)
 *   edit=none|dig|build|all  * what a route may do to the map (none)
 *   spend=<n>                blocks a route may use (50)
 *   water=lethal|safe
 *   fire=hold|free           hold: no bot pulls a trigger or strikes a blow
 *   water.damage=<n>         health a second a wading body loses (0)
 *   built=T:k[.n],...        the blocks standing that team T built, for an
 *                            engine that came late: added to what it knows
 *                            (built_runs)
 *   zone=x0 y0 x1 y1 [nodig] [nobuild] [team N][; ...]   the rectangles
 *                            where routes do not edit (both, when neither
 *                            is said), for everybody or for team N's bots;
 *                            each set the whole list; zone=clear
 *   protect=x y z            a voxel the server will refuse to change
 *   blueprint.<name>=x y z; ...   a structure the team builds a part each
 *                            ("x y z floor": where a body climbs it)
 *                            (blueprint.h; name@team for a team's)
 *   leaders.per=<n>          leaders: one for every n of a team (5; 0:
 *                            no squads); every person leads, bots make up the rest
 *   plan.greed=<x>           how greedy a route search is (1.5; nav.h h_weight;
 *                            1: exact, and water searched as land is)
 *   plan.cap=<n>             expansions a search may take before the bot sets
 *                            off for the nearest place it found (8000; 0: none)
 *   plan.share=0|1           a team's bots going the same way share one search
 *                            (1; routes.h, the route board)
 *   plan.wait=walk|stand     what a bot does while its route is searched
 *                            (walk: on toward the goal)
 *   gaze=0|1                 1 (default): a travelling bot's head is its
 *                            own (skill_look.c). 0: it faces as it steers
 *   ping_takers=<n>          how many bots answer one ping (2)
 *   ping_radius=<voxels>     and from how far (40; aosbot's numbers)
 *   item.<name>=<count>    * what a bot holds ("inf": without end)
 *   item.<name>.tree=<text>  the item's own decision (engine.c, THE ITEMS TREE)
 *   item.<name>.guide=<secs> how long the aim stays on the man it was
 *                            used on (a guided thing follows the aim)
 *   item.<name>.blast=<blocks> how far from the point aimed at its use takes
 *                            blocks out (0: none; a rocket's crater 3)
 *   extra.<name>.tree=<text> a script's addition to every bot (engine.c, THE EXTRAS TREE)
 *   anything else            is kept, for a tree's `if setting <key>`.
 *
 * A setting marked * is not kept for `if setting`, nor is one with a name
 * in its key (item., extra., fact., place., blueprint.); every other is.
 *
 * A VALUE TOO LONG FOR ONE RECORD (a tree's text: a record is under 1000
 * bytes) comes in pieces, each a record of its own: "+key#<total>=..."
 * first, "+key=..." for those between, and "+key!=..." last
 * (part_add). The whole is taken only if every piece came -- its length
 * is the total said -- and is else refused and said: a tree is never run
 * cut short. The most is 64 KiB.
 */
#ifndef BC_SETTINGS_H
#define BC_SETTINGS_H

#include "brain.h"

/* A BL_EV_SET's text, for the bot `pid` or (BL_NO_PLAYER) for everybody.
 * One for a bot there is none of, or for one bot when the key is
 * everybody's (or the other way about), is ignored. */
void bc_settings_event(bc_engine *e, int pid, const char *text);

/* The table, read: the i-th key, NULL past the last, and whom it may be
 * sent for. A key that ends in "." is the beginning of one ("item."). */
enum { BC_SET_WORLD, BC_SET_BOT, BC_SET_EITHER };
const char *bc_settings_key(int i, int *who);

/* --- what the rows ask of engine.c ------------------------------------- */

/* tree=, for a bot (b) or for everybody (NULL) */
void bc_engine_set_tree(bc_engine *e, bc_bot *b, const char *val);
/* item.<key>=, or extra.<key>= (extra): a count for one bot (only) or
 * all, or a part of the item's definition */
void bc_engine_set_item(bc_engine *e, bc_bot *only, const char *key, const char *val, int extra);
/* A new table of kinds: the mix said before read again over it (a mix
 * naming a kind it has not keeps the old table: 0), every bot drawn again. */
int bc_engine_use_kinds(bc_engine *e, const bc_kinds *t);
/* a bot's character, drawn from its seed over the mix and traits= as they are */
void bc_engine_roll_persona(bc_engine *e, bc_bot *b);
/* THE BRIDGE: fact.<name>= and place.<name>=, for a bot or (NULL) the world */
void bc_bridge_fact(bc_engine *e, bc_bot *b, const char *name, const char *val);
void bc_bridge_place(bc_engine *e, bc_bot *b, const char *name, const char *val);

#endif
