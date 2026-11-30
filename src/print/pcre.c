/*
 * Copyright 2008-2017 Katherine Flavel
 *
 * See LICENCE for the full copyright terms.
 */

#include <ctype.h>
#include <assert.h>
#include <limits.h>
#include <stdlib.h>
#include <stdio.h>

#include <fsm/fsm.h>
#include <fsm/options.h>

#include <print/esc.h>

int
pcre_escputc(FILE *f, const struct fsm_options *opt, char c)
{
	assert(f != NULL);
	assert(opt != NULL);

	if (opt->always_hex) {
		return fprintf(f, "\\x%02x", (unsigned char) c);
	}

	switch (c) {
	case '^': return fprintf(f, "\\^");
	case '$': return fprintf(f, "\\$");
	case '(': return fprintf(f, "\\(");
	case ')': return fprintf(f, "\\)");

	case '|': return fprintf(f, "\\|");
	case '[': return fprintf(f, "\\[");
	case ']': return fprintf(f, "\\]");
	case '+': return fprintf(f, "\\+");
	case '*': return fprintf(f, "\\*");
	case '?': return fprintf(f, "\\?");
	case '.': return fprintf(f, "\\.");
	case '{': return fprintf(f, "\\{");
	case '}': return fprintf(f, "\\}");

	case '\f': return fprintf(f, "\\f");
	case '\n': return fprintf(f, "\\n");
	case '\r': return fprintf(f, "\\r");
	case '\t': return fprintf(f, "\\t");

	/* TODO: probably others; this is a cursory attempt */

	case '\\': return fprintf(f, "\\\\");

	default:
		break;
	}

	if (!isprint((unsigned char) c)) {
		return fprintf(f, "\\x%02x", (unsigned char) c);
	}

	return fprintf(f, "%c", c);
}

int
pcre_escputc_class(FILE *f, const struct fsm_options *opt, char c)
{
	if (c == '-') {
		return fprintf(f, "\\-");
	}

	return pcre_escputc(f, opt, c);
}

