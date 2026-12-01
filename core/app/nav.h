/* SPDX-License-Identifier: Apache-2.0 */
/*
 * core/app/nav.h — the screen stack: which screen is up and the path back
 * to the main menu, plus the list epoch, the counter every list rebuild and
 * every stack move bumps. The stack and the counter are private to nav.c.
 */

#ifndef CORE_APP_NAV_H
#define CORE_APP_NAV_H

#include <stdint.h>

/* The list epoch: bumped by every list rebuild and every stack move, compared
 * by whatever caches something about a list (the partial repaint, the A-Z
 * index, a pending row tap). */
uint32_t list_epoch(void);
void     list_epoch_bump(void);

typedef enum { SCR_MENU, SCR_MUSIC, SCR_ARTISTS, SCR_SONGS, SCR_GENRES,
               SCR_PLAYLISTS, SCR_PLAYLIST, SCR_OTG, SCR_SEARCH,
               SCR_BROWSER, SCR_NOWPLAYING, SCR_QUEUE, SCR_SETTINGS,
               SCR_BATTERY, SCR_CHARGING } screen_t;
/* The deepest legal path is 8: MENU, MUSIC, ARTISTS, BROWSER, SONGS,
 * NOWPLAYING, QUEUE, plus ONE modal (Search is no deeper: it sits where
 * ARTISTS does, and the BROWSER an album hit opens sits where BROWSER does;
 * On-The-Go is no deeper either — MENU, PLAYLISTS, OTG, NOWPLAYING, QUEUE
 * plus a modal is 6) (scr_push_modal replaces a modal with a
 * modal, so BATTERY and CHARGING never stack). The headroom is deliberate:
 * this used to be exactly 8 without SONGS counted, and a DISKSAFE edge at
 * the bottom of that path retried the push every pass with dirty set — a
 * full-repaint loop until a button cleared it. A new screen still deserves
 * a look at the arithmetic; the UART line is what says it was wrong. RIGHT
 * on a list pushes NOWPLAYING where a SELECT would have, so the jump adds no
 * depth beyond the path above. */
#define SCR_STACK_MAX 12

/* Reading the stack: 0 is the bottom, scr_depth() - 1 the screen that is up. */
int       scr_depth(void);
screen_t  scr_at(int i);
int       scr_on_stack(screen_t s);
/* Empty it (boot; the caller pushes the root), or keep only the bottom `n`.
 * Neither bumps the epoch; scr_truncate(0) leaves the main menu alone on it. */
void      scr_reset(void);
void      scr_truncate(int n);

void      scr_push(screen_t s);
void      scr_pop(void);
screen_t  scr_cur(void);
int       scr_is_modal(screen_t s);
void      scr_push_modal(screen_t s);
int scr_pop_to_root(void);

#endif /* CORE_APP_NAV_H */
