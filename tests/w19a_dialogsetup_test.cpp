// The owner-drawn dialogs' set-up (wave 19a, foundation): the HWND
// dictionaries' start-up constructors and members, the tooltip text
// request, the extra window classes, WM_DRAWITEM, the edit controls
// replaced by list boxes, the controls subclassed and registered, the
// scaling and the out-of-game art. The windows are tests/w19a_windowworld.h's.
//
// Expected values by hand from the pseudocode and the disassembly (the
// scaling's divisions worked out on paper: each product divided toward
// zero, -3300 / 600 is -5).
// VERIFIES 0x600A50
// VERIFIES 0x6006B0
// VERIFIES 0x600880
// VERIFIES 0x624930
// VERIFIES 0x624BE0
// VERIFIES 0x603F00
// VERIFIES 0x60D450
// VERIFIES 0x6213A0
// VERIFIES 0x60F320
// VERIFIES 0x60F760
// VERIFIES 0x60F4B0
// VERIFIES 0x60F9A0
// VERIFIES 0x775BA0
// VERIFIES 0x775BC0
// VERIFIES 0x72D820
// VERIFIES 0x72DAE0
// VERIFIES 0x72AFF0
// VERIFIES 0x60CF00
#include "w19a_windowworld.h"

#include "bitfont/bitfont.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "runtime/fixes.h"
#include "text/stringtable.h"
#include "ui/ui.h"

#include <cstdint>
#include <cstdio>
#include <string>

namespace {

int failures = 0;

void Check(bool ok, char const * what)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

void CheckLog(std::string const & got, std::string const & want, char const * what)
{
	if (got != want) {
		std::printf("FAIL: %s\n--- got:\n%s--- want:\n%s", what, got.c_str(), want.c_str());
		++failures;
	}
}

template<class T>
T * Fake(std::uintptr_t value)
{
	return reinterpret_cast<T *>(value);
}

void * Key(std::uintptr_t value)
{
	return reinterpret_cast<void *>(value);
}

bool SameText(WideChar const * a, WideChar const * b)
{
	if (a == nullptr || b == nullptr) {
		return a == b;
	}
	std::size_t const length = std::char_traits<WideChar>::length(a);
	return length == std::char_traits<WideChar>::length(b) && std::char_traits<WideChar>::compare(a, b, length) == 0;
}

template<class V>
void CheckBuilt(Dictionary<void *, V> const & dict, char const * what)
{
	bool const ok = dict.Table != nullptr && dict.TableSize == 128 && dict.TableBits == 7 && dict.Count == 0
		&& dict.Log2Size == 0 && !dict.KeepSize && dict.HashFunction == &OwnerDraw::HashWindow
		&& dict.ShrinkThreshold == 0.2 && dict.ExpandThreshold == 0.8 && dict.MinTableSize == 128;
	Check(ok, what);
	bool empty = true;
	for (unsigned i = 0; ok && i < dict.TableSize; ++i) {
		empty = empty && dict.Table[i] == nullptr;
	}
	Check(empty, what);
}

void TestTables()
{
	// Before anything is put in: as the start-up constructors built them.
	CheckBuilt(OwnerDraw::Dialogs, "Dialogs: 128 buckets, HashWindow, 0.2 / 0.8");
	CheckBuilt(OwnerDraw::DialogProcs, "DialogProcs: 128 buckets, HashWindow, 0.2 / 0.8");
	CheckBuilt(OwnerDraw::SubclassProcs, "SubclassProcs: 128 buckets, HashWindow, 0.2 / 0.8");
	Check(OwnerDraw::HashWindow(Key(0x12345678)) == 0x12345678u, "HashWindow: the handle's value");

	// The rounding of the size: down to a power of two, one bucket for 0.
	OwnerDraw::WindowProcDict none(0, &OwnerDraw::HashWindow);
	Check(none.TableSize == 1 && none.TableBits == 0 && none.MinTableSize == 0, "size 0: one bucket");
	OwnerDraw::WindowProcDict five(5, &OwnerDraw::HashWindow);
	Check(five.TableSize == 4 && five.TableBits == 2 && five.MinTableSize == 5, "size 5: four buckets");
}

void TestProcDictionary()
{
	OwnerDraw::WindowProcDict procs(2, &OwnerDraw::HashWindow);
	std::uintptr_t * value = Fake<std::uintptr_t>(0x1234);
	Check(!procs.FindValue(Key(0x10), &value) && value == Fake<std::uintptr_t>(0x1234), "FindValue: empty, untouched");

	// 0x10 and 0x12 share bucket 0 of two; the second makes 2 / 2 reach
	// 0.8: four buckets, 0x10 in 0 and 0x12 in 2.
	procs.Insert(Key(0x10), 0xA10);
	Check(procs.TableSize == 2 && procs.Count == 1, "one in: two buckets still");
	procs.Insert(Key(0x12), 0xA12);
	Check(procs.TableSize == 4 && procs.TableBits == 2 && procs.Count == 2, "Expand: four buckets");
	Check(procs.Table[0] != nullptr && procs.Table[0]->Key == Key(0x10) && procs.Table[0]->Next == nullptr,
		"Expand: 0x10 alone in bucket 0");
	Check(procs.Table[2] != nullptr && procs.Table[2]->Key == Key(0x12) && procs.Table[1] == nullptr
			&& procs.Table[3] == nullptr,
		"Expand: 0x12 in bucket 2");
	Check(procs.FindValue(Key(0x12), &value) && value != nullptr && *value == 0xA12, "FindValue: 0x12's");
	std::uintptr_t * kept = Fake<std::uintptr_t>(0x99);
	Check(!procs.FindValue(Key(0x16), &kept) && kept == Fake<std::uintptr_t>(0x99), "FindValue: a missing key");

	// A chain that stays together is reversed: 0x24 then 0x20 in bucket 0
	// of two, then 0x20 then 0x24 in bucket 0 of four.
	OwnerDraw::WindowProcDict chain(2, &OwnerDraw::HashWindow);
	chain.Insert(Key(0x20), 1);
	chain.Insert(Key(0x24), 2);
	Check(chain.Table[0] != nullptr && chain.Table[0]->Key == Key(0x20) && chain.Table[0]->Next != nullptr
			&& chain.Table[0]->Next->Key == Key(0x24),
		"Expand: the chain reversed");

	// KeepSize: no growth.
	OwnerDraw::WindowProcDict kept2(2, &OwnerDraw::HashWindow);
	kept2.KeepSize = true;
	kept2.Insert(Key(0x30), 1);
	kept2.Insert(Key(0x31), 2);
	kept2.Insert(Key(0x32), 3);
	Check(kept2.TableSize == 2 && kept2.Count == 3, "KeepSize: two buckets");
	W19a::Clear(procs);
	W19a::Clear(chain);
	W19a::Clear(kept2);
}

OwnerDraw::TooltipTextRequest const * SeenRequest = nullptr;

void TestTooltipText()
{
	W19a::Reset();
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
		-> std::intptr_t {
		auto * const request = reinterpret_cast<OwnerDraw::TooltipTextRequest *>(lParam);
		W19a::Log.push_back("send " + W19a::Name(window) + " " + W19a::Hex(message) + " " + W19a::Hex(wParam) + " "
			+ W19a::Name(request->Control) + " " + std::to_string(request->Value)
			+ (request->Text.Buffer == nullptr ? " null" : " text"));
		SeenRequest = request;
		if (request->Value == 3) {
			request->Text = u"Tip";
		}
		return 0;
	};
	W19a::Add(nullptr, "#32770", 0);
	W19a::Add(W19a::Handle(0), "Button", 0);
	WideWstring const tip = OwnerDraw::GetTooltipText(W19a::Handle(0), W19a::Handle(1), 3);
	CheckLog(W19a::Since(0), "send w0 0x4E9 0x0 w1 3 null\n", "tooltip text: the request");
	Check(tip == u"Tip", "tooltip text: the dialog's answer copied");
	Check(SeenRequest != nullptr, "tooltip text: a request");
	WideWstring const none = OwnerDraw::GetTooltipText(W19a::Handle(0), W19a::Handle(1), -1);
	Check(none.Buffer == nullptr, "tooltip text: none filled in, a null string");
	W19a::Uninstall();
}

void * SeenInstance = nullptr;

void TestRegisterClasses()
{
	W19a::Reset();
	void * const savedInstance = Game::hInstance;
	Game::hInstance = Key(0x400000);
	Platform::RegisterClassHandler = [](Platform::WindowClass const * windowClass) -> unsigned short {
		W19a::Log.push_back("register " + std::string(windowClass->ClassName) + " " + W19a::Hex(windowClass->Style)
			+ " " + W19a::Hex(windowClass->Procedure) + " "
			+ (windowClass->MenuName != nullptr ? std::string(windowClass->MenuName) : std::string("nomenu")) + " "
			+ std::to_string(windowClass->ClassExtra + windowClass->WindowExtra)
			+ (windowClass->Icon == nullptr && windowClass->Cursor == nullptr && windowClass->Background == nullptr
				? "" : " extra"));
		SeenInstance = windowClass->Instance;
		return 0;
	};
	OwnerDraw::ExtraClassesRegistered = 0;
	UI::RegisterComboDropAndNewEditClasses();
	CheckLog(W19a::Since(0),
		"register ComboDropWin 0x3 0x60D540 ComboDropWin 0\n"
		"register NewEdit 0x83 0x60D520 nomenu 0\n",
		"classes: ComboDropWin, then NewEdit");
	Check(SeenInstance == Key(0x400000), "classes: the game's module");
	Check(OwnerDraw::ExtraClassesRegistered == 1, "classes: noted");
	std::size_t const mark = W19a::Log.size();
	UI::RegisterComboDropAndNewEditClasses();
	Check(W19a::Log.size() == mark, "classes: once");
	// The flag is compared with 1: any other value registers again.
	OwnerDraw::ExtraClassesRegistered = 2;
	UI::RegisterComboDropAndNewEditClasses();
	Check(W19a::Log.size() == mark + 2 && OwnerDraw::ExtraClassesRegistered == 1, "classes: flag 2 is not 1");
	Game::hInstance = savedInstance;
	W19a::Uninstall();
}

void TestDrawItem()
{
	W19a::Reset();
	Surface * const savedPrimary = DSurface::Primary;
	Surface * const savedAlternate = DSurface::Alternate;
	W19a::Add(nullptr, "#32770", 0);
	W19a::Add(W19a::Handle(0), "Button", 0x80000B);
	W19a::Add(W19a::Handle(0), "Button", 0xB);
	OwnerDraw::Dialogs.Insert(W19a::Handle(1), OwnerDrawDialogElement());
	OwnerDrawDialogElement * const button = OwnerDraw::Dialogs.Find(W19a::Handle(1));

	OwnerDraw::DrawItemStruct item;
	item.CtlType = 4;
	item.ItemState = 0x11;
	item.HwndItem = W19a::Handle(1);
	item.RcItem = LTRBStruct{1, 2, 3, 4};

	// No surfaces: nothing at all.
	DSurface::Primary = nullptr;
	DSurface::Alternate = Fake<Surface>(0x2000);
	OwnerDraw::DrawItem(&item);
	DSurface::Primary = Fake<Surface>(0x1000);
	DSurface::Alternate = nullptr;
	OwnerDraw::DrawItem(&item);
	Check(W19a::Log.empty() && button->DrawItemState() == 0, "draw item: no surfaces, nothing");

	DSurface::Alternate = Fake<Surface>(0x2000);
	OwnerDraw::DrawItem(&item);
	CheckLog(W19a::Since(0),
		"metrics 5\n"
		"metrics 6\n"
		"invalidate w1 1,2,3,4 0\n"
		"update w1\n",
		"draw item: a bordered button");
	Check(button->DrawItemState() == 0x11, "draw item: the state kept");

	// Another control type: the metrics only.
	std::size_t mark = W19a::Log.size();
	item.CtlType = 3;
	item.ItemState = 0x22;
	OwnerDraw::DrawItem(&item);
	CheckLog(W19a::Since(mark), "metrics 5\nmetrics 6\n", "draw item: a combo box");
	Check(button->DrawItemState() == 0x11, "draw item: a combo box keeps nothing");

	// A button without a border not in Dialogs: nothing logged.
	mark = W19a::Log.size();
	item.CtlType = 4;
	item.HwndItem = W19a::Handle(2);
	OwnerDraw::DrawItem(&item);
	Check(W19a::Log.size() == mark, "draw item: no border, not in Dialogs");

	DSurface::Primary = savedPrimary;
	DSurface::Alternate = savedAlternate;
	W19a::Uninstall();
}

void TestReplaceEdit()
{
	W19a::Reset();
	W19a::Add(nullptr, "#32770", 0x10000000, W19a::Box(100, 50, 400, 300));
	W19a::Win & edit = W19a::Add(W19a::Handle(0), "Edit", 0x10010000, W19a::Box(130, 80, 120, 20));
	edit.Id = 0x500;
	edit.UserData = 0x55;
	Check(OwnerDraw::ReplaceEditWithListboxProc(W19a::Handle(1), 9) == 1, "replace: 1");
	CheckLog(W19a::Since(0),
		"setlong w1 -21 0x0\n"
		"create ListBox 0x40010110 30,30 120x20 in w0\n"
		"setlong w2 -21 info\n"
		"enable w1 0\n"
		"show w1 0\n"
		"enable w2 1\n"
		"show w2 1\n"
		"setlong w1 -12 0x7777\n"
		"setlong w2 -12 0x500\n",
		"replace: a visible edit with a tab stop");
	auto const * const standIn = reinterpret_cast<OwnerDraw::EditStandIn const *>(W19a::Windows[2].UserData);
	Check(W19a::Windows[1].UserData == 0, "replace: the edit's user value cleared");
	Check(standIn != nullptr && std::string(standIn->ClassName) == "NewEdit" && standIn->Style == 0x10010000,
		"replace: the stand-in names NewEdit with the edit's style");
	Check(W19a::Windows[1].Id == 0x7777 && W19a::Windows[2].Id == 0x500, "replace: the ids swapped");
	delete standIn;

	// Without a tab stop: the plain style.
	W19a::Reset();
	W19a::Add(nullptr, "#32770", 0, W19a::Box(0, 0, 400, 300));
	W19a::Add(W19a::Handle(0), "Edit", 0x10000000, W19a::Box(10, 20, 30, 40));
	OwnerDraw::ReplaceEditWithListboxProc(W19a::Handle(1), 0);
	Check(W19a::Log.size() > 1 && W19a::Log[1] == "create ListBox 0x40000110 10,20 30x40 in w0",
		"replace: no tab stop");
	delete reinterpret_cast<OwnerDraw::EditStandIn const *>(W19a::Windows[2].UserData);

	// Hidden, disabled or not an edit: the user value cleared only.
	W19a::Reset();
	W19a::Add(nullptr, "#32770", 0);
	W19a::Add(W19a::Handle(0), "Edit", 0x00010000);
	W19a::Add(W19a::Handle(0), "Edit", 0x18000000);
	W19a::Add(W19a::Handle(0), "Static", 0x10000000);
	W19a::Add(W19a::Handle(0), "edit", 0x10000000); // the compare is case-sensitive
	for (int i = 1; i <= 4; ++i) {
		OwnerDraw::ReplaceEditWithListboxProc(W19a::Handle(i), 0);
	}
	CheckLog(W19a::Since(0),
		"setlong w1 -21 0x0\n"
		"setlong w2 -21 0x0\n"
		"setlong w3 -21 0x0\n"
		"setlong w4 -21 0x0\n",
		"replace: hidden, disabled, a static, lower case");
	W19a::Uninstall();
}

void TestNeedsControlImage()
{
	W19a::Reset();
	Check(OwnerDraw::SetNeedsControlImage(W19a::Handle(3), 5) == 1, "needs image: 1");
	OwnerDrawDialogElement * const element = OwnerDraw::Dialogs.Find(W19a::Handle(3));
	Check(OwnerDraw::Dialogs.Count == 1 && element != nullptr, "needs image: the window entered");
	Check(element != nullptr && element->NeedsControlImage == 5 && element->ControlType == 0xB
			&& element->StaticSoundIndex == -1 && element->Font == BitFont::Instance && element->NewEditText != nullptr,
		"needs image: a default element with the value");
	OwnerDraw::SetNeedsControlImage(W19a::Handle(3), 0);
	Check(OwnerDraw::Dialogs.Count == 1 && element->NeedsControlImage == 0, "needs image: the same element again");
	W19a::Uninstall();
}

void TestPrepareDialog()
{
	W19a::Reset();
	Unsorted::PCXInitialized = 1; // the pictures are loaded (w19a_pcx loads them)
	OwnerDraw::ExtraClassesRegistered = 0;
	OwnerDraw::PositionedDialog = nullptr;
	W19a::Win & dialog = W19a::Add(nullptr, "#32770", 0x10000000, W19a::Box(0, 0, 640, 480));
	dialog.Procedure = 0x1000;
	W19a::Win & ok = W19a::Add(W19a::Handle(0), "Button", 0x1000000B, W19a::Box(10, 10, 50, 20));
	ok.Id = 0x501;
	ok.Procedure = 0x1001;
	ok.Text = "GUI:OK";
	W19a::Win & edit = W19a::Add(W19a::Handle(0), "Edit", 0x10010000, W19a::Box(20, 40, 100, 20));
	edit.Id = 0x502;
	edit.Procedure = 0x1002;
	W19a::Win & label = W19a::Add(W19a::Handle(0), "Static", 0, W19a::Box(5, 5, 10, 10));
	label.Id = 0x503;
	label.Procedure = 0x1003;
	label.Text = "TXT_X";

	Check(OwnerDraw::PrepareDialogChildControls(W19a::Handle(0), 7) == 1, "prepare: 1");
	CheckLog(W19a::Since(0),
		"register ComboDropWin 0x3 0x60D540 ComboDropWin\n"
		"register NewEdit 0x83 0x60D520 nomenu\n"
		"enum w0 1\n"
		"enum w0 1\n"
		"setlong w1 -21 0x0\n"
		"setlong w2 -21 0x0\n"
		"create ListBox 0x40010110 20,40 100x20 in w0\n"
		"setlong w4 -21 info\n"
		"enable w2 0\n"
		"show w2 0\n"
		"enable w4 1\n"
		"show w4 1\n"
		"setlong w2 -12 0x7777\n"
		"setlong w4 -12 0x502\n"
		"setlong w3 -21 0x0\n"
		"enum w0 7\n"
		"setlong w1 -4 0x610CA0\n"
		"call 0x1001 w1 0xD 0x800\n"
		"send w1 0x497 0x0 0\n"
		"setlong w2 -4 0x610CA0\n"
		"call 0x1002 w2 0xD 0x800\n"
		"send w2 0x497 0x0 0\n"
		"setlong w3 -4 0x610CA0\n"
		"call 0x1003 w3 0xD 0x800\n"
		"send w3 0x497 0x0 0\n"
		"setlong w4 -4 0x610CA0\n"
		"call 0x0 w4 0xD 0x800\n"
		"send w4 0x497 0x0 0\n"
		"setlong w0 -4 0x610CA0\n"
		"call 0x1000 w0 0xD 0x800\n"
		"send w0 0x497 0x0 0\n"
		"enum w0 0\n",
		"prepare: the whole set-up in order");
	Check(OwnerDraw::PositionedDialog == W19a::Handle(0), "prepare: the dialog noted");
	Check(OwnerDraw::Dialogs.Count == 5, "prepare: the dialog and four controls entered");

	int const types[5] = {0xB, 0, 1, 2, 1};
	std::uintptr_t const subclass[5] = {0x612A60, 0x612B70, 0x614190, 0x6153E0, 0x614B30};
	std::uintptr_t const original[5] = {0x1000, 0x1001, 0x1002, 0x1003, 0};
	for (int i = 0; i < 5; ++i) {
		OwnerDrawDialogElement const * const element = OwnerDraw::Dialogs.Find(W19a::Handle(i));
		Check(element != nullptr && element->ControlType == types[i] && element->EnumParam == 7
				&& element->NeedsControlImage == 0 && element->HasText == 0,
			"prepare: type, parameter, image flag cleared");
		std::uintptr_t * value = nullptr;
		Check(OwnerDraw::SubclassProcs.FindValue(W19a::Handle(i), &value) && *value == subclass[i],
			"prepare: the owner-draw procedure");
		Check(OwnerDraw::DialogProcs.FindValue(W19a::Handle(i), &value) && *value == original[i],
			"prepare: the original procedure");
		Check(W19a::Windows[i].Procedure == 0x610CA0, "prepare: DefaultHandler in");
	}
	OwnerDrawDialogElement const * const okElement = OwnerDraw::Dialogs.Find(W19a::Handle(1));
	OwnerDrawDialogElement const * const editElement = OwnerDraw::Dialogs.Find(W19a::Handle(2));
	OwnerDrawDialogElement const * const listElement = OwnerDraw::Dialogs.Find(W19a::Handle(4));
	Check(SameText(okElement->TextBuffer, StringTable::LoadString("GUI:OK", nullptr, "", 0)),
		"prepare: the text a label");
	Check(editElement->TextBuffer == nullptr, "prepare: no text, no buffer");
	Check(listElement->NewEditStyleFlags == 0x10010000 && editElement->NewEditStyleFlags == 0,
		"prepare: the stand-in's edit style");
	Check(OwnerDraw::DisabledTextColor == 0x9F && OwnerDraw::DisabledBorderColor == 0x9F
			&& OwnerDraw::ControlInsetPx == 1 && OwnerDraw::ScrollButtonBevelAlpha == 0x7F
			&& OwnerDraw::PrimaryTextColor == 0xFFFF && OwnerDraw::AltComboTextColor == 0xEEEEEE
			&& OwnerDraw::ImeCompositionTextColor == 0x9F9F && OwnerDraw::CaretColor == 0xFFFFFF
			&& OwnerDraw::UnusedMidGrayColor == 0x808080 && OwnerDraw::ListSelectionFillColor == 0xFF
			&& OwnerDraw::AltSelectionFillColor == 0x626262 && OwnerDraw::DefaultBorderColor == 0xFF
			&& OwnerDraw::AltBorderColor == 0x929292 && OwnerDraw::BevelLightColor == 0xC5BEA7
			&& OwnerDraw::BevelShadowColor == 0x807A68 && OwnerDraw::AltDisabledTextColor == 0x8F8F8F
			&& OwnerDraw::AltDisabledBorderColor == 0x646464 && OwnerDraw::DisabledOverlayAlpha == 0x60
			&& OwnerDraw::SelectedTabTextColor == 0xAAAA && OwnerDraw::TooltipBackgroundColor == 0x221B0B
			&& OwnerDraw::UnusedDarkAccentColor == 0x443716,
		"prepare: the control style");
	delete reinterpret_cast<OwnerDraw::EditStandIn const *>(W19a::Windows[4].UserData);

	// Registered again: the dictionaries keep the first procedures (the
	// old one now DefaultHandler is not put in), the parameter is new.
	std::size_t const mark = W19a::Log.size();
	OwnerDraw::RegisterChildControlProc(W19a::Handle(1), 9);
	CheckLog(W19a::Since(mark),
		"setlong w1 -4 0x610CA0\n"
		"call 0x1001 w1 0xD 0x800\n"
		"send w1 0x497 0x0 0\n",
		"register again: the first original procedure called");
	std::uintptr_t * value = nullptr;
	Check(OwnerDraw::DialogProcs.FindValue(W19a::Handle(1), &value) && *value == 0x1001
			&& OwnerDraw::DialogProcs.Count == 5,
		"register again: DialogProcs keeps the first");
	Check(okElement->EnumParam == 9, "register again: the new parameter");
	W19a::Uninstall();
}

void TestControlClasses()
{
	W19a::Reset();
	Unsorted::PCXInitialized = 1;
	struct Case
	{
		char const * Class;
		std::intptr_t Style;
		std::uintptr_t Procedure;
		int Type;
	};
	Case const cases[] = {
		{"ScrollBar", 0, 0x61C690, 8},
		{"ListBox", 0, 0x618D40, 4},
		{"ComboBox", 0, 0x617250, 3},
		{"msctls_trackbar32", 0, 0x61D950, 7},
		{"msctls_progress32", 0, 0x61D6D0, 6},
		{"NewEdit", 0, 0x614B30, 1},
		{"Edit", 0, 0x614190, 1},
		{"Static", 0, 0x6153E0, 2},
		{"SysTabControl32", 0, 0x6137D0, 0xA},
		{"Button", 7, 0x61E700, 0},    // BS_GROUPBOX
		{"Button", 0xF, 0x61E700, 0},  // &7 first
		{"Button", 0xB, 0x612B70, 0},  // BS_OWNERDRAW
		{"Button", 3, 0x6163A0, 0},    // BS_AUTOCHECKBOX
		{"Button", 9, 0x616980, 0},    // BS_AUTORADIOBUTTON
		{"Button", 0, 0, 0},           // a push button: none
		{"msctls_hotkey32", 0, 0x61ECA0, 9},
		{"SysListView32", 0, 0x612A60, 0xB},
		{"scrollbar", 0, 0x612A60, 0xB}, // case-sensitive
	};
	int index = 0;
	for (Case const & c : cases) {
		W19a::Add(nullptr, c.Class, c.Style);
		OwnerDraw::RegisterChildControlProc(W19a::Handle(index), 0);
		std::uintptr_t * value = nullptr;
		OwnerDrawDialogElement const * const element = OwnerDraw::Dialogs.Find(W19a::Handle(index));
		bool const ok = OwnerDraw::SubclassProcs.FindValue(W19a::Handle(index), &value) && *value == c.Procedure
			&& element != nullptr && element->ControlType == c.Type;
		if (!ok) {
			std::printf("  class %s style 0x%lX\n", c.Class, static_cast<unsigned long>(c.Style));
		}
		Check(ok, "classes: the procedure and type");
		++index;
	}
	// A stand-in's class name wins over the window's.
	OwnerDraw::EditStandIn standIn;
	standIn.ClassName = "Static";
	standIn.Style = 0x44;
	W19a::Win & list = W19a::Add(nullptr, "ListBox", 0);
	list.UserData = reinterpret_cast<std::intptr_t>(&standIn);
	OwnerDraw::RegisterChildControlProc(W19a::Handle(index), 0);
	OwnerDrawDialogElement const * const element = OwnerDraw::Dialogs.Find(W19a::Handle(index));
	Check(element != nullptr && element->ControlType == 2 && element->NewEditStyleFlags == 0x44,
		"classes: the stand-in's name and style");
	W19a::Uninstall();
}

void TestScale()
{
	W19a::Reset();
	OwnerDraw::ScaleBaseWidth = 0;
	OwnerDraw::ScaleBaseHeight = 0;
	W19a::Add(nullptr, "#32770", 0, W19a::Box(100, 50, 600, 400));
	W19a::Add(W19a::Handle(0), "Button", 0, W19a::Box(130, 70, 60, 20));
	W19a::Add(W19a::Handle(0), "ComboBox", 0, W19a::Box(89, 39, 101, 30));
	OwnerDraw::ScaleControls(W19a::Handle(0));
	// The button from its owner: 30, 20 to 90, 40; the combo box -11, -11
	// to 90, 19; the base 600 by 326.
	CheckLog(W19a::Since(0),
		"enum w0 1\n"
		"dialog 0xC6 in null proc0\n"
		"destroy w3\n"
		"move w1 15,10 30x10 1\n"
		"send w2 0x152 0x0 ptr\n"
		"move w2 -5,-5 51x15 1\n"
		"move w0 50,25 300x200 1\n",
		"scale: measured once, children then the dialog");
	Check(OwnerDraw::ScaleBaseWidth == 600 && OwnerDraw::ScaleBaseHeight == 326, "scale: the base kept");
	std::size_t const mark = W19a::Log.size();
	Check(OwnerDraw::ScaleControl(W19a::Handle(1), 0) == 1, "scale: 1");
	CheckLog(W19a::Since(mark), "move w1 65,35 30x10 1\n", "scale: measured from the screen, not again");

	if constexpr (Fixes::Enabled) {
		// No measure (no dialog made): nothing moved (FIX
		// ScaleControlZeroBase: the executable divides by zero).
		OwnerDraw::ScaleBaseWidth = 0;
		Platform::CreateDialogParamHandler = nullptr;
		std::size_t const before = W19a::Log.size();
		Check(OwnerDraw::ScaleControl(W19a::Handle(1), 1) == 1, "scale: no base, 1");
		CheckLog(W19a::Since(before), "destroy null\n", "scale: no base, no move");
	}
	W19a::Uninstall();
	OwnerDraw::ScaleBaseWidth = 0;
	OwnerDraw::ScaleBaseHeight = 0;
}

void TestNotInGameResources()
{
	using namespace OwnerDraw;
	W19a::Reset();
	MainScreenSmallShape = Fake<SHPStruct>(0x5000);
	MainScreenLargeShape = Fake<SHPStruct>(0x5001);
	FSBackgroundShape = Fake<SHPStruct>(0x5002);
	MPScreenShape = Fake<SHPStruct>(0x5003);
	ScreenBackgroundShape = Fake<SHPStruct>(0x5004);
	FSBackgroundConvert = Fake<ConvertClass>(0x6000);
	MPScreenConvert = Fake<ConvertClass>(0x6001);
	ScreenAnimConvert = Fake<ConvertClass>(0x6002);
	ShellConvert = Fake<ConvertClass>(0x6003);
	DialogConvert = Fake<ConvertClass>(0x6004);
	ScreenArt * const arts[] = {&CustomizeBattleArt, &CoopGameSetupArt, &CustomMatchLobbyArt, &MyInformationArt,
		&MultiplaySelectionArt, &LoginArt, &RegistrationArt, &NewNickArt, &BuddyListArt, &QuickMatchArt,
		&AutoLoginQueryArt, &WOLOptionsArt, &WOLSoundOptionsArt};
	for (std::uintptr_t i = 0; i < 13; ++i) {
		arts[i]->Shape = Fake<SHPStruct>(0x7000 + i);
		arts[i]->Convert = Fake<ConvertClass>(0x8000 + i);
	}
	Check(GetMPScreenConvert() == Fake<ConvertClass>(0x6001) && GetFSBackgroundConvert() == Fake<ConvertClass>(0x6000)
			&& GetDialogConvert() == Fake<ConvertClass>(0x6004),
		"getters");

	struct Case
	{
		int DialogID;
		std::uintptr_t Drawer;
		std::uintptr_t Background;
		std::uintptr_t BackgroundEx;
	};
	Case const cases[] = {
		{0x94, 0x6000, 0x5002, 0x5002},
		{0x108, 0x6001, 0x5003, 0x5003},
		{0x103, 0x6002, 0x5004, 0x5004},
		{0xBC6, 0x6002, 0x5004, 0x5004},
		{0xBC7, 0x6002, 0x5004, 0x5004},
		{0x6B, 0x8000, 0x5000, 0x7000},
		{0x102, 0x8001, 0x5000, 0x7001},
		{0xBC, 0x8001, 0x5000, 0x7001},
		{0xBD, 0x8001, 0x5000, 0x7001},
		{0xC2, 0x8001, 0x5000, 0x7001},
		{0xC9, 0x8001, 0x5000, 0x7001},
		{0x113, 0x8002, 0x5000, 0x7002},
		{0x114, 0x8003, 0x5000, 0x7003},
		{0x10E, 0x8004, 0x5000, 0x7004},
		{0x11C, 0x8004, 0x5000, 0x7004},
		{0x10F, 0x8005, 0x5000, 0x7005},
		{0x11D, 0x8005, 0x5000, 0x7005},
		{0xE6, 0x8006, 0x5000, 0x7006},
		{0xF3, 0x8006, 0x5000, 0x7006},
		{0xF4, 0x8006, 0x5000, 0x7006},
		{0xE7, 0x8007, 0x5000, 0x7007},
		{0x116, 0x8008, 0x5000, 0x7008},
		{0x117, 0x8009, 0x5000, 0x7009},
		{0x112, 0x800A, 0x5000, 0x700A},
		{0x2BC, 0x800B, 0x5000, 0x700B},
		{0xD6, 0x800C, 0x5000, 0x700C},
		{0, 0x6003, 0x5000, 0x5001},
		{0x95, 0x6003, 0x5000, 0x5001},
	};
	Dialogs.Insert(W19a::Handle(0), OwnerDrawDialogElement());
	OwnerDrawDialogElement * const element = Dialogs.Find(W19a::Handle(0));
	for (Case const & c : cases) {
		element->DialogID = c.DialogID;
		element->StaticShapeDrawer = nullptr;
		element->DialogBackground = nullptr;
		element->DialogBackgroundEx = nullptr;
		LoadNotInGameResources(W19a::Handle(0));
		bool const ok = element->StaticShapeDrawer == Fake<ConvertClass>(c.Drawer)
			&& element->DialogBackground == Fake<SHPStruct>(c.Background)
			&& element->DialogBackgroundEx == Fake<SHPStruct>(c.BackgroundEx);
		if (!ok) {
			std::printf("  dialog 0x%X\n", c.DialogID);
		}
		Check(ok, "not in game: the art by DialogID");
	}
	// A window not in Dialogs: nothing (the other element untouched).
	element->StaticShapeDrawer = nullptr;
	LoadNotInGameResources(W19a::Handle(1));
	Check(element->StaticShapeDrawer == nullptr, "not in game: a window not entered");

	MainScreenSmallShape = nullptr;
	MainScreenLargeShape = nullptr;
	FSBackgroundShape = nullptr;
	MPScreenShape = nullptr;
	ScreenBackgroundShape = nullptr;
	FSBackgroundConvert = nullptr;
	MPScreenConvert = nullptr;
	ScreenAnimConvert = nullptr;
	ShellConvert = nullptr;
	DialogConvert = nullptr;
	for (ScreenArt * art : arts) {
		art->Shape = nullptr;
		art->Convert = nullptr;
	}
	W19a::Uninstall();
}

} // namespace

int main()
{
	TestTables();
	TestProcDictionary();
	TestTooltipText();
	TestRegisterClasses();
	TestDrawItem();
	TestReplaceEdit();
	TestNeedsControlImage();
	TestPrepareDialog();
	TestControlClasses();
	TestScale();
	TestNotInGameResources();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w19a_dialogsetup: ok\n");
	return 0;
}
