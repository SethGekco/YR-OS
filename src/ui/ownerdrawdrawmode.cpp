// How the owner-drawn static controls draw (wave 17a, shell pass): the
// pickers that look at a control's dialog and id, the EnumChildWindows
// callbacks that set each control up from them or have it skip drawing,
// and the fade-out of a dialog that waits on its animation.
#include "platform/systemcall.h"
#include "ui/ownerdraw.h"

#include "audio/vocclass.h"
#include "file/filesystem.h"
#include "game/game.h"
#include "game/mainloop.h"
#include "graphics/shpstruct.h"
#include "library/alpha3.h"
#include "library/gamma2campaign.h"
#include "library/library.h"
#include "platform/dialogcontrol.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/windowtree.h"
#include "platform/wintimer.h"
#include "rules/rulesclass.h"
#include "session/sessionclass.h"
#include "ui/dialogcontrolclass.h"
#include "ui/dialogshims.h"
#include "ui/inputmanagerclass.h"

#include <cstring>

int OwnerDrawDialogElement::IntAt(int offset) const
{
	int value;
	std::memcpy(&value, &Unknown_094[offset - 0x94], sizeof(value));
	return value;
}

void OwnerDrawDialogElement::SetIntAt(int offset, int value)
{
	std::memcpy(&Unknown_094[offset - 0x94], &value, sizeof(value));
}

namespace {

template<int N>
bool IsOneOf(int value, int const (&set)[N])
{
	for (int entry : set) {
		if (value == entry) {
			return true;
		}
	}
	return false;
}

// The DialogID of `dialog` in Dialogs, 0 when it is not there (the bucket
// walk is inline in the executable).
int DialogIdOf(void * dialog)
{
	OwnerDrawDialogElement const * const element = OwnerDraw::Dialogs.Find(dialog);
	return element != nullptr ? element->DialogID : 0; // +0x6C
}

// The dialogs whose 0x694 is typewriter text (with IsListedDialogID2's;
// the list NudgeControl moves 0x694 on as well).
int const TypewriterDialogs[] = {
	0x10C, 0x94, 0xA3, 0x73, 0xD8, 0xBBB, 0xF5, 0x105, 0xE2, 0xD5, 0x2B5, 0xB7, 0x2B4, 0xBC7, 0x101, 0x129,
	0xBC6, 0xD7, 0x108, 0xBC, 0xBD, 0xBB, 0xB5, 0xBBA, 0xFF, 0x6B, 0x100, 0x102, 0xB8, 0xD6, 0x103,
};
int const TwoTextDialogs[] = {0xBC, 0xBD, 0x102, 0xC2, 0xC9, 0xBC6};
// The typewriter controls of the main screens (0x103, 0xBC7).
int const MainScreenTexts[] = {
	0x6F3, 0x6F4, 0x69F, 0x6F6, 0x6EF, 0x6F1, 0x6F0, 0x6F2, 0x733, 0x735, 0x732, 0x3EA, 0x736, 0x737, 0x73C,
	0x73D, 0x73E, 0x73F, 0x740, 0x411, 0x412, 0x419, 0x41A, 0x6A3, 0x6A4, 0x6A5, 0x6A7, 0x6A6, 0x6A8, 0x73A,
	0x739, 0x73B, 0x738,
};
// The typewriter controls of 0x108 and 0xBC6.
int const ScoreTexts[] = {
	0x6D2, 0x3EA, 0x69D, 0x69F, 0x69E, 0x6A0, 0x78B, 0x5C8, 0x411, 0x412, 0x413, 0x414, 0x415, 0x416, 0x417,
	0x418, 0x419, 0x41A, 0x41B, 0x41C, 0x41D, 0x41E, 0x41F, 0x420, 0x6A3, 0x6A4, 0x6A9, 0x6AC, 0x6AF, 0x6B2,
	0x6B5, 0x6B8, 0x6A5, 0x6A7, 0x6AA, 0x6AD, 0x6B0, 0x6B3, 0x6B6, 0x6B9, 0x6A6, 0x6A8, 0x6AB, 0x6AE, 0x6B1,
	0x6B4, 0x6B7, 0x6BA, 0x70A, 0x70B, 0x70C, 0x70D, 0x70E, 0x70F, 0x710, 0x711, 0x733, 0x732, 0x71B, 0x735,
};

// The 0x71C dialogs (see ownerdraw.h).
int const WarningDialogs[] = {
	0x94, 0xD8, 0xF5, 0xE2, 0xD5, 0x101, 0x129, 0xD7, 0xBB, 0x100, 0xD6, 0x125, 0x122, 0x112, 0xE7, 0x116,
	0x11D, 0x11C, 0xFE, 0x10F, 0x117, 0x114, 0xE6, 0xF3, 0xF4, 0x2BC, 0x10E, 0x108, 0xBC6, 0xBC7,
};

bool IsWarningControl(int dialogID, int id)
{
	return IsOneOf(dialogID, WarningDialogs) && id == 0x71C;
}

// The controls of 0x103 and 0xBC7 that skip drawing while the dialog fades:
// MainScreenTexts and the animated 0x72B (in the executable's order).
int const MainScreenAnimated[] = {
	0x6F3, 0x6F4, 0x72B, 0x6EF, 0x6F1, 0x6F0, 0x6F2, 0x69F, 0x6F6, 0x733, 0x735, 0x732, 0x3EA, 0x736, 0x737,
	0x73C, 0x73D, 0x73E, 0x73F, 0x740, 0x411, 0x412, 0x419, 0x41A, 0x6A3, 0x6A4, 0x6A5, 0x6A7, 0x6A6, 0x6A8,
	0x73A, 0x739, 0x73B, 0x738,
};
// The dialogs whose 0x468 animates.
int const TopPanelDialogs[] = {0xBC, 0xBD, 0x102, 0xC2, 0xC9, 0xBC6, 0x105, 0x6B, 0x113};

// An owner-drawn button (GWL_STYLE & 0xB == 0xB, BS_OWNERDRAW) of control
// type 0 in Dialogs that `predicate` picks out on `parent`.
bool IsAnimatedButton(void * parent, void * control, bool (*predicate)(void *, void *))
{
	if ((Platform::Get_Window_Long(control, -16) & 0xB) != 0xB) { // 0x7E1474
		return false;
	}
	OwnerDrawDialogElement const * const element = OwnerDraw::Dialogs.Find(control); // inline
	return element != nullptr && element->ControlType == 0 && predicate(parent, control); // +0x68
}

} // namespace

// gamemd 0x6023F0 OwnerDraw::GetTextRevealSound(HWND, HWND) (?)
int OwnerDraw::GetTextRevealSound(void * dialog, void * control)
{
	int const dialogID = DialogIdOf(dialog); // inline: 0xAC1B00, its hash 0xAC1B18
	int const id = Platform::Get_Dialog_Control_Id(control); // GetDlgCtrlID 0x7E13B4
	if ((dialogID == 0x103 || dialogID == 0xBC7) && id == 0x6F4) {
		return RulesClass::Instance->MessageCharTyped; // 0x8871E0, +0x6C4
	}
	return -1;
}

// gamemd 0x602490 OwnerDraw::IsTypewriterControl(HWND, HWND) (?)
bool OwnerDraw::IsTypewriterControl(void * dialog, void * control)
{
	int const dialogID = DialogIdOf(dialog); // inline
	int const id = Platform::Get_Dialog_Control_Id(control); // 0x7E13B4
	if ((IsOneOf(dialogID, TypewriterDialogs) || IsListedDialogID2(dialogID)) && id == 0x694) {
		return true;
	}
	if (IsOneOf(dialogID, TwoTextDialogs) && (id == 0x6EC || id == 0x5A8)) {
		return true;
	}
	if ((dialogID == 0x103 || dialogID == 0xBC7) && IsOneOf(id, MainScreenTexts)) {
		return true;
	}
	if ((dialogID == 0x108 || dialogID == 0xBC6) && IsOneOf(id, ScoreTexts)) {
		return true;
	}
	return IsListedDialogID(dialogID) && id == 0x695 && !SessionClass::Instance.IsInGameFrameActive(); // 0x601360; 0x69BBE0
}

// gamemd 0x602B90 OwnerDraw::IsPictureControl(HWND, HWND) (?)
bool OwnerDraw::IsPictureControl(void * dialog, void * control)
{
	int const dialogID = DialogIdOf(dialog); // inline
	int const id = Platform::Get_Dialog_Control_Id(control);
	if ((dialogID == 0xBC || dialogID == 0xBD || dialogID == 0xC2 || dialogID == 0xC9 || dialogID == 0xBC6)
		&& id >= 0x6D2 && id <= 0x6D9) {
		return true;
	}
	if ((dialogID == 0x102 || dialogID == 0xBC || dialogID == 0xBD || dialogID == 0xC2 || dialogID == 0xC9)
		&& id >= 0x6DA && id <= 0x6E1) {
		return true;
	}
	if ((dialogID == 0xC2 || dialogID == 0xC9) && id >= 0x754 && id <= 0x75B) {
		return true;
	}
	return dialogID == 0xBC6 && (id == 0x77F || id == 0x6DB);
}

// gamemd 0x602DD0 OwnerDraw::IsAnimatedControl(HWND, HWND) (?)
bool OwnerDraw::IsAnimatedControl(void * dialog, void * control)
{
	int const dialogID = DialogIdOf(dialog); // inline
	int const id = Platform::Get_Dialog_Control_Id(control); // 0x7E13B4
	if (IsWarningControl(dialogID, id)) {
		return true;
	}
	if (dialogID == 0x94) {
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 (0.2): the fourth campaign button too.
			if (Library::Gamma2::Campaign_Button_Slot(id) >= 0) {
				return true;
			}
		}
		return id == 0x6EA || id == 0x6EC || id == 0x6EB;
	}
	if (dialogID == 0x103 || dialogID == 0xBC7) {
		return id == 0x72B;
	}
	return dialogID == 0xC4 && id == 0x7A9;
}

// gamemd 0x603040 OwnerDraw::GetExtraWidth(HWND, HWND) (?)
int OwnerDraw::GetExtraWidth(void * dialog, void * control)
{
	int const dialogID = DialogIdOf(dialog); // inline
	int const id = Platform::Get_Dialog_Control_Id(control); // 0x7E13B4
	if (IsWarningControl(dialogID, id)) {
		return 0x25;
	}
	if (IsOneOf(dialogID, TwoTextDialogs) && (id == 0x6EC || id == 0x5A8)) {
		return 0xE;
	}
	return 0;
}

// gamemd 0x603240 OwnerDraw::GetFrameDelay(HWND, HWND) (?)
int OwnerDraw::GetFrameDelay(void * dialog, void * control)
{
	int const dialogID = DialogIdOf(dialog); // inline
	int const id = Platform::Get_Dialog_Control_Id(control);
	return IsWarningControl(dialogID, id) ? 1 : 0;
}

// gamemd 0x6035F0 OwnerDraw::GetAnimationDrawer(HWND, HWND) (?)
ConvertClass * OwnerDraw::GetAnimationDrawer(void * dialog, void * control)
{
	int const dialogID = DialogIdOf(dialog); // inline
	int const id = Platform::Get_Dialog_Control_Id(control);
	ConvertClass * drawer = GetShellConvert(); // 0x72E280
	if (IsWarningControl(dialogID, id)) {
		drawer = GetShell2Convert(); // 0x72E2A0
	}
	if (dialogID == 0x94) {
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 CampaignX.Palette= (0.2).
			if (ConvertClass * const own = Library::Gamma2::Campaign_Button_Drawer(dialogID, id)) {
				return own;
			}
		}
		if (id == 0x6EA) {
			return GetFSAConvert(); // 0x72DAC0
		}
		if (id == 0x6EC) {
			return GetFSSConvert(); // 0x72DAD0
		}
		if constexpr (Library::Points) {
			// LIBRARY Alpha3 (1.06): the third button's THIRDBUTTON.PAL.
			if (ConvertClass * const third = Library::Alpha3::Third_Button_Drawer(dialogID, id)) {
				return third;
			}
		}
	} else if (dialogID == 0x103 || dialogID == 0xBC7) {
		if (id == 0x72B) {
			return GetScreenAnimConvert(); // 0x72D450
		}
	} else if (dialogID == 0xC4 && id == 0x7A9) {
		return GetWaitCycloConvert(); // 0x72CC80
	}
	return drawer;
}

// gamemd 0x603870 OwnerDraw::GetAnimationShape(HWND, HWND, bool *) (?)
SHPStruct * OwnerDraw::GetAnimationShape(void * dialog, void * control, bool * allocated)
{
	int const dialogID = DialogIdOf(dialog); // inline
	int const id = Platform::Get_Dialog_Control_Id(control);
	if (IsWarningControl(dialogID, id)) {
		return static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx(WarningAnimShapeName, *allocated)); // 0x4A38D0; 0x833674
	}
	if (dialogID == 0x94) {
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 CampaignX.Image= (0.2).
			if (SHPStruct * const own = Library::Gamma2::Campaign_Button_Shape(dialogID, id)) {
				return own;
			}
		}
		if (id == 0x6EA) {
			return FSAShape; // 0xB0FB48
		}
		if (id == 0x6EC) {
			return FSSShape; // 0xB0FB10
		}
		if constexpr (Library::Points) {
			// LIBRARY Alpha3 (1.06): the third button's THIRDBUTTON.SHP.
			if (SHPStruct * const third = Library::Alpha3::Third_Button_Shape(dialogID, id)) {
				return third;
			}
		}
	} else if (dialogID == 0x103 || dialogID == 0xBC7) {
		if (id == 0x72B) {
			return ScreenAnimShape; // 0xB0FB30
		}
	} else if (dialogID == 0xC4 && id == 0x7A9) {
		return WaitCycloShape; // 0xB0FAD0
	}
	return nullptr;
}

// gamemd 0x60A5B0 OwnerDraw::ResetControlDrawModeAndTimerProc(HWND, LPARAM)
int OPENYR_CALLBACK OwnerDraw::ResetControlDrawModeAndTimerProc(void * control, std::intptr_t)
{
	void * const parent = Platform::Get_Parent(control); // 0x7E14EC
	OwnerDrawDialogElement * const element = Dialogs.Find(control); // inline with 0x625070
	if (element == nullptr) {
		return 1;
	}
	if (IsTypewriterControl(parent, control)) {
		element->StaticDrawMode = 1;                                         // +0x70
		element->SetStaticAnimationRunning(false);                           // +0xA8
		element->StaticTextRevealCount = 1;                                  // +0x80
		element->StaticTextRevealDelay = GetTextRevealDelay(parent, control); // +0x84
		element->StaticTextRevealStep = GetTextRevealStep(parent, control);   // +0x88
		element->StaticColorAdjust = GetColorAdjust(parent, control);         // +0x8C
		OwnerDrawDialogElement * dialogElement = nullptr;
		Dialogs.FindValue(parent, &dialogElement); // 0x624760
		int const dialogID = dialogElement != nullptr ? dialogElement->DialogID : 0;
		int const id = Platform::Get_Dialog_Control_Id(control);
		// The main screens' 0x6F4 types with the typewriter sound.
		element->StaticSoundIndex = (dialogID == 0x103 || dialogID == 0xBC7) && id == 0x6F4
			? RulesClass::Instance->MessageCharTyped // 0x8871E0, +0x6C4
			: -1; // +0x90
		return 1;
	}
	bool animated = false;
	bool restart = false;
	if (IsPictureControl(parent, control)) {
		element->StaticDrawMode = 2;
		if (element->ControlImage == nullptr) { // +0x14
			// The executable looks the parent up (inline) and asks the
			// control's id here; neither answer is read (the store of the
			// inlined 0x603810, which answers null).
			Dialogs.Find(parent);
			Platform::Get_Dialog_Control_Id(control);
			element->ControlImage = nullptr;
		}
		restart = true;
	} else {
		// The parent looked up (inline, with a direct call of the hash
		// function) and the control's id asked; neither answer is read.
		Dialogs.Find(parent);
		Platform::Get_Dialog_Control_Id(control);
		OwnerDrawDialogElement * dialogElement = nullptr;
		Dialogs.FindValue(parent, &dialogElement); // 0x624760
		int const dialogID = dialogElement != nullptr ? dialogElement->DialogID : 0;
		int const id = Platform::Get_Dialog_Control_Id(control);
		animated = IsWarningControl(dialogID, id)
			|| (dialogID == 0x94 && (id == 0x6EA || id == 0x6EC || id == 0x6EB))
			|| ((dialogID == 0x103 || dialogID == 0xBC7) && id == 0x72B)
			|| (dialogID == 0xC4 && id == 0x7A9);
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 (0.2): the fourth campaign button too.
			if (dialogID == 0x94 && Library::Gamma2::Campaign_Button_Slot(id) >= 0) {
				animated = true;
			}
		}
		if (animated) {
			element->StaticDrawMode = 4;
			if (element->StaticShape == nullptr) { // +0x78
				bool allocated = false;
				ConvertClass * const drawer = GetAnimationDrawer(parent, control);
				element->StaticShape = GetAnimationShape(parent, control, &allocated);
				element->StaticShapeDrawer = drawer;           // +0x74
				element->StaticShapeFlags = allocated ? 1 : 0; // +0x7C, one byte
			}
			restart = true;
		}
	}
	if (restart) {
		element->SetStaticCurrentFrame(0);                                                      // +0x98
		element->SetStaticLastFrameTick(static_cast<int>(Platform::Get_Tick_Count()));          // +0x9C; 0x7E1138
		element->SetStaticFrameDelayMs(GetFrameDelay(parent, control));                          // +0xA0
	}
	// Quirk: a control that is neither (no restart) still gets a timer when
	// the delay it kept from before is positive.
	int const delay = element->StaticFrameDelayMs();
	if (delay > 0) {
		Platform::Timer_Set(control, 0, static_cast<unsigned>(delay)); // SetTimer 0x7E1494, no callback
		if (animated) {
			element->SetStaticAnimationRunning(true);
		}
	} else if (animated && element->StaticShape != nullptr) {
		element->SetStaticFrameCount(element->StaticShape->Frames); // +0x94; SHPStruct +0x06 (movswl)
		element->SetStaticAnimationRunning(false);
	}
	return 1;
}

// gamemd 0x60AA60 OwnerDraw::SendTransitionCompleteToCustomTextChildProc(HWND, LPARAM)
int OPENYR_CALLBACK OwnerDraw::SendTransitionCompleteToCustomTextChildProc(void * control, std::intptr_t)
{
	if (IsTypewriterControl(Platform::Get_Parent(control), control)) {
		Platform::Send_Message(control, 0x4EE, 0, 0); // 0x7E14A4
	}
	return 1;
}

// gamemd 0x60AAA0 OwnerDraw::SendTransitionComplete(HWND) (?)
void OwnerDraw::SendTransitionComplete(void * dialog)
{
	Platform::Enum_Child_Windows(dialog, &SendTransitionCompleteToCustomTextChildProc, 0); // 0x7E14E4
}

namespace {

// The compact dialogs (laid out in band 2, their text inputs see-through).
int const CompactDialogs[] = {
	0x10D, 0xD9, 0xF0, 0xCE, 0x120, 0x121, 0x115, 0xD3, 0xCF, 0x11F, 0xC3, 0x11B, 0xE1, 0x11E, 0xC4, 0x130,
	0xD0, 0xFC, 0x126,
};

} // namespace

// gamemd 0x60AAB0 OwnerDraw::InitCompactDialogControlsProc(HWND, LPARAM)
int OPENYR_CALLBACK OwnerDraw::InitCompactDialogControlsProc(void * control, std::intptr_t)
{
	void * const parent = Platform::Get_Parent(control); // 0x7E14EC
	OwnerDrawDialogElement * const element = Dialogs.Find(control); // inline
	if (element == nullptr) {
		return 1;
	}
	int const dialogID = DialogIdOf(parent); // its bucket through 0x625070
	int const id = Platform::Get_Dialog_Control_Id(control); // 0x7E13B4
	int extra = 0;
	if (IsWarningControl(dialogID, id)) {
		extra = 0x25;
	} else if (IsOneOf(dialogID, TwoTextDialogs) && (id == 0x6EC || id == 0x5A8)) {
		extra = 0xE;
	}
	element->SetExtraWidth(extra); // +0xDC

	int alpha = 0;
	OwnerDrawDialogElement * dialog = nullptr;
	Dialogs.FindValue(parent, &dialog); // 0x624760
	if (dialog != nullptr && IsOneOf(dialog->DialogID, CompactDialogs)) { // +0x6C
		dialog->SetLayoutBand(2); // +0xB0
		// IsTextInputControl (0x6242B0) inline: GetClassNameA (0x7E14DC)
		// into a buffer of 0x80, then Edit, NewEdit, ListBox (Dialogs,
		// 0x624760: ControlType 1) and ComboBox (GetWindowLongA 0x7E1474,
		// style & 3 != 3), its buffer what the stack held when GetClassNameA
		// writes nothing (see FIX IsTextInputClassUnset).
		if (IsTextInputControl(control)) {
			alpha = 0xC0;
		}
	}
	element->SetAlpha(alpha); // +0xC8
	return 1;
}

// gamemd 0x603AA0 OwnerDraw::GetCompactAlpha(HWND, HWND) (?)
int OwnerDraw::GetCompactAlpha(void * dialog, void * control)
{
	OwnerDrawDialogElement * const element = Dialogs.Find(dialog); // inline: 0xAC1B00, its hash 0xAC1B18
	if (element == nullptr || !IsOneOf(element->DialogID, CompactDialogs)) { // +0x6C
		return 0;
	}
	element->SetLayoutBand(2); // +0xB0
	// IsTextInputControl (0x6242B0) inline: GetClassNameA (0x7E14DC) into
	// a buffer of 0x80, then Edit, NewEdit, ListBox (the control's
	// ControlType 1, its lookup inline) and ComboBox (GetWindowLongA
	// 0x7E1474, style & 3 != 3); the buffer what the stack held when
	// GetClassNameA writes nothing (see FIX IsTextInputClassUnset).
	return IsTextInputControl(control) ? 0xC0 : 0;
}

// gamemd 0x606800 OwnerDraw::SkipAnimatedControlDrawProc(HWND, LPARAM) (?)
int OPENYR_CALLBACK OwnerDraw::SkipAnimatedControlDrawProc(void * control, std::intptr_t skip)
{
	void * const parent = Platform::Get_Parent(control); // 0x7E14EC
	int const dialogID = DialogIdOf(parent); // its bucket through 0x625070
	int const id = Platform::Get_Dialog_Control_Id(control); // 0x7E13B4
	bool animates = false;
	if ((IsOneOf(dialogID, TypewriterDialogs) || IsListedDialogID2(dialogID)) && id == 0x694) { // 0x602AE0
		animates = true;
	} else if (IsListedDialogID(dialogID) && id == 0x695) { // 0x601360; not asked about the game
		animates = true;
	} else if (IsWarningControl(dialogID, id)) {
		animates = true;
	} else if (IsOneOf(dialogID, TopPanelDialogs) && id == 0x468) {
		animates = true;
	} else if (IsOneOf(dialogID, TwoTextDialogs) && (id == 0x6EC || id == 0x5A8)) {
		animates = true;
	} else if ((dialogID == 0x103 || dialogID == 0xBC7) && IsOneOf(id, MainScreenAnimated)) {
		animates = true;
	} else if ((dialogID == 0x108 || dialogID == 0xBC6) && IsOneOf(id, ScoreTexts)) {
		animates = true;
	} else {
		// The style is read again for the second predicate.
		animates = IsAnimatedButton(parent, control, &IsLayoutButtonA) // 0x608CD0
			|| IsAnimatedButton(parent, control, &IsLayoutButtonB); // 0x609730
	}
	if (animates) {
		OwnerDrawDialogElement * const element = Dialogs.Find(control); // inline
		if (element != nullptr) {
			element->SetSkipDraw(skip != 0); // +0xBC
		}
	}
	return 1;
}

// gamemd 0x608260 OwnerDraw::RunOpenAnimationIfNeeded(HWND)
bool OwnerDraw::RunOpenAnimationIfNeeded(void * dialog)
{
	if (SessionClass::Instance.IsInGameFrameActive()) { // 0x69BBE0
		return false;
	}
	OwnerDrawDialogElement const * const element = Dialogs.Find(dialog); // inline: 0xAC1B00, its hash 0xAC1B18
	if (element == nullptr) {
		return false;
	}
	bool const opens = element->HasOpenAnimation() && element->LayoutBand() == 1; // +0xBD, +0xB0
	bool const visible = Platform::Is_Window_Visible(dialog) != 0; // 0x7E14E0, asked before the test
	if (!opens || !visible) {
		return false;
	}
	VocClass::PlayGlobal(RulesClass::Instance->GUIMoveInSound, 0x2000, 1.0f, nullptr); // +0x1A0; 0x750920
	bool const wasEnabled = Platform::Is_Window_Enabled(dialog) != 0; // 0x7E14E8
	Platform::Enable_Window(dialog, 0); // 0x7E14A0
	Platform::Enum_Child_Windows(dialog, &SkipAnimatedControlDrawProc, 1); // 0x7E14E4
	DrawCampaignMenuTransition(dialog, true); // 0x6071E0
	Platform::Enum_Child_Windows(dialog, &SkipAnimatedControlDrawProc, 0);
	Platform::Enable_Window(dialog, wasEnabled ? 1 : 0);
	Platform::Invalidate_Rect(dialog, nullptr, 0); // 0x7E149C
	return true;
}

// gamemd 0x606740 OwnerDraw::SetWindowSkipDraw(HWND, bool) (?)
void OwnerDraw::SetWindowSkipDraw(void * window, bool skip)
{
	OwnerDrawDialogElement * const element = Dialogs.Find(window); // inline: 0xAC1B00, its hash 0xAC1B18
	if (element != nullptr) {
		element->SetSkipDraw(skip); // +0xBC
	}
}

// gamemd 0x6067A0 OwnerDraw::WindowSkipDraw(HWND) (?)
bool OwnerDraw::WindowSkipDraw(void * window)
{
	OwnerDrawDialogElement const * const element = Dialogs.Find(window); // inline
	return element != nullptr && element->SkipDraw(); // +0xBC
}

// gamemd 0x607FD0 OwnerDraw::RunPendingFadeOut(HWND) (?)
void OwnerDraw::RunPendingFadeOut(void * dialog)
{
	OwnerDrawDialogElement * const element = Dialogs.Find(dialog); // inline
	if (element == nullptr || !element->HasFadeAnimation()) { // +0xBE
		return;
	}
	void * const control = Platform::Get_Dialog_Item(dialog, 0x71A); // 0x7E14A8
	if (control != nullptr) {
		Platform::Send_Message(control, 0x4E2, 0, 0); // 0x7E14A4
	}
	DrawCampaignMenuTransition(dialog, false); // 0x6071E0, closing
	// Modelling: the executable clears the flag through the element it
	// found before the transition; should the dialog leave Dialogs
	// meanwhile, that writes a byte into freed memory, which this host's
	// heap does not lay out as the executable's (what the byte would hit
	// cannot be copied). Cleared here only while the element is still the
	// dialog's.
	if (Dialogs.Find(dialog) == element) {
		element->SetHasFadeAnimation(false); // +0xBE
	}
}

// gamemd 0x608070 OwnerDraw::FadeDialog(HWND) (?)
bool OwnerDraw::FadeDialog(void * dialog)
{
	if (SessionClass::Instance.IsInGameFrameActive()) { // 0x69BBE0
		return false;
	}
	OwnerDrawDialogElement const * const element = Dialogs.Find(dialog); // inline
	if (element == nullptr) {
		return false;
	}
	bool const fades = element->HasOpenAnimation() && element->LayoutBand() == 1; // +0xBD, +0xB0
	bool const visible = Platform::Is_Window_Visible(dialog) != 0; // 0x7E14E0, asked before the test
	if (!fades || !visible) {
		return false;
	}
	VocClass::PlayGlobal(RulesClass::Instance->GUIMoveOutSound, 0x2000, 1.0f, nullptr); // +0x19C; 0x750920
	bool const wasEnabled = Platform::Is_Window_Enabled(dialog) != 0; // 0x7E14E8
	Platform::Enable_Window(dialog, 0); // 0x7E14A0
	Platform::Enum_Child_Windows(dialog, &SkipAnimatedControlDrawProc, 1); // 0x7E14E4
	OwnerDrawDialogElement * const fading = Dialogs.Find(dialog); // looked up again, inline
	if (fading == nullptr) {
		return false; // quirk: the dialog stays disabled, its controls skipping their drawing
	}
	fading->SetHasFadeAnimation(true); // +0xBE
	Platform::Invalidate_Rect(dialog, nullptr, 0); // 0x7E149C
	unsigned const start = Platform::Get_Tick_Count(); // 0x7E1138
	SessionClass const & session = SessionClass::Instance; // 0xA8B238
	for (;;) {
		Message_Pump(); // 0x5D4D50
		if (session.GameMode == 0 || session.GameMode == 5 || session.InLobby // +0x00, +0x23D6
			|| session.Suspended != 0) { // +0x287C
			Game::CallBack(); // 0x48D080
		} else if (!Game::IsInMainLoop() && Game::MainLoop()) { // 0x55CBF0, 0x55D360
			break;
		}
		// The original reads the element it found before the wait; should
		// the dialog leave Dialogs meanwhile, that is freed memory nothing
		// clears, so the wait runs to the time limit, as it does here.
		OwnerDrawDialogElement const * const now = Dialogs.Find(dialog);
		bool const done = now != nullptr && !now->HasFadeAnimation(); // +0xBE
		if (static_cast<int>(Platform::Get_Tick_Count() - start) > 5000 || done) { // signed
			break;
		}
	}
	Platform::Enum_Child_Windows(dialog, &SkipAnimatedControlDrawProc, 0);
	Platform::Enable_Window(dialog, wasEnabled ? 1 : 0);
	return true;
}
