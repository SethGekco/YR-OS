// The owner-drawn check box's window procedure (0x6163A0; wave 26,
// w26c17). Expected values by hand from the disassembly: the messages'
// answers and calls (the check kept in the element at +0xE8, the art
// bytes at +0xD9 and +0xDA), the click's WM_COMMAND (the id low, the new
// check high); for WM_PAINT the picture chosen (each test picture filled
// with its own colour), its place (the display rectangle's corner, 18 by
// 18), the text's box (BitFont's bounds: 0x1A right of the corner to the
// rectangle's right and bottom) and colour, checked pixel by pixel by hand
// and against a twin surface the same verified helpers draw on in the
// executable's order (XSurface's CopyFromPart 0x7BBB90, BlendRect
// 0x621B80). The click's sound (VocClass::PlayGlobal) cannot be heard
// here: RulesClass is there so the read does not fault. A missing picture
// faults in the executable: only the FIX build paints without one.
// VERIFIES 0x6163A0
#include "w25w_od_world.h"

#include "bitfont/bitfont.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "ui/pcx.h"

#include <cstring>
#include <string>

namespace {

using W25wOd::Check;

unsigned short PixelAt(Surface & surface, int x, int y)
{
	auto const * const pixels = static_cast<unsigned char const *>(surface.Lock(0, 0));
	unsigned short value;
	std::memcpy(&value, pixels + (y * surface.GetWidth() + x) * 2, 2);
	surface.Unlock();
	return value;
}

void Fill(Surface & surface, unsigned short color)
{
	auto * const pixels = static_cast<unsigned char *>(surface.Lock(0, 0));
	for (int i = 0; i < surface.GetWidth() * surface.GetHeight(); ++i) {
		std::memcpy(pixels + i * 2, &color, 2);
	}
	surface.Unlock();
}

bool Same(Surface & a, Surface & b)
{
	for (int y = 0; y < a.GetHeight(); ++y) {
		for (int x = 0; x < a.GetWidth(); ++x) {
			if (PixelAt(a, x, y) != PixelAt(b, x, y)) {
				return false;
			}
		}
	}
	return true;
}

bool Bounds(BitFont const & font, int left, int top, int right, int bottom)
{
	return font.Bounds.Left == left && font.Bounds.Top == top && font.Bounds.Right == right
		&& font.Bounds.Bottom == bottom;
}

std::intptr_t Send(void * box, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return OwnerDraw::CheckBoxButtonHandlerProc(box, message, wParam, lParam);
}

// The world's CallWindowProc (it logs) answering 0x55, BM_GETCHECK
// CheckAnswer.
std::intptr_t (*worldCall)(std::uintptr_t, void *, unsigned, std::uintptr_t, std::intptr_t) = nullptr;
std::intptr_t CheckAnswer = 0;

void InstallCalls()
{
	worldCall = Platform::CallWindowProcHandler;
	Platform::CallWindowProcHandler = [](std::uintptr_t procedure, void * window, unsigned message,
		std::uintptr_t wParam, std::intptr_t lParam) -> std::intptr_t {
		worldCall(procedure, window, message, wParam, lParam);
		return message == 0xF0 ? CheckAnswer : 0x55;
	};
}

void TestMessages()
{
	W25wOd::Reset();
	InstallCalls();
	static RulesClass rules;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	W19a::Add(nullptr, "#32770", 0, W19a::Box(0, 0, 200, 100));
	void * const dialog = W19a::Handle(0);
	W19a::Add(dialog, "Button", 0x3, W19a::Box(10, 20, 100, 24)).Id = 0xC;
	void * const box = W19a::Handle(1);
	W19a::Add(dialog, "Button", 0x3, W19a::Box(10, 60, 100, 24));
	void * const stray = W19a::Handle(2);

	// A window not in Dialogs: 0 for everything, nothing called.
	OwnerDraw::DialogProcs.Insert(stray, std::uintptr_t{0x99});
	Check(Send(stray, 0xF0, 0, 0) == 0 && Send(stray, 0xF, 0, 0) == 0 && Send(stray, 0x201, 0, 0) == 0
			&& Send(stray, 0x200, 0, 0) == 0 && W19a::Log.empty(),
		"not in Dialogs: 0, nothing called");

	OwnerDrawDialogElement * const element = W25wOd::Enter(box, 0);
	// Without an old procedure: 0 is called.
	Check(Send(box, 0x200, 7, 0) == 0x55 && W19a::Since(0) == "call 0x0 w1 0x200 0x7\n", "no old procedure: 0 called");
	W19a::Log.clear();
	OwnerDraw::DialogProcs.Insert(box, std::uintptr_t{0x4321});

	// BM_GETCHECK: the check as it is, nothing else.
	element->SetDrawItemState(5);
	Check(Send(box, 0xF0, 0, 0) == 5 && W19a::Log.empty(), "BM_GETCHECK: the check");
	element->SetDrawItemState(-2);
	Check(Send(box, 0xF0, 0, 0) == -2 && W19a::Log.empty(), "BM_GETCHECK: negative as it is");

	// BM_SETCHECK: kept, invalidated (not erased), 0; the old procedure not
	// called.
	Check(Send(box, 0xF1, 1, 0) == 0 && element->DrawItemState() == 1 && W19a::Since(0) == "invalidate w1 all 0\n",
		"BM_SETCHECK 1");
	W19a::Log.clear();
	Check(Send(box, 0xF1, 7, 0) == 0 && element->DrawItemState() == 7 && W19a::Since(0) == "invalidate w1 all 0\n",
		"BM_SETCHECK 7 kept as it is");
	W19a::Log.clear();

	// A click in the box (x 5, y 17): 1 becomes 0, anything else 1; the
	// window invalidated, WM_COMMAND to the dialog (id 0xC low, the new
	// check high, the window as lParam), 0.
	std::intptr_t const inside = (17 << 16) | 5;
	element->SetDrawItemState(0);
	Check(Send(box, 0x201, 1, inside) == 0 && element->DrawItemState() == 1
			&& W19a::Since(0) == "invalidate w1 all 0\nsend w0 0x111 0x1000C ptr\n",
		"click, unchecked: checked, WM_COMMAND with 1 high");
	W19a::Log.clear();
	Check(Send(box, 0x203, 1, inside) == 0 && element->DrawItemState() == 0
			&& W19a::Since(0) == "invalidate w1 all 0\nsend w0 0x111 0xC ptr\n",
		"double click, checked: unchecked, BN_CLICKED");
	W19a::Log.clear();
	element->SetDrawItemState(2);
	Check(Send(box, 0x201, 0, 0) == 0 && element->DrawItemState() == 1
			&& W19a::Since(0) == "invalidate w1 all 0\nsend w0 0x111 0x1000C ptr\n",
		"click on (0, 0), check 2: 1");
	W19a::Log.clear();
	// Outside the 18 by 18 box (x or y 18, the words unsigned): 0, nothing.
	element->SetDrawItemState(0);
	for (std::intptr_t const point : {std::intptr_t{0x12}, std::intptr_t{0x120000}, std::intptr_t{0x110012},
			 static_cast<std::intptr_t>(0xFFFF0000u), std::intptr_t{0xFFFF}}) {
		Check(Send(box, 0x201, 0, point) == 0 && Send(box, 0x203, 0, point) == 0, "outside: 0");
	}
	Check(W19a::Log.empty() && element->DrawItemState() == 0, "outside: nothing done");
	Check(Send(box, 0x201, 0, (0x11 << 16) | 0x11) == 0 && element->DrawItemState() == 1, "click on (17, 17): inside");
	W19a::Log.clear();

	// WM_SETFOCUS, WM_KILLFOCUS: invalidated (not erased), then the old
	// procedure's answer.
	Check(Send(box, 0x7, 3, 0) == 0x55 && Send(box, 0x8, 4, 0) == 0x55
			&& W19a::Since(0) == "invalidate w1 all 0\ncall 0x4321 w1 0x7 0x3\ninvalidate w1 all 0\ncall 0x4321 w1 0x8 0x4\n",
		"focus: invalidated, the old procedure");
	W19a::Log.clear();

	// 0x497: the check from the old procedure's BM_GETCHECK, then 0x497 to
	// it.
	CheckAnswer = 6;
	element->SetDrawItemState(0);
	Check(Send(box, 0x497, 9, 0) == 0x55 && element->DrawItemState() == 6
			&& W19a::Since(0) == "call 0x4321 w1 0xF0 0x0\ncall 0x4321 w1 0x497 0x9\n",
		"0x497: the old procedure's check");
	W19a::Log.clear();
	CheckAnswer = 0;

	// 0x4E6: ArtVariant from lParam, invalidated when it changes, then the
	// old procedure. 0x4E5: UseExtendedArt from lParam, invalidated when
	// the new value differs from ArtVariant (quirk). 0x4E7 answers
	// ArtVariant alone.
	element->SetByte(0xD9, 0);
	element->SetByte(0xDA, 0);
	Check(Send(box, 0x4E5, 0, 1) == 0x55 && element->Byte(0xD9) == 1
			&& W19a::Since(0) == "invalidate w1 all 0\ncall 0x4321 w1 0x4E5 0x0\n",
		"0x4E5 1, variant 0: invalidated");
	W19a::Log.clear();
	Check(Send(box, 0x4E5, 0, 3) == 0x55 && element->Byte(0xD9) == 1
			&& W19a::Since(0) == "invalidate w1 all 0\ncall 0x4321 w1 0x4E5 0x0\n",
		"0x4E5 again, unchanged: invalidated again (against the variant)");
	W19a::Log.clear();
	Check(Send(box, 0x4E6, 0, 5) == 0x55 && element->Byte(0xDA) == 1
			&& W19a::Since(0) == "invalidate w1 all 0\ncall 0x4321 w1 0x4E6 0x0\n",
		"0x4E6 5: variant 1, invalidated");
	W19a::Log.clear();
	Check(Send(box, 0x4E6, 0, 7) == 0x55 && element->Byte(0xDA) == 1 && W19a::Since(0) == "call 0x4321 w1 0x4E6 0x0\n",
		"0x4E6 again: unchanged, not invalidated");
	W19a::Log.clear();
	Check(Send(box, 0x4E5, 0, 0) == 0x55 && element->Byte(0xD9) == 0
			&& W19a::Since(0) == "invalidate w1 all 0\ncall 0x4321 w1 0x4E5 0x0\n",
		"0x4E5 0, variant 1: invalidated");
	W19a::Log.clear();
	Check(Send(box, 0x4E5, 0, 1) == 0x55 && element->Byte(0xD9) == 1 && W19a::Since(0) == "call 0x4321 w1 0x4E5 0x0\n",
		"0x4E5 1, variant 1: changed but not invalidated (quirk)");
	W19a::Log.clear();
	Check(Send(box, 0x4E7, 0, 0) == 1 && W19a::Log.empty(), "0x4E7: the variant");
	Check(Send(box, 0x4E6, 0, 0) == 0x55 && Send(box, 0x4E7, 0, 0) == 0, "0x4E7: 0 after 0x4E6 0");
	W19a::Log.clear();

	// Their neighbours go to the old procedure, the state untouched.
	element->SetDrawItemState(1);
	for (unsigned message : {0x6u, 0x9u, 0xEu, 0x10u, 0xEFu, 0xF2u, 0x200u, 0x202u, 0x204u, 0x496u, 0x498u, 0x4E4u,
			 0x4E8u}) {
		Check(Send(box, message, 2, 0) == 0x55, "neighbour: the old procedure's answer");
	}
	Check(W19a::Since(0) == "call 0x4321 w1 0x6 0x2\ncall 0x4321 w1 0x9 0x2\ncall 0x4321 w1 0xE 0x2\n"
							"call 0x4321 w1 0x10 0x2\ncall 0x4321 w1 0xEF 0x2\ncall 0x4321 w1 0xF2 0x2\n"
							"call 0x4321 w1 0x200 0x2\ncall 0x4321 w1 0x202 0x2\ncall 0x4321 w1 0x204 0x2\n"
							"call 0x4321 w1 0x496 0x2\ncall 0x4321 w1 0x498 0x2\ncall 0x4321 w1 0x4E4 0x2\n"
							"call 0x4321 w1 0x4E8 0x2\n"
			&& element->DrawItemState() == 1,
		"the neighbours: the old procedure");
	W19a::Log.clear();

	RulesClass::Instance = savedRules;
	Platform::CallWindowProcHandler = worldCall;
	W25wOd::Uninstall();
}

// The pictures, each filled with its own colour.
struct Picture
{
	char const * Name;
	unsigned short Color;
	BSurface * Surface;
};

Picture pictures[] = {
	{"cue_i.pcx", 0x1111, nullptr},
	{"cce_i.pcx", 0x2222, nullptr},
	{"cce_il.pcx", 0x3333, nullptr},
	{"cce_ir.pcx", 0x4444, nullptr},
};

void LoadPictures()
{
	for (Picture & picture : pictures) {
		picture.Surface = new BSurface(18, 18);
		Fill(*picture.Surface, picture.Color);
		PCX::Entry entry;
		entry.Surface = picture.Surface;
		PCX::Instance.Pictures.Insert(Wstring(picture.Name), entry);
	}
}

void FreePictures()
{
	for (Picture & picture : pictures) {
		PCX::Entry out;
		PCX::Instance.Pictures.Remove(Wstring(picture.Name), &out);
		delete picture.Surface;
		picture.Surface = nullptr;
	}
}

// The screen as the picture `color` at (10, 20), 18 by 18, leaves it on
// the background 0x7BEF.
bool Shows(Surface & screen, unsigned short color)
{
	return PixelAt(screen, 10, 20) == color && PixelAt(screen, 27, 37) == color && PixelAt(screen, 19, 30) == color
		&& PixelAt(screen, 28, 20) == 0x7BEF && PixelAt(screen, 10, 38) == 0x7BEF && PixelAt(screen, 9, 20) == 0x7BEF
		&& PixelAt(screen, 10, 19) == 0x7BEF;
}

void TestPaint()
{
	W25wOd::Reset();
	InstallCalls();
	unsigned const savedText = OwnerDraw::PrimaryTextColor;
	unsigned const savedDisabled = OwnerDraw::DisabledTextColor;
	int const savedAlpha = OwnerDraw::DisabledOverlayAlpha;
	OwnerDraw::PrimaryTextColor = 0x00FFFFFF; // 0xFFFF
	OwnerDraw::DisabledTextColor = 0x000000FF; // red: 0xF800
	OwnerDraw::DisabledOverlayAlpha = 0x80;
	LoadPictures();

	BSurface screen(200, 100);
	Fill(screen, 0x7BEF);
	Surface * const savedAlternate = DSurface::Alternate;
	DSurface::Alternate = &screen;

	W19a::Add(nullptr, "#32770", 0, W19a::Box(0, 0, 200, 100));
	void * const dialog = W19a::Handle(0);
	W19a::Add(dialog, "Button", 0x3, W19a::Box(10, 20, 100, 24));
	void * const box = W19a::Handle(1);
	static BitFont font;
	OwnerDrawDialogElement * const element = W25wOd::Enter(box, 0);
	element->Font = &font;
	element->SetTextBuffer(u"Go");
	OwnerDraw::DialogProcs.Insert(box, std::uintptr_t{0x4321});

	// Unchecked: cue_i at the corner, the text from 0x1A right of it to
	// the rectangle's right and bottom in the text colour; validated, 0,
	// the old procedure not called.
	element->SetDrawItemState(0);
	Check(Send(box, 0xF, 0, 0) == 0 && W19a::Since(0) == "validate w1 all\n", "paint: 0, validated");
	Check(Shows(screen, 0x1111), "paint, unchecked: cue_i");
	Check(Bounds(font, 36, 20, 110, 44) && font.Color == 0xFFFF, "paint: the text's box and colour");
	W19a::Log.clear();

	// Checked (1 only): cce_i; a check of 2 draws unchecked.
	element->SetDrawItemState(1);
	Send(box, 0xF, 0, 0);
	Check(Shows(screen, 0x2222), "paint, checked: cce_i");
	element->SetDrawItemState(2);
	Send(box, 0xF, 0, 0);
	Check(Shows(screen, 0x1111), "paint, check 2: cue_i");

	// UseExtendedArt: by the check and ArtVariant.
	element->SetByte(0xD9, 1);
	struct
	{
		int State;
		unsigned char Variant;
		unsigned short Color;
		char const * What;
	} const art[] = {
		{1, 0, 0x3333, "extended, checked: cce_il"},
		{1, 1, 0x2222, "extended, checked, variant: cce_i"},
		{0, 1, 0x4444, "extended, unchecked, variant: cce_ir"},
		{0, 0, 0x1111, "extended, unchecked: cue_i"},
		{2, 1, 0x4444, "extended, check 2, variant: cce_ir"},
	};
	for (auto const & each : art) {
		element->SetDrawItemState(each.State);
		element->SetByte(0xDA, each.Variant);
		Send(box, 0xF, 0, 0);
		Check(Shows(screen, each.Color), each.What);
	}
	element->SetByte(0xD9, 0);
	element->SetByte(0xDA, 0);
	W19a::Log.clear();

	// Disabled: the picture, then its 18 by 18 blended 0x80 dark (the
	// screen as a twin drawn so); the text in the disabled colour.
	BSurface twin(200, 100);
	Fill(screen, 0x7BEF);
	Fill(twin, 0x7BEF);
	Platform::Set_Window_Long(box, -16, 0x08000003);
	W19a::Log.clear();
	element->SetDrawItemState(1);
	Check(Send(box, 0xF, 0, 0) == 0 && W19a::Since(0) == "validate w1 all\n", "disabled: 0, validated");
	RectangleStruct const place{10, 20, 18, 18};
	RectangleStruct const all{0, 0, 18, 18};
	twin.CopyFromPart(&place, pictures[1].Surface, &all, false, true);
	OwnerDraw::BlendRect(&place, &twin, 0, 0x80);
	Check(Same(screen, twin), "disabled: the screen as the twin, blended");
	Check(PixelAt(screen, 10, 20) != 0x2222 && PixelAt(screen, 27, 37) != 0x2222 && PixelAt(screen, 28, 20) == 0x7BEF,
		"disabled: the picture blended, not past it");
	Check(Bounds(font, 36, 20, 110, 44) && font.Color == 0xF800, "disabled: the text in the disabled colour");
	Platform::Set_Window_Long(box, -16, 0x3);
	W19a::Log.clear();

	// No text: none drawn.
	font.Bounds = LTRBStruct{1, 2, 3, 4};
	element->SetTextBuffer(nullptr);
	Send(box, 0xF, 0, 0);
	Check(Bounds(font, 1, 2, 3, 4), "no text: none drawn");
	W19a::Log.clear();

	// NeedsControlImage: the control's own procedure paints; nothing drawn.
	element->NeedsControlImage = 1;
	Fill(screen, 0x7BEF);
	Check(Send(box, 0xF, 0, 0) == 0x55 && W19a::Since(0) == "call 0x4321 w1 0xF 0x0\n" && PixelAt(screen, 10, 20) == 0x7BEF,
		"NeedsControlImage: the old procedure");
	element->NeedsControlImage = 0;
	W19a::Log.clear();

	if constexpr (Fixes::Enabled) {
		// FIX CheckBoxNoPicture: the picture missing, the rest drawn.
		element->SetTextBuffer(u"Go");
		PCX::Entry out;
		PCX::Instance.Pictures.Remove(Wstring("cue_i.pcx"), &out);
		element->SetDrawItemState(0);
		font.Bounds = LTRBStruct{};
		Check(Send(box, 0xF, 0, 0) == 0 && W19a::Since(0) == "validate w1 all\n" && PixelAt(screen, 10, 20) == 0x7BEF
				&& Bounds(font, 36, 20, 110, 44),
			"FIX CheckBoxNoPicture: no picture, the text drawn");
		PCX::Instance.Pictures.Insert(Wstring("cue_i.pcx"), out);
		W19a::Log.clear();
	}

	FreePictures();
	DSurface::Alternate = savedAlternate;
	OwnerDraw::PrimaryTextColor = savedText;
	OwnerDraw::DisabledTextColor = savedDisabled;
	OwnerDraw::DisabledOverlayAlpha = savedAlpha;
	Platform::CallWindowProcHandler = worldCall;
	W25wOd::Uninstall();
}

} // namespace

int main()
{
	TestMessages();
	TestPaint();
	if (W25wOd::Failures != 0) {
		std::printf("%d failure(s)\n", W25wOd::Failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
