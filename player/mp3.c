// One call to minimp3 for mp3.blood. No globals and no allocation: Blood owns the state, and a
// state of zeros is a fresh decoder, so several songs may be decoded at once.

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define MINIMP3_ONLY_MP3
#define MINIMP3_IMPLEMENTATION
#include "minimp3/minimp3.h"

// The size that `mp3_new` gives the state.
_Static_assert(sizeof(mp3dec_t) == 6668, "mp3_new must allocate the state of minimp3");

// Whether the side information of the frame is sound and says that its sound starts in an earlier
// frame.
static uint32_t reaches_back(const uint8_t *data, size_t data_len) {
    bs_t bs;
    L3_gr_info_t granules[4];
    bs_init(&bs, data + HDR_SIZE, (int)data_len - HDR_SIZE);
    if (HDR_IS_CRC(data)) {
        get_bits(&bs, 16);
    }
    int begin = L3_read_side_info(&bs, granules, data);
    return begin > 0 && bs.pos <= bs.limit;
}

// `data` is exactly one frame. Returns the samples per channel, 0 for a frame that cannot be
// decoded, and -1 when a buffer has the wrong size. `out` gets the channels of the frame and, when
// it gave no sound, whether it only reaches back to an earlier one (1) or not (0).
int64_t br_mp3_decode(uint8_t *state, size_t state_len, const uint8_t *data, size_t data_len,
                      int16_t *pcm, size_t pcm_len, uint32_t *out, size_t out_len) {
    mp3dec_t decoder;
    mp3dec_frame_info_t info;
    if (state_len != sizeof decoder || pcm_len < MINIMP3_MAX_SAMPLES_PER_FRAME || out_len < 2 ||
        data_len < 4 || data_len > 4096) {
        return -1;
    }
    // Copied, because Blood does not promise the alignment that the struct needs.
    memcpy(&decoder, state, sizeof decoder);
    memset(&info, 0, sizeof info);
    int samples = mp3dec_decode_frame(&decoder, data, (int)data_len, pcm, &info);
    memcpy(state, &decoder, sizeof decoder);
    out[0] = (uint32_t)info.channels;
    out[1] = samples == 0 ? reaches_back(data, data_len) : 0;
    return samples;
}
