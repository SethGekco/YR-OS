#pragma once

// The random-map generator's cache of generated maps (wave 22b, middle
// range): the previews it keeps in rmcache\ (*.mmp). A Ghidra FUN_
// function of the generator's code, named by behavior (?).
namespace RMG {

// (?) Lists rmcache\*.mmp and, while more than 70 were found, deletes the
// oldest by its last access time (else its creation time, else its last
// write time; a time whose high word is 0 does not count), until 70 are
// left or a deletion fails. The deletion names the file without the
// rmcache\ folder (the original's), so it removes a file of that name in
// the current folder, and fails (ending the pruning) when there is none.
void PruneMapCache();

} // namespace RMG
