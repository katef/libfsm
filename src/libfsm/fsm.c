/*
 * Copyright 2008-2017 Katherine Flavel
 *
 * See LICENCE for the full copyright terms.
 */

#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <errno.h>

#include <fsm/alloc.h>
#include <fsm/fsm.h>
#include <fsm/endid.h>
#include <fsm/eager.h>
#include <fsm/pred.h>

#include <adt/alloc.h>
#include <adt/set.h>
#include <adt/stateset.h>
#include <adt/edgeset.h>

#include "internal.h"
#include "capture.h"
#include "endids.h"
#include "eager_output.h"

/* guess for default state allocation */
#define FSM_DEFAULT_STATEALLOC 128

static void
free_contents(struct fsm *fsm)
{
	size_t i;

	assert(fsm != NULL);

	for (i = 0; i < fsm->statecount; i++) {
		state_set_free(fsm->states[i].epsilons);
		edge_set_free(fsm->alloc, fsm->states[i].edges);
	}

	fsm_capture_free(fsm);
	fsm_endid_free(fsm);
	fsm_eager_output_free(fsm);

	if (fsm->linkage_info != NULL) {
		state_set_free(fsm->linkage_info->anchored_starts);
		state_set_free(fsm->linkage_info->anchored_ends);
		f_free(fsm->alloc, fsm->linkage_info);
	}
	f_free(fsm->alloc, fsm->states);
}

struct fsm *
fsm_new_statealloc(const struct fsm_alloc *alloc, size_t statealloc)
{
	struct fsm *new;

	if (alloc != NULL) {
		assert(alloc->free != NULL);
		assert(alloc->calloc != NULL);
		assert(alloc->malloc != NULL);
		assert(alloc->realloc != NULL);
	}

	if (statealloc == 0) {
		return fsm_new(alloc);
	}

	if (statealloc > FSM_STATECOUNT_MAX) {
		errno = ENOMEM;
		return NULL;
	}

	new = f_malloc(alloc, sizeof *new);
	if (new == NULL) {
		return NULL;
	}

	new->alloc        = alloc;
	new->statealloc   = statealloc;
	new->statecount   = 0;
	new->endcount     = 0;
	new->capture_info = NULL;
	new->endid_info   = NULL;
	new->linkage_info = NULL;

	new->states = f_malloc(new->alloc, new->statealloc * sizeof *new->states);
	if (new->states == NULL) {
		f_free(new->alloc, new);
		return NULL;
	}

	fsm_clearstart(new);

	if (!fsm_capture_init(new)) {
		f_free(new->alloc, new->states);
		f_free(new->alloc, new);
		return NULL;
	}

	if (!fsm_endid_init(new)) {
		fsm_capture_free(new);
		f_free(new->alloc, new->states);
		f_free(new->alloc, new);
		return NULL;
	}

	if (!fsm_eager_output_init(new)) {
		fsm_capture_free(new);
		fsm_endid_free(new);
		f_free(new->alloc, new->states);
		f_free(new->alloc, new);
		return NULL;
	}

	return new;
}

struct fsm *
fsm_new(const struct fsm_alloc *alloc)
{
	return fsm_new_statealloc(alloc, FSM_DEFAULT_STATEALLOC);
}

void
fsm_free(struct fsm *fsm)
{
	assert(fsm != NULL);

	free_contents(fsm);

	f_free(fsm->alloc, fsm);
}

void
fsm_move(struct fsm *dst, struct fsm *src)
{
	assert(src != NULL);
	assert(dst != NULL);

	if (dst->alloc != src->alloc) {
		fsm_free(src);
		errno = EINVAL;
		return; /* XXX: failure is destructive to src */
	}

	free_contents(dst);

	dst->states     = src->states;
	dst->start      = src->start;
	dst->hasstart   = src->hasstart;
	dst->statecount = src->statecount;
	dst->statealloc = src->statealloc;
	dst->endcount   = src->endcount;

	dst->capture_info = src->capture_info;
	dst->endid_info = src->endid_info;
	dst->eager_output_info = src->eager_output_info;
	dst->linkage_info = src->linkage_info;

	f_free(src->alloc, src);
}

unsigned int
fsm_countstates(const struct fsm *fsm)
{
	assert(fsm != NULL);

	return fsm->statecount;
}

unsigned int
fsm_countedges(const struct fsm *fsm)
{
	unsigned int n = 0;
	size_t i;

	for (i = 0; i < fsm->statecount; i++) {
		n += edge_set_count(fsm->states[i].edges);
	}

	return n;
}

