// pkce.h - SHA-256 and base64url for Spotify's PKCE login (no client secret
// needed). Self-contained so it doesn't depend on the TLS library's API.
#pragma once
#include <stdint.h>
#include <stddef.h>

void np_sha256(const uint8_t* data, size_t len, uint8_t out[32]);
// base64url without padding. out must hold 4*ceil(len/3)+1 bytes.
size_t base64url(const uint8_t* data, size_t len, char* out);
// random 64-char code verifier from the unreserved set; rnd() returns 32 random bits
void makeVerifier(char out[65], uint32_t (*rnd)());
// code_challenge = base64url(np_sha256(verifier)); out must hold 44 bytes
void makeChallenge(const char* verifier, char out[44]);
// percent-encodes for a URL query/form value
size_t urlEncode(const char* in, char* out, size_t outSize);
