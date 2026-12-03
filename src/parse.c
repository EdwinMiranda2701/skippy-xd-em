#include "parse.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *
dup_range(const char *start, size_t len) {
	if (len == SIZE_MAX)
		return NULL;
	char *copy = malloc(len + 1u);
	if (!copy)
		return NULL;
	memcpy(copy, start, len);
	copy[len] = '\0';
	return copy;
}

static void
trim_span(const char **start, size_t *len) {
	const char *s = *start;
	size_t n = *len;
	while (n > 0 && isspace((unsigned char)*s)) {
		s++;
		n--;
	}
	while (n > 0 && isspace((unsigned char)s[n - 1u]))
		n--;
	*start = s;
	*len = n;
}

int
status_code_unpack(int code, bool *negated) {
	if (code > 0) {
		if (negated)
			*negated = false;
		return code;
	}
	if (code == -1) {
		if (negated)
			*negated = false;
		return -1;
	}
	if (code == -2) {
		if (negated)
			*negated = true;
		return -1;
	}
	if (code <= -3) {
		if (negated)
			*negated = true;
		return -(code + 2);
	}
	if (negated)
		*negated = false;
	return 0;
}

bool
status_code_valid(int code) {
	bool negated = false;
	int base = status_code_unpack(code, &negated);
	(void)negated;
	switch (base) {
		case -1:
		case 1:
		case 4:
		case 8:
		case 12:
		case 16:
		case 32:
			return true;
		default:
			return false;
	}
}

static bool
status_single_matches(int status, unsigned int state_mask, bool is_floating) {
	if (status == -1)
		return is_floating;
	if (status > 0)
		return (state_mask & (unsigned int)status) == (unsigned int)status;
	return false;
}

bool
status_filter_matches(const int *codes, size_t count,
		unsigned int state_mask, bool is_floating) {
	if (!codes || count == 0)
		return true;

	bool has_positive = false;
	bool positive_matched = false;

	for (size_t i = 0; i < count; i++) {
		bool negated = false;
		int status = status_code_unpack(codes[i], &negated);
		if (status == 0)
			return false;
		bool matched = status_single_matches(status, state_mask, is_floating);
		if (negated) {
			if (matched)
				return false;
		} else {
			has_positive = true;
			positive_matched |= matched;
		}
	}

	return !has_positive || positive_matched;
}

bool
parse_status_list(const char *input, status_lookup_fn lookup,
		int **statuses, size_t *count, char **encoded) {
	if (!input || !*input || !lookup || !statuses || !count || !encoded)
		return false;

	int *values = NULL;
	size_t nvalues = 0;
	const char *start = input;
	for (;;) {
		const char *end = strchr(start, ',');
		size_t raw_len = end ? (size_t)(end - start) : strlen(start);
		const char *tok = start;
		size_t len = raw_len;
		trim_span(&tok, &len);
		if (!len)
			goto fail;

		bool negated = false;
		if (*tok == '!') {
			negated = true;
			tok++;
			len--;
			trim_span(&tok, &len);
			if (!len || *tok == '!')
				goto fail;
		}

		char *token = dup_range(tok, len);
		if (!token)
			goto fail;
		int base = lookup(token);
		free(token);
		if (!base)
			goto fail;

		int encoded_val = base;
		if (negated) {
			if (base == -1) {
				encoded_val = -2;
			} else if (base > 0 && base <= SCHAR_MAX - 2) {
				encoded_val = -(base + 2);
			} else {
				goto fail;
			}
		}

		int *grown = realloc(values, (nvalues + 1u) * sizeof(*values));
		if (!grown)
			goto fail;
		values = grown;
		values[nvalues++] = encoded_val;
		if (!end)
			break;
		start = end + 1;
	}

	if (nvalues > SIZE_MAX - 1u)
		goto fail;
	char *wire = malloc(nvalues + 1u);
	if (!wire)
		goto fail;
	for (size_t i = 0; i < nvalues; i++) {
		if (values[i] < SCHAR_MIN || values[i] > SCHAR_MAX || values[i] == 0) {
			free(wire);
			goto fail;
		}
		wire[i] = (char)(signed char)values[i];
	}
	wire[nvalues] = '\0';
	*statuses = values;
	*count = nvalues;
	*encoded = wire;
	return true;

fail:
	free(values);
	return false;
}

static bool
desktop_token(const char *start, size_t len, long *value, bool *negated) {
	trim_span(&start, &len);
	if (!len)
		return false;

	bool neg = false;
	if (*start == '!') {
		neg = true;
		start++;
		len--;
		trim_span(&start, &len);
		if (!len || *start == '!')
			return false;
	}

	char *token = dup_range(start, len);
	if (!token)
		return false;
	errno = 0;
	char *end = NULL;
	long parsed = strtol(token, &end, 10);
	bool valid = !errno && end == token + len
		&& parsed >= (neg ? 0 : -1) && parsed <= INT_MAX;
	free(token);
	if (valid) {
		if (value)
			*value = parsed;
		if (negated)
			*negated = neg;
	}
	return valid;
}

static bool
desktop_filter_scan(const char *input, long desktop, bool match_only) {
	if (!input || !*input)
		return false;
	const char *start = input;
	bool has_positive = false;
	bool positive_matched = false;
	bool negative_matched = false;

	for (;;) {
		const char *end = strchr(start, ',');
		size_t len = end ? (size_t)(end - start) : strlen(start);
		long value = 0;
		bool negated = false;
		if (!desktop_token(start, len, &value, &negated))
			return false;
		if (negated) {
			negative_matched |= (value == desktop);
		} else {
			has_positive = true;
			positive_matched |= (value == -1 || value == desktop);
		}
		if (!end) {
			if (!match_only)
				return true;
			return (!has_positive || positive_matched) && !negative_matched;
		}
		start = end + 1;
	}
}

bool
desktop_filter_valid(const char *input) {
	return desktop_filter_scan(input, 0, false);
}

bool
desktop_filter_matches(const char *input, long desktop) {
	return desktop_filter_scan(input, desktop, true);
}

char *
desktop_name_at(const unsigned char *data, size_t length, unsigned int desktop) {
	const unsigned char *cursor = data;
	size_t remaining = length;
	for (unsigned int i = 0; cursor && i <= desktop; i++) {
		const unsigned char *nul = memchr(cursor, '\0', remaining);
		if (!nul)
			break;
		if (i == desktop)
			return dup_range((const char *)cursor, (size_t)(nul - cursor));
		size_t consumed = (size_t)(nul - cursor) + 1u;
		cursor += consumed;
		remaining -= consumed;
	}
	char fallback[32];
	int len = snprintf(fallback, sizeof(fallback), "%u", desktop);
	return len > 0 ? dup_range(fallback, (size_t)len) : NULL;
}

static bool
contains_ci_span(const char *text, const char *sub, size_t sub_len) {
	if (!sub_len)
		return true;
	if (!text)
		return false;
	for (const char *s = text; *s; s++) {
		size_t i = 0;
		while (i < sub_len && s[i] &&
				tolower((unsigned char)s[i]) == tolower((unsigned char)sub[i]))
			i++;
		if (i == sub_len)
			return true;
	}
	return false;
}

static const char *
utf8_next_char(const char *s) {
	if (!*s)
		return s;
	s++;
	while (*s && (((unsigned char)*s & 0xC0u) == 0x80u))
		s++;
	return s;
}

static bool
glob_match_ci_span(const char *pat, size_t pat_len, const char *text) {
	const char *s = text ? text : "";
	size_t pi = 0;
	size_t star_pi = SIZE_MAX;
	const char *star_si = NULL;

	while (*s) {
		if (pi < pat_len && pat[pi] == '*') {
			star_pi = pi++;
			star_si = s;
		} else if (pi < pat_len && pat[pi] == '?') {
			pi++;
			s = utf8_next_char(s);
		} else if (pi < pat_len &&
				tolower((unsigned char)pat[pi]) == tolower((unsigned char)*s)) {
			pi++;
			s++;
		} else if (star_pi != SIZE_MAX) {
			pi = star_pi + 1u;
			star_si = utf8_next_char(star_si);
			s = star_si;
		} else {
			return false;
		}
	}

	while (pi < pat_len && pat[pi] == '*')
		pi++;

	return pi == pat_len;
}

static bool
token_matches_text(const char *pat, size_t pat_len, const char *text) {
	const char *s = text ? text : "";
	for (size_t i = 0; i < pat_len; i++) {
		if (pat[i] == '*' || pat[i] == '?')
			return glob_match_ci_span(pat, pat_len, s);
	}
	return contains_ci_span(s, pat, pat_len);
}

static bool
pattern_filter_eval(const char *input, const char *text1, const char *text2,
		bool dual_texts, bool match_only) {
	if (!input || !*input)
		return false;

	const char *start = input;
	bool has_positive = false;
	bool positive_matched = false;
	bool negative_matched = false;

	for (;;) {
		const char *end = strchr(start, ',');
		size_t raw_len = end ? (size_t)(end - start) : strlen(start);
		const char *tok = start;
		size_t len = raw_len;
		trim_span(&tok, &len);
		if (!len)
			return false;

		bool negated = false;
		if (*tok == '!') {
			negated = true;
			tok++;
			len--;
			trim_span(&tok, &len);
			if (!len || *tok == '!')
				return false;
		}

		if (match_only) {
			bool matched = false;
			if (dual_texts) {
				if (!text1 && !text2) {
					matched = token_matches_text(tok, len, "");
				} else {
					if (text1)
						matched |= token_matches_text(tok, len, text1);
					if (text2)
						matched |= token_matches_text(tok, len, text2);
				}
			} else {
				matched = token_matches_text(tok, len, text1 ? text1 : "");
			}

			if (negated) {
				negative_matched |= matched;
			} else {
				has_positive = true;
				positive_matched |= matched;
			}
		}

		if (!end) {
			if (!match_only)
				return true;
			return (!has_positive || positive_matched) && !negative_matched;
		}
		start = end + 1;
	}
}

bool
pattern_filter_valid(const char *input) {
	return pattern_filter_eval(input, NULL, NULL, false, false);
}

bool
pattern_filter_matches(const char *input, const char *text) {
	return pattern_filter_eval(input, text, NULL, false, true);
}

bool
class_filter_matches(const char *input, const char *res_class,
		const char *res_name) {
	return pattern_filter_eval(input, res_class, res_name, true, true);
}

static void
u64_square_sum(uint64_t a, uint64_t b, uint64_t *hi, uint64_t *lo) {
	/* a, b <= 2^32, so a*a and b*b each fit in uint64_t without overflow,
	 * and their sum fits in 65 bits (carry into *hi is 0 or 1). */
	uint64_t sa = a * a;
	uint64_t sb = b * b;
	*lo = sa + sb;
	*hi = (*lo < sa) ? 1u : 0u;
}

int
nearest_rect_index(const rect_bounds_t *rects, size_t count,
		int x, int y, int width, int height) {
	if (!rects || count == 0 || count > (size_t)INT_MAX)
		return -1;

	int64_t cw = width > 0 ? width : 0;
	int64_t ch = height > 0 ? height : 0;
	int64_t midx = (int64_t)x + cw / 2;
	int64_t midy = (int64_t)y + ch / 2;
	int best = -1;
	uint64_t best_hi = UINT64_MAX, best_lo = UINT64_MAX;

	for (size_t i = 0; i < count; i++) {
		int64_t w = rects[i].width > 1 ? rects[i].width : 1;
		int64_t h = rects[i].height > 1 ? rects[i].height : 1;
		int64_t rx0 = rects[i].x;
		int64_t ry0 = rects[i].y;
		int64_t rx1 = rx0 + w - 1;
		int64_t ry1 = ry0 + h - 1;

		int64_t dx = midx < rx0 ? (rx0 - midx)
			: (midx > rx1 ? (midx - rx1) : 0);
		int64_t dy = midy < ry0 ? (ry0 - midy)
			: (midy > ry1 ? (midy - ry1) : 0);

		uint64_t hi = 0, lo = 0;
		u64_square_sum((uint64_t)dx, (uint64_t)dy, &hi, &lo);
		if (best < 0 || hi < best_hi || (hi == best_hi && lo < best_lo)) {
			best_hi = hi;
			best_lo = lo;
			best = (int)i;
		}
	}

	return best;
}
