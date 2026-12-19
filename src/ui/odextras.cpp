#include "platform/systemcall.h"
#include "ui/odextras.h"

#include "platform/dialogcontrol.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/windowtree.h"
#include "runtime/structures.h"
#include "session/sessionclass.h"
#include "ui/ownerdraw.h"

// gamemd 0x602D70 OwnerDraw::IsNoneControl(HWND, HWND) (?)
bool OwnerDraw::IsNoneControl(void * dialog, void * control)
{
	Dialogs.Find(dialog); // the lookup of 0xAC1B00 inline, its answer not read
	Platform::Get_Dialog_Control_Id(control); // GetDlgCtrlID 0x7E13B4, not read
	return false;
}

// gamemd 0x602FE0 OwnerDraw::GetFixedTwelve(HWND, HWND) (?)
int OwnerDraw::GetFixedTwelve(void * dialog, void * control)
{
	Dialogs.Find(dialog);
	Platform::Get_Dialog_Control_Id(control);
	return 0xC;
}

// gamemd 0x603810 OwnerDraw::GetPictureShape(HWND, HWND) (?)
SHPStruct * OwnerDraw::GetPictureShape(void * dialog, void * control)
{
	Dialogs.Find(dialog);
	Platform::Get_Dialog_Control_Id(control);
	return nullptr;
}

// gamemd 0x603DF0 OwnerDraw::Query4E7(HWND) (?)
bool OwnerDraw::Query4E7(void * window)
{
	return Platform::Send_Message(window, 0x4E7, 0, 0) != 0; // 0x7E14A4
}

// gamemd 0x603E10 OwnerDraw::Send4E8(HWND, unsigned, int) (?)
std::intptr_t OwnerDraw::Send4E8(void * window, unsigned low, int high)
{
	unsigned const word = (static_cast<unsigned>(high) & 0xFFFF) << 16 | (low & 0xFFFF);
	return Platform::Send_Message(window, 0x4E8, 0, static_cast<std::intptr_t>(static_cast<int>(word))); // 0x7E14A4
}

// gamemd 0x603EA0 OwnerDraw::GetTooltipVariant(HWND) (?)
int OwnerDraw::GetTooltipVariant(void * window)
{
	OwnerDrawDialogElement const * const element = Dialogs.Find(window); // inline
	return element != nullptr ? element->TooltipVariant() : -1; // +0xC0
}

// gamemd 0x6071C0 OwnerDraw::Skip_Animated_Control_Draws(void *) (?)
void OwnerDraw::Skip_Animated_Control_Draws(void * dialog)
{
	Platform::Enum_Child_Windows(dialog, &SkipAnimatedControlDrawProc, 1); // 0x7E14E4; 0x606800
}

// gamemd 0x6071D0 OwnerDraw::Resume_Animated_Control_Draws(void *) (?)
void OwnerDraw::Resume_Animated_Control_Draws(void * dialog)
{
	Platform::Enum_Child_Windows(dialog, &SkipAnimatedControlDrawProc, 0); // 0x7E14E4; 0x606800
}

// gamemd 0x60A230 OwnerDraw::Count_Layout_Buttons_A(HWND) (?)
int OwnerDraw::Count_Layout_Buttons_A(void * dialog)
{
	LayoutButtonCountA = 0; // 0xAC1CAC
	Platform::Enum_Child_Windows(dialog, &CountLayoutButtonA, 0); // 0x7E14E4; 0x60A180
	return LayoutButtonCountA;
}

// gamemd 0x60A300 OwnerDraw::Has_Layout_Button_B(HWND) (?)
bool OwnerDraw::Has_Layout_Button_B(void * dialog)
{
	LayoutButtonCountB = 0; // 0xAC4894
	Platform::Enum_Child_Windows(dialog, &CountLayoutButtonB, 0); // 0x7E14E4; 0x60A250
	return LayoutButtonCountB >= 1;
}

// gamemd 0x60A5A0 OwnerDraw::Classify_Layout_Bands(HWND) (?)
void OwnerDraw::Classify_Layout_Bands(void * dialog)
{
	Platform::Enum_Child_Windows(dialog, &ClassifyLayoutBand, 0); // 0x7E14E4; 0x60A330
}

// gamemd 0x60AA50 OwnerDraw::Reset_Control_Draw_Modes(HWND) (?)
void OwnerDraw::Reset_Control_Draw_Modes(void * dialog)
{
	Platform::Enum_Child_Windows(dialog, &ResetControlDrawModeAndTimerProc, 0); // 0x7E14E4; 0x60A5B0
}

// gamemd 0x60AF40 OwnerDraw::Init_Compact_Dialog_Controls(HWND) (?)
void OwnerDraw::Init_Compact_Dialog_Controls(void * dialog)
{
	Platform::Enum_Child_Windows(dialog, &InitCompactDialogControlsProc, 0); // 0x7E14E4; 0x60AAB0
}

// gamemd 0x622440 OwnerDraw::RepaintChildProc(HWND, LPARAM) (?)
int OPENYR_CALLBACK OwnerDraw::RepaintChildProc(void * window, std::intptr_t rect)
{
	Platform::Invalidate_Rect(window, reinterpret_cast<void const *>(rect), 0); // 0x7E149C
	Platform::Update_Window(window); // 0x7E146C
	return 1;
}

// gamemd 0x6084A0 OwnerDraw::UnmarkDialog(HWND) (?)
void OwnerDraw::UnmarkDialog(void * window)
{
	OwnerDrawDialogElement * const element = Dialogs.Find(window); // inline
	if (element != nullptr) {
		element->SetUnknown0D4(false); // +0xD4
	}
}

// gamemd 0x60C4E0 OwnerDraw::GetStaticShapeDrawer(HWND) (?)
ConvertClass * OwnerDraw::GetStaticShapeDrawer(void * window)
{
	OwnerDrawDialogElement const * const element = Dialogs.Find(window);
	return element != nullptr ? element->StaticShapeDrawer : nullptr; // +0x74
}

// gamemd 0x60C8D0 OwnerDraw::IsButtonAnimationEnabled(HWND) (?)
bool OwnerDraw::IsButtonAnimationEnabled(void * window)
{
	OwnerDrawDialogElement const * const element = Dialogs.Find(window);
	return element != nullptr && element->HasButtonAnimation(); // +0xD6
}

// gamemd 0x60C9D0 OwnerDraw::EnableButtonAnimation(HWND) (?)
void OwnerDraw::EnableButtonAnimation(void * window)
{
	OwnerDrawDialogElement * const element = Dialogs.Find(window);
	if (element != nullptr) {
		element->SetHasButtonAnimation(true); // +0xD6
	}
}

// gamemd 0x60CA30 OwnerDraw::DisableButtonAnimation(HWND) (?)
void OwnerDraw::DisableButtonAnimation(void * window)
{
	OwnerDrawDialogElement * const element = Dialogs.Find(window);
	if (element != nullptr) {
		element->SetHasButtonAnimation(false); // +0xD6
	}
}

// gamemd 0x60CA90 OwnerDraw::IsTopPanelAnimationEnabled(HWND) (?)
bool OwnerDraw::IsTopPanelAnimationEnabled(void * window)
{
	OwnerDrawDialogElement const * const element = Dialogs.Find(window);
	return element != nullptr && element->HasTopPanelAnimation(); // +0xD5
}

// gamemd 0x60CC60 OwnerDraw::IsMainScreenAnimationEnabled(HWND) (?)
bool OwnerDraw::IsMainScreenAnimationEnabled(void * window)
{
	OwnerDrawDialogElement const * const element = Dialogs.Find(window);
	return element != nullptr && element->HasMainScreenAnimation(); // +0xD7
}

// gamemd 0x60CD50 OwnerDraw::GetFlagD8(HWND) (?)
bool OwnerDraw::GetFlagD8(void * window)
{
	OwnerDrawDialogElement const * const element = Dialogs.Find(window);
	return element != nullptr && element->FlagD8(); // +0xD8
}

// gamemd 0x60CE40 OwnerDraw::GetDialogBackground(HWND) (?)
SHPStruct * OwnerDraw::GetDialogBackground(void * window)
{
	OwnerDrawDialogElement const * const element = Dialogs.Find(window);
	return element != nullptr ? element->DialogBackground : nullptr; // +0xE0
}

// gamemd 0x60CEA0 OwnerDraw::GetDialogBackgroundEx(HWND) (?)
SHPStruct * OwnerDraw::GetDialogBackgroundEx(void * window)
{
	OwnerDrawDialogElement const * const element = Dialogs.Find(window);
	return element != nullptr ? element->DialogBackgroundEx : nullptr; // +0xE4
}

namespace {

// An owner-drawn button of control type 0 that `predicate` picks out on
// `dialog` (each caller asks for the entry inline).
bool OwnerDrawnTypeZero(void * dialog, void * control, bool (*predicate)(void *, void *))
{
	if ((Platform::Get_Window_Long(control, -16) & 0xB) != 0xB) { // GetWindowLongA 0x7E1474, GWL_STYLE
		return false;
	}
	OwnerDrawDialogElement const * const element = OwnerDraw::Dialogs.Find(control); // inline
	return element != nullptr && element->ControlType == 0 && predicate(dialog, control); // +0x68
}

} // namespace

// gamemd 0x6096A0 OwnerDraw::IsBandButtonA(HWND, HWND) (?)
bool OwnerDraw::IsBandButtonA(void * dialog, void * control)
{
	return OwnerDrawnTypeZero(dialog, control, &IsLayoutButtonA); // 0x608CD0
}

// gamemd 0x609AA0 OwnerDraw::IsBandButtonB(HWND, HWND) (?)
bool OwnerDraw::IsBandButtonB(void * dialog, void * control)
{
	return OwnerDrawnTypeZero(dialog, control, &IsLayoutButtonB); // 0x609730
}

// gamemd 0x609B30 OwnerDraw::IsListedDialogControl695(HWND, HWND) (?)
bool OwnerDraw::IsListedDialogControl695(void * dialog, void * control)
{
	OwnerDrawDialogElement const * const element = Dialogs.Find(dialog); // inline
	int const dialogId = element != nullptr ? element->DialogID : 0; // +0x6C
	int const controlId = Platform::Get_Dialog_Control_Id(control); // GetDlgCtrlID 0x7E13B4
	return IsListedDialogID(dialogId) && controlId == 0x695; // 0x601360
}

// gamemd 0x609BC0 OwnerDraw::IsBandOneButton(HWND, HWND) (?)
bool OwnerDraw::IsBandOneButton(void * dialog, void * control)
{
	if (SessionClass::Instance.IsInGameFrameActive()) { // 0xA8B238; 0x69BBE0
		return false;
	}
	return OwnerDrawnTypeZero(dialog, control, &IsLayoutButtonA) || OwnerDrawnTypeZero(dialog, control, &IsLayoutButtonB);
}

// gamemd 0x609CF0 OwnerDraw::IsBandTwoButton(HWND, HWND) (?)
bool OwnerDraw::IsBandTwoButton(void * dialog, void * control)
{
	if (!SessionClass::Instance.IsInGameFrameActive()) { // 0xA8B238; 0x69BBE0
		return false;
	}
	return OwnerDrawnTypeZero(dialog, control, &IsLayoutButtonA) || OwnerDrawnTypeZero(dialog, control, &IsLayoutButtonB);
}

// gamemd 0x60A100 OwnerDraw::IsDialogE2Control71D(HWND, HWND) (?)
bool OwnerDraw::IsDialogE2Control71D(void * dialog, void * control)
{
	OwnerDrawDialogElement const * const element = Dialogs.Find(dialog); // inline
	int const dialogId = element != nullptr ? element->DialogID : 0; // +0x6C
	int const controlId = Platform::Get_Dialog_Control_Id(control); // GetDlgCtrlID 0x7E13B4, asked either way
	return dialogId == 0xE2 && controlId == 0x71D;
}

// gamemd 0x60B740 OwnerDraw::Keep_Control_Place(HWND) (?)
void OwnerDraw::Keep_Control_Place(void * control)
{
	void * const parent = Platform::Get_Parent(control); // GetParent 0x7E14EC
	LTRBStruct outer{}; // stack garbage in the executable when not filled
	LTRBStruct inner{};
	Platform::Get_Window_Rect(parent, &outer); // GetWindowRect 0x7E13BC
	Platform::Get_Window_Rect(control, &inner);
	Platform::Move_Window(control, inner.Left - outer.Left, inner.Top - outer.Top, inner.Right - inner.Left,
		inner.Bottom - inner.Top, 0); // MoveWindow 0x7E1398
}
