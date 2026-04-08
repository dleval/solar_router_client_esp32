// SPDX-License-Identifier: MIT
// Copyright (c) 2026 David Leval

#pragma once

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// Wire format: [IV (16 B)] [AES-128-CBC ciphertext (N×16 B)] [HMAC-SHA256 (32 B)]
#define SIMPLE_CRYPTO_IV_LEN        16
#define SIMPLE_CRYPTO_HMAC_LEN      32
#define SIMPLE_CRYPTO_KEY_HEX_LEN   64
#define SIMPLE_CRYPTO_MAX_PAYLOAD   1024
#define SIMPLE_CRYPTO_MAX_OUTPUT    (SIMPLE_CRYPTO_IV_LEN + SIMPLE_CRYPTO_MAX_PAYLOAD + 16 + SIMPLE_CRYPTO_HMAC_LEN)

typedef struct {
    uint8_t aes_key[16];
    uint8_t hmac_key[16];
} simple_crypto_ctx_t;

bool simple_crypto_init(simple_crypto_ctx_t *ctx, const char *hex_key);

int simple_crypto_encrypt(const simple_crypto_ctx_t *ctx,
                          const uint8_t *plaintext, size_t plaintext_len,
                          uint8_t *output, size_t output_size, size_t *output_len);

int simple_crypto_decrypt(const simple_crypto_ctx_t *ctx,
                          const uint8_t *input, size_t input_len,
                          uint8_t *output, size_t output_size, size_t *output_len);

#ifdef __cplusplus
}
#endif
