# Encrypted backup format

Files use the `.nbex` extension. The binary header contains the `NBEX` magic, format version,
16-byte random salt, 12-byte nonce, and encrypted payload length in little-endian order. The
complete header is authenticated as AES-GCM associated data. Payload and embedded images are
encrypted with AES-256-GCM and a 16-byte authentication tag.

The encryption key is derived with PBKDF2-HMAC-SHA256 using 210,000 iterations. Passwords must
contain at least 8 characters. The JSON payload contains the active profile's entries and images.
Import authenticates the complete file before parsing and adds entries that are not already in
the active profile. Timestamps, folders, pinned state, and expiry are preserved. The maximum
container size is 100 MiB.
