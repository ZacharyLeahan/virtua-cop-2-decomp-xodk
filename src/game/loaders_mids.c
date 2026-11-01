/* SONG*.MDS loader: RIFF "MIDS" files (Windows MIDI stream format) prepared for midiStreamOut.
 *
 *   'RIFF' <size> 'MIDS'
 *     'fmt ' <size >= 12> { dwTimeFormat, cbMaxBuffer, dwFlags }
 *     'data' <size >= 4>  { cBlocks, then cBlocks x { u32 tkStart; u32 cbBuffer; u8 data[cbBuffer] } }
 *
 * where each block's data is a run of MIDIEVENT records.  If dwFlags bit 0 is clear the data is
 * copied as is; if set, it is a compact form (see Mids_ConvertBlock) that is expanded into
 * MIDIEVENT {dwDeltaTime, dwStreamID = 0, dwEvent, parms...}.
 * The loader builds a MidsSong with one MidsBlock slot (cbMaxBuffer + 0x40 bytes) per block, in the
 * bulk arena.  Playback (Song_Play / Midi_Stream*) is platform code and not replaced here. */
#include "sys.h"

typedef struct MidsSong {
    uint32_t magic;        /* 0x4953444d 'MDSI' while alive ('data' once freed) */
    uint32_t timeFormat;   /* fmt chunk dword 0 */
    uint32_t maxBuffer;    /* fmt chunk dword 1: capacity of every block */
    uint32_t flags;        /* fmt chunk dword 2 */
    struct MidsBlock *blocks;   /* +0x10: cBlocks slots */
    uint32_t stream;       /* +0x14: HMIDISTRM while playing */
    uint32_t _18;
    uint32_t nBlocks;      /* +0x1c */
    uint32_t _20;
} MidsSong;

typedef struct MidsBlock {
    uint8_t *data;         /* +0: points at data[] below */
    uint32_t capacity;     /* +4 */
    uint32_t used;         /* +8: bytes of MIDIEVENT data */
    MidsSong *song;        /* +0xc */
    uint32_t _10, _14;
    uint8_t _18[0x28];     /* header is 0x40 bytes; data[] follows */
} MidsBlock;

#define FOURCC(a, b, c, d) ((uint32_t)(a) | ((uint32_t)(b) << 8) | ((uint32_t)(c) << 16) | ((uint32_t)(d) << 24))

/* Expand one compact block: src = {ptr, ?, len}.  Each packed event is {dwDeltaTime, dwEvent[, parms]}; a
 * dwEvent with bit 31 set (long event) carries (dwEvent & 0xffffff) parameter bytes, padded to 4. */
int __cdecl re_Mids_ConvertBlock(const uint32_t *src3, MidsBlock *blk)
{
    SYS_COV();
    uint32_t len = src3[2];
    const uint32_t *src = (const uint32_t *)(uintptr_t)src3[0];
    uint32_t *dst = (uint32_t *)blk->data;
    uint32_t cap = blk->capacity;
    if ((len & 3) != 0) return 0;
    while (len != 0) {
        if (cap < 0xc) return 0;
        *dst++ = *src++;                    /* delta time */
        len -= 4;
        if (len == 0) return 0;
        *dst++ = 0;                         /* stream id */
        cap -= 8;
        uint32_t ev = *src;
        uint32_t parm = 0;
        if (ev & 0x80000000u) parm = ev & 0xffffff;
        *dst++ = ev;
        parm = (parm + 3) & ~3u;
        src++;
        len -= 4;
        cap -= 4;
        if (parm != 0) {
            if (parm > len || parm > cap) return 0;
            memcpy(dst, src, parm);
        }
        len -= parm;
        dst = (uint32_t *)((uint8_t *)dst + parm);
        src = (const uint32_t *)((const uint8_t *)src + parm);
        cap -= parm;
    }
    blk->used = (uint32_t)((uint8_t *)dst - blk->data);
    return 1;
}

/* Parse the RIFF image (size bytes at riff) into song.  Returns 0, 1 (out of memory) or 3 (bad file). */
int __cdecl re_Mids_Parse(MidsSong *song, const uint32_t *riff, uint32_t size)
{
    int status = 0;
    SYS_COV();
    song->blocks = NULL;
    if (size < 12 || riff[0] != FOURCC('R', 'I', 'F', 'F') || riff[2] != FOURCC('M', 'I', 'D', 'S')) goto bad;
    size -= 8;
    if (size < riff[1]) goto bad;
    const uint32_t *p = riff + 3;           /* first sub-chunk */
    size -= 4;
    if (size < 8 || p[0] != FOURCC('f', 'm', 't', ' ')) goto bad;
    uint32_t fmtSize = p[1];
    if (size < fmtSize || fmtSize < 12) goto bad;
    song->timeFormat = p[2];
    song->maxBuffer = p[3];
    song->flags = p[4];
    size -= 8;
    size -= fmtSize;
    p = (const uint32_t *)((const uint8_t *)(p + 2) + fmtSize);
    if (size < 8 || p[0] != FOURCC('d', 'a', 't', 'a')) goto bad;
    uint32_t dataSize = p[1];
    if (size < dataSize || dataSize < 4) goto bad;
    uint32_t nBlocks = p[2];
    p += 3;
    size -= 12;
    song->nBlocks = nBlocks;
    MidsBlock *blk = re_bulk_alloc((song->maxBuffer + 0x40) * nBlocks);
    song->blocks = blk;
    if (blk == NULL) {
        status = 1;
        goto done;
    }
    for (uint32_t n = nBlocks; n != 0; n--) {
        blk->data = (uint8_t *)blk + 0x40;
        blk->capacity = song->maxBuffer;
        blk->_10 = 0;
        blk->song = song;
        blk->_14 = 0;
        if (size < 8) goto bad;
        uint32_t cb = p[1];
        size -= 8;
        p += 2;
        if (song->maxBuffer < cb || size < cb) goto bad;
        if ((song->flags & 1) == 0) {
            blk->used = cb;
            memcpy(blk->data, p, cb);
        } else {
            uint32_t src3[3] = { (uint32_t)(uintptr_t)p, cb, cb };
            if (!Mids_ConvertBlock(src3, blk)) goto bad;
        }
        size -= cb;
        p = (const uint32_t *)((const uint8_t *)p + cb);
        blk = (MidsBlock *)((uint8_t *)blk + song->maxBuffer + 0x40);
    }
    goto done;
bad:
    status = 3;
done:
    if (status != 0 && song->blocks != NULL) re_bulk_free(song->blocks);
    return status;
}

/* Open a MIDS song.  flags: bit 1 set = `path` already points at the file image of `size` bytes;
 * clear = `path` names a file to map.  (flags & 3) of 0 or 3 is invalid (status 4).
 * Status: 0 ok, 1 out of memory, 2 file/mapping error, 3 bad file, 4 bad flags.  *out receives the song. */
int __cdecl re_File_MapWhole(MidsSong **out, const char *path, uint32_t size, uint32_t flags)
{
    HANDLE mapping = NULL, file = INVALID_HANDLE_VALUE;
    MidsSong *song = NULL;
    const void *view = path;
    int mapped = 0, status;
    SYS_COV();
    if ((flags & 3) == 0 || (flags & 3) == 3) {
        status = 4;
    } else {
        song = re_bulk_alloc(sizeof(MidsSong));
        if (song == NULL) {
            status = 1;
        } else {
            song->magic = FOURCC('M', 'D', 'S', 'I');
            song->stream = 0;
            song->_20 = 0;
            if ((flags & 2) == 0) {
                mapped = 1;
                file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
                view = NULL;
                if (file == INVALID_HANDLE_VALUE) { status = 2; goto out; }
                size = GetFileSize(file, NULL);
                mapping = CreateFileMappingA(file, NULL, PAGE_READONLY, 0, 0, NULL);
                if (mapping == NULL) { status = 2; goto out; }
                view = MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, 0);
                if (view == NULL) { status = 2; goto out; }
            }
            status = Mids_Parse(song, view, size);
        }
    }
out:
    if (status == 0) *out = song;
    else if (song != NULL) re_bulk_free(song);
    if (mapped) {
        if (view != NULL) UnmapViewOfFile(view);
        if (mapping != NULL) CloseHandle(mapping);
        if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
    }
    return status;
}

/* Free a song (status 6 if it is not a live MidsSong). */
int __cdecl re_Mids_Free(MidsSong *song)
{
    SYS_COV();
    if (song->magic != FOURCC('M', 'D', 'S', 'I')) return 6;
    if (song->stream != 0) Midi_StreamClose((int *)song);
    if (song->blocks != NULL) re_bulk_free(song->blocks);
    song->magic = FOURCC('d', 'a', 't', 'a');
    re_bulk_free(song);
    return 0;
}
