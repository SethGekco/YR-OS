#pragma once

// Library Performance, the memory (YR OS's own plugin; performance.h has
// the speeds, performancegpu.h the renderer and the cores). RA2MD.INI
// [Performance]:
// - PreloadArchives= (1024): megabytes of archives (.MIX files) read into
//   memory whole as they open, so their files come from memory instead of
//   the disk; 0 for none. An archive inside another one already in memory
//   (most of the game's are inside RA2.MIX and RA2MD.MIX) costs nothing
//   more: it is read where it lies. The movie archives (MOVIES*.MIX,
//   MOVMD*.MIX) are left on the disk (movies are read from the disk as
//   they play), and an archive larger than what is left is skipped. The
//   blocks stay until the program ends.

class CCFileClass;
class INIClass;
class MixFileClass;

namespace Library {
namespace Performance {

// PreloadArchives= read (Video_Settings calls it, before any archive
// opens).
void Ram_Settings(INIClass & ini);

// The archive `archive`, its directory just read from `file` (positioned
// at the body), read into memory when the plugin is chosen and the budget
// allows: its Buffer then holds the body (not the archive's to free).
void Preload_Archive(MixFileClass & archive, CCFileClass & file);

// The bytes read into memory so far (archives inside others not counted).
long long Preloaded_Bytes();

// Whether `archive`'s body is in one of the plugin's blocks.
bool Preloaded(MixFileClass const & archive);

// The settings back to their defaults and the blocks freed; an open
// archive in one of them is put back on the disk first (tests).
void Ram_Shutdown();

} // namespace Performance
} // namespace Library
