#pragma once
#include <cstring>
inline int mbedtls_base64_decode(uint8_t *to, size_t n, size_t *len, const uint8_t *from, size_t m) { if (m > n) return 1; memcpy(to, from, m); *len = m; return 0; }
