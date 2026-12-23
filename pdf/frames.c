#include "frames.h"

#include <math.h>
#include <string.h>

uint32_t read32(const uint8_t *p) {
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static uint64_t read64(const uint8_t *p) {
    return (uint64_t)read32(p) << 32 | read32(p + 4);
}

bool valid_size(uint32_t size, uint64_t next) {
    if (next == 1) return size >= REQUEST && size <= REQUEST + MAX_INPUT;
    return next != 0 && (size == TEXT_SIZE || size == RENDER_SIZE);
}

// The caller reads only the fixed fields here. The rest of Open is opaque.
bool decode(const uint8_t *p, uint32_t size, uint64_t next, uint64_t remaining,
            struct request *out) {
    if (!valid_size(size, next) || p[0] != 1 || p[1] != 1 ||
        p[2] != (next == 1 ? OPEN : size == TEXT_SIZE ? TEXT : RENDER) || read64(p + 3) != next ||
        read64(p + 11) > remaining) return false;
    *out = (struct request){.op = p[2], .id = next, .visits = read64(p + 11),
                            .pages_or_index = read32(p + 19)};
    if (next == 1) return out->pages_or_index <= MAX_PAGES;
    if (out->op == RENDER) {
        out->full_w = read32(p + 23);
        out->full_h = read32(p + 27);
        out->x = read32(p + 31);
        out->y = read32(p + 35);
        out->w = read32(p + 39);
        out->h = read32(p + 43);
        out->pixels = read64(p + 47);
        return out->pages_or_index && out->w && out->h && out->x < out->full_w &&
               out->y < out->full_h && out->w <= out->full_w - out->x &&
               out->h <= out->full_h - out->y && out->pixels <= MAX_PIXELS;
    }
    out->text_bytes = read64(p + 23);
    return out->pages_or_index != 0 && out->text_bytes <= MAX_TEXT;
}

void write32(uint8_t *p, uint32_t value) {
    for (int i = 3; i >= 0; --i, value >>= 8) p[i] = (uint8_t)value;
}

static void write64(uint8_t *p, uint64_t value) {
    write32(p, (uint32_t)(value >> 32));
    write32(p + 4, (uint32_t)value);
}

static void number(uint8_t *p, float value) {
    uint32_t bits;
    _Static_assert(sizeof bits == sizeof value, "binary32 required");
    memcpy(&bits, &value, sizeof bits);
    write32(p, bits);
}

static bool box(uint8_t *p, struct rect r) {
    if (!isfinite(r.left) || !isfinite(r.bottom) || !isfinite(r.right) ||
        !isfinite(r.top) || r.left >= r.right || r.bottom >= r.top) return false;
    number(p, r.left);
    number(p + 4, r.bottom);
    number(p + 8, r.right);
    number(p + 12, r.top);
    return true;
}

bool encode_fact(uint8_t *p, struct fact f) {
    struct rect v = f.visible, m = f.media;
    float w = v.right - v.left, h = v.top - v.bottom;
    if (f.rotation < 0 || f.rotation > 3 || !isfinite(f.width) || !isfinite(f.height) ||
        v.left < m.left || v.bottom < m.bottom || v.right > m.right || v.top > m.top ||
        f.width != (f.rotation % 2 ? h : w) || f.height != (f.rotation % 2 ? w : h))
        return false;
    number(p, f.width);
    number(p + 4, f.height);
    p[8] = (uint8_t)f.rotation;
    return box(p + 9, m) && box(p + 25, v);
}

size_t encode(uint8_t *p, struct request req, uint64_t visited, struct reply reply) {
    p[4] = 1;
    p[5] = 1;
    p[6] = req.op;
    write64(p + 7, req.id);
    p[15] = reply.status;
    write64(p + 16, visited);
    uint32_t n = RESPONSE;
    if (reply.status != SUCCESS) {
        p[4 + n++] = reply.reason;
        if (reply.status == FINAL && reply.reason == LIMIT) {
            p[4 + n++] = reply.kind;
            write64(p + 4 + n, reply.allowed);
            write64(p + 4 + n + 8, reply.asked);
            n += 16;
        } else if (reply.status == FINAL && reply.reason == NO_PAGE) {
            write32(p + 4 + n, req.pages_or_index);
            write32(p + 4 + n + 4, (uint32_t)reply.allowed);
            n += 8;
        }
    }
    write32(p, n + reply.size);
    return 4 + n;
}

size_t utf8(uint8_t *p, uint32_t u) {
    if (u == 0 || (u >= 0xd800 && u <= 0xdfff) || u > 0x10ffff) return 0;
    if (u < 128) {
        *p = (uint8_t)u;
        return 1;
    }
    size_t n = u < 0x800 ? 2 : u < 0x10000 ? 3 : 4;
    for (size_t i = n - 1; i > 0; --i, u >>= 6) p[i] = 0x80 | (u & 63);
    *p = (uint8_t)((n == 2 ? 0xc0 : n == 3 ? 0xe0 : 0xf0) | u);
    return n;
}
