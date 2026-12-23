#ifndef PDF_FRAMES_H
#define PDF_FRAMES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    OPEN = 1, TEXT = 2, RENDER = 3,
    REQUEST = 23, TEXT_SIZE = 31, RENDER_SIZE = 55, RESPONSE = 20, FACT = 41,
    MAX_DIMENSION = 65535, MAX_PIXELS = 16 * 1024 * 1024,
    MAX_INPUT = 25 * 1024 * 1024, MAX_PAGES = 65536, MAX_TEXT = 16 * 1024 * 1024
};
enum status { SUCCESS, FINAL, PASSING };
enum refusal { DAMAGED = 1, PROTECTED, UNSUPPORTED, FORMS, NO_PAGE, LIMIT, EXTRACTION };
enum failure { ALLOCATION = 1, INTERNAL };
enum budget { INPUT_BYTES = 1, PAGES, VISITED_BYTES, TEXT_BYTES, PIXELS, DIMENSION = 9 };
enum text_tag { FOUND, EMPTY, UNMAPPABLE };

struct request {
    uint8_t op;
    uint64_t id, visits;
    uint32_t pages_or_index;
    uint64_t text_bytes;
    uint32_t full_w, full_h, x, y, w, h;
    uint64_t pixels;
};

struct reply {
    uint8_t status, reason, kind;
    uint64_t allowed, asked;
    uint8_t *payload;
    uint32_t size;
};

struct rect { float left, bottom, right, top; };
struct fact {
    float width, height;
    int rotation;
    struct rect media, visible;
};

uint32_t read32(const uint8_t *p);
bool valid_size(uint32_t size, uint64_t next);
bool decode(const uint8_t *p, uint32_t size, uint64_t next, uint64_t remaining,
            struct request *out);
void write32(uint8_t *p, uint32_t value);
bool encode_fact(uint8_t *p, struct fact fact);
// Prefix, echoed header, status, accounting and optional error detail.
// Success payload follows separately, avoiding a second output buffer.
enum { MAX_HEADER = 4 + RESPONSE + 18 };
size_t encode(uint8_t *p, struct request req, uint64_t visited, struct reply reply);
size_t utf8(uint8_t *p, uint32_t scalar);

#endif
