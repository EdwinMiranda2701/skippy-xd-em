#include "src/fifo.h"
#include "src/parse.h"

#include <assert.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int
lookup_status(const char *status) {
	if (!strcmp(status, "sticky")) return 1;
	if (!strcmp(status, "maximized_vert")) return 4;
	if (!strcmp(status, "maximized_horz")) return 8;
	if (!strcmp(status, "maximized")) return 12;
	if (!strcmp(status, "minimized")) return 16;
	if (!strcmp(status, "shaded")) return 32;
	if (!strcmp(status, "float")) return -1;
	return 0;
}

static void
test_statuses(void) {
	int *values = NULL;
	size_t count = 0;
	char *encoded = NULL;
	assert(parse_status_list("sticky,maximized,float", lookup_status,
			&values, &count, &encoded));
	assert(count == 3 && values[0] == 1 && values[1] == 12 && values[2] == -1);
	assert((unsigned char)encoded[2] == 0xff);
	assert(status_filter_matches(values, count, 1u, false));
	assert(status_filter_matches(values, count, 12u, false));
	assert(!status_filter_matches(values, count, 4u, false));
	assert(status_filter_matches(values, count, 0u, true));
	assert(!status_filter_matches(values, count, 16u, false));
	free(values); free(encoded);

	assert(parse_status_list("!minimized, !shaded", lookup_status,
			&values, &count, &encoded));
	assert(count == 2);
	bool neg0 = false, neg1 = false;
	assert(status_code_unpack((int)(signed char)encoded[0], &neg0) == 16 && neg0);
	assert(status_code_unpack((int)(signed char)encoded[1], &neg1) == 32 && neg1);
	assert(status_filter_matches(values, count, 0u, true));
	assert(status_filter_matches(values, count, 12u, false));
	assert(!status_filter_matches(values, count, 16u, false));
	assert(!status_filter_matches(values, count, 32u, false));
	free(values); free(encoded);

	assert(parse_status_list("!float", lookup_status, &values, &count, &encoded));
	assert(count == 1 && (signed char)encoded[0] == -2);
	assert(!status_filter_matches(values, count, 0u, true));
	assert(status_filter_matches(values, count, 4u, false));
	free(values); free(encoded);

	assert(!parse_status_list("sticky,,float", lookup_status,
			&values, &count, &encoded));
	assert(!parse_status_list("unknown", lookup_status,
			&values, &count, &encoded));
	assert(!parse_status_list("!", lookup_status,
			&values, &count, &encoded));
	assert(!parse_status_list("!!sticky", lookup_status,
			&values, &count, &encoded));
}

static void
test_desktops(void) {
	assert(desktop_filter_valid("0,2,-1"));
	assert(desktop_filter_matches("0,2", 2));
	assert(!desktop_filter_matches("0,2", 3));
	assert(desktop_filter_valid("!0,!2"));
	assert(!desktop_filter_matches("!0,!2", 0));
	assert(desktop_filter_matches("!0,!2", 1));
	assert(!desktop_filter_matches("!0,!2", 2));
	assert(desktop_filter_matches("0,1,!1", 0));
	assert(!desktop_filter_matches("0,1,!1", 1));
	assert(!desktop_filter_valid(""));
	assert(!desktop_filter_valid("!"));
	assert(!desktop_filter_valid("!-1"));
	assert(!desktop_filter_valid("!!0"));
	assert(!desktop_filter_valid("1,"));
	assert(!desktop_filter_valid("1,,2"));
	assert(!desktop_filter_valid("one"));
	assert(!desktop_filter_valid("999999999999999999999999"));

	const unsigned char names[] = "one\0two\0three\0";
	char *name = desktop_name_at(names, sizeof(names) - 1u, 1);
	assert(name && !strcmp(name, "two"));
	free(name);
	name = desktop_name_at(names, sizeof(names) - 1u, 8);
	assert(name && !strcmp(name, "8"));
	free(name);
	const unsigned char malformed[] = "unterminated";
	name = desktop_name_at(malformed, sizeof(malformed) - 1u, 0);
	assert(name && !strcmp(name, "0"));
	free(name);
}

static void
test_patterns_and_geometry(void) {
	assert(pattern_filter_valid("firefox,!*private*"));
	assert(!pattern_filter_valid(""));
	assert(!pattern_filter_valid("!"));
	assert(!pattern_filter_valid("!!firefox"));
	assert(!pattern_filter_valid("firefox,"));
	assert(!pattern_filter_valid(",firefox"));

	/* Substring (no glob chars), glob (* and ?), literal * in text, UTF-8 ?, spaces, and negation */
	assert(pattern_filter_matches("firefox", "Mozilla Firefox"));
	assert(pattern_filter_matches("Visual Studio Code", "main.c - Visual Studio Code"));
	assert(pattern_filter_matches("*firefox", "Mozilla Firefox"));
	assert(!pattern_filter_matches("firefox*", "Mozilla Firefox"));
	assert(pattern_filter_matches("v?m*", "VIM - Vi IMproved"));
	assert(pattern_filter_matches("*a", "*ba"));
	assert(pattern_filter_matches("a*b", "a*xb"));
	assert(pattern_filter_matches("caf?", "caf\xc3\xa9"));
	assert(!pattern_filter_matches("caf?", "caf\xc3\xa9s"));
	assert(pattern_filter_matches("firefox,!*private*", "Mozilla Firefox"));
	assert(!pattern_filter_matches("firefox,!*private*", "Mozilla Firefox (Private Browsing)"));
	assert(pattern_filter_matches("!firefox", NULL));
	assert(!pattern_filter_matches("firefox", NULL));

	/* Status wire validation */
	assert(status_code_valid(1) && status_code_valid(-1) && status_code_valid(-2) && status_code_valid(-18));
	assert(!status_code_valid(0) && !status_code_valid(7) && !status_code_valid(-99));

	/* Dual WM_CLASS (res_class + res_name) negation & NULL safety */
	assert(class_filter_matches("firefox", "firefox", "Navigator"));
	assert(class_filter_matches("navigator", "firefox", "Navigator"));
	assert(!class_filter_matches("!firefox", "firefox", "Navigator"));
	assert(!class_filter_matches("!navigator", "firefox", "Navigator"));
	assert(class_filter_matches("!firefox", NULL, NULL));
	assert(!class_filter_matches("firefox", NULL, NULL));
	assert(class_filter_matches("*", NULL, NULL));

	/* Off-screen nearest monitor selection (including extreme 32-bit coordinates) */
	const rect_bounds_t mons[] = {
		{ .x = 0, .y = 0, .width = 1920, .height = 1080 },
		{ .x = 1920, .y = 0, .width = 2560, .height = 1440 },
	};
	assert(nearest_rect_index(mons, 2, -800, 200, 400, 300) == 0);
	assert(nearest_rect_index(mons, 2, 5000, 500, 400, 300) == 1);
	assert(nearest_rect_index(mons, 2, -32768, -32768, 100, 100) == 0);
	const rect_bounds_t extreme[] = {
		{ .x = 1000000000, .y = 1000000000, .width = 1, .height = 1 },
		{ .x = 1100000000, .y = 1100000000, .width = 1, .height = 1 },
	};
	assert(nearest_rect_index(extreme, 2, -2000000000, -2000000000, 0, 0) == 0);
	assert(nearest_rect_index(NULL, 0, 0, 0, 100, 100) == -1);
}

static void
test_fifo(void) {
	uint8_t payload[FIFO_MAX_PAYLOAD];
	uint8_t frame[FIFO_MAX_PAYLOAD + FIFO_FRAME_OVERHEAD];
	for (size_t i = 0; i < sizeof(payload); i++) payload[i] = (uint8_t)i;
	for (size_t len = 0; len <= FIFO_MAX_PAYLOAD; len += len < 127 ? 127 : 1) {
		size_t frame_len = 0;
		assert(fifo_encode_command(42, payload, len, frame, sizeof(frame), &frame_len));
		for (size_t split = 0; split < frame_len; split++) {
			fifo_frame_t decoded;
			assert(fifo_decode_command(frame, split, &decoded) == FIFO_DECODE_INCOMPLETE);
		}
		fifo_frame_t decoded;
		assert(fifo_decode_command(frame, frame_len, &decoded) == FIFO_DECODE_COMPLETE);
		assert(decoded.pid == 42 && decoded.payload_len == len &&
				decoded.frame_len == frame_len);
		assert(!memcmp(decoded.payload, payload, len));
		if (len == FIFO_MAX_PAYLOAD) break;
	}
	size_t ignored = 0;
	assert(!fifo_encode_command(42, payload, FIFO_MAX_PAYLOAD + 1u,
			frame, sizeof(frame), &ignored));
	memcpy(frame, "0000000042", FIFO_PID_LEN);
	frame[FIFO_PID_LEN] = 1;
	frame[FIFO_PID_LEN + 1u] = 0x80;
	frame[FIFO_PID_LEN + 2u] = 1;
	assert(fifo_decode_command(frame, FIFO_FRAME_OVERHEAD + 1u,
			&(fifo_frame_t){0}) == FIFO_DECODE_MALFORMED);
	frame[0] = 'x';
	assert(fifo_decode_command(frame, FIFO_FRAME_OVERHEAD + 1u,
			&(fifo_frame_t){0}) == FIFO_DECODE_MALFORMED);

	uint8_t combined[2u * (FIFO_FRAME_OVERHEAD + 1u)];
	size_t first_len = 0, second_len = 0;
	uint8_t first = 0x80, second = 0xff;
	assert(fifo_encode_command(7, &first, 1u, combined, sizeof(combined), &first_len));
	assert(fifo_encode_command(8, &second, 1u, combined + first_len,
			sizeof(combined) - first_len, &second_len));
	fifo_frame_t decoded;
	assert(fifo_decode_command(combined, first_len + second_len, &decoded) ==
			FIFO_DECODE_COMPLETE);
	assert(decoded.pid == 7 && decoded.frame_len == first_len && decoded.payload[0] == 0x80);
	assert(fifo_decode_command(combined + decoded.frame_len, second_len, &decoded) ==
			FIFO_DECODE_COMPLETE);
	assert(decoded.pid == 8 && decoded.payload[0] == 0xff);
}

static void
test_fifo_drain(void) {
	int fds[2];
	assert(pipe(fds) == 0);
	int flags = fcntl(fds[0], F_GETFL);
	assert(flags >= 0);
	assert(fcntl(fds[0], F_SETFL, flags | O_NONBLOCK) == 0);

	static const char data[] = "pending FIFO data";
	assert(write(fds[1], data, sizeof(data)) == (ssize_t)sizeof(data));
	assert(fifo_drain_fd(fds[0]));
	assert(fifo_drain_fd(fds[0]));
	assert(close(fds[1]) == 0);
	assert(fifo_drain_fd(fds[0]));
	assert(close(fds[0]) == 0);
	assert(!fifo_drain_fd(-1));
}

int main(void) {
	test_statuses();
	test_desktops();
	test_patterns_and_geometry();
	test_fifo();
	test_fifo_drain();
	return 0;
}
