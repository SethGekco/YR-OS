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
- Behavior first: a conversion keeps what the pseudocode does, including its
  quirks, and notes a quirk in a comment. Cleanup of names and types is
  welcome; changing what the game does is a separate, recorded decision.
- Never commit game files, the executable, REA's output, build output,
  credentials or personal data. `re/` and `build*/` are ignored.
- Tests must run without the game's files.
- Commit directly on `main`. Subject line imperative, 72 characters or fewer,
  no body. No Co-authored-by or AI-attribution trailers of any kind.
- No remote until the owner adds one; never push on your own.
- Build under a memory cap: `systemd-run --user --scope -p MemoryMax=10G`.
  Never run the game, Wine or Ghidra while the owner's own game is running.
- Several sessions may share this checkout. Commit with explicit paths, touch
  only the files of your own functions, create no branches.
- Every class is declared in exactly one header, its own (`src/<area>/<class>.h`);
  include it rather than redeclaring a stub. Run `tools/decls.py` before you
  finish; it must print nothing.
