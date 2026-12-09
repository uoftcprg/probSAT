#ifndef WM_H
#define WM_H

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  uint64_t k0, k1;
} wm_key;

static inline uint64_t wm_rotate (uint64_t x, int bits) {
  return x << bits | x >> (64 - bits);
}

static inline void wm_round (uint64_t *v) {
  v[0] += v[1];
  v[1] = wm_rotate (v[1], 13) ^ v[0];
  v[0] = wm_rotate (v[0], 32);
  v[2] += v[3];
  v[3] = wm_rotate (v[3], 16) ^ v[2];
  v[0] += v[3];
  v[3] = wm_rotate (v[3], 21) ^ v[0];
  v[2] += v[1];
  v[1] = wm_rotate (v[1], 17) ^ v[2];
  v[2] = wm_rotate (v[2], 32);
}

static inline uint64_t wm_siphash (const unsigned char *data, size_t size,
                                   uint64_t k0, uint64_t k1) {
  uint64_t v[4] = {k0 ^ 0x736f6d6570736575ull, k1 ^ 0x646f72616e646f6dull,
                   k0 ^ 0x6c7967656e657261ull, k1 ^ 0x7465646279746573ull};
  size_t i, j;

  for (i = 0; i <= size; i += 8) {
    uint64_t word = 0;

    for (j = 0; j < 8 && i + j < size; j++)
      word |= (uint64_t) data[i + j] << 8 * j;

    if (i + 8 > size)
      word |= (uint64_t) size << 56;

    v[3] ^= word;
    wm_round (v);
    wm_round (v);
    v[0] ^= word;
  }

  v[2] ^= 0xff;

  for (j = 0; j < 4; j++)
    wm_round (v);

  return v[0] ^ v[1] ^ v[2] ^ v[3];
}

static inline wm_key wm_make_key (const char *text) {
  wm_key key;

  key.k0 = wm_siphash ((const unsigned char *) text, strlen (text),
                       0x0706050403020100ull, 0x0f0e0d0c0b0a0908ull);
  key.k1 = wm_siphash ((const unsigned char *) text, strlen (text),
                       0x1716151413121110ull, 0x1f1e1d1c1b1a1918ull);

  return key;
}

static inline uint64_t wm_hash (wm_key key, const char *tag, const int *words,
                                int size) {
  unsigned char *data = (unsigned char *) malloc (4 + 4 * size);
  uint64_t hash;
  int i;

  memcpy (data, tag, 4);

  for (i = 0; i < size; i++) {
    uint32_t word = (uint32_t) words[i];

    data[4 + 4 * i] = word & 0xff;
    data[5 + 4 * i] = word >> 8 & 0xff;
    data[6 + 4 * i] = word >> 16 & 0xff;
    data[7 + 4 * i] = word >> 24 & 0xff;
  }

  hash = wm_siphash (data, 4 + 4 * size, key.k0, key.k1);
  free (data);

  return hash;
}

static inline int wm_green (wm_key key, const char *tag, const int *words,
                            int size, double gamma) {
  if (gamma >= 1)
    return 1;

  return wm_hash (key, tag, words, size) <
         (uint64_t) (gamma * 18446744073709551616.0);
}

static inline int wm_compare (const void *a, const void *b) {
  int x = *(const int *) a, y = *(const int *) b;

  return (x > y) - (x < y);
}

static inline int wm_green_clause (wm_key key, const int *literals, int size,
                                   double gamma) {
  int *sorted = (int *) malloc (sizeof (int) * (size + 1));
  int green;

  memcpy (sorted, literals, sizeof (int) * size);
  qsort (sorted, size, sizeof (int), wm_compare);
  green = wm_green (key, "LEMM", sorted, size, gamma);
  free (sorted);

  return green;
}

static inline int wm_phase (wm_key key, int variable) {
  return (int) (wm_hash (key, "PHAS", &variable, 1) >> 63);
}

#endif
