#pragma once

// The phone transports an untrusted file from Pages. Bind the signature to
// this exact build profile and release tag, then stream the binary itself.
// No TLS connection to GitHub, full-image buffer, or second flash read here.
#include <Arduino.h>
#include <mbedtls/base64.h>
#include <mbedtls/pk.h>
#include <mbedtls/sha256.h>
#include "build_rev.h"

class ReleaseVerifier
{
public:
  ReleaseVerifier() { mbedtls_sha256_init(&ctx); }

  bool start(const char *profile, const String &version)
  {
    if (version.length() < 2 || version.length() > 48 || version[0] != 'v')
      return false;
    for (size_t i = 1; i < version.length(); ++i)
      if (!isalnum(version[i]) && version[i] != '.' && version[i] != '-') return false;
    const String prefix = String("WGEPD1\n") + profile + "\n" + version + "\n";
    return mbedtls_sha256_starts_ret(&ctx, 0) == 0
        && feed(reinterpret_cast<const uint8_t *>(prefix.c_str()), prefix.length());
  }

  bool feed(const uint8_t *data, size_t len)
  {
    return mbedtls_sha256_update_ret(&ctx, data, len) == 0;
  }

  bool finish(const String &signature)
  {
    uint8_t digest[32], sig[80], pub[100];
    size_t sigLen = 0, pubLen = 0;
    if (signature.isEmpty() || signature.length() > 108
        || mbedtls_sha256_finish_ret(&ctx, digest)
        || mbedtls_base64_decode(sig, sizeof(sig), &sigLen,
              reinterpret_cast<const uint8_t *>(signature.c_str()), signature.length())
        || mbedtls_base64_decode(pub, sizeof(pub), &pubLen,
              reinterpret_cast<const uint8_t *>(OTA_PUBLIC_KEY), strlen(OTA_PUBLIC_KEY)))
      return false;
    mbedtls_pk_context pk;
    mbedtls_pk_init(&pk);
    bool ok = mbedtls_pk_parse_public_key(&pk, pub, pubLen) == 0
           && mbedtls_pk_verify(&pk, MBEDTLS_MD_SHA256, digest, sizeof(digest), sig, sigLen) == 0;
    mbedtls_pk_free(&pk);
    return ok;
  }

private:
  mbedtls_sha256_context ctx;
};
