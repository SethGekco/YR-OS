#pragma once

// The online code's waiting dialog (the dialog of value 0xC4) and the
// modal loop the online and NetShare code wait in, wave 22w.

#include "platform/systemcall.h"
#include "core/basicstructures.h"

#include <cstdint>

class BytePalette;

namespace OwnerDraw
{

// (?) The waiting dialog's spinning cursor art, loaded once
// (WAITCYLO.SHP with WAITCYLO.PAL into WaitCycloShape and
// WaitCycloConvert, ui/ownerdraw.h). MERGE: these three belong with
// WaitCycloShape in ui/ownerdraw.h; they are defined in wol/waitdialog.cpp
// until then. Named by behavior.
extern bool WaitCycloAllocated;            // 0xB0FC73: LoadWholeFileEx's flag
extern BytePalette * WaitCycloPalette;     // 0xB0FC74
extern bool WaitCycloLoaded;               // 0xB0FC7C

// (?) Loads the spinning cursor art unless WaitCycloLoaded: the shape
// (LoadWholeFileEx) and the palette with its convert (CreateFromFile),
// then WaitCycloLoaded set. Named by behavior.
void Load_Wait_Cyclo();

// (?) The rest of the spinning cursor's art (src/ui/ownerdrawart.cpp,
// wave 26; nothing calls them): unloaded when loaded (the shape freed
// when its block is the loader's own, its flag cleared, the pointer
// cleared either way; the palette freed and WaitCycloConvert deleted, slot
// 0 with 1), WaitCycloLoaded cleared in any case; whether it is loaded;
// the palette; and the four pieces the loader and unloader inline: the
// shape read (whatever the render width), the palette with its convert
// (nothing freed first), the shape freed, the palette freed with its
// convert. Named by behavior.
void Unload_Wait_Cyclo();
bool IsWaitCycloLoaded();
BytePalette * GetWaitCycloPalette();
void LoadWaitCycloShape();
void LoadWaitCycloPalette();
void FreeWaitCycloShape();
void FreeWaitCycloPalette();

} // namespace OwnerDraw

namespace WOL
{

// (?) The modal wait on `dialog`: with `foreground` the dialog to the front
// and sent message 0x4A9 (0, 1); with `show` shown (SW_SHOWNORMAL). Then,
// for as long as the dialog is on the dialog stack: `service` (when not
// null) called, and when it answers true the dialog closed with 2; the
// dialog frame refreshed unless ChatMuted; the message pump counted
// (MessagePumpCount) and every waiting message translated and dispatched
// (removed by Peek_Message) while the dialog stays on the stack;
// Sleep(0). When the dialog has left the stack: with `foreground`
// message 0x4A9 (0, 0) to it; the answer is UI::DialogResult. `unused`
// (the first stack word) is not read. A __fastcall (`dialog` in ECX,
// `service` in EDX). MERGE: the function sits among UI's (0x7757E0,
// 0x775940) and belongs to that class; it is here until then. Named by
// behavior.
int Run_Modal_Dialog(void * dialog, bool (*service)(), int unused, bool foreground, bool show);

// The waiting dialog's procedure (0x792CF0, not in the ledger):
// WM_DESTROY its timer 0x45 killed; WM_PAINT the owner-draw paint, the
// pending fade-out and the window validated; WM_ERASEBKGND 1 (nothing
// erased); WM_DRAWITEM the owner-draw item drawn, 1; WM_COMMAND from
// 0x58D (cancel) EV_ABORT set and the dialog closed with 1, from 0x58E
// the browser dialog for "NetStatus"; WM_TIMER 0x45 the dialog shown
// (SW_SHOW) and the timer killed; message 0x497 (sent once it is set up)
// message 0x4A9 (0, 1) to it, timer 0x45 set to WaitDialogDelay, the
// dialog marked for owner draw, messages 0x4D5 and 0x4D3 posted to its
// control 0x7A9. Everything else 0.
std::intptr_t OPENYR_CALLBACK Wait_Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) How long the waiting dialog stays hidden before it shows (the word
// at 0x84A248, 7,000 ms). Named by behavior.
extern int WaitDialogDelay; // 0x84A248

// (?) `text` given to the waiting dialog's control 0x5B2 (message 0x4B2,
// the text as lParam) when the dialog (0xC4) is up. A __fastcall (`text`
// in ECX). Named by behavior.
void Set_Wait_Text(WideChar const * text);

// (?) An awaited answer came: with the waiting dialog (0xC4) up, `bit`
// cleared from AwaitedAnswers and the dialog closed (0) when none is left;
// then the focus to control 0x540 of the top dialog when it has one. A
// __fastcall (`bit` in ECX). Named by behavior.
void Answer_Arrived(unsigned bit);

// (?) The embedded web browser dialog opened on the page `topic` names
// ("NetStatus" from the waiting dialog; wave 23w). A null or empty topic
// is only logged. Otherwise the dialog 0x131 begun (WebBrowser::
// Dialog_Proc; nothing more when it cannot be made), its DWL_USER value
// pointed at a quit flag, its drawing skipped (SetWindowSkipDraw) and the
// focus given to it; a WebBrowser object made for it, and when the
// browser component can be created (CoCreateInstance, which the host's
// COM shim refuses unless a class is registered) the object made its
// event sink, the component started over the 800 x 600 centre of the
// dialog's client area and given option 1. The object is
// WebBrowser::Instance while the page `topic` is shown (Show_Topic):
// when that succeeds, the dialog waits (UI::Updated each round) until
// the quit flag is set or Updated answers true. Then the object
// released, Instance cleared and the dialog ended. A __fastcall (`topic`
// in ECX). Named by behavior.
void Open_Browser_Dialog(char const * topic);

// (?) Open_Browser_Dialog of "Battleclans" (0x77D8C0, and its byte for
// byte copy 0x77D8D0) and of "Ladder" (0x77D8E0): `mov ecx, topic; jmp`.
// No caller in the executable reaches them (the procedures call
// Open_Browser_Dialog themselves). Wave 26 (w26b13); named by behavior.
void Open_Battleclans_Page();
void Open_Ladder_Page();

// (?) The same of "News" (0x77D8F0) and of "Manage" (0x77D900), no
// caller either. Wave 26 (w26b14); named by behavior.
void Open_News_Page();
void Open_Manage_Page();

} // namespace WOL
