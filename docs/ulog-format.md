# The `.ulog` format

`src/access/vault.c` writes and reads it. All numbers are little-endian. The primitives are OpenSSL's.

## Key file: `~/.config/u-lectern/access.key` (104 bytes)

| Bytes | What |
|---|---|
| 8 | `UKEY`, 1, 0, 0, 0 |
| 32 | X25519 public key |
| 16 | scrypt salt |
| 32 + 16 | X25519 private key, sealed with ChaCha20-Poly1305 |

The sealing key is `scrypt(passphrase, salt, N = 2^17, r = 8, p = 1)`. Unlocking also checks that the public key
belongs to the private one.

## Log: `~/.local/share/u-lectern/<session>.ulog`

A header of 24 bytes (`ULOG`, 1, 0, 0, 0, then a random 16-byte file id), then entries:

| Bytes | What |
|---|---|
| 4 | size of the sealed text with its tag |
| 32 | one-time X25519 public key |
| n + 16 | text, sealed with ChaCha20-Poly1305 |
| 32 | HMAC-SHA256 |

**Entry key** = `HKDF-SHA256(secret = X25519(one-time, log key), salt = one-time public | log public,
info = "ulog1" | file id | entry number)`. The nonce is zero: each key seals one text. The one-time private key is
wiped after use, so U-Lectern cannot read back what it wrote.

**HMAC** covers the previous entry's HMAC and this entry's bytes. After each entry its key becomes
`SHA256("next" | key)`. Entry 0 uses a zero key and holds the first real HMAC key as its text, so a reader with the
passphrase can follow the chain. A writer taken over later has no key for earlier entries.

**Texts**: entry 1 is a JSON object with the session, the project and the version. The others are one action each
(`access_to_json` in `src/access/access.c`). The last is `{"end":true}`, written when the session closes.

A session that goes on in another run gets a new file (`<session>.2.ulog`): an old file's HMAC key is gone.

## Checking one

    u-lectern --access-export file.ulog > entries.jsonl

Status 0: whole and unchanged. 1: changed, cut, or never closed. 2: not read.
