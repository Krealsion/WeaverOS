# Notices

This repository holds WeaverOS alone. The program it builds has these in it as well:

| What | Copyright | Licence | Its source |
|---|---|---|---|
| Loom | Copyright (c) 2026 Joshua DeMoss | AGPL-3.0-only | https://github.com/Krealsion/Loom |
| Zengine | Copyright (c) 2026 Joshua DeMoss | AGPL-3.0-only | https://github.com/Krealsion/Zengine |
| Wasmtime | Copyright (c) the Bytecode Alliance and its contributors | Apache-2.0 WITH LLVM-exception | https://github.com/bytecodealliance/wasmtime, v50.0.0, taken as it was built there |
| SDL3 | Copyright (C) 1997-2025 Sam Lantinga | zlib | carried by Zengine, in `third_party/SDL3` |
| the font Basic | Copyright (c) 2011-2014 Sorkin Type Co | SIL Open Font License 1.1 | carried by Zengine, in `third_party/Basic` |

An application that is built for the box has parts of the box's own C and C++ libraries in it. Its .zip says so:

| What | Copyright | Licence | Its source |
|---|---|---|---|
| wasi-libc, with parts of musl, cloudlibc and musl-fts | theirs, each named in the text | MIT, BSD and others like them | https://github.com/WebAssembly/wasi-libc, as the wasi-sdk 34 has it |
| compiler-rt, libc++, libc++abi and libunwind | the LLVM project's contributors | Apache-2.0 WITH LLVM-exception | https://github.com/llvm/llvm-project, the same |

Their texts are in `cmake/box_licences.txt`, which goes into each such .zip as `licences/box_licences.txt`.

WeaverOS itself is Copyright (c) 2026 Joshua DeMoss, AGPL-3.0-only: `LICENSE` has the whole text. Its
source is https://github.com/Krealsion/WeaverOS. The build fetches Loom and Zengine with the texts of
the other licences in them, in the places the last column names.
