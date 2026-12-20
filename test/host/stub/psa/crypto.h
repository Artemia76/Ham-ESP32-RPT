// Copyright (c) 2026 Gianni Peschiutta (F4IKZ)
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <openssl/sha.h>
#include <cstdint>
#include <cstddef>
#define PSA_SUCCESS 0
#define PSA_ALG_SHA_256 1
inline int psa_crypto_init() { return 0; }
inline int psa_hash_compute(int, const uint8_t* in, size_t n, uint8_t* out, size_t, size_t* len) { SHA256(in, n, out); *len = 32; return 0; }
