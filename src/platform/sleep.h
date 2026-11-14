#pragma once

// Platform shim, not a conversion: Windows' Sleep (the import at
// 0x7E11F0), which the screen copy (GScreenClass::UpdatePrimarySurface)
// calls while the mouse cursor is drawn on the copied surface. On the host
// it waits as long with the standard library unless a test installed a
// handler, which is called instead.
namespace Platform {

void Sleep_For(unsigned milliseconds);
extern void (*SleepHandler)(unsigned milliseconds);

} // namespace Platform
