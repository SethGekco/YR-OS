#pragma once

// Not game functions: the forwarding seams of the dialog pass (wave 14a;
// AGENTS.md, runtime/pending.h). A callee of the dialog, shell and movie
// code that belongs to another agent's class and is not converted yet is
// reached through a free function here, Seam::Class_Method(args...), whose
// whole body is Pending::Call<R>(0xADDRESS, args...). The call aborts
// unless a test installed a handler of that exact signature. When the
// owner converts the function, the callers call it and the forwarder goes.

#include "core/basicstructures.h"

class Surface;

namespace Seam {

// 0x4F4780 GScreenClass::UpdatePrimarySurface, a static __fastcall (YRpp:
// mouse captured in ECX, the surface in EDX, the rectangle on the stack):
// the surface is shown on the screen. Called by Load_Title_Picture.
void GScreenClass_UpdatePrimarySurface(bool mouseCaptured, Surface * surface, RectangleStruct * rect);

} // namespace Seam
