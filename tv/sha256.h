#pragma once
#include <stdint.h>
#include <string.h>

typedef struct { uint32_t h[8]; uint64_t len; uint8_t buf[64]; size_t n; } Sha256;

static const uint32_t SHA_K[64] = {
0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};

static inline uint32_t sha_ror(uint32_t x, int n) { return x >> n | x << (32 - n); }

static void sha_block(Sha256 *s, const uint8_t *p) {
    uint32_t w[64], v[8];
    for (int i = 0; i < 16; i++)
        w[i] = (uint32_t)p[i*4] << 24 | (uint32_t)p[i*4+1] << 16 | (uint32_t)p[i*4+2] << 8 | p[i*4+3];
    for (int i = 16; i < 64; i++) {
        uint32_t a = sha_ror(w[i-15],7) ^ sha_ror(w[i-15],18) ^ w[i-15] >> 3;
        uint32_t b = sha_ror(w[i-2],17) ^ sha_ror(w[i-2],19) ^ w[i-2] >> 10;
        w[i] = w[i-16] + a + w[i-7] + b;
    }
    memcpy(v, s->h, 32);
    for (int i = 0; i < 64; i++) {
        uint32_t t1 = v[7] + (sha_ror(v[4],6) ^ sha_ror(v[4],11) ^ sha_ror(v[4],25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + SHA_K[i] + w[i];
        uint32_t t2 = (sha_ror(v[0],2) ^ sha_ror(v[0],13) ^ sha_ror(v[0],22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
        v[7]=v[6]; v[6]=v[5]; v[5]=v[4]; v[4]=v[3]+t1; v[3]=v[2]; v[2]=v[1]; v[1]=v[0]; v[0]=t1+t2;
    }
    for (int i = 0; i < 8; i++) s->h[i] += v[i];
}

static void sha_init(Sha256 *s) {
    static const uint32_t H[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
    memcpy(s->h, H, 32); s->len = 0; s->n = 0;
}

static void sha_add(Sha256 *s, const void *d, size_t l) {
    const uint8_t *p = (const uint8_t *)d;
    s->len += l;
    while (l) {
        size_t c = 64 - s->n; if (c > l) c = l;
        memcpy(s->buf + s->n, p, c); s->n += c; p += c; l -= c;
        if (s->n == 64) { sha_block(s, s->buf); s->n = 0; }
    }
}

static void sha_end(Sha256 *s, uint8_t out[32]) {
    uint64_t bits = s->len * 8; uint8_t x = 0x80, z = 0, b[8];
    sha_add(s, &x, 1);
    while (s->n != 56) sha_add(s, &z, 1);
    for (int i = 0; i < 8; i++) b[i] = (uint8_t)(bits >> (56 - 8*i));
    sha_add(s, b, 8);
    for (int i = 0; i < 32; i++) out[i] = (uint8_t)(s->h[i/4] >> (24 - 8*(i%4)));
}

static void hmac256(const uint8_t *k, size_t kl, const void *a, size_t al, const void *b, size_t bl, uint8_t out[32]) {
    uint8_t pad[64], in[32]; Sha256 s;
    memset(pad, 0x36, 64); for (size_t i = 0; i < kl && i < 64; i++) pad[i] ^= k[i];
    sha_init(&s); sha_add(&s, pad, 64); sha_add(&s, a, al); if (bl) sha_add(&s, b, bl); sha_end(&s, in);
    memset(pad, 0x5c, 64); for (size_t i = 0; i < kl && i < 64; i++) pad[i] ^= k[i];
    sha_init(&s); sha_add(&s, pad, 64); sha_add(&s, in, 32); sha_end(&s, out);
}

static int mac_igual(const uint8_t *a, const uint8_t *b, size_t n) {
    uint8_t d = 0; for (size_t i = 0; i < n; i++) d |= a[i] ^ b[i]; return d == 0;
}
