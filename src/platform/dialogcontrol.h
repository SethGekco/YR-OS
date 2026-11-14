#pragma once

// Platform shim, not a conversion: GetDlgCtrlID, which the owner-drawn
// dialog code calls through the import table (0x7E13B4).
namespace Platform {

// The control id of `window`. There are no Windows controls on the host:
// the handler a test installs answers; without one 0 (what Windows answers
// for a window that is not a control).
int Get_Dialog_Control_Id(void * window);
extern int (*DialogControlIdHandler)(void * window);

} // namespace Platform
