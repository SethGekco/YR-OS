// The owner-drawn auto radio button's window procedure (0x616980; wave 26,
// w26c15). Expected values by hand from the disassembly: the messages'
// answers and calls (the check kept in the element's state, +0xE8); for
// WM_PAINT the pieces' places (the box's top plus the box's height less
// the art's halved toward zero, 2 lower checked; the middle tiled from 7
// in over the width less 10, the right piece 10 from the right end), the
// text's box (BitFont's bounds: from the box's left and one below the
// pieces' top to 2 short of the right end and of the pieces' top plus the
// left piece's height; 2 right and 4 down checked) and colour, checked
// pixel by pixel by hand and against a twin surface the same verified
// helpers draw on in the executable's order (XSurface's CopyFromPart
// 0x7BBB90, TileToSurface 0x6BA3E0, BlendRect 0x621B80). The click
// (VocClass::PlayGlobal) cannot be heard here: RulesClass is there so the
// read does not fault. A window not in Dialogs faults in the executable:
// only the FIX build sends it one.
// VERIFIES 0x616980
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

std::intptr_t Send(void * button, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return OwnerDraw::AutoRadioButtonHandlerProc(button, message, wParam, lParam);
}

// The world's CallWindowProc (it logs) with answers of its own: 0x55 for
// WM_LBUTTONUP, `CheckAnswer` for BM_GETCHECK.
std::intptr_t (*worldCall)(std::uintptr_t, void *, unsigned, std::uintptr_t, std::intptr_t) = nullptr;
std::intptr_t CheckAnswer = 0;

void InstallCalls()
{
	worldCall = Platform::CallWindowProcHandler;
	Platform::CallWindowProcHandler = [](std::uintptr_t procedure, void * window, unsigned message,
		std::uintptr_t wParam, std::intptr_t lParam) -> std::intptr_t {
		std::intptr_t const answer = worldCall(procedure, window, message, wParam, lParam);
		if (message == 0x202) {
			return 0x55;
		}
		if (message == 0xF0) {
			return CheckAnswer;
		}
		return answer;
	};
	Platform::LockWindowUpdateHandler = [](void * window) {
		W19a::Log.push_back("lock " + W19a::Name(window));
		return 1;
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
	W19a::Add(dialog, "Button", 0x9, W19a::Box(10, 20, 60, 28));
	void * const button = W19a::Handle(1);
	OwnerDrawDialogElement * const element = W25wOd::Enter(button, 0);

	// Without an old procedure: 0 is called.
	Check(Send(button, 0x200, 7, 0) == 0 && W19a::Since(0) == "call 0x0 w1 0x200 0x7\n", "no old procedure: 0 called");
	W19a::Log.clear();
	OwnerDraw::DialogProcs.Insert(button, std::uintptr_t{0x4321});

	// BM_GETCHECK: the state, nothing else.
	element->SetDrawItemState(5);
	Check(Send(button, 0xF0, 0, 0) == 5 && W19a::Log.empty(), "BM_GETCHECK: the state");
	element->SetDrawItemState(-2);
	Check(Send(button, 0xF0, 0, 0) == -2 && W19a::Log.empty(), "BM_GETCHECK: negative as it is");

	// BM_SETCHECK: kept, invalidated (erased), the old procedure.
	Send(button, 0xF1, 1, 0);
	Check(element->DrawItemState() == 1 && W19a::Since(0) == "invalidate w1 all 1\ncall 0x4321 w1 0xF1 0x1\n",
		"BM_SETCHECK 1");
	W19a::Log.clear();
	Send(button, 0xF1, 0, 0);
	Check(element->DrawItemState() == 0 && W19a::Since(0) == "invalidate w1 all 1\ncall 0x4321 w1 0xF1 0x0\n",
		"BM_SETCHECK 0");
	W19a::Log.clear();

	// The mouse button down on an unchecked button: checked, invalidated
	// (erased), the click, the old procedure; on a checked one 0 and
	// nothing.
	Check(Send(button, 0x201, 1, 0) == 0 && element->DrawItemState() == 1
			&& W19a::Since(0) == "invalidate w1 all 1\ncall 0x4321 w1 0x201 0x1\n",
		"WM_LBUTTONDOWN, unchecked: checked");
	W19a::Log.clear();
	Check(Send(button, 0x201, 1, 0) == 0 && Send(button, 0x203, 1, 0) == 0 && W19a::Log.empty()
			&& element->DrawItemState() == 1,
		"WM_LBUTTONDOWN, WM_LBUTTONDBLCLK, checked: 0");
	element->SetDrawItemState(2); // any nonzero state is checked here
	Check(Send(button, 0x201, 1, 0) == 0 && W19a::Log.empty() && element->DrawItemState() == 2, "state 2: 0");
	element->SetDrawItemState(0);
	Send(button, 0x203, 4, 0);
	Check(element->DrawItemState() == 1 && W19a::Since(0) == "invalidate w1 all 1\ncall 0x4321 w1 0x203 0x4\n",
		"WM_LBUTTONDBLCLK, unchecked: checked");
	W19a::Log.clear();

	// The mouse button up: the parent's drawing locked around the old
	// procedure, whose answer is answered.
	Check(Send(button, 0x202, 3, 0) == 0x55 && W19a::Since(0) == "lock w0\ncall 0x4321 w1 0x202 0x3\nlock null\n",
		"WM_LBUTTONUP: locked, the old procedure's answer");
	W19a::Log.clear();

	// 0x497: the state from the old procedure's BM_GETCHECK, then 0x497 to
	// it.
	CheckAnswer = 1;
	element->SetDrawItemState(0);
	Check(Send(button, 0x497, 9, 0) == 0 && element->DrawItemState() == 1
			&& W19a::Since(0) == "call 0x4321 w1 0xF0 0x0\ncall 0x4321 w1 0x497 0x9\n",
		"0x497: the old procedure's check");
	W19a::Log.clear();
	CheckAnswer = 0;
	Send(button, 0x497, 0, 0);
	Check(element->DrawItemState() == 0, "0x497: unchecked");
	W19a::Log.clear();

	// Their neighbours go to the old procedure, the state untouched.
	element->SetDrawItemState(1);
	for (unsigned message : {0xEu, 0x10u, 0xEFu, 0xF2u, 0x200u, 0x204u, 0x496u, 0x498u}) {
		Send(button, message, 2, 0);
	}
	Check(W19a::Since(0) == "call 0x4321 w1 0xE 0x2\ncall 0x4321 w1 0x10 0x2\ncall 0x4321 w1 0xEF 0x2\n"
							"call 0x4321 w1 0xF2 0x2\ncall 0x4321 w1 0x200 0x2\ncall 0x4321 w1 0x204 0x2\n"
							"call 0x4321 w1 0x496 0x2\ncall 0x4321 w1 0x498 0x2\n"
			&& element->DrawItemState() == 1,
		"the neighbours: the old procedure");
	W19a::Log.clear();

	if constexpr (Fixes::Enabled) {
		// FIX AutoRadioButtonNoElement: a window not in Dialogs, every
		// message to the old procedure.
		W19a::Add(dialog, "Button", 0x9, W19a::Box(10, 60, 60, 28));
		void * const stray = W19a::Handle(2);
		OwnerDraw::DialogProcs.Insert(stray, std::uintptr_t{0x99});
		Check(Send(stray, 0xF0, 0, 0) == 0 && Send(stray, 0xF, 0, 0) == 0
				&& W19a::Since(0) == "call 0x99 w2 0xF0 0x0\ncall 0x99 w2 0xF 0x0\n",
			"FIX AutoRadioButtonNoElement: the old procedure");
		W19a::Log.clear();
	}

	RulesClass::Instance = savedRules;
	Platform::CallWindowProcHandler = worldCall;
	W25wOd::Uninstall();
}

// The pictures of the PCX pieces, each filled with its own colour.
struct Piece
{
	char const * Name;
	int Width;
	int Height;
	unsigned short Color;
	BSurface * Surface;
};

Piece pieces[] = {
	{"bue_li24.pcx", 7, 20, 0x2222, nullptr},  // 20 high: the text's box takes it
	{"bue_mi24.pcx", 4, 24, 0x1111, nullptr},
	{"bue_ri24.pcx", 10, 24, 0x3333, nullptr},
	{"bde_li24.pcx", 7, 24, 0x4444, nullptr},
	{"bde_mi24.pcx", 4, 24, 0x5555, nullptr},
	{"bde_ri24.pcx", 10, 22, 0x6666, nullptr}, // 22 high: copied at its own height
	{"bue_li30.pcx", 7, 30, 0x0707, nullptr},
	{"bue_mi30.pcx", 4, 30, 0x0808, nullptr},
	{"bue_ri30.pcx", 10, 30, 0x0909, nullptr},
};

BSurface * PieceOf(char const * name)
{
	for (Piece & piece : pieces) {
		if (std::strcmp(piece.Name, name) == 0) {
			return piece.Surface;
		}
	}
	return nullptr;
}

void LoadPieces()
{
	for (Piece & piece : pieces) {
		piece.Surface = new BSurface(piece.Width, piece.Height);
		Fill(*piece.Surface, piece.Color);
		PCX::Entry entry;
		entry.Surface = piece.Surface;
		PCX::Instance.Pictures.Insert(Wstring(piece.Name), entry);
	}
}

void FreePieces()
{
	for (Piece & piece : pieces) {
		PCX::Entry out;
		PCX::Instance.Pictures.Remove(Wstring(piece.Name), &out);
		delete piece.Surface;
		piece.Surface = nullptr;
	}
}

// The executable's drawing of the pieces on the twin: the picture put
// back, the left piece at the art's height, the middle tiled, the right
// piece at its own height; the box's left, the pieces' top and the width.
void DrawPiecesTwin(Surface & twin, Surface & picture, RectangleStruct const & under, char letter, int art, int x,
	int y, int width)
{
	RectangleStruct const all{0, 0, under.Width, under.Height};
	twin.CopyFromPart(&under, &picture, &all, false, true);
	char name[0x28];
	std::snprintf(name, sizeof name, "b%ce_li%d.pcx", letter, art);
	RectangleStruct const leftPlace{x, y, 7, art};
	RectangleStruct const leftAll{0, 0, 7, art};
	twin.CopyFromPart(&leftPlace, PieceOf(name), &leftAll, false, true);
	std::snprintf(name, sizeof name, "b%ce_mi%d.pcx", letter, art);
	BSurface * const middle = PieceOf(name);
	RectangleStruct const tile{x + 7, y, width - 10, middle->GetHeight()};
	PCX::Instance.TileToSurface(&tile, &twin, middle, 0, 0);
	std::snprintf(name, sizeof name, "b%ce_ri%d.pcx", letter, art);
	BSurface * const right = PieceOf(name);
	RectangleStruct const rightPlace{x + width - 10, y, 10, right->GetHeight()};
	RectangleStruct const rightAll{0, 0, 10, right->GetHeight()};
	twin.CopyFromPart(&rightPlace, right, &rightAll, false, true);
}

void TestPiecesPaint()
{
	W25wOd::Reset();
	unsigned const savedText = OwnerDraw::PrimaryTextColor;
	OwnerDraw::PrimaryTextColor = 0x00FFFFFF; // 0xFFFF
	char const savedVariant = OwnerDraw::ButtonSliceVariant;
	OwnerDraw::ButtonSliceVariant = 'x';
	LoadPieces();

	BSurface screen(200, 100);
	BSurface twin(200, 100);
	Fill(screen, 0x7BEF);
	Fill(twin, 0x7BEF);
	Surface * const savedAlternate = DSurface::Alternate;
	DSurface::Alternate = &screen;

	W19a::Add(nullptr, "#32770", 0, W19a::Box(0, 0, 200, 100));
	void * const dialog = W19a::Handle(0);
	W19a::Add(dialog, "Button", 0x9, W19a::Box(10, 20, 60, 28));
	void * const button = W19a::Handle(1);
	W19a::Add(dialog, "Button", 0x9, W19a::Box(100, 10, 80, 30));
	void * const tall = W19a::Handle(2);
	W19a::Add(dialog, "Button", 0x9, W19a::Box(100, 60, 50, 21));
	void * const low = W19a::Handle(3);
	static BitFont font;
	for (void * const window : {button, tall, low}) {
		OwnerDrawDialogElement * const element = W25wOd::Enter(window, 0);
		element->Font = &font;
		element->SetTextBuffer(u"Go");
	}
	OwnerDraw::DialogProcs.Insert(button, std::uintptr_t{0x4321});
	int const count = OwnerDraw::CacheSurfaceCount;

	// Unchecked, 28 high: the art 24 high (30 is more), 2 down. The
	// picture of the screen under the button (61 by 29) made, put back
	// (the window invalidated, not erased), then the pieces at
	// 20 + (28 - 24) / 2 = 22; the old procedure not called.
	Check(Send(button, 0xF, 0, 0) == 0 && W19a::Since(0) == "invalidate w1 all 0\nvalidate w1 all\n",
		"pieces, unchecked: 0, put back, validated");
	OwnerDrawDialogElement * element = OwnerDraw::Dialogs.Find(button);
	Surface * const picture = element->CacheSurface;
	Check(picture != nullptr && picture->GetWidth() == 61 && picture->GetHeight() == 29
			&& OwnerDraw::CacheSurfaceCount == count + 1,
		"pieces: the picture made at the client area's size plus one");
	Check(OwnerDraw::ButtonSliceVariant == 'x', "pieces: the push button's letter untouched");
	RectangleStruct const under{10, 20, 61, 29};
	DrawPiecesTwin(twin, *picture, under, 'u', 24, 10, 22, 60);
	Check(Same(screen, twin), "pieces, unchecked: the screen as the twin");
	// By hand: the left piece from 10 (rows 22 to 41: its 20 rows of
	// colour, the art's 24 copied), the middle from 17 to 66 (3 columns
	// under the right piece), the right piece from 60 to 69, rows 22 on.
	Check(PixelAt(screen, 10, 22) == 0x2222 && PixelAt(screen, 16, 41) == 0x2222 && PixelAt(screen, 17, 22) == 0x1111
			&& PixelAt(screen, 59, 45) == 0x1111 && PixelAt(screen, 60, 22) == 0x3333 && PixelAt(screen, 69, 45) == 0x3333
			&& PixelAt(screen, 66, 30) == 0x3333 && PixelAt(screen, 10, 21) == 0x7BEF && PixelAt(screen, 70, 30) == 0x7BEF
			&& PixelAt(screen, 17, 46) == 0x7BEF,
		"pieces, unchecked: the places");
	// The text: from the box's left, one below the pieces' top (23), to 2
	// short of the right end (68) and to 22 + 20 - 2 = 40 (the left
	// piece's height, quirk kept).
	Check(Bounds(font, 10, 23, 68, 40) && font.Color == 0xFFFF, "pieces, unchecked: the text's box and colour");

	// Checked: 'd', 2 lower (24), the text 2 right and 4 down; the left
	// piece 24 high; the right piece 22 high at its own height.
	element->SetDrawItemState(1);
	W19a::Log.clear();
	Send(button, 0xF, 0, 0);
	Check(W19a::Since(0) == "invalidate w1 all 0\nvalidate w1 all\n", "pieces, checked: put back, validated");
	Check(OwnerDraw::Dialogs.Find(button)->CacheSurface == picture && OwnerDraw::CacheSurfaceCount == count + 1,
		"pieces, checked: the picture kept");
	DrawPiecesTwin(twin, *picture, under, 'd', 24, 10, 24, 60);
	Check(Same(screen, twin), "pieces, checked: the screen as the twin");
	Check(PixelAt(screen, 10, 23) == 0x7BEF && PixelAt(screen, 10, 24) == 0x4444 && PixelAt(screen, 17, 47) == 0x5555
			&& PixelAt(screen, 60, 24) == 0x6666 && PixelAt(screen, 69, 45) == 0x6666 && PixelAt(screen, 66, 46) == 0x5555
			&& PixelAt(screen, 69, 46) == 0x7BEF && PixelAt(screen, 69, 48) == 0x7BEF,
		"pieces, checked: the places (the picture put back first)");
	Check(Bounds(font, 12, 29, 68, 46) && font.Color == 0xFFFF, "pieces, checked: the text's box");

	// Checked and disabled: drawn up (the 'u' pieces) but still 2 lower,
	// the text as checked (the 'u' left piece 20 high) in the text colour,
	// then the box blended 0x80 dark.
	Platform::Set_Window_Long(button, -16, 0x08000009);
	W19a::Log.clear();
	Send(button, 0xF, 0, 0);
	Check(W19a::Since(0) == "invalidate w1 all 0\nvalidate w1 all\n", "pieces, disabled: put back, validated");
	DrawPiecesTwin(twin, *picture, under, 'u', 24, 10, 24, 60);
	RectangleStruct const whole{10, 20, 60, 28};
	OwnerDraw::BlendRect(&whole, &twin, 0, 0x80);
	Check(Same(screen, twin), "pieces, disabled: the screen as the twin, blended");
	Check(PixelAt(screen, 10, 24) != 0x2222 && PixelAt(screen, 70, 30) == 0x7BEF && PixelAt(screen, 69, 47) != 0x3333,
		"pieces, disabled: the box blended, not past it");
	Check(Bounds(font, 12, 29, 68, 42) && font.Color == 0xFFFF, "pieces, disabled: the text in the text colour");
	Platform::Set_Window_Long(button, -16, 0x9);
	element->SetDrawItemState(0);

	// 30 high: the 30-high art at the box's top; the text to 10 + 30 - 2.
	W19a::Log.clear();
	Send(tall, 0xF, 0, 0);
	Check(W19a::Since(0) == "invalidate w2 all 0\nvalidate w2 all\n" && OwnerDraw::CacheSurfaceCount == count + 2,
		"pieces, 30 high: a picture of its own");
	Check(PixelAt(screen, 100, 10) == 0x0707 && PixelAt(screen, 106, 39) == 0x0707 && PixelAt(screen, 107, 10) == 0x0808
			&& PixelAt(screen, 169, 39) == 0x0808 && PixelAt(screen, 170, 10) == 0x0909 && PixelAt(screen, 179, 39) == 0x0909
			&& PixelAt(screen, 100, 9) == 0x7BEF && PixelAt(screen, 180, 20) == 0x7BEF,
		"pieces, 30 high: the 30-high art");
	Check(Bounds(font, 100, 11, 178, 38), "pieces, 30 high: the text's box");

	// 21 high: the 24-high art, (21 - 24) / 2 toward zero: one up (59).
	Send(low, 0xF, 0, 0);
	Check(PixelAt(screen, 100, 59) == 0x2222 && PixelAt(screen, 100, 58) == 0x7BEF && PixelAt(screen, 107, 82) == 0x1111
			&& PixelAt(screen, 140, 59) == 0x3333,
		"pieces, 21 high: one up");
	Check(Bounds(font, 100, 60, 148, 77), "pieces, 21 high: the text's box");

	// No text: nothing drawn for it.
	font.Bounds = LTRBStruct{1, 2, 3, 4};
	OwnerDraw::Dialogs.Find(low)->SetTextBuffer(nullptr);
	Send(low, 0xF, 0, 0);
	Check(Bounds(font, 1, 2, 3, 4), "pieces, no text: none drawn");

	if constexpr (Fixes::Enabled) {
		// FIX AutoRadioButtonNoPicture: a missing piece is left out, the
		// text taking the art's height.
		OwnerDraw::Dialogs.Find(low)->SetTextBuffer(u"Go");
		PCX::Entry out;
		PCX::Instance.Pictures.Remove(Wstring("bue_li24.pcx"), &out);
		PCX::Instance.Pictures.Remove(Wstring("bue_mi24.pcx"), &out);
		PCX::Instance.Pictures.Remove(Wstring("bue_ri24.pcx"), &out);
		W19a::Log.clear();
		Check(Send(low, 0xF, 0, 0) == 0 && W19a::Since(0) == "invalidate w3 all 0\nvalidate w3 all\n",
			"FIX AutoRadioButtonNoPicture: drawn");
		Check(PixelAt(screen, 100, 60) == 0x7BEF && PixelAt(screen, 110, 60) == 0x7BEF && PixelAt(screen, 145, 60) == 0x7BEF,
			"FIX AutoRadioButtonNoPicture: the pieces left out (the picture put back)");
		Check(Bounds(font, 100, 60, 148, 81), "FIX AutoRadioButtonNoPicture: the text to 59 + 24 - 2");
	}

	for (void * const window : {button, tall, low}) {
		OwnerDrawDialogElement * const entry = OwnerDraw::Dialogs.Find(window);
		delete entry->CacheSurface;
		entry->CacheSurface = nullptr;
	}
	OwnerDraw::CacheSurfaceCount = count;
	FreePieces();
	DSurface::Alternate = savedAlternate;
	OwnerDraw::PrimaryTextColor = savedText;
	OwnerDraw::ButtonSliceVariant = savedVariant;
	W25wOd::Uninstall();
}

void TestImagePaint()
{
	W25wOd::Reset();
	unsigned const savedText = OwnerDraw::PrimaryTextColor;
	OwnerDraw::PrimaryTextColor = 0x00FFFFFF;
	BSurface screen(200, 100);
	BSurface twin(200, 100);
	Fill(screen, 0x7BEF);
	Fill(twin, 0x7BEF);
	Surface * const savedAlternate = DSurface::Alternate;
	DSurface::Alternate = &screen;
	BSurface up(60, 28);
	BSurface down(60, 28);
	Fill(up, 0x5A5A);
	Fill(down, 0x2525);

	W19a::Add(nullptr, "#32770", 0, W19a::Box(0, 0, 200, 100));
	W19a::Add(W19a::Handle(0), "Button", 0x9, W19a::Box(10, 20, 60, 28));
	void * const button = W19a::Handle(1);
	OwnerDrawDialogElement * const element = W25wOd::Enter(button, 0);
	static BitFont font;
	element->Font = &font;
	element->SetTextBuffer(u"Go");
	element->ControlImage = &up;
	element->Value018 = reinterpret_cast<std::intptr_t>(&down);
	font.Bounds = LTRBStruct{1, 2, 3, 4};
	int const count = OwnerDraw::CacheSurfaceCount;

	// The image over the box; the picture made but not put back (no
	// invalidate); no text.
	Check(Send(button, 0xF, 0, 0) == 0 && W19a::Since(0) == "validate w1 all\n", "image: validated only");
	Check(element->CacheSurface != nullptr && OwnerDraw::CacheSurfaceCount == count + 1, "image: the picture made");
	Check(PixelAt(screen, 10, 20) == 0x5A5A && PixelAt(screen, 69, 47) == 0x5A5A && PixelAt(screen, 70, 47) == 0x7BEF
			&& PixelAt(screen, 10, 48) == 0x7BEF && PixelAt(screen, 9, 20) == 0x7BEF,
		"image: over the box");
	Check(Bounds(font, 1, 2, 3, 4), "image: no text");
	// Checked: the checked image (+0x18); without one, the image.
	element->SetDrawItemState(1);
	Send(button, 0xF, 0, 0);
	Check(PixelAt(screen, 10, 20) == 0x2525 && PixelAt(screen, 69, 47) == 0x2525, "image, checked: the checked image");
	element->Value018 = 0;
	Send(button, 0xF, 0, 0);
	Check(PixelAt(screen, 10, 20) == 0x5A5A, "image, checked without a checked image: the image");
	// Disabled: the image, then blended.
	element->SetDrawItemState(0);
	Platform::Set_Window_Long(button, -16, 0x08000009);
	Send(button, 0xF, 0, 0);
	RectangleStruct const whole{10, 20, 60, 28};
	RectangleStruct const all{0, 0, 60, 28};
	twin.CopyFromPart(&whole, &up, &all, false, true);
	OwnerDraw::BlendRect(&whole, &twin, 0, 0x80);
	Check(Same(screen, twin) && PixelAt(screen, 10, 20) != 0x5A5A, "image, disabled: blended");
	Check(Bounds(font, 1, 2, 3, 4), "image, disabled: no text");

	delete element->CacheSurface;
	element->CacheSurface = nullptr;
	element->ControlImage = nullptr;
	OwnerDraw::CacheSurfaceCount = count;
	DSurface::Alternate = savedAlternate;
	OwnerDraw::PrimaryTextColor = savedText;
	W25wOd::Uninstall();
}

} // namespace

int main()
{
	TestMessages();
	TestPiecesPaint();
	TestImagePaint();
	if (W25wOd::Failures != 0) {
		std::printf("%d failure(s)\n", W25wOd::Failures);
		return 1;
	}
	std::printf("w26c15_ownerdrawradio: ok\n");
	return 0;
}
