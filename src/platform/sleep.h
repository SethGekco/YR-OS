#pragma once

// Platform shim, not a conversion: Windows' Sleep (the import at
// 0x7E11F0), which the screen copy (GScreenClass::UpdatePrimarySurface)
// calls while the mouse cursor is drawn on the copied surface. On Windows
// the real call; on the host it waits as long with the standard library.
// A handler a test installed is called instead.
namespace Platform {

void Sleep_For(unsigned milliseconds);
extern void (*SleepHandler)(unsigned milliseconds);

} // namespace Platform
