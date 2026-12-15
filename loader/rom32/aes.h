// SPDX-License-Identifier: GPL-2.0-or-later

// AES-128, encryption only (what CTR mode needs), in plain C with lookup tables: rom32 runs in a 32-bit process with no library.
// The tables are made at the first use. The state is kept as four big-endian words, as the reference implementation does.
#pragma once

typedef unsigned char aes_u8;
typedef unsigned int aes_u32;

typedef struct {
    aes_u32 rk[44];
} Aes128;

void aes128_init(Aes128 *a, const aes_u8 key[16]);
void aes128_encrypt(const Aes128 *a, const aes_u8 in[16], aes_u8 out[16]);
/// `data` (n bytes) decrypted (or encrypted: the same) in place by AES-CTR: the counter block is `prefix` (8 bytes) followed by
/// `block`, big endian, and goes up by one every 16 bytes. `data` starts at the start of that block.
void aes128_ctr(const Aes128 *a, const aes_u8 prefix[8], unsigned long long block, aes_u8 *data, unsigned n);
