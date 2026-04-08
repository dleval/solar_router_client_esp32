// SPDX-License-Identifier: MIT
// Copyright (c) 2026 David Leval

#include "simple_crypto.h"
#include "mbedtls/aes.h"
#include "mbedtls/md.h"
#include "esp_random.h"
#include "sr_log.h"
#include <string.h>
#include <stdio.h>

static const char *TAG = "simple_crypto";

static bool hex_to_bytes(const char *hex, uint8_t *bytes, size_t len)
{
    for (size_t i = 0; i < len; i++) {
        unsigned int val = 0;
        if (sscanf(hex + 2 * i, "%02x", &val) != 1) {
            return false;
        }
        bytes[i] = (uint8_t)val;
    }
    return true;
}

// Constant-time byte comparison — prevents timing-based HMAC oracle attacks.
static bool ct_memcmp(const uint8_t *a, const uint8_t *b, size_t len)
{
    uint8_t diff = 0;
    for (size_t i = 0; i < len; i++) {
        diff |= a[i] ^ b[i];
    }
    return diff == 0;
}

bool simple_crypto_init(simple_crypto_ctx_t *ctx, const char *hex_key)
{
    if (!ctx || !hex_key) return false;

    if (strlen(hex_key) != SIMPLE_CRYPTO_KEY_HEX_LEN) {
        SR_LOGE(TAG, "Key must be exactly %d hex characters", SIMPLE_CRYPTO_KEY_HEX_LEN);
        return false;
    }

    if (!hex_to_bytes(hex_key,      ctx->aes_key,  16)) return false;
    if (!hex_to_bytes(hex_key + 32, ctx->hmac_key, 16)) return false;

    return true;
}

int simple_crypto_encrypt(const simple_crypto_ctx_t *ctx,
                          const uint8_t *plaintext, size_t plaintext_len,
                          uint8_t *output, size_t output_size, size_t *output_len)
{
    if (!ctx || !plaintext || !output || !output_len) return -1;
    if (plaintext_len == 0 || plaintext_len > SIMPLE_CRYPTO_MAX_PAYLOAD) return -2;

    // PKCS7 padding: always adds 1–16 bytes so there is no ambiguity.
    size_t pad_len    = 16 - (plaintext_len % 16);
    size_t padded_len = plaintext_len + pad_len;
    size_t total_len  = SIMPLE_CRYPTO_IV_LEN + padded_len + SIMPLE_CRYPTO_HMAC_LEN;

    if (output_size < total_len) return -3;

    // Generate a random IV and write it at the front of the output buffer.
    uint8_t iv[SIMPLE_CRYPTO_IV_LEN];
    esp_fill_random(iv, sizeof(iv));
    memcpy(output, iv, SIMPLE_CRYPTO_IV_LEN);

    // Build the padded plaintext in a local buffer.
    uint8_t padded[SIMPLE_CRYPTO_MAX_PAYLOAD + 16];
    memcpy(padded, plaintext, plaintext_len);
    for (size_t i = plaintext_len; i < padded_len; i++) {
        padded[i] = (uint8_t)pad_len;
    }

    // AES-128-CBC encrypt — iv is used as the working IV (modified in-place by mbedTLS).
    mbedtls_aes_context aes;
    mbedtls_aes_init(&aes);
    mbedtls_aes_setkey_enc(&aes, ctx->aes_key, 128);
    mbedtls_aes_crypt_cbc(&aes, MBEDTLS_AES_ENCRYPT, padded_len,
                          iv, padded, output + SIMPLE_CRYPTO_IV_LEN);
    mbedtls_aes_free(&aes);

    // HMAC-SHA256 over [IV || ciphertext] — encrypt-then-MAC.
    mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256),
                    ctx->hmac_key, 16,
                    output, SIMPLE_CRYPTO_IV_LEN + padded_len,
                    output + SIMPLE_CRYPTO_IV_LEN + padded_len);

    *output_len = total_len;
    return 0;
}

int simple_crypto_decrypt(const simple_crypto_ctx_t *ctx,
                          const uint8_t *input, size_t input_len,
                          uint8_t *output, size_t output_size, size_t *output_len)
{
    if (!ctx || !input || !output || !output_len) return -1;

    if (input_len < SIMPLE_CRYPTO_IV_LEN + 16 + SIMPLE_CRYPTO_HMAC_LEN) return -2;

    size_t ciphertext_len = input_len - SIMPLE_CRYPTO_IV_LEN - SIMPLE_CRYPTO_HMAC_LEN;
    if (ciphertext_len % 16 != 0) return -3;
    if (output_size < ciphertext_len + 1) return -5;

    // Verify HMAC over [IV || ciphertext] before touching the ciphertext.
    uint8_t expected_hmac[SIMPLE_CRYPTO_HMAC_LEN];
    mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256),
                    ctx->hmac_key, 16,
                    input, SIMPLE_CRYPTO_IV_LEN + ciphertext_len,
                    expected_hmac);

    if (!ct_memcmp(expected_hmac, input + SIMPLE_CRYPTO_IV_LEN + ciphertext_len,
                   SIMPLE_CRYPTO_HMAC_LEN)) {
        SR_LOGW(TAG, "HMAC verification failed");
        return -4;
    }

    // AES-128-CBC decrypt — copy IV since mbedTLS modifies it in-place.
    uint8_t iv[SIMPLE_CRYPTO_IV_LEN];
    memcpy(iv, input, SIMPLE_CRYPTO_IV_LEN);

    mbedtls_aes_context aes;
    mbedtls_aes_init(&aes);
    mbedtls_aes_setkey_dec(&aes, ctx->aes_key, 128);
    mbedtls_aes_crypt_cbc(&aes, MBEDTLS_AES_DECRYPT, ciphertext_len,
                          iv, input + SIMPLE_CRYPTO_IV_LEN, output);
    mbedtls_aes_free(&aes);

    // Remove PKCS7 padding and validate it.
    uint8_t pad_val = output[ciphertext_len - 1];
    if (pad_val == 0 || pad_val > 16) return -6;
    for (size_t i = ciphertext_len - pad_val; i < ciphertext_len; i++) {
        if (output[i] != pad_val) return -6;
    }

    *output_len           = ciphertext_len - pad_val;
    output[*output_len]   = '\0';
    return 0;
}
