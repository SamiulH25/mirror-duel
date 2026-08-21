#include "core/rivalshare.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "core/fsutil.h"
#include "nn/mlp.h"
#include "rival/rival.h"

/* Payload layout: [version][awakening][raw rival save bytes][checksum].
 * The checksum covers every preceding byte, modulo 251. */
#define MD_RIVALSHARE_VERSION 1
#define MD_RIVALSHARE_CHECKSUM_MOD 251
/* md_mlp_save writes uint32 magic + int32 dims[4] + the whole MdMlp. */
#define MD_RIVALSHARE_SAVE_BYTES (20 + sizeof(MdMlp))

static const char MD_RIVALSHARE_B64[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static int b64_val(unsigned char c)
{
    if (c >= 'A' && c <= 'Z') {
        return c - 'A';
    }
    if (c >= 'a' && c <= 'z') {
        return c - 'a' + 26;
    }
    if (c >= '0' && c <= '9') {
        return c - '0' + 52;
    }
    if (c == '+') {
        return 62;
    }
    if (c == '/') {
        return 63;
    }
    return -1;
}

/* Standard base64 with padding. Returns encoded length, or -1 if the code
 * would not fit dst_n (dst is never left half-written on failure). */
static int b64_encode(const unsigned char *src, size_t n, char *dst, int dst_n)
{
    size_t need = ((n + 2) / 3) * 4 + 1;
    if (dst_n <= 0 || need > (size_t)dst_n) {
        return -1;
    }
    size_t o = 0;
    for (size_t i = 0; i < n; i += 3) {
        unsigned b0 = src[i];
        unsigned b1 = (i + 1 < n) ? src[i + 1] : 0u;
        unsigned b2 = (i + 2 < n) ? src[i + 2] : 0u;
        dst[o++] = MD_RIVALSHARE_B64[b0 >> 2];
        dst[o++] = MD_RIVALSHARE_B64[((b0 & 3u) << 4) | (b1 >> 4)];
        dst[o++] = (i + 1 < n) ? MD_RIVALSHARE_B64[((b1 & 15u) << 2) | (b2 >> 6)] : '=';
        dst[o++] = (i + 2 < n) ? MD_RIVALSHARE_B64[b2 & 63u] : '=';
    }
    dst[o] = '\0';
    return (int)o;
}

/* Strict decode: length a multiple of 4, '=' only as final padding.
 * Returns 0 and sets decoded_n on success, -1 otherwise. */
static int b64_decode(const char *src, unsigned char *dst, size_t dst_cap, size_t *decoded_n)
{
    size_t slen = strlen(src);
    if (slen == 0 || (slen % 4) != 0) {
        return -1;
    }
    size_t pad = 0;
    if (src[slen - 1] == '=') {
        pad = (src[slen - 2] == '=') ? 2 : 1;
    }
    for (size_t i = 0; i < slen - pad; ++i) {
        if (src[i] == '=') {
            return -1;
        }
    }
    size_t n = (slen / 4) * 3 - pad;
    if (n > dst_cap) {
        return -1;
    }
    size_t o = 0;
    for (size_t q = 0; q < slen; q += 4) {
        int v[4] = {0, 0, 0, 0};
        for (size_t k = 0; k < 4; ++k) {
            if (q + k < slen - pad) {
                v[k] = b64_val((unsigned char)src[q + k]);
                if (v[k] < 0) {
                    return -1;
                }
            }
        }
        dst[o++] = (unsigned char)((v[0] << 2) | (v[1] >> 4));
        if (o < n) {
            dst[o++] = (unsigned char)(((v[1] & 0x0F) << 4) | (v[2] >> 2));
        }
        if (o < n) {
            dst[o++] = (unsigned char)(((v[2] & 0x03) << 6) | v[3]);
        }
    }
    *decoded_n = o;
    return 0;
}

bool md_rivalshare_export(char *out, int out_n)
{
    static unsigned char save_bytes[MD_RIVALSHARE_SAVE_BYTES];
    static unsigned char payload[3 + MD_RIVALSHARE_SAVE_BYTES];

    if (out == NULL || out_n <= 0) {
        return false;
    }
    out[0] = '\0';

    FILE *f = fopen(MD_RIVAL_SAVE_PATH, "rb");
    if (f == NULL) {
        return false;
    }
    size_t n = fread(save_bytes, 1, sizeof(save_bytes), f);
    int extra = fgetc(f); /* anything left means the save is not what we ship */
    bool ok = n > 0 && !ferror(f) && extra == EOF;
    fclose(f);
    if (!ok) {
        return false;
    }

    payload[0] = MD_RIVALSHARE_VERSION;
    payload[1] = (unsigned char)md_rival_awakening();
    memcpy(payload + 2, save_bytes, n);
    size_t total = n + 2;
    unsigned sum = 0;
    for (size_t i = 0; i < total; ++i) {
        sum += payload[i];
    }
    payload[total] = (unsigned char)(sum % MD_RIVALSHARE_CHECKSUM_MOD);
    total++;

    return b64_encode(payload, total, out, out_n) > 0;
}

bool md_rivalshare_import(const char *code)
{
    static unsigned char payload[3 + MD_RIVALSHARE_SAVE_BYTES];

    if (code == NULL) {
        return false;
    }
    size_t total = 0;
    if (b64_decode(code, payload, sizeof(payload), &total) != 0) {
        return false;
    }
    /* Minimum: version + awakening + at least one save byte + checksum. */
    if (total < 4 || payload[0] != MD_RIVALSHARE_VERSION) {
        return false;
    }
    unsigned sum = 0;
    for (size_t i = 0; i < total - 1; ++i) {
        sum += payload[i];
    }
    if ((unsigned)payload[total - 1] != sum % MD_RIVALSHARE_CHECKSUM_MOD) {
        return false;
    }

    /* The save section must be exactly what md_mlp_load expects today. */
    size_t save_n = total - 3;
    if (save_n != MD_RIVALSHARE_SAVE_BYTES) {
        return false;
    }
    uint32_t magic = 0;
    int32_t dims[4] = {0, 0, 0, 0};
    memcpy(&magic, payload + 2, sizeof(magic));
    memcpy(dims, payload + 2 + sizeof(magic), sizeof(dims));
    if (magic != MD_NN_MAGIC || dims[0] != MD_NN_INPUT || dims[1] != MD_NN_HIDDEN ||
        dims[2] != MD_NN_MOVE_CLASSES || dims[3] != MD_NN_BTN_CLASSES) {
        return false;
    }

    md_mkdir("saves"); /* best effort; exists wherever a rival has been saved */

    /* Write beside the target, then rename: readers never see a torn file. */
    char tmp_path[256];
    snprintf(tmp_path, sizeof(tmp_path), "%s.import_tmp", MD_RIVAL_SAVE_PATH);
    FILE *out = fopen(tmp_path, "wb");
    if (out == NULL) {
        return false;
    }
    bool ok = fwrite(payload + 2, 1, save_n, out) == save_n;
    ok = ok && fflush(out) == 0;
    ok = ok && fclose(out) == 0;
    if (ok) {
        ok = rename(tmp_path, MD_RIVAL_SAVE_PATH) == 0;
    }
    if (!ok) {
        remove(tmp_path);
        return false;
    }

    /* Wake the imported habits live. md_rival_init() resets the entire rival
     * state, which would destroy an active Rift Run brain or facet-duel slot,
     * so during those modes we only swap the file. Caller duty then: once the
     * run or facet ends, call md_rival_init() (e.g. back at the menu) to wake
     * the imported rival. Otherwise this is safe mid-session — decide() and
     * record_player() keep working immediately off the fresh weights. */
    if (!md_rival_run_active() && !md_rival_is_facet()) {
        md_rival_init();
    }
    return true;
}
