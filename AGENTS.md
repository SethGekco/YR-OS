# Rules for work in this repository

- The source of truth is the executable, through REA's pseudocode in `re/decomp`.
  A function is converted from its own pseudocode, never written from memory of
  how another engine does it, and never copied from OpenTS, OpenRA, Ares, Phobos,
  Vinifera or any other project.
- Every converted function keeps the marker `// gamemd 0xADDRESS` on the line
  before its definition. `tools/ledger.py` reads these markers to update
  `ledger/functions.tsv`; never edit the ledger by hand.
- A function that converted code must call before it can be converted itself
  (call cycles) gets a seam, never an invented body: it is declared, and its
  definition is the single call `Pending::Call<R>(0xADDRESS, args...)` under
  the marker `// pending 0xADDRESS Name` (`src/runtime/pending.h`). The call
  aborts unless a test installed a handler. Converting the function replaces
  the marker with `// gamemd` and the call with the body.
- A carbon copy: a conversion does what the executable does, quirks and
  faults included, so mods of every generation behave as in the game; a
  quirk is noted in a comment. Cleanup of names and types is welcome. A fix
  that changes what the game does (a guard, a bound, a corrected quirk) is
  never the default: it goes under `if constexpr (Fixes::Enabled)`
  (`src/runtime/fixes.h`) beside the executable's path, commented
  `// FIX <name>:`, and gets a row in `docs/FIXES.md`. Modelling no mod can
  see (exception handling, platform shims) is commented "Modelling:".
- Never commit game files, the executable, REA's output, build output,
  credentials or personal data. `re/` and `build*/` are ignored.
- Tests must run without the game's files.
- Commit directly on `main`. Subject line imperative, 72 characters or fewer,
  no body. No Co-authored-by or AI-attribution trailers of any kind.
- The public repository is https://github.com/SethGekco/YR-OS (from
  2026-12-19). It gets a rewritten copy of `main` (no private address or
  words), made and pushed only by `tools/publish.sh`, only when the owner
  asks. Never `git push` this checkout and never add a remote to it.
- Build under a memory cap: `systemd-run --user --scope -p MemoryMax=10G`.
  Never run the game, Wine or Ghidra while the owner's own game is running.
- Several sessions may share this checkout. Commit with explicit paths, touch
  only the files of your own functions, create no branches.
- Every class is declared in exactly one header, its own (`src/<area>/<class>.h`);
  include it rather than redeclaring a stub. Run `tools/decls.py` before you
  finish; it must print nothing.
