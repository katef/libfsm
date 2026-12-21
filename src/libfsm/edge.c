/*
 * Copyright 2008-2017 Katherine Flavel
 *
 * See LICENCE for the full copyright terms.
 */

#include <assert.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdio.h>
#include <limits.h>
#include <errno.h>

#include <fsm/fsm.h>

#include <print/esc.h>

#include <adt/set.h>
#include <adt/bitmap.h>
#include <adt/stateset.h>
#include <adt/edgeset.h>

#include "internal.h"

int
fsm_addedge_epsilon(struct fsm *fsm,
	fsm_state_t from, fsm_state_t to)
{
	assert(fsm != NULL);
	assert(from < fsm->statecount);
	assert(to < fsm->statecount);

	if (!state_set_add(&fsm->states[from].epsilons, fsm->alloc, to)) {
		return 0;
	}

	return 1;
}

int
fsm_addedge_any(struct fsm *fsm,
	fsm_state_t from, fsm_state_t to)
{
	struct bm bm;

	assert(fsm != NULL);
	assert(from < fsm->statecount);
	assert(to < fsm->statecount);

	bm_clear(&bm);
	bm_invert(&bm);

	if (!edge_set_add_bulk(&fsm->states[from].edges, fsm->alloc, bm.map, to)) {
		return 0;
	}

	return 1;
}

int
fsm_addedge_literal(struct fsm *fsm,
	fsm_state_t from, fsm_state_t to,
	char c)
{
	assert(fsm != NULL);
	assert(from < fsm->statecount);
	assert(to < fsm->statecount);

	if (!edge_set_add(&fsm->states[from].edges, fsm->alloc, (unsigned char) c, to)) {
		return 0;
	}

	return 1;
}

int
fsm_addedge_range(struct fsm *fsm,
	fsm_state_t from, fsm_state_t to,
	char x, char y)
{
	struct bm bm;

	assert(fsm != NULL);
	assert(from < fsm->statecount);
	assert(to < fsm->statecount);

	if ((unsigned char) x > (unsigned char) y) {
		errno = EINVAL;
		return 0;
	}

	bm_clear(&bm);
	bm_range(&bm, (unsigned char) x, (unsigned char) y);

	if (!edge_set_add_bulk(&fsm->states[from].edges, fsm->alloc, bm.map, to)) {
		return 0;
	}

	return 1;
}

