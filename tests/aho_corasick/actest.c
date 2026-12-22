/*
 * Copyright 2008-2017 Katherine Flavel
 *
 * See LICENCE for the full copyright terms.
 */

#define _POSIX_C_SOURCE 200112L

#include <unistd.h>

#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>

#include <fsm/fsm.h>
#include <fsm/eager.h>
#include <fsm/endid.h>
#include <fsm/bool.h>
#include <fsm/print.h>
#include <fsm/options.h>

#include <re/re.h>
#include <re/strings.h>

// XXX
struct trie_graph;
void
trie_dump(const struct trie_graph *g, FILE *f);

static struct fsm_options opt;

struct word_list {
	char **list;
	size_t len;
	size_t cap;
};

static void
wordlist_init(struct word_list *words, size_t cap)
{
	static const struct word_list zero;

	*words = zero;

	words->cap = cap;
	words->list = malloc(cap * sizeof(words->list[0]));
	if (words->list == NULL) {
		perror("allocating word list");
		exit(EXIT_FAILURE);  /* YOLO! */
	}
}

static void
wordlist_add(struct word_list *words, const char *w0)
{
	size_t wlen;
	char *w;

	if (words->len >= words->cap) {
		size_t newcap;
		char **wl;

		if (words->cap < 16384) {
			newcap = words->cap * 2;
		} else {
			newcap = words->cap + words->cap/4;
		}

		wl = malloc(newcap * sizeof wl[0]);
		if (wl == NULL) {
			perror("adding word");
			exit(EXIT_FAILURE);
		}

		memcpy(wl, words->list, words->len * sizeof words->list[0]);
		free(words->list);

		words->list = wl;
		words->cap = newcap;
	}

	wlen = strlen(w0);
	w = malloc(wlen+1);
	if (w == NULL) {
		perror("adding word");
		exit(EXIT_FAILURE);  /* YOLO! */
	}

	memcpy(w,w0,wlen+1);
	words->list[words->len++] = w;
}

static void
wordlist_finalize(struct word_list *words)
{
	static const struct word_list zero;
	size_t i;

	assert(words != NULL);

	for (i=0; i < words->len; i++) {
		free(words->list[i]);
	}

	free(words->list);
	*words = zero;
}

int main(int argc, char *argv[]) {
	struct fsm *fsm;
	char s[BUFSIZ];
	enum fsm_print_lang lang;

	const char *pname = argv[0];

	int anchored_left   = 1;
	int anchored_right  = 1;
	int flag_trie_dump  = 0;
	int flag_use_endids = 0;

	enum re_strings_flags flags;

	struct word_list words;

	opt.anonymous_states  = 1;
	opt.consolidate_edges = 1;

	lang = FSM_PRINT_FSM;

	{
		int c;

		while (c = getopt(argc, argv, "h" "d" "lrute"), c != -1) {
			switch (c) {
			case 'u': anchored_left  = 0;
				  anchored_right = 0;  break;

			case 'l': anchored_left  = 1;  break;
			case 'r': anchored_right = 1;  break;

			case 'd': lang = FSM_PRINT_DOT; break;

			case 't': flag_trie_dump  = 1; break;
			case 'e': flag_use_endids = 1; break;

			case 'h':
			case '?':
			default:
				goto usage;
			}
		}

		argc -= optind;
		argv += optind;
	}

	if (argc > 0) {
		goto usage;
	}

	wordlist_init(&words, 1024);

	while (fgets(s, sizeof s, stdin) != NULL) {
		const char *p = s;

		s[strcspn(s, "\n")] = '\0';
		wordlist_add(&words, p);
	}

	flags = 0;
	if (anchored_left) {
		flags |= RE_STRINGS_ANCHOR_LEFT;
	}

	if (anchored_right) {
		flags |= RE_STRINGS_ANCHOR_RIGHT;
	}

	if (!flag_use_endids && !flag_trie_dump) {
		fsm = re_strings(NULL, (const char **) words.list, words.len, flags);
	} else {
		/* this is re_strings(), but with support for endids */
		struct re_strings *g;
		size_t i;

		g = re_strings_new();
		if (g == NULL) {
			perror("re_strings_new");
			abort();
		}

		for (i = 0; i < words.len; i++) {
			fsm_end_id_t endid = i;

			if (!re_strings_add_str(g, words.list[i], flag_use_endids ? &endid : NULL)) {
				perror("re_strings_add_str");
				abort();
			}
		}

		fsm = re_strings_build(g, NULL, flags);

		if (flag_trie_dump) {
			trie_dump((void *) g, stderr);
		}

		re_strings_free(g);

	}

	wordlist_finalize(&words);

	if (fsm == NULL) {
		perror("converting trie to fsm");

		exit(EXIT_FAILURE);
	}

	fsm_print(stdout, fsm, &opt, NULL, lang);

	fsm_free(fsm);

	return 0;

usage:

	fprintf(stderr, "usage: %s [-dlrute]\n", pname);
	fprintf(stderr, "       %s -h\n", pname);

	return 1;
}

