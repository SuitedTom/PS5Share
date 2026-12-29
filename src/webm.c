#include "webm.h"

#include <stdlib.h>
#include <string.h>

#define ID_EBML       0x1A45DFA3u
#define ID_SEGMENT    0x18538067u
#define ID_CUES       0x1C53BB6Bu
#define ID_CUE_POINT  0xBBu
#define ID_CUE_TIME   0xB3u
#define ID_CLUSTER    0x1F43B675u
#define ID_TIMECODE   0xE7u

// Enough for several hours of PS5 clips (~1.5 MB worst case).
#define MAX_PATCHES   65536

static bool read_exact(FILE *f, int64_t off, uint8_t *buf, size_t n)
{
    if (fseeko(f, (off_t)off, SEEK_SET) != 0) return false;
    return fread(buf, 1, n, f) == n;
}

// Reads an EBML variable-length integer at *pos (bounded by `end`).
// Keeps the length marker bit when mask is false (element IDs); strips it
// and checks for the all-ones unknown-size sentinel when mask is true.
static bool read_vint(FILE *f, int64_t *pos, int64_t end, bool mask,
                      uint64_t *out, bool *unknown)
{
    if (*pos < 0 || *pos >= end) return false;

    uint8_t first;
    if (!read_exact(f, *pos, &first, 1)) return false;

    int len = 1;
    while (len <= 8 && (first & (0x80u >> (len - 1))) == 0) len++;
    if (len > 8 || end - *pos < len) return false;

    uint8_t buf[8];
    buf[0] = first;
    if (len > 1 && !read_exact(f, *pos + 1, buf + 1, (size_t)(len - 1)))
        return false;

    uint64_t val = mask ? (uint64_t)(first & ((1u << (8 - len)) - 1)) : (uint64_t)first;
    for (int i = 1; i < len; i++) val = (val << 8) | buf[i];

    if (unknown != NULL) {
        uint64_t all_ones = (1ULL << (7 * len)) - 1;
        *unknown = mask && (val == all_ones);
    }
    *pos += len;
    *out = val;
    return true;
}

static bool read_uint(FILE *f, int64_t off, uint8_t len, uint64_t *out)
{
    if (len == 0) {
        *out = 0;
        return true;
    }
    if (len > 8) return false;

    uint8_t buf[8];
    if (!read_exact(f, off, buf, len)) return false;

    uint64_t val = 0;
    for (uint8_t i = 0; i < len; i++) val = (val << 8) | buf[i];
    *out = val;
    return true;
}

static bool push_patch(WebmPatchList *list, int64_t offset, uint8_t len, uint64_t value)
{
    if (len == 0 || len > 8) return true;
    if (list->count >= MAX_PATCHES) return false;
    if (list->count == list->cap) {
        size_t new_cap = list->cap ? list->cap * 2 : 256;
        if (new_cap > MAX_PATCHES) new_cap = MAX_PATCHES;
        WebmPatch *items = realloc(list->items, new_cap * sizeof(*items));
        if (items == NULL) return false;
        list->items = items;
        list->cap = new_cap;
    }
    WebmPatch *p = &list->items[list->count++];
    p->offset = offset;
    p->len = len;
    p->data.value = value;
    return true;
}

static bool scan_cues(FILE *f, int64_t pos, int64_t end, WebmPatchList *out)
{
    while (pos < end) {
        uint64_t id, size;
        bool unknown = false;
        if (!read_vint(f, &pos, end, false, &id, NULL)) return false;
        if (!read_vint(f, &pos, end, true, &size, &unknown) || unknown) return false;
        if (size > (uint64_t)(end - pos)) return false;
        int64_t elem_end = pos + (int64_t)size;

        if (id == ID_CUE_POINT) {
            int64_t cpos = pos;
            while (cpos < elem_end) {
                uint64_t cid, csize;
                bool cunknown = false;
                if (!read_vint(f, &cpos, elem_end, false, &cid, NULL)) return false;
                if (!read_vint(f, &cpos, elem_end, true, &csize, &cunknown) || cunknown) return false;
                if (csize > (uint64_t)(elem_end - cpos)) return false;
                if (cid == ID_CUE_TIME && csize >= 1 && csize <= 8) {
                    uint64_t val;
                    if (!read_uint(f, cpos, (uint8_t)csize, &val)) return false;
                    if (!push_patch(out, cpos, (uint8_t)csize, val)) return false;
                }
                cpos += (int64_t)csize;
            }
        }
        pos = elem_end;
    }
    return true;
}

static bool scan_cluster(FILE *f, int64_t pos, int64_t end, WebmPatchList *out,
                         bool *have_tc, uint64_t *min_tc)
{
    while (pos < end) {
        uint64_t id, size;
        bool unknown = false;
        if (!read_vint(f, &pos, end, false, &id, NULL)) return false;
        if (!read_vint(f, &pos, end, true, &size, &unknown) || unknown) return false;
        if (size > (uint64_t)(end - pos)) return false;

        if (id == ID_TIMECODE) {
            if (size > 8) return false;
            uint64_t val;
            if (!read_uint(f, pos, (uint8_t)size, &val)) return false;
            if (!*have_tc || val < *min_tc) {
                *min_tc = val;
                *have_tc = true;
            }
            if (val == 0) return true;   // already 0-based; caller will bail out
            return push_patch(out, pos, (uint8_t)size, val);
        }
        pos += (int64_t)size;
    }
    return true;
}

void webm_patches_free(WebmPatchList *list)
{
    free(list->items);
    list->items = NULL;
    list->count = 0;
    list->cap = 0;
}

void webm_build_patches(FILE *f, int64_t file_size, WebmPatchList *out)
{
    out->items = NULL;
    out->count = 0;
    out->cap = 0;

    if (file_size < 16) return;

    // Verify EBML header magic, then locate the Segment element.
    int64_t pos = 0;
    uint64_t id, size;
    bool unknown = false;
    if (!read_vint(f, &pos, file_size, false, &id, NULL) || id != ID_EBML) return;
    if (!read_vint(f, &pos, file_size, true, &size, &unknown) || unknown) return;
    if (size > (uint64_t)(file_size - pos)) return;
    pos += (int64_t)size;

    int64_t seg_end = 0;
    while (pos < file_size) {
        if (!read_vint(f, &pos, file_size, false, &id, NULL)) return;
        if (!read_vint(f, &pos, file_size, true, &size, &unknown)) return;
        if (unknown) {
            if (id != ID_SEGMENT) return;
            seg_end = file_size;
            break;
        }
        if (size > (uint64_t)(file_size - pos)) return;
        if (id == ID_SEGMENT) {
            seg_end = pos + (int64_t)size;
            break;
        }
        pos += (int64_t)size;
    }
    if (seg_end == 0) return;

    // Walk top-level Segment children in file order so patches stay sorted.
    bool have_tc = false;
    uint64_t min_tc = 0;
    bool ok = true;

    while (pos < seg_end && ok) {
        if (!read_vint(f, &pos, seg_end, false, &id, NULL)) { ok = false; break; }
        if (!read_vint(f, &pos, seg_end, true, &size, &unknown) || unknown) { ok = false; break; }
        if (size > (uint64_t)(seg_end - pos)) { ok = false; break; }
        int64_t elem_end = pos + (int64_t)size;

        if (id == ID_CUES) {
            ok = scan_cues(f, pos, elem_end, out);
        } else if (id == ID_CLUSTER) {
            ok = scan_cluster(f, pos, elem_end, out, &have_tc, &min_tc);
            if (ok && have_tc && min_tc == 0) {
                // Already 0-based; no patching needed.
                webm_patches_free(out);
                return;
            }
        }
        pos = elem_end;
    }

    if (!ok || !have_tc || min_tc == 0) {
        webm_patches_free(out);
        return;
    }

    // Rewrite each recorded value as (old - min_tc), big-endian, in its
    // original byte width so every offset in the file remains unchanged.
    for (size_t i = 0; i < out->count; i++) {
        WebmPatch *p = &out->items[i];
        uint64_t new_val = p->data.value > min_tc ? p->data.value - min_tc : 0;
        for (int b = (int)p->len - 1; b >= 0; b--) {
            p->data.bytes[b] = (uint8_t)(new_val & 0xFFu);
            new_val >>= 8;
        }
    }
}

void webm_apply_patches(const WebmPatchList *list, size_t *cursor,
                        int64_t pos, uint8_t *buf, size_t n)
{
    if (list->count == 0 || n == 0) return;

    int64_t buf_end = pos + (int64_t)n;
    while (*cursor < list->count &&
           list->items[*cursor].offset + list->items[*cursor].len <= pos) {
        (*cursor)++;
    }
    for (size_t i = *cursor; i < list->count && list->items[i].offset < buf_end; i++) {
        const WebmPatch *p = &list->items[i];
        int64_t p_end = p->offset + p->len;
        int64_t ov_start = p->offset > pos ? p->offset : pos;
        int64_t ov_end = p_end < buf_end ? p_end : buf_end;
        memcpy(buf + (ov_start - pos),
               p->data.bytes + (ov_start - p->offset),
               (size_t)(ov_end - ov_start));
    }
}
