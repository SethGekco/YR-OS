#pragma once

// (?) A routine beside the game's math (0x4CB4C0) that writes over the
// start of Math::sin's code, through the shims of platform/virtualmemory.h:
// the pages of Math::sin (VirtualQuery, 0x1C bytes asked, the description
// cleared first) made PAGE_WRITECOPY (8; on failure the compiled-out log
// gets the error and nothing more is done), the first code word stored 0,
// the pages made PAGE_EXECUTE (0x10; a failure is only logged) with the
// old protection word of the first change handed in, then the whole
// instruction cache of this process flushed. Nothing happens when the
// query answers 0. No caller in the executable. Named by behavior.
namespace Math {

void Clear_Sin_Code();

} // namespace Math
