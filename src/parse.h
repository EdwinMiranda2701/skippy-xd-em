#ifndef SKIPPY_PARSE_H
#define SKIPPY_PARSE_H

#include <stdbool.h>
#include <stddef.h>

typedef int (*status_lookup_fn)(const char *status);

typedef struct {
	int x;
	int y;
	int width;
	int height;
} rect_bounds_t;

bool parse_status_list(const char *input, status_lookup_fn lookup,
		int **statuses, size_t *count, char **encoded);
int status_code_unpack(int code, bool *negated);
bool status_code_valid(int code);
bool status_filter_matches(const int *codes, size_t count,
		unsigned int state_mask, bool is_floating);

bool desktop_filter_valid(const char *input);
bool desktop_filter_matches(const char *input, long desktop);
char *desktop_name_at(const unsigned char *data, size_t length,
		unsigned int desktop);

bool pattern_filter_valid(const char *input);
bool pattern_filter_matches(const char *input, const char *text);
bool class_filter_matches(const char *input, const char *res_class,
		const char *res_name);

int nearest_rect_index(const rect_bounds_t *rects, size_t count,
		int x, int y, int width, int height);

#endif
