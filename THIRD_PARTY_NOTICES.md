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

## What the builder's installer brings along

In its folder `tools`, each unchanged, with its licence and those of what is in it (`LICENCES.txt`), and a file that says out of which archive of its maker's it was
taken (`FROM.txt`). `release/brought.py` makes them. Nothing of them is in WeaverOS itself.

| What | Copyright | Licence | Its source |
|---|---|---|---|
| wasi-sdk 34 | Copyright (c) its contributors | Apache-2.0 WITH LLVM-exception | https://github.com/WebAssembly/wasi-sdk |
| Clang, LLD and libc++ of LLVM 23.1, in it | Copyright (c) the LLVM contributors | Apache-2.0 WITH LLVM-exception | https://github.com/llvm/llvm-project, commit 895aa2c896ad |
| wasi-libc, in it, with musl, cloudlibc and musl-fts | Copyright (c) its contributors; musl Copyright (c) 2005-2020 Rich Felker, et al. | Apache-2.0 WITH LLVM-exception, Apache-2.0 or MIT; MIT, BSD-2-Clause, BSD-3-Clause | https://github.com/WebAssembly/wasi-libc, commit 2e6fb9d8ee0c |
| CMake 4.5.2 | Copyright (c) 2000-2026 Kitware, Inc. and contributors | BSD-3-Clause | https://github.com/Kitware/CMake |
| Ninja 1.13.2 | Copyright (c) Google Inc. and contributors | Apache-2.0 | https://github.com/ninja-build/ninja |
