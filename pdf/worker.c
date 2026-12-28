// One document per process. No path input, form environment or script engine.
#include "frames.h"
#include "fpdf_annot.h"
#include "fpdf_edit.h"
#include "fpdf_progressive.h"
#include "fpdf_formfill.h"
#include "fpdf_text.h"
#include "fpdf_transformpage.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __linux__
#include <errno.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

struct source {
    FPDF_FILEACCESS file;
    uint8_t *bytes;
    uint64_t cap, visited, denied;
};

struct document {
    struct source src;
    FPDF_DOCUMENT handle;
    uint32_t count;
};

static int block(void *ctx, unsigned long at, unsigned char *dst, unsigned long n) {
    struct source *s = ctx;
    if (s->denied || at > s->file.m_FileLen || n > s->file.m_FileLen - at) return 0;
    if (n > s->cap - s->visited) {
        s->denied = s->visited + n;
        return 0;
    }
    memcpy(dst, s->bytes + at, n);
    s->visited += n;
    return 1;
}

static struct reply limit(enum budget kind, uint64_t allowed, uint64_t asked) {
    return (struct reply){.status = FINAL, .reason = LIMIT, .kind = kind,
                          .allowed = allowed, .asked = asked};
}

static struct reply refused(enum refusal why) {
    return (struct reply){.status = FINAL, .reason = why};
}

static struct reply failure(enum failure why) {
    return (struct reply){.status = PASSING, .reason = why};
}

static struct rect bounds(FS_RECTF r) {
    return (struct rect){r.left, r.bottom, r.right, r.top};
}

// GetMediaBox reads only direct entries. For inherited boxes, suppress the
// crop on a separate PDFium view to obtain the effective media bounds.
// The document used by subsequent requests must keep its original crop.
static bool media_box(struct document *doc, FPDF_PAGE page, int i,
                      FPDF_DOCUMENT *copy, struct rect *m) {
    if (FPDFPage_GetMediaBox(page, &m->left, &m->bottom, &m->right, &m->top)) {
        if (m->left > m->right) {
            float x = m->left;
            m->left = m->right;
            m->right = x;
        }
        if (m->bottom > m->top) {
            float y = m->bottom;
            m->bottom = m->top;
            m->top = y;
        }
        return true;
    }
    if (!*copy) *copy = FPDF_LoadCustomDocument(&doc->src.file, NULL);
    if (!*copy) return false;
    FPDF_PAGE other = FPDF_LoadPage(*copy, i);
    if (!other) return false;
    FPDFPage_SetCropBox(other, 0, 0, 0, 0);
    FS_RECTF r;
    bool ok = FPDF_GetPageBoundingBox(other, &r);
    if (ok) *m = bounds(r);
    FPDF_ClosePage(other);
    return ok;
}

static bool page_fact(struct document *doc, int i, FPDF_DOCUMENT *copy, uint8_t *out) {
    FPDF_PAGE page = FPDF_LoadPage(doc->handle, i);
    if (!page) return false;
    struct fact f = {.width = FPDF_GetPageWidthF(page), .height = FPDF_GetPageHeightF(page),
                     .rotation = FPDFPage_GetRotation(page)};
    FS_RECTF visible;
    bool ok = FPDF_GetPageBoundingBox(page, &visible) &&
              media_box(doc, page, i, copy, &f.media);
    FPDF_ClosePage(page);
    if (!ok) return false;
    f.visible = bounds(visible);
    return encode_fact(out, f);
}

static struct reply open_document(struct document *doc, uint32_t cap) {
    if (!doc->src.file.m_FileLen) return refused(DAMAGED);
    doc->handle = FPDF_LoadCustomDocument(&doc->src.file, NULL);
    if (!doc->handle) {
        switch (FPDF_GetLastError()) {
        case FPDF_ERR_PASSWORD:
        case FPDF_ERR_SECURITY: return refused(PROTECTED);
        case FPDF_ERR_FORMAT:
        case FPDF_ERR_PAGE: return refused(DAMAGED);
        default: return failure(INTERNAL);
        }
    }
    if (FPDF_GetSecurityHandlerRevision(doc->handle) != -1) return refused(PROTECTED);
    int form = FPDF_GetFormType(doc->handle);
    if (form != FORMTYPE_NONE && form != FORMTYPE_ACRO_FORM) return refused(UNSUPPORTED);
    int n = FPDF_GetPageCount(doc->handle);
    if (n <= 0) return refused(DAMAGED);
    doc->count = (uint32_t)n;
    if (doc->count > cap) return limit(PAGES, cap, doc->count);
    uint32_t size = 4 + FACT * doc->count;
    uint8_t *payload = malloc(size);
    if (!payload) return failure(ALLOCATION);
    write32(payload, doc->count);
    FPDF_DOCUMENT copy = NULL;
    bool ok = true;
    for (int i = 0; i < n; ++i) {
        if (doc->src.denied || !page_fact(doc, i, &copy, payload + 4 + FACT * i)) {
            ok = false;
            break;
        }
    }
    if (copy) FPDF_CloseDocument(copy);
    if (!ok) {
        free(payload);
        return refused(DAMAGED);
    }
    return (struct reply){.payload = payload, .size = size};
}

// PDFium can omit a whole run with no mapping. A zero character count
// alone is insufficient to identify a page that contains no text.
static int has_text(FPDF_PAGE page, FPDF_PAGEOBJECT form, unsigned depth) {
    if (depth > 64) return -1;
    int count = form ? FPDFFormObj_CountObjects(form) : FPDFPage_CountObjects(page);
    if (count < 0) return -1;
    for (int i = 0; i < count; ++i) {
        FPDF_PAGEOBJECT obj = form ? FPDFFormObj_GetObject(form, (unsigned long)i)
                                   : FPDFPage_GetObject(page, i);
        if (!obj) return -1;
        int type = FPDFPageObj_GetType(obj);
        if (type == FPDF_PAGEOBJ_TEXT) return 1;
        if (type == FPDF_PAGEOBJ_FORM) {
            int found = has_text(page, obj, depth + 1);
            if (found) return found;
        }
    }
    return 0;
}

// A ToUnicode entry can surface as two successive UTF-16 units even
// on Linux. Count the resulting scalar once against the UTF-8 limit.
static int next_char(FPDF_TEXTPAGE page, int count, int *index, uint8_t buf[4]) {
    int i = (*index)++;
    int error = FPDFText_HasUnicodeMapError(page, i);
    if (error) return error < 0 ? -1 : 0;
    uint32_t u = FPDFText_GetUnicode(page, i);
    if (u >= 0xd800 && u <= 0xdbff) {
        if (*index == count) return 0;
        i = (*index)++;
        error = FPDFText_HasUnicodeMapError(page, i);
        if (error) return error < 0 ? -1 : 0;
        uint32_t low = FPDFText_GetUnicode(page, i);
        if (low < 0xdc00 || low > 0xdfff) return 0;
        u = 0x10000 + (u - 0xd800) * 1024 + (low - 0xdc00);
    }
    return (int)utf8(buf, u);
}

static struct reply text(FPDF_PAGE source, FPDF_TEXTPAGE page, uint64_t cap) {
    int count = FPDFText_CountChars(page);
    if (count < 0) return refused(EXTRACTION);
    uint8_t tag = FOUND;
    if (!count) {
        int found = has_text(source, NULL, 0);
        if (found < 0) return refused(EXTRACTION);
        tag = found ? UNMAPPABLE : EMPTY;
    }
    uint64_t size = 0;
    for (int i = 0; i < count;) {
        uint8_t buf[4];
        int n = next_char(page, count, &i, buf);
        if (n < 0) return refused(EXTRACTION);
        if (!n) {
            tag = UNMAPPABLE;
            size = 0;
            break;
        }
        size += (unsigned)n;
        if (size > cap) return limit(TEXT_BYTES, cap, size);
    }
    uint8_t *payload = malloc(1 + size);
    if (!payload) return failure(ALLOCATION);
    payload[0] = tag;
    if (tag == FOUND) {
        size_t pos = 1;
        for (int i = 0; i < count;) {
            uint8_t buf[4];
            int n = next_char(page, count, &i, buf);
            if (n <= 0 || (unsigned)n > 1 + size - pos) {
                free(payload);
                return failure(INTERNAL);
            }
            memcpy(payload + pos, buf, (size_t)n);
            pos += (size_t)n;
        }
        if (pos != 1 + size) {
            free(payload);
            return failure(INTERNAL);
        }
    }
    return (struct reply){.payload = payload, .size = (uint32_t)size + 1};
}

static struct reply read_text(struct document *doc, struct request req) {
    if (req.pages_or_index > doc->count)
        return (struct reply){.status = FINAL, .reason = NO_PAGE, .allowed = doc->count};
    FPDF_PAGE page = FPDF_LoadPage(doc->handle, (int)req.pages_or_index - 1);
    if (!page) return refused(EXTRACTION);
    FPDF_TEXTPAGE tp = FPDFText_LoadPage(page);
    struct reply r = tp ? text(page, tp, req.text_bytes) : refused(EXTRACTION);
    if (tp) FPDFText_ClosePage(tp);
    FPDF_ClosePage(page);
    return r;
}

static FPDF_BOOL uninterrupted(IFSDK_PAUSE *pause) {
    (void)pause;
    return 0;
}

static struct reply paint(struct source *source, FPDF_PAGE page, struct request req,
                          uint32_t bytes) {
    int count = FPDFPage_GetAnnotCount(page);
    if (count < 0) return refused(DAMAGED);
    for (int i = 0; i < count; ++i) {
        FPDF_ANNOTATION a = FPDFPage_GetAnnot(page, i);
        if (!a) return refused(DAMAGED);
        int type = FPDFAnnot_GetSubtype(a);
        FPDFPage_CloseAnnot(a);
        if (type == FPDF_ANNOT_WIDGET) return refused(FORMS);
    }

    if (source->denied) return failure(INTERNAL);
    uint8_t *rgba = malloc(bytes);
    if (!rgba) return failure(ALLOCATION);
    // PDFium can rasterize a clipped glyph differently. Give every pixel
    // the same device origin and clip in both the whole and partial views.
    enum { TILE = 256, GUARD = 16, SIDE = TILE + 2 * GUARD };
    static uint8_t scratch[SIDE * SIDE * 4];
    FPDF_BITMAP bitmap = FPDFBitmap_CreateEx(SIDE, SIDE, FPDFBitmap_BGRx, scratch, SIDE * 4);
    if (!bitmap) {
        free(rgba);
        return failure(ALLOCATION);
    }
    IFSDK_PAUSE pause = {.version = 1, .NeedToPauseNow = uninterrupted};
    uint32_t right = req.x + req.w, bottom = req.y + req.h;
    for (uint32_t y = req.y / TILE * TILE; y < bottom; y += TILE) {
        for (uint32_t x = req.x / TILE * TILE; x < right; x += TILE) {
            memset(scratch, 255, sizeof scratch);
            int status = FPDF_RenderPageBitmap_Start(bitmap, page, GUARD - (int)x, GUARD - (int)y,
                                                     req.full_w, req.full_h, 0, FPDF_ANNOT, &pause);
            while (status == FPDF_RENDER_TOBECONTINUED)
                status = FPDF_RenderPage_Continue(page, &pause);
            FPDF_RenderPage_Close(page);
            if (status != FPDF_RENDER_DONE || source->denied) {
                FPDFBitmap_Destroy(bitmap);
                free(rgba);
                return failure(INTERNAL);
            }
            uint32_t left = x < req.x ? req.x : x;
            uint32_t top = y < req.y ? req.y : y;
            for (uint32_t j = top; j < bottom && j < y + TILE; ++j) {
                uint8_t *dst = rgba + ((j - req.y) * req.w + left - req.x) * 4;
                const uint8_t *src = scratch + ((j - y + GUARD) * SIDE + left - x + GUARD) * 4;
                for (uint32_t i = left; i < right && i < x + TILE; ++i) {
                    dst[0] = src[2];
                    dst[1] = src[1];
                    dst[2] = src[0];
                    dst[3] = 255;
                    src += 4;
                    dst += 4;
                }
            }
        }
    }
    FPDFBitmap_Destroy(bitmap);
    return (struct reply){.payload = rgba, .size = bytes};
}

static struct reply render(struct document *doc, struct request req) {
    _Static_assert(MAX_PIXELS <= (UINT32_MAX - RESPONSE) / 4, "RGBA reply must fit u32");
    if (req.pages_or_index > doc->count)
        return (struct reply){.status = FINAL, .reason = NO_PAGE, .allowed = doc->count};
    uint32_t dim = req.full_w > req.full_h ? req.full_w : req.full_h;
    if (dim > MAX_DIMENSION) return limit(DIMENSION, MAX_DIMENSION, dim);
    uint64_t pixels = (uint64_t)req.w * req.h;
    if (pixels > req.pixels) return limit(PIXELS, req.pixels, pixels);
    FPDF_PAGE page = FPDF_LoadPage(doc->handle, (int)req.pages_or_index - 1);
    if (!page) return refused(DAMAGED);
    struct reply r = paint(&doc->src, page, req, (uint32_t)(pixels * 4));
    FPDF_ClosePage(page);
    return r;
}

static bool send_reply(struct request req, uint64_t visited, struct reply r) {
    uint8_t header[MAX_HEADER];
    size_t n = encode(header, req, visited, r);
    bool ok = fwrite(header, 1, n, stdout) == n &&
              (!r.size || fwrite(r.payload, 1, r.size, stdout) == r.size) &&
              fflush(stdout) == 0;
    free(r.payload);
    return ok;
}

static int serve(struct document *doc) {
    uint64_t remaining = UINT64_MAX;
    for (uint64_t next = 1; ; ++next) {
        uint8_t buf[RENDER_SIZE];
        size_t got = fread(buf, 1, 4, stdin);
        if (!got && feof(stdin) && !ferror(stdin)) return 0;
        if (got != 4) return 1;
        uint32_t size = read32(buf);
        if (!valid_size(size, next)) return 1;
        size_t fixed = next == 1 ? REQUEST : size;
        struct request req;
        if (fread(buf, 1, fixed, stdin) != fixed ||
            !decode(buf, size, next, remaining, &req)) return 1;
        struct source *s = &doc->src;
        s->cap = req.visits;
        s->visited = 0;
        struct reply r;
        if (req.op == OPEN) {
            uint32_t n = size - REQUEST;
            s->file = (FPDF_FILEACCESS){n, block, s};
            if (n) {
                s->bytes = malloc(n);
                if (!s->bytes) return send_reply(req, 0, failure(ALLOCATION)) ? 0 : 1;
                if (fread(s->bytes, 1, n, stdin) != n) return 1;
            }
            r = open_document(doc, req.pages_or_index);
        } else {
            r = req.op == RENDER ? render(doc, req) : read_text(doc, req);
        }
        // A short read can look recoverable to PDFium. Never keep a document
        // or publish any result from a call that hit this boundary.
        if (s->denied) {
            free(r.payload);
            r = limit(VISITED_BYTES, s->cap, s->denied);
        }
        if (!send_reply(req, s->visited, r)) return 1;
        if (s->denied || r.status == PASSING || (req.op == OPEN && r.status != SUCCESS))
            return 0;
        remaining = s->cap - s->visited;
    }
}

static bool confined(void) {
#ifdef __linux__
    struct rlimit core;
    if (getrlimit(RLIMIT_CORE, &core) || core.rlim_cur != 1 || core.rlim_max != 1) return false;
    if (setrlimit(RLIMIT_CORE, &core) == 0 ||
        (errno != EPERM && errno != EACCES && errno != ENOSYS)) return false;
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return errno == EPERM || errno == EACCES || errno == ENOSYS;
    close(fd);
#endif
    return false;
}

static bool hello(void) {
    static const uint8_t expected[15] = {0, 0, 0, 11, 1};
    uint8_t request[sizeof expected];
    if (fread(request, 1, sizeof request, stdin) != sizeof request ||
        memcmp(request, expected, sizeof request) != 0) return false;
    uint8_t answer[25] = {0, 0, 0, 21, 1};
    answer[24] = confined();
    return fwrite(answer, 1, sizeof answer, stdout) == sizeof answer && fflush(stdout) == 0;
}

int main(void) {
    if (!hello()) return 1;
    const char *no_fonts[] = {NULL};
    FPDF_LIBRARY_CONFIG config = {.version = 2, .m_pUserFontPaths = no_fonts};
    FPDF_InitLibraryWithConfig(&config);
    struct document doc = {0};
    int status = serve(&doc);
    if (doc.handle) FPDF_CloseDocument(doc.handle);
    free(doc.src.bytes);
    FPDF_DestroyLibrary();
    return status;
}
