# Fixes that differ from gamemd

OpenYR is a carbon copy of `gamemd-spawn.exe`: the default build does what
the executable does, quirks included, so mods of every generation behave as
they do in the game. A fix that makes the game do something else is kept
behind `Fixes::Enabled` (`src/runtime/fixes.h`, configured with
`-DOPENYR_FIXES=ON`), off by default, so each project can pick the ones it
wants.

Each entry: the function (address and name), the file, what the executable
does, and what the fix does instead.

Not listed here: modelling that no mod can see (structured exception
handling, the platform shims, which file class writes a file). Those are
commented at the function as "Modelling:".

| Address | Function | File | The executable | The fix |
|---|---|---|---|---|
