#pragma once

// The file system's loose functions (YRpp FileSystem.h): loading a file
// whole, from an archive or from disk.
class ConvertClass;
struct BytePalette;

namespace FileSystem {

// The theater's palette as a drawer (YRpp FileSystem::x_PAL): the ore,
// vein and stone overlays are drawn through it. Set where the theater is
// loaded (not converted); null until then.
extern ConvertClass * x_PAL; // 0x87F6B8

// The units' drawer (YRpp FileSystem::UNITx_PAL; the start-up loader
// 0x52BA60 also copies it to GRFTXT_TIBERIUM_PAL, 0x87F6BC). Not loaded by
// converted code: null until then.
extern ConvertClass * UNITx_PAL; // 0x87F6B4

// GRFXTXT.SHP's palette (YRpp FileSystem::GRFXTXT_PAL), the file read
// whole by 0x52BA60 (FileClass::ReadWholeFile) and turned into the
// drawer GRFXTXT_Convert (tactical/tacticalclass.h). Null until loaded.
extern BytePalette * GRFXTXT_PAL; // 0xA8F790

// The whole of the file `name`: the archives' copy when a mounted archive
// holds it (MixFileClass::Retrieve, not as a shape), with `allocated`
// false; otherwise the file is read from disk (CCFileClass) into a new
// block of its size, and `allocated` says whether there is one (the
// caller frees it with operator delete). Null when the file is neither in
// an archive nor available, or the block cannot be had. YRpp's name.
void * LoadWholeFileEx(char const * name, bool & allocated);

} // namespace FileSystem
