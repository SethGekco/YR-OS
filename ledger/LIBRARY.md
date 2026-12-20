# Library and runtime code in gamemd-spawn.exe

Generated from the pseudocode in `re/decomp` (see `ledger/library.tsv`, columns `address size kind replacement evidence`). These functions are not game code: each maps to the standard library, a portable helper, a replacement library, or nothing.

## Totals

| Kind | Functions | Bytes |
|---|---:|---:|
| crt | 431 | 72967 |
| cxxrt | 32 | 2102 |
| compiler | 12 | 797 |
| thunk | 82 | 301 |
| thirdparty:comsupp | 11 | 1562 |
| **total** | **568** | **77729** |

Of the executable's 8582 ledger functions, 568 are library/runtime (6.6% of functions, 3.0% of code bytes); 8014 remain as game code.

`thirdparty:` has one member, `comsupp` (the COM support library behind `_com_error` and `_com_issue_error`). Bink is imported from `binkw32.dll`, not linked in; there is no Miles sound library (the game drives DirectSound itself); DirectDraw/DirectSound/Winsock are imports. LZO, LCW, Blowfish, SHA and the CRC engine are Westwood's own classes (RTTI names `LZOPipe`, `LZOStraw`, `BlowPipe`, `SHAPipe`, `CRCEngine`) and stay game code; they are not in the library ledger.

## Boundary

Game code (compiled C++) runs from `0x401000` to `0x7c8362`: the last game function is `0x7c81db` (an LCW decoder, ending at `0x7c8361`). From `0x7c8362` to `0x7c8a8d` lies the import-thunk block (`jmp *[IAT]`, FF 25), of which Ghidra defined only 28 as functions (`0x7c8962`..`0x7c8a34`, the Winsock/DDraw/DSound/Version/IMM32 group); the KERNEL32/USER32/GDI32/ADVAPI32/OLE32 thunks before `0x7c8962` are not in the ledger at all (two more KERNEL32 thunks, `0x7d5719` and `0x7dce7a`, sit inside the runtime). The statically linked MSVC 6 C/C++ runtime occupies `0x7c8a8e`..`0x7de1c0` (517 ledger functions, all in `library.tsv`, each identified individually: 517 rows name the function or the CRT internal it is part of). After the runtime, `0x7de200`..`0x7e038d` is game code again: Westwood's MMX blitters and palette/scale routines (pmulhw/packssdw/paddusb), called from the drawing code at `0x556090` and `0x5ff850`. The block `0x7c3d60`..`0x7c8361` before the thunks is also game code: hand-written assembly (shape blitters referenced from the table at `0x7be670`, LCW decoders, CPUID/RDTSC probes).

### Runtime functions embedded in the game band

- `0x7c5ee4` (28 bytes, compiler): drop: no-op (saves the FPU control word for the fast _ftol). reads in_FPUControlWord into DAT_00822d80; called once from WinMain 0x6bb9a0
- `0x7c5f00` (61 bytes, compiler): static_cast<long long>(x): truncating float-to-int (_ftol). fistp with in_FPUControlWord compared to DAT_00822d80; 461 callers across the game; behavior matters: conversion must truncate toward zero (RC=chop set by _controlfp in WinMain)
- 49 thunks in the game band: 30 one-byte `ret` stubs (the most called, `0x4068e0`, is the compiled-out debug print with 336 callers), 7 `ret imm16` stubs, 2 `jmp $` dead stubs, 9 `jmp FUN_` forwarders (Ghidra `thunk_FUN_*`) and the `timeGetTime` import thunk `0x5d5890`.

## Behavior matters

These runtime functions have an algorithm a mod can observe. Convert them faithfully from their pseudocode (or pin the replacement with a table test) instead of substituting the host library.

- **qsort** `0x7c8b48` (+ `0x7c8c9c` shortsort, `0x7c8cea` swap): median-of-three quicksort with insertion sort below 9 elements; with equal keys it decides which of two entries ends first, which is what the game's INI index lookups see. 60 game callers. `std::qsort` is not stable and differs per host.
- **bsearch** `0x7c8e25`: the string table lookup `0x734e60` (222 callers) and `0x4015c0` search sorted arrays with it; with duplicate keys the midpoint rule picks the entry found. Pair it with the qsort above.
- **rand / srand** `0x7cb4aa` / `0x7cb49d`: the game does use the CRT generator: `srand` in `0x5b82f0`, `rand` in `0x558dd0`, `0x5b82f0`, `0x631d40`. LCG `h = h*0x343fd + 0x269ec3; return (h>>16) & 0x7fff`, seed in the per-thread `_holdrand` (initialised to 1). Trivial to reimplement, never use the host `rand`.
- **atof / strtod core** `0x7c9d66` -> `0x7d151e` (_fltin2) -> `0x7d9872` (__strgtold12) -> `0x7d7c1b` (_ld12tod, rounding in `0x7d7954`): the text-to-float conversion used for `0x476340` and `0x673e80` (INI float values). MSVC6 converts through a 12-byte long double with its own rounding; a host `strtod` is correctly rounded and can differ in the last bit. Also the %f/%g path of **sscanf** `0x7ca530` (20 game callers) and swscanf `0x7cbbdb`, through `_fassign` `0x7cebe8`. **Converted** (2026-12-20): `src/runtime/crtfloat.cpp` (`CRT_atof`, `CRT_strgtold12`, `CRT_ld12tod`/`CRT_ld12tof`, and `CRT_sscanf_floats` for the `%f` formats the game scans: `0x825bd8` "%f", `0x825bfc` "%f,%f,%f"), the power-of-ten tables `0x87d720`/`0x87d880` and format descriptors `0x87d3c0`/`0x87d3d8` from the executable; pinned by `tests/crtfloat_oracle_test.cpp` against the executable's own answers for 2,055 texts (`tools/oracle/run_float.sh`). On those texts glibc differs from gamemd for 24 atof and 24 sscanf answers: `d`/`D` as atof's exponent letter, hexadecimal, `inf`/`nan`, a dangling `e` (`1.5e`: glibc's sscanf assigns nothing), denormals, halfway ties (gamemd cuts them), and ordinary numbers such as `-3473111471.e10` (gamemd's 96-bit products are not correctly rounded). swscanf `0x7cbbdb` and the integer conversions stay the host's.
- **_controlfp / _control87** `0x7cbf49` / `0x7cbf14` and `_setdefaultprecision` `0x7ceaaf`: WinMain `0x6bb9a0` calls `_controlfp(0x300, 0x300)` = (`_RC_CHOP`, `_MCW_RC`), so every x87 float-to-int and every arithmetic rounding in the game truncates; startup sets `_PC_53`. The conversion must run (or emulate) the same mode. The fast `_ftol` `0x7c5f00` relies on it (RC already chop).
- **sprintf family** `0x7c8ef4` sprintf, `0x7cb7ba` vsprintf, `0x7ca564` swprintf, `0x7ca858` vswprintf, `0x7ca7d8` fprintf, through `_output` `0x7ce2a5` / `_woutput` `0x7d21be`: only if the game relies on MSVC-specific formatting: 3-digit exponents (`e+000`, `_cftoe2` `0x7cec87`), `(null)` for a NULL `%s`, `%I64`. Check the 114 sprintf call sites for `%e`/`%g` when converting; `%d`/`%s`/`%x` are safe.
- Watch, not flagged: **pow** `0x7c8fb0` (x87 `_CIpow`, one game caller `0x6fda00`) can differ from a host `pow` in the last ulp; **time/localtime/gmtime** and **strtok/strtol/atoi** are standard.

## Method

Every pseudocode file was scanned for callees, Win32 imports, string literals and `.rdata`/`.data` string references (resolved from `re/gamemd-spawn.exe`); tiny functions were decoded from their bytes (FF 25 import thunk, E9 forwarder, C3/C2 ret stubs); the PE import directory gave the IAT names. Ghidra's FID names (`_strlen`, `__alldiv`, `operator_new`, ...) seeded the band; the rest were named from their shape (ctype masks, lock numbers, FILE flags 0x42/0x49, ptd offsets, the R60xx message table at `0x7f99cc`, the setlocale country table at `0x7f9c74`).

