#ifndef WEBM_H
#define WEBM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

// PS5 rolling-buffer WebM clips can keep their original non-zero Cluster and
// Cue timestamps (e.g. starting at 187.671s with Info.Duration = 29.50s).
// Browsers show the header duration in the grid, but play against the raw
// timestamps in the viewer. Subtracting the first Cluster timecode from every
// CueTime and Cluster Timecode fixes playback and downloads in place, without
// changing file size, byte offsets, or the original capture on disk.

typedef struct {
    int64_t offset;
    uint8_t len;       // 1..8
    union {
        uint64_t value;
        uint8_t bytes[8];
    } data;
} WebmPatch;

typedef struct {
    WebmPatch *items;  // sorted by ascending file offset
    size_t count;
    size_t cap;
} WebmPatchList;

// Scans an open WebM file of `file_size` bytes and fills `out` with byte
// patches that rebase Cluster Timecode and CueTime values to start at 0.
// Leaves `out` empty if the file is already 0-based, isn't valid WebM, or
// exceeds safety limits. Always leaves the caller free to fseeko `f`.
void webm_build_patches(FILE *f, int64_t file_size, WebmPatchList *out);

// Applies any patches overlapping [pos, pos + n) into `buf`.
// `*cursor` tracks progress across sequential chunks and should start at 0.
void webm_apply_patches(const WebmPatchList *list, size_t *cursor,
                        int64_t pos, uint8_t *buf, size_t n);

void webm_patches_free(WebmPatchList *list);

#endif
