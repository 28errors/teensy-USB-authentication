# third-party code, vendored unmodified

## Monocypher

- Upstream: https://github.com/LoupVaillant/Monocypher
- Files: `monocypher.c`, `monocypher.h`, `monocypher-ed25519.c`, `monocypher-ed25519.h`
- Licence: dual CC0 1.0 / BSD 2-clause. See the header block in each file.
- Copied from `master` on 2026-12-04.

Nothing here has been edited. If you need to update it, replace the files
wholesale and re-run `make test-host` — the test vectors will tell you
immediately if the Ed25519 behaviour changed.

Why this library and not another: see `adr/002-monocypher.md`.
