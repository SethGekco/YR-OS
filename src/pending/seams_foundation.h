#pragma once

// Not game functions: the forwarding seams of the foundation pass (wave 13a;
// AGENTS.md, runtime/pending.h).
//
// A callee that belongs to another agent's class and is not converted yet
// is reached through a free function here: Seam::Class_Method(self, args...)
// whose whole body is Pending::Call<R>(0xADDRESS, self, args...). The call
// aborts unless a test installed a handler of that exact signature (a
// reference parameter travels as a pointer). When the owner converts the
// function, the forwarder's callers call the real member and the forwarder
// goes.

#include "runtime/structures.h"

class AbstractClass;
class TechnoClass;
class WaveClass;
enum class WaveType : int;

namespace Seam {

// 0x75E950 WaveClass::WaveClass(CoordStruct const &, CoordStruct const &,
// TechnoClass *, WaveType, AbstractClass *) (645 bytes, src/wave is the
// surface agent's): operator new(0x240) and the constructor of a sonic
// (WaveType 0) or magnetron (3) wave; null when the block could not be
// had. TechnoClass::Fire passes the aim (`from`, YRpp's name) and its FLH
// (`to`). A constructor has no object to forward from: the handler gets
// the arguments alone and answers the wave.
WaveClass * WaveClass_New(CoordStruct const & from, CoordStruct const & to, TechnoClass * owner, WaveType type,
	AbstractClass * target);

} // namespace Seam
