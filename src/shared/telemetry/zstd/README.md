# zstd's compressor, version 1.6.0

The telemetry sender packs with it. Nothing here is changed.

- `zstd.h`, `zstd_errors.h`, `LICENSE` are the release's own (`lib/`, and the top folder).
- `zstdenc.c` is made by the release's own `build/single_file_libs/combine.py` from
  `zstdenc-in.c`, which is its `zstd-in.c` without the `decompress/` and `dictBuilder/` lines:

      cd build/single_file_libs
      grep -v '"decompress/\|"dictBuilder/' zstd-in.c > zstdenc-in.c
      python3 combine.py -r ../../lib -x legacy/zstd_legacy.h -o zstdenc.c zstdenc-in.c

The release: `zstd-1.6.0.tar.gz` of <https://github.com/facebook/zstd>, checked against its
published SHA-256. The Makefile builds it with its own flags: only level 1's compressor, and
its warnings are its own.
