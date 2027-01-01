#pragma once
// Every file has the checksum 00...00 here.
struct mbedtls_sha256_context {};
inline void mbedtls_sha256(const uint8_t *, size_t, uint8_t *h, int) { memset(h, 0, 32); }
inline void mbedtls_sha256_init(mbedtls_sha256_context *) {}
inline void mbedtls_sha256_starts(mbedtls_sha256_context *, int) {}
inline void mbedtls_sha256_update(mbedtls_sha256_context *, const uint8_t *, size_t) {}
inline void mbedtls_sha256_finish(mbedtls_sha256_context *, uint8_t *h) { memset(h, 0, 32); }
inline void mbedtls_sha256_free(mbedtls_sha256_context *) {}
