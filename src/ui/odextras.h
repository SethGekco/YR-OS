#pragma once

#include "platform/systemcall.h"
#include <cstdint>

class ConvertClass;
struct SHPStruct;

// OwnerDraw free functions converted outside ui/ownerdraw* (wave 25b, the
// upper range's part A): the namespace reopened. None of these has a
// caller in the executable; each looks a window up in OwnerDraw::Dialogs
// or sends it a message as its neighbours do.
namespace OwnerDraw {

// (?) 0x602D70 (__fastcall: `dialog` in ECX, `control` in EDX): the
// dialog looked up in Dialogs and the control's id asked, neither answer
// used; false (the low byte cleared, the id's upper bytes left in EAX).
// A predicate whose every case was compiled out, between IsPictureControl
// and GetFrameDelay. Named by behavior.
bool IsNoneControl(void * dialog, void * control);

// (?) 0x602FE0 (__fastcall): the same lookup and id, neither used; 12.
// Named by behavior.
int GetFixedTwelve(void * dialog, void * control);

// (?) 0x603810 (__fastcall): the same lookup and id, neither used; null.
// The picture setup of the static draw mode holds it in line for a
// picture control's ControlImage. Named by behavior.
SHPStruct * GetPictureShape(void * dialog, void * control);

// (?) 0x603DF0 (__fastcall, `window` in ECX): whether the control answers
// the owner-draw message 0x4E7 (wParam and lParam 0) with something other
// than 0. Named by behavior.
bool Query4E7(void * window);

// (?) 0x603E10 (__fastcall: `window` in ECX, `low` in EDX, `high` on the
// stack): the owner-draw message 0x4E8 sent with wParam 0 and lParam the
// two low words, `high` above `low`. SendMessageA's answer is what EAX
// holds at the end (taken as the answer here). Named by behavior.
std::intptr_t Send4E8(void * window, unsigned low, int high);

// (?) 0x603EA0 (__fastcall, `window` in ECX): `window`'s TooltipVariant
// in Dialogs (+0xC0), -1 when it has no entry; SetTooltipVariant's
// reader. Named by behavior.
int GetTooltipVariant(void * window);

// (?) The two 15-byte functions in the gap 0x6071C0 .. 0x6071E0 after
// SkipAnimatedControlDrawProc (0x606800), not in the ledger's index:
// converted without a marker. Each runs EnumChildWindows on `dialog` with
// SkipAnimatedControlDrawProc, 1 (0x6071C0: the animating controls skip
// drawing) or 0 (0x6071D0: they draw again); the answer is not read.
// __fastcall (`dialog` in ECX). No call reaches either: PlayOpenAnimation
// and its neighbours hold both in line. Named by behavior.
void Skip_Animated_Control_Draws(void * dialog);
void Resume_Animated_Control_Draws(void * dialog);

// (?) The EnumChildWindows runs of the layout code (__fastcall, `dialog`
// in ECX; 0x7E14E4 with the parameter 0), no call reaching any of them:
// ScaleControls, PlayOpenAnimation and their neighbours hold each in line.
// 0x60A230 clears LayoutButtonCountA (0xAC1CAC), lets CountLayoutButtonA
// (0x60A180) count the dialog's buttons of group A and answers the count.
// 0x60A300 does the same for group B with CountLayoutButtonB (0x60A250,
// LayoutButtonCountB 0xAC4894) and answers whether one was counted (the
// count at least 1). Named by behavior.
int Count_Layout_Buttons_A(void * dialog);
bool Has_Layout_Button_B(void * dialog);

// (?) 0x60A5A0, 0x60AA50 and 0x60AF40 (__fastcall, `dialog` in ECX): each
// child of `dialog` handed to ClassifyLayoutBand (0x60A330),
// ResetControlDrawModeAndTimerProc (0x60A5B0) or
// InitCompactDialogControlsProc (0x60AAB0) with the parameter 0.
// EnumChildWindows' answer is what EAX holds at the end, not read here.
// Named by behavior.
void Classify_Layout_Bands(void * dialog);
void Reset_Control_Draw_Modes(void * dialog);
void Init_Compact_Dialog_Controls(void * dialog);

// (?) 0x622440, an EnumChildWindows callback (__stdcall, ret 8) no code
// names: `window` invalidated over the rectangle `rect` points to (the
// parameter; the whole client area for 0), the background not erased
// (InvalidateRect 0x7E149C), then painted at once (UpdateWindow
// 0x7E146C). Always 1 (go on). Named by behavior.
int OPENYR_CALLBACK RepaintChildProc(void * window, std::intptr_t rect);

// (?) Getters and setters of a dialog's entry in Dialogs (__fastcall,
// `window` in ECX; the lookup of 0xAC1B00 inline), none of them called:
// the callers hold each in line. A window not in Dialogs: nothing set,
// false or 0 answered (a getter's byte answer leaves the entry's address
// in the upper bytes of EAX). Named by behavior.
// 0x6084A0: Unknown0D4 (+0xD4) cleared, what MarkDialog sets.
void UnmarkDialog(void * window);
// 0x60C4E0: StaticShapeDrawer (+0x74).
ConvertClass * GetStaticShapeDrawer(void * window);
// 0x60C8D0, 0x60C9D0, 0x60CA30: HasButtonAnimation (+0xD6) read, set,
// cleared.
bool IsButtonAnimationEnabled(void * window);
void EnableButtonAnimation(void * window);
void DisableButtonAnimation(void * window);
// 0x60CA90: HasTopPanelAnimation (+0xD5) read.
bool IsTopPanelAnimationEnabled(void * window);
// 0x60CC60: HasMainScreenAnimation (+0xD7) read.
bool IsMainScreenAnimationEnabled(void * window);
// 0x60CD50: FlagD8 (+0xD8) read.
bool GetFlagD8(void * window);
// 0x60CE40, 0x60CEA0: DialogBackground (+0xE0) and DialogBackgroundEx
// (+0xE4), the shapes LoadNotInGameResources stores.
SHPStruct * GetDialogBackground(void * window);
SHPStruct * GetDialogBackgroundEx(void * window);

// (?) The tests UpdateControlPositionProc (0x60C0C0) holds in line, each a
// __fastcall (`dialog` in ECX, its child `control` in EDX), none called.
// 0x6096A0 and 0x609AA0: `control` is an owner-drawn button (GWL_STYLE's
// low bits BS_OWNERDRAW, 0xB), its entry in Dialogs of control type 0
// (+0x68) and IsLayoutButtonA (0x608CD0) or IsLayoutButtonB (0x609730)
// picks it out on `dialog`. 0x609BC0: one of those two while the in-game
// frame is down (SessionClass::IsInGameFrameActive, 0x69BBE0), the layout
// band 1 buttons; 0x609CF0 the same while it is up (band 2). 0x609B30:
// control 0x695 of a dialog IsListedDialogID (0x601360) names, the
// dialog's DialogID (+0x6C) 0 when it is not in Dialogs. 0x60A100:
// control 0x71D of dialog 0xE2. Named by behavior.
bool IsBandButtonA(void * dialog, void * control);
bool IsBandButtonB(void * dialog, void * control);
bool IsBandOneButton(void * dialog, void * control);
bool IsBandTwoButton(void * dialog, void * control);
bool IsListedDialogControl695(void * dialog, void * control);
bool IsDialogE2Control71D(void * dialog, void * control);

// (?) 0x60B740 (__fastcall, `control` in ECX): UpdateControlPositionProc's
// last case held apart: `control` moved to where its window rectangle is,
// measured from its parent's window rectangle (GetParent 0x7E14EC,
// GetWindowRect 0x7E13BC twice, MoveWindow 0x7E1398 without a repaint).
// A rectangle GetWindowRect does not fill is stack garbage in the
// executable, zeros here. Named by behavior.
void Keep_Control_Place(void * control);

} // namespace OwnerDraw
