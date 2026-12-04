// OwnerDraw's out-of-line copies of tests other code holds in line, and the
// callbacks converted before without markers (wave 26, batch B01): the
// window hash 0x600660, the typing sound 0x6023F0, the animated-control
// test 0x602DD0, the extra width 0x603040, the compact alpha 0x603AA0, the
// tooltip text at a point 0x603FC0, SkipAnimatedControlDrawProc 0x606800,
// the centered-dialog test 0x60B880, UpdateControlPositionProc 0x60C0C0
// (the control's id asked before the 0xE2 test whatever the dialog) and
// the NewEdit class's procedure 0x60D520. Expected values by hand from the
// disassembly. The windows and Dialogs are tests/w17s_dialogworld.h's.
// VERIFIES 0x600660
// VERIFIES 0x6023F0
// VERIFIES 0x602DD0
// VERIFIES 0x603040
// VERIFIES 0x603AA0
// VERIFIES 0x603FC0
// VERIFIES 0x606800
// VERIFIES 0x60B880
// VERIFIES 0x60C0C0
// VERIFIES 0x60D520
#include "w17s_dialogworld.h"

#include "graphics/surface.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "session/sessionclass.h"
#include "ui/dialogshims.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// Window 0 the dialog (in Dialogs with `dialogID` unless negative), window
// 1 its control with `id` (in Dialogs with `controlType` unless negative).
OwnerDrawDialogElement * Stage(int dialogID, int id, int controlType = -1)
{
	W17s::Reset();
	W17s::Windows[1].Parent = W17s::Handle(0);
	W17s::Windows[1].ID = id;
	if (dialogID >= 0) {
		W17s::Enter(0).DialogID = dialogID;
	}
	OwnerDrawDialogElement * control = nullptr;
	if (controlType >= 0) {
		control = &W17s::Enter(1);
		control->ControlType = controlType;
		control->SetSkipDraw(false); // the world's elements outlive a stage
	}
	return control;
}

int IdsAsked = 0;

int CountedId(void * window)
{
	++IdsAsked;
	W17s::Window const * const found = W17s::Find(window);
	return found != nullptr ? found->ID : 0;
}

int Sound(int dialogID, int id)
{
	Stage(dialogID, id);
	return OwnerDraw::GetTextRevealSound(W17s::Handle(0), W17s::Handle(1));
}

bool Animated(int dialogID, int id)
{
	Stage(dialogID, id);
	return OwnerDraw::IsAnimatedControl(W17s::Handle(0), W17s::Handle(1));
}

int ExtraWidth(int dialogID, int id)
{
	Stage(dialogID, id);
	return OwnerDraw::GetExtraWidth(W17s::Handle(0), W17s::Handle(1));
}

bool Centered(int dialogID)
{
	Stage(dialogID, 0x123);
	Platform::DialogControlIdHandler = &CountedId;
	IdsAsked = 0;
	bool const answer = OwnerDraw::IsCenteredDialogControl(W17s::Handle(0), W17s::Handle(1));
	return answer && IdsAsked == 1;
}

void TestHash()
{
	void * const window = reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x12345678u));
	Check("hash: the handle's value", OwnerDraw::HashWindow(window) == 0x12345678u);
	void * const none = nullptr;
	Check("hash: null is 0", OwnerDraw::HashWindow(none) == 0);
}

void TestSound()
{
	RulesClass * const rules = new RulesClass; // never deleted, as the game's
	rules->MessageCharTyped = 0x1F;
	RulesClass::Instance = rules;
	Check("sound: 0x6F4 of 0x103", Sound(0x103, 0x6F4) == 0x1F);
	Check("sound: 0x6F4 of 0xBC7", Sound(0xBC7, 0x6F4) == 0x1F);
	Check("sound: 0x6F3 of 0x103", Sound(0x103, 0x6F3) == -1);
	Check("sound: 0x6F4 of 0x94", Sound(0x94, 0x6F4) == -1);
	Check("sound: a dialog not in Dialogs", Sound(-1, 0x6F4) == -1);
	RulesClass::Instance = nullptr;
}

void TestAnimated()
{
	Check("animated: 0x71C of 0x94", Animated(0x94, 0x71C));
	Check("animated: 0x71C of 0x2BC", Animated(0x2BC, 0x71C));
	Check("animated: 0x71C of 0x103 (not a 0x71C dialog)", !Animated(0x103, 0x71C));
	Check("animated: 0x6EA, 0x6EC, 0x6EB of 0x94", Animated(0x94, 0x6EA) && Animated(0x94, 0x6EC)
		&& Animated(0x94, 0x6EB));
	Check("animated: 0x6ED of 0x94", !Animated(0x94, 0x6ED));
	Check("animated: 0x72B of 0x103 and 0xBC7", Animated(0x103, 0x72B) && Animated(0xBC7, 0x72B));
	Check("animated: 0x72A of 0x103", !Animated(0x103, 0x72A));
	Check("animated: 0x7A9 of 0xC4", Animated(0xC4, 0x7A9));
	Check("animated: 0x72B of 0xC4", !Animated(0xC4, 0x72B));
	Check("animated: 0x6EA of 0xC4", !Animated(0xC4, 0x6EA));
	Check("animated: a dialog not in Dialogs", !Animated(-1, 0x71C));
}

void TestExtraWidth()
{
	Check("extra: 0x71C of 0x2BC", ExtraWidth(0x2BC, 0x71C) == 0x25);
	Check("extra: 0x71C of 0xBC6 (the first test wins)", ExtraWidth(0xBC6, 0x71C) == 0x25);
	Check("extra: 0x6EC of 0xBC", ExtraWidth(0xBC, 0x6EC) == 0xE);
	Check("extra: 0x5A8 of 0xBC6", ExtraWidth(0xBC6, 0x5A8) == 0xE);
	Check("extra: 0x5A8 of 0x102", ExtraWidth(0x102, 0x5A8) == 0xE);
	Check("extra: 0x6EC of 0x94", ExtraWidth(0x94, 0x6EC) == 0);
	Check("extra: 0x6EB of 0xC9", ExtraWidth(0xC9, 0x6EB) == 0);
	Check("extra: a dialog not in Dialogs", ExtraWidth(-1, 0x71C) == 0);
}

char const * ClassNow = "";

int ClassName(void *, char * buffer, int size)
{
	std::strncpy(buffer, ClassNow, static_cast<std::size_t>(size));
	return static_cast<int>(std::strlen(ClassNow));
}

// The alpha for window 1 of class `name`, style `style`, on a dialog
// `dialogID`; `band` the dialog element's LayoutBand after (-1 without one).
int Alpha(int dialogID, char const * name, int style, int controlType, int * band)
{
	Stage(dialogID, 0x500, controlType);
	OwnerDrawDialogElement * const dialog = dialogID >= 0 ? OwnerDraw::Dialogs.Find(W17s::Handle(0)) : nullptr;
	if (dialog != nullptr) {
		dialog->SetLayoutBand(7);
	}
	W17s::Windows[1].Style = style;
	ClassNow = name;
	Platform::ClassNameHandler = &ClassName;
	int const answer = OwnerDraw::GetCompactAlpha(W17s::Handle(0), W17s::Handle(1));
	Platform::ClassNameHandler = nullptr;
	*band = dialog != nullptr ? dialog->LayoutBand() : -1;
	return answer;
}

void TestCompactAlpha()
{
	int band = 0;
	Check("alpha: an Edit of 0x10D", Alpha(0x10D, "Edit", 0, -1, &band) == 0xC0 && band == 2);
	Check("alpha: a NewEdit of 0x126", Alpha(0x126, "NewEdit", 0, -1, &band) == 0xC0 && band == 2);
	Check("alpha: a Button of 0xC4 (the band set all the same)", Alpha(0xC4, "Button", 0, -1, &band) == 0
		&& band == 2);
	Check("alpha: an Edit of 0x94 (not compact)", Alpha(0x94, "Edit", 0, -1, &band) == 0 && band == 7);
	Check("alpha: a dialog not in Dialogs", Alpha(-1, "Edit", 0, -1, &band) == 0 && band == -1);
	Check("alpha: a ComboBox, drop-down list", Alpha(0xD0, "ComboBox", 3, -1, &band) == 0 && band == 2);
	Check("alpha: a ComboBox, drop-down", Alpha(0xD0, "ComboBox", 2, -1, &band) == 0xC0);
	Check("alpha: a ListBox of control type 1", Alpha(0xFC, "ListBox", 0, 1, &band) == 0xC0);
	Check("alpha: a ListBox of control type 4", Alpha(0xFC, "ListBox", 0, 4, &band) == 0);
	Check("alpha: a ListBox not in Dialogs", Alpha(0xFC, "ListBox", 0, -1, &band) == 0);
}

struct TooltipSends
{
	int Count = 0;
	std::intptr_t PositionWord = 0;
	void * PositionWindow = nullptr;
	void * TextWindow = nullptr;
	void * RequestControl = nullptr;
	int RequestValue = 0;
	bool RequestEmpty = false;
} Sends;

std::intptr_t OnTooltipSend(void * window, unsigned message, std::uintptr_t, std::intptr_t lParam)
{
	++Sends.Count;
	if (message == 0x4E8) {
		Sends.PositionWindow = window;
		Sends.PositionWord = lParam;
		return 0x2A;
	}
	if (message == 0x4E9) {
		auto * const request = reinterpret_cast<OwnerDraw::TooltipTextRequest *>(lParam);
		Sends.TextWindow = window;
		Sends.RequestControl = request->Control;
		Sends.RequestValue = request->Value;
		Sends.RequestEmpty = request->Text.PeekBuffer() == nullptr || request->Text.PeekBuffer()[0] == 0;
		request->Text = u"Tip";
	}
	return 0;
}

void TestTooltipAt()
{
	void * const dialog = W17s::Handle(0);
	void * const control = W17s::Handle(1);
	Platform::SendMessageHandler = &OnTooltipSend;
	Sends = TooltipSends{};
	WideWstring const text = OwnerDraw::GetTooltipTextAt(dialog, control, 0x12345, 0x7ABCD);
	Platform::SendMessageHandler = nullptr;
	Check("tooltip at: two messages", Sends.Count == 2);
	Check("tooltip at: 0x4E8 to the control, high above low", Sends.PositionWindow == control
		&& static_cast<unsigned>(Sends.PositionWord) == 0xABCD2345u);
	Check("tooltip at: 0x4E9 to the dialog with the control and its answer", Sends.TextWindow == dialog
		&& Sends.RequestControl == control && Sends.RequestValue == 0x2A && Sends.RequestEmpty);
	Check("tooltip at: the text", text == u"Tip");
}

void TestSkipDraw()
{
	// 0x72B of 0x103 skips drawing, and draws again.
	OwnerDrawDialogElement * control = Stage(0x103, 0x72B, 2);
	Check("skip: 0x72B of 0x103 set", OwnerDraw::SkipAnimatedControlDrawProc(W17s::Handle(1), 1) == 1
		&& control->SkipDraw());
	Check("skip: 0x72B of 0x103 cleared", OwnerDraw::SkipAnimatedControlDrawProc(W17s::Handle(1), 0) == 1
		&& !control->SkipDraw());
	// Any nonzero parameter sets it.
	control = Stage(0x94, 0x71C, 2);
	Check("skip: 0x71C of 0x94, parameter 5", OwnerDraw::SkipAnimatedControlDrawProc(W17s::Handle(1), 5) == 1
		&& control->SkipDraw());
	control = Stage(0x108, 0x70F, 2);
	Check("skip: 0x70F of 0x108", OwnerDraw::SkipAnimatedControlDrawProc(W17s::Handle(1), 1) == 1
		&& control->SkipDraw());
	control = Stage(0x113, 0x468, 2);
	Check("skip: 0x468 of 0x113", OwnerDraw::SkipAnimatedControlDrawProc(W17s::Handle(1), 1) == 1
		&& control->SkipDraw());
	// A control that does not animate is left alone.
	control = Stage(0x103, 0x72A, 2);
	Check("skip: 0x72A of 0x103 left", OwnerDraw::SkipAnimatedControlDrawProc(W17s::Handle(1), 1) == 1
		&& !control->SkipDraw());
	control = Stage(0x55, 0x71C, 2);
	Check("skip: 0x71C of 0x55 left", OwnerDraw::SkipAnimatedControlDrawProc(W17s::Handle(1), 1) == 1
		&& !control->SkipDraw());
	// One not in Dialogs: 1, nothing written.
	Stage(0x103, 0x72B);
	Check("skip: a control not in Dialogs", OwnerDraw::SkipAnimatedControlDrawProc(W17s::Handle(1), 1) == 1);
}

void TestCentered()
{
	int const centered[] = {0xB7, 0x2B4, 0xBBB, 0xF5, 0x2B5, 0xB8, 0xA3, 0xB6, 0x10C, 0x73, 0xFF, 0xEA};
	bool all = true;
	for (int dialogID : centered) {
		all = all && Centered(dialogID);
	}
	Check("centered: the twelve, the id asked once", all);
	Stage(0x94, 0x123);
	Check("centered: 0x94 is not", !OwnerDraw::IsCenteredDialogControl(W17s::Handle(0), W17s::Handle(1)));
	Stage(-1, 0x123);
	Check("centered: a dialog not in Dialogs", !OwnerDraw::IsCenteredDialogControl(W17s::Handle(0), W17s::Handle(1)));
}

// UpdateControlPositionProc for a plain control (0x123, style 0, not in
// Dialogs) of `dialogID`: it goes through every test to the move where it
// is. The ids asked: GetFixedControlRect, IsLayoutButtonA, IsLayoutButtonB,
// the 0x695 test, the 0xE2 test, the centered test and NudgeControl.
int PositionAsks(int dialogID, bool * moved)
{
	Stage(dialogID, 0x123);
	W17s::Windows[0].Rect = W17s::Box(100, 50, 800, 600);
	W17s::Windows[0].Client = LTRBStruct{0, 0, 794, 575};
	W17s::Windows[1].Rect = W17s::Box(140, 80, 80, 22);
	Platform::DialogControlIdHandler = &CountedId;
	OwnerDraw::PositionedDialog = W17s::Handle(0);
	IdsAsked = 0;
	OwnerDrawLayoutSize base{1024, 768};
	int const answer = OwnerDraw::UpdateControlPositionProc(W17s::Handle(1), reinterpret_cast<std::intptr_t>(&base));
	OwnerDraw::PositionedDialog = nullptr;
	W17s::Move const * const move = W17s::Moves.empty() ? nullptr : &W17s::Moves.front();
	*moved = answer == 1 && W17s::Moves.size() == 1 && move->Target == W17s::Handle(1) && move->X == 40
		&& move->Y == 30 && move->Width == 80 && move->Height == 22 && move->Repaint == 0;
	return IdsAsked;
}

void TestUpdatePosition()
{
	int const savedWidth = Drawing::RenderWidth;
	int const savedHeight = Drawing::RenderHeight;
	Drawing::RenderWidth = 800;
	Drawing::RenderHeight = 600;
	SessionClass::Instance.InGameFrameActive = false;
	bool moved = false;
	Check("update position: 0x55, seven ids", PositionAsks(0x55, &moved) == 7 && moved);
	Check("update position: 0xE2, seven ids", PositionAsks(0xE2, &moved) == 7 && moved);
	Drawing::RenderWidth = savedWidth;
	Drawing::RenderHeight = savedHeight;
}

void TestNewEdit()
{
	Platform_DefaultMessages().clear();
	void * const window = W17s::Handle(2);
	std::intptr_t const answer = OwnerDraw::NewEditDefaultHandlerProc(window, 0x102, 0x41, 0x1234);
	std::vector<Platform::Message> const & seen = Platform_DefaultMessages();
	Check("new edit: DefWindowProcA's answer", answer == 0);
	Check("new edit: the message passed on", seen.size() == 1 && seen[0].Window == window && seen[0].Id == 0x102
		&& seen[0].WParam == 0x41 && seen[0].LParam == 0x1234);
	Platform_DefaultMessages().clear();
}

} // namespace

int main()
{
	TestHash();
	TestSound();
	TestAnimated();
	TestExtraWidth();
	TestCompactAlpha();
	TestTooltipAt();
	TestSkipDraw();
	TestCentered();
	TestUpdatePosition();
	TestNewEdit();
	W17s::Uninstall();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w26b01_ownerdraw: all checks passed\n");
	return 0;
}
