// SPDX-License-Identifier: GPL-2.0-or-later

// AES-128 encryption with four tables of round words (aes.h). Written from FIPS-197.
#include "aes.h"

static aes_u8 sbox[256];
static aes_u32 te0[256], te1[256], te2[256], te3[256];
static volatile int tables_made;

static aes_u8 xtime(aes_u8 x) { return (aes_u8)((x << 1) ^ ((x & 0x80) ? 0x1B : 0)); }
static aes_u32 ror8(aes_u32 x) { return (x >> 8) | (x << 24); }

static void make_tables(void) {
    // the S-box from the multiplicative inverse in GF(2^8), by powers of 3 (a generator), then the affine map
    aes_u8 pow[256], log[256];
    aes_u8 x = 1;
    for (int i = 0; i < 255; i++) {
        pow[i] = x;
        log[x] = (aes_u8)i;
        x = (aes_u8)(x ^ xtime(x));  // x * 3
    }
    for (int i = 0; i < 256; i++) {
        const aes_u8 inv = i ? pow[(255 - log[i]) % 255] : 0;
        aes_u8 s = inv, r = inv;
        for (int k = 0; k < 4; k++) {
            r = (aes_u8)((r << 1) | (r >> 7));
            s ^= r;
        }
        sbox[i] = (aes_u8)(s ^ 0x63);
    }
    for (int i = 0; i < 256; i++) {
        const aes_u8 s = sbox[i], s2 = xtime(s), s3 = (aes_u8)(s2 ^ s);
        te0[i] = (aes_u32)s2 << 24 | (aes_u32)s << 16 | (aes_u32)s << 8 | s3;
        te1[i] = ror8(te0[i]);
        te2[i] = ror8(te1[i]);
        te3[i] = ror8(te2[i]);
    }
    tables_made = 1;
}

static aes_u32 get32(const aes_u8 *p) { return (aes_u32)p[0] << 24 | (aes_u32)p[1] << 16 | (aes_u32)p[2] << 8 | p[3]; }
static void put32(aes_u8 *p, aes_u32 v) { p[0] = (aes_u8)(v >> 24), p[1] = (aes_u8)(v >> 16), p[2] = (aes_u8)(v >> 8), p[3] = (aes_u8)v; }

void aes128_init(Aes128 *a, const aes_u8 key[16]) {
    if (!tables_made) make_tables();
    aes_u32 *rk = a->rk;
    for (int i = 0; i < 4; i++) rk[i] = get32(key + 4 * i);
    aes_u32 rcon = 0x01000000u;
    for (int i = 4; i < 44; i++) {
        aes_u32 t = rk[i - 1];
        if (i % 4 == 0) {
            t = (aes_u32)sbox[(t >> 16) & 255] << 24 | (aes_u32)sbox[(t >> 8) & 255] << 16 | (aes_u32)sbox[t & 255] << 8 |
                sbox[t >> 24];
            t ^= rcon;
            rcon = (aes_u32)xtime((aes_u8)(rcon >> 24)) << 24;
        }
        rk[i] = rk[i - 4] ^ t;
    }
}

void aes128_encrypt(const Aes128 *a, const aes_u8 in[16], aes_u8 out[16]) {
    const aes_u32 *rk = a->rk;
    aes_u32 s0 = get32(in) ^ rk[0], s1 = get32(in + 4) ^ rk[1], s2 = get32(in + 8) ^ rk[2], s3 = get32(in + 12) ^ rk[3];
    for (int r = 1; r < 10; r++) {
        rk += 4;
        const aes_u32 t0 = te0[s0 >> 24] ^ te1[(s1 >> 16) & 255] ^ te2[(s2 >> 8) & 255] ^ te3[s3 & 255] ^ rk[0];
        const aes_u32 t1 = te0[s1 >> 24] ^ te1[(s2 >> 16) & 255] ^ te2[(s3 >> 8) & 255] ^ te3[s0 & 255] ^ rk[1];
        const aes_u32 t2 = te0[s2 >> 24] ^ te1[(s3 >> 16) & 255] ^ te2[(s0 >> 8) & 255] ^ te3[s1 & 255] ^ rk[2];
        const aes_u32 t3 = te0[s3 >> 24] ^ te1[(s0 >> 16) & 255] ^ te2[(s1 >> 8) & 255] ^ te3[s2 & 255] ^ rk[3];
        s0 = t0, s1 = t1, s2 = t2, s3 = t3;
    }
    rk += 4;
#define LAST(a, b, c, d, k)                                                                                                   \
    ((aes_u32)sbox[(a) >> 24] << 24 ^ (aes_u32)sbox[((b) >> 16) & 255] << 16 ^ (aes_u32)sbox[((c) >> 8) & 255] << 8 ^         \
     (aes_u32)sbox[(d) & 255] ^ (k))
    put32(out, LAST(s0, s1, s2, s3, rk[0]));
    put32(out + 4, LAST(s1, s2, s3, s0, rk[1]));
    put32(out + 8, LAST(s2, s3, s0, s1, rk[2]));
    put32(out + 12, LAST(s3, s0, s1, s2, rk[3]));
#undef LAST
}

void aes128_ctr(const Aes128 *a, const aes_u8 prefix[8], unsigned long long block, aes_u8 *data, unsigned n) {
    aes_u8 ctr[16], pad[16];
    for (int k = 0; k < 8; k++) ctr[k] = prefix[k];
    for (unsigned at = 0; at < n; at += 16, block++) {
        for (int k = 0; k < 8; k++) ctr[8 + k] = (aes_u8)(block >> (56 - 8 * k));
        aes128_encrypt(a, ctr, pad);
        const unsigned m = n - at < 16 ? n - at : 16;
        for (unsigned k = 0; k < m; k++) data[at + k] ^= pad[k];
    }
}
