// The owner-drawn push button's window procedure (wave 26, w26c08).
// Expected values by hand from the disassembly: the messages' answers and
// calls; for WM_PAINT the pieces' places (the box less the art's height
// halved toward zero, 2 lower pressed; the middle tiled from 7 in over the
// width less 10, the right piece 10 from the right end), the text's box
// (BitFont's bounds) and colour (a 5-6-5 pixel), checked pixel by pixel
// by hand and against a twin surface the same verified helpers draw on in
// the executable's order (XSurface's CopyFromPart 0x7BBB90, TileToSurface
// 0x6BA3E0, BlendRect 0x621B80). Shapes are drawn through the converted
// CC_Draw_Shape with converts whose blitters record where each frame's
// pixel went (as w19a_dialogpaint_test does). The clicks
// (VocClass::PlayGlobal) cannot be heard here: RulesClass is there so the
// reads do not fault.
// VERIFIES 0x612B70
#include "w25w_od_world.h"

#include "bitfont/bitfont.h"
#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "graphics/blitters.h"
#include "graphics/shpstruct.h"
#include "platform/windowops.h"
#include "platform/wintimer.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "ui/pcx.h"

#include <cstring>
#include <vector>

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
	return OwnerDraw::OwnerDrawButtonHandlerProc(button, message, wParam, lParam);
}

// ---- recorded shapes (as w19a_dialogpaint_test) ------------------------------

constexpr int Frames = 8;
constexpr int PixelBase = 0x200;
constexpr int ShapeCount = 3;

// A shape of 8 one-pixel frames, each frame's pixel at its own offset.
struct TestShape
{
	TestShape()
	{
		SHPStruct * const shape = Shape();
		shape->Type = 0;
		shape->Width = 1;
		shape->Height = 1;
		shape->Frames = Frames;
		for (int i = 0; i < Frames; ++i) {
			SHPFrame * const frame = SHPStruct::FrameHeader(shape, i);
			frame->Left = 0;
			frame->Top = 0;
			frame->Width = 1;
			frame->Height = 1;
			frame->Flags = 0;
			frame->Offset = PixelBase + i;
			Bytes[PixelBase + i] = static_cast<unsigned char>(i + 1);
		}
	}
	SHPStruct * Shape() { return reinterpret_cast<SHPStruct *>(Bytes); }
	alignas(8) unsigned char Bytes[PixelBase + Frames] = {};
};

TestShape shapes[ShapeCount];

struct Draw
{
	int Shape;
	int Frame;
	int X;
	int Y;
	int Convert;
};

std::vector<Draw> draws;
BSurface * target = nullptr;

struct Recorder final : Blitter
{
	explicit Recorder(int convert) : Convert(convert) {}
	void Note(void * dst, unsigned char * src)
	{
		auto * const base = static_cast<unsigned char *>(target->Buffer.Block);
		int const at = static_cast<int>(static_cast<unsigned char *>(dst) - base);
		int const pitch = target->GetPitch();
		int const x = (at % pitch) / target->GetBytesPerPixel();
		int const y = at / pitch;
		for (int s = 0; s < ShapeCount; ++s) {
			int const frame = static_cast<int>(src - shapes[s].Bytes) - PixelBase;
			if (frame >= 0 && frame < Frames) {
				draws.push_back(Draw{s, frame, x, y, Convert});
				return;
			}
		}
		draws.push_back(Draw{-1, -1, x, y, Convert});
	}
	void Blit_Copy(void * dst, unsigned char * src, int, int, unsigned short *, unsigned short *, int, int) override
	{
		Note(dst, src);
	}
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int, int, unsigned short *, unsigned short *, int, int,
		unsigned short) override
	{
		Note(dst, src);
	}
	void Blit_Move(void * dst, unsigned char * src, int, int, unsigned short *, unsigned short *, int) override
	{
		Note(dst, src);
	}
	void Blit_Move_Tinted(void * dst, unsigned char * src, int, int, unsigned short *, unsigned short *, int,
		unsigned short) override
	{
		Note(dst, src);
	}
	int Convert;
};

// A ConvertClass whose blitters are all one recorder.
struct Palette
{
	explicit Palette(int id) : Blit(id), Convert(BytePalette{}, BytePalette{}, &Screen, 1, true)
	{
		for (Blitter *& entry : Convert.Blitters) {
			entry = &Blit;
		}
		for (RLEBlitter *& entry : Convert.RLEBlitters) {
			entry = nullptr;
		}
	}
	~Palette()
	{
		for (Blitter *& entry : Convert.Blitters) {
			entry = nullptr;
		}
	}
	Recorder Blit;
	BSurface Screen{1, 1, 1, nullptr};
	ConvertClass Convert;
};

bool Is(Draw const & draw, int shape, int frame, int x, int y, int convert)
{
	return draw.Shape == shape && draw.Frame == frame && draw.X == x && draw.Y == y && draw.Convert == convert;
}

// ---- the cases ---------------------------------------------------------------

void TestInitialValues()
{
	using OwnerDraw::ButtonDisabledColor;
	using OwnerDraw::ButtonDisabledSide0Color;
	using OwnerDraw::ButtonDisabledSide1Color;
	using OwnerDraw::ButtonDisabledSideOtherColor;
	Check(OwnerDraw::ButtonSliceVariant == 'u', "ButtonSliceVariant: 'u' in .data");
	Check(ButtonDisabledColor.R == 0x48 && ButtonDisabledColor.G == 0 && ButtonDisabledColor.B == 0,
		"ButtonDisabledColor: 0x72A8C0's");
	Check(ButtonDisabledSide0Color.R == 0 && ButtonDisabledSide0Color.G == 0x52 && ButtonDisabledSide0Color.B == 0x75,
		"ButtonDisabledSide0Color: 0x72A8E0's");
	Check(ButtonDisabledSide1Color.R == 0x48 && ButtonDisabledSide1Color.G == 0 && ButtonDisabledSide1Color.B == 0,
		"ButtonDisabledSide1Color: 0x72A900's");
	Check(ButtonDisabledSideOtherColor.R == 0x48 && ButtonDisabledSideOtherColor.G == 0
			&& ButtonDisabledSideOtherColor.B == 0,
		"ButtonDisabledSideOtherColor: 0x72A920's");
}

void TestMessages()
{
	W25wOd::Reset();
	static RulesClass rules;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	W19a::Add(nullptr, "#32770", 0, W19a::Box(0, 0, 200, 100));
	void * const dialog = W19a::Handle(0);
	W19a::Add(dialog, "Button", 0xB, W19a::Box(10, 20, 60, 28));
	void * const button = W19a::Handle(1);

	// Not in Dialogs: every message to the old procedure (none: 0).
	Check(Send(button, 0x201, 1, 0) == 0 && W19a::Since(0) == "call 0x0 w1 0x201 0x1\n",
		"not in Dialogs: the old procedure");
	W19a::Log.clear();
	Check(Send(button, 0xF, 0, 0) == 0 && W19a::Since(0) == "call 0x0 w1 0xF 0x0\n",
		"not in Dialogs: WM_PAINT to the old procedure");
	W19a::Log.clear();
	OwnerDrawDialogElement * const element = W25wOd::Enter(button, 0);
	OwnerDraw::DialogProcs.Insert(button, std::uintptr_t{0x4321});

	// WM_ACTIVATE, WM_KILLFOCUS, WM_MOUSEACTIVATE: 0, nothing else.
	Check(Send(button, 0x6, 1, 0) == 0 && Send(button, 0x8, 1, 0) == 0 && Send(button, 0x21, 1, 0) == 0
			&& W19a::Log.empty(),
		"6, 8, 0x21: 0");
	// Their neighbours in the table go to the old procedure.
	Send(button, 0x7, 2, 0);
	Send(button, 0x5, 3, 0);
	Send(button, 0x22, 4, 0);
	Send(button, 0x112, 5, 0);
	Check(W19a::Since(0) == "call 0x4321 w1 0x7 0x2\ncall 0x4321 w1 0x5 0x3\ncall 0x4321 w1 0x22 0x4\n"
							"call 0x4321 w1 0x112 0x5\n",
		"5, 7, 0x22, 0x112: the old procedure");
	W19a::Log.clear();

	// WM_TIMER: the other look flipped, the window invalidated (erased),
	// then the old procedure.
	Send(button, 0x113, 0, 0);
	Check(element->Byte(0xC5) == 1 && W19a::Since(0) == "invalidate w1 all 1\ncall 0x4321 w1 0x113 0x0\n",
		"WM_TIMER: on");
	W19a::Log.clear();
	Send(button, 0x113, 0, 0);
	Check(element->Byte(0xC5) == 0 && W19a::Since(0) == "invalidate w1 all 1\ncall 0x4321 w1 0x113 0x0\n",
		"WM_TIMER: off");
	W19a::Log.clear();

	// The mouse button: 0 while SkipDraw is set, else the sound and the
	// old procedure.
	element->SetSkipDraw(true);
	Check(Send(button, 0x201, 1, 0) == 0 && Send(button, 0x203, 1, 0) == 0 && W19a::Log.empty(),
		"WM_LBUTTONDOWN, SkipDraw: 0");
	element->SetSkipDraw(false);
	Send(button, 0x201, 1, 0);
	Send(button, 0x203, 1, 0);
	Check(W19a::Since(0) == "call 0x4321 w1 0x201 0x1\ncall 0x4321 w1 0x203 0x1\n",
		"WM_LBUTTONDOWN, WM_LBUTTONDBLCLK: the old procedure");
	W19a::Log.clear();
	Send(button, 0x202, 0, 0);
	Check(W19a::Since(0) == "call 0x4321 w1 0x202 0x0\n", "WM_LBUTTONUP: the old procedure");
	W19a::Log.clear();

	// WW_BUTTON_SETANIMATED 1: the flash's timer set once.
	int const sets = Platform::Timer_Sets;
	int const kills = Platform::Timer_Kills;
	Send(button, 0x4DC, 0, 1);
	Check(element->Byte(0xC4) == 1 && Platform::Timer_Sets == sets + 1 && Platform::Timer_Running
			&& Platform::Timer_Window == button && Platform::Timer_ID == 0 && Platform::Timer_Delay == 1000
			&& W19a::Since(0) == "call 0x4321 w1 0x4DC 0x0\n",
		"0x4DC 1: the timer set");
	W19a::Log.clear();
	Send(button, 0x4DC, 0, 1);
	Check(element->Byte(0xC4) == 1 && Platform::Timer_Sets == sets + 1 && W19a::Since(0) == "call 0x4321 w1 0x4DC 0x0\n",
		"0x4DC 1 again: not set twice");
	W19a::Log.clear();
	// Any other lParam: the flash stopped.
	element->SetByte(0xC5, 1);
	Send(button, 0x4DC, 0, 2);
	Check(element->Byte(0xC4) == 0 && element->Byte(0xC5) == 0 && Platform::Timer_Kills == kills + 1
			&& !Platform::Timer_Running && W19a::Since(0) == "invalidate w1 all 1\ncall 0x4321 w1 0x4DC 0x0\n",
		"0x4DC 2: the timer killed, redrawn");
	W19a::Log.clear();
	element->SetByte(0xC5, 1);
	Send(button, 0x4DC, 0, 0);
	Check(element->Byte(0xC5) == 1 && Platform::Timer_Kills == kills + 1 && W19a::Since(0) == "call 0x4321 w1 0x4DC 0x0\n",
		"0x4DC 0, not flashing: nothing");
	element->SetByte(0xC5, 0);
	W19a::Log.clear();

	// WM_PAINT while SkipDraw is set: validated, nothing made.
	element->SetSkipDraw(true);
	Check(Send(button, 0xF, 0, 0) == 0 && W19a::Since(0) == "validate w1 all\n" && element->CacheSurface == nullptr,
		"WM_PAINT, SkipDraw: validated only");
	element->SetSkipDraw(false);

	RulesClass::Instance = savedRules;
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
	{"bde_ri24.pcx", 10, 24, 0x6666, nullptr},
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
// piece at its own height; the box (x, y, width) as moved.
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
	static RulesClass rules;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	unsigned const savedText = OwnerDraw::PrimaryTextColor;
	OwnerDraw::PrimaryTextColor = 0x00FFFFFF; // 0xFFFF
	char const savedVariant = OwnerDraw::ButtonSliceVariant;
	OwnerDraw::ButtonSliceVariant = 'u';
	LoadPieces();

	BSurface screen(200, 100);
	BSurface twin(200, 100);
	Fill(screen, 0x7BEF);
	Fill(twin, 0x7BEF);
	Surface * const savedAlternate = DSurface::Alternate;
	DSurface::Alternate = &screen;

	W19a::Add(nullptr, "#32770", 0, W19a::Box(0, 0, 200, 100));
	void * const dialog = W19a::Handle(0);
	W19a::Add(dialog, "Button", 0xB, W19a::Box(10, 20, 60, 28));
	void * const button = W19a::Handle(1);
	W19a::Add(dialog, "Button", 0xB, W19a::Box(100, 10, 80, 30));
	void * const tall = W19a::Handle(2);
	W19a::Add(dialog, "Button", 0xB, W19a::Box(100, 60, 50, 21));
	void * const low = W19a::Handle(3);
	static BitFont font;
	for (void * const window : {button, tall, low}) {
		OwnerDrawDialogElement * const element = W25wOd::Enter(window, 0);
		element->Font = &font;
		element->SetTextBuffer(u"Go");
	}
	OwnerDraw::DialogProcs.Insert(button, std::uintptr_t{0x4321});
	int const count = OwnerDraw::CacheSurfaceCount;

	// Up, 28 high: the art 24 high (30 is more), 2 down. The picture of the
	// screen under the button (61 by 29) made, put back (the window
	// invalidated, not erased), then the pieces at 20 + (28 - 24) / 2 = 22.
	Check(Send(button, 0xF, 0, 0) == 0 && W19a::Since(0) == "invalidate w1 all 0\nvalidate w1 all\n",
		"pieces, up: 0, put back, validated");
	OwnerDrawDialogElement * element = OwnerDraw::Dialogs.Find(button);
	Surface * const picture = element->CacheSurface;
	Check(picture != nullptr && picture->GetWidth() == 61 && picture->GetHeight() == 29
			&& OwnerDraw::CacheSurfaceCount == count + 1,
		"pieces: the picture made at the client area's size plus one");
	Check(OwnerDraw::ButtonSliceVariant == 'u', "pieces, up: 'u'");
	RectangleStruct const under{10, 20, 61, 29};
	DrawPiecesTwin(twin, *picture, under, 'u', 24, 10, 22, 60);
	Check(Same(screen, twin), "pieces, up: the screen as the twin");
	// By hand: the left piece from 10, the middle from 17 to 66 (3 columns
	// under the right piece), the right piece from 60 to 69, rows 22 on.
	Check(PixelAt(screen, 10, 22) == 0x2222 && PixelAt(screen, 16, 41) == 0x2222 && PixelAt(screen, 17, 22) == 0x1111
			&& PixelAt(screen, 59, 45) == 0x1111 && PixelAt(screen, 60, 22) == 0x3333 && PixelAt(screen, 69, 45) == 0x3333
			&& PixelAt(screen, 66, 30) == 0x3333 && PixelAt(screen, 10, 21) == 0x7BEF && PixelAt(screen, 70, 30) == 0x7BEF
			&& PixelAt(screen, 17, 46) == 0x7BEF,
		"pieces, up: the places");
	// The text: from the box's left, one below its top, to 2 short of its
	// right end and its top plus the left piece's height (20, quirk kept).
	Check(Bounds(font, 10, 23, 68, 42) && font.Color == 0xFFFF, "pieces, up: the text's box and colour");

	// Pressed: 'd', 2 lower (24), the text 2 right and 4 down; the box's
	// height the 'd' left piece's 24.
	element->SetDrawItemState(1);
	W19a::Log.clear();
	Send(button, 0xF, 0, 0);
	Check(OwnerDraw::ButtonSliceVariant == 'd' && W19a::Since(0) == "invalidate w1 all 0\nvalidate w1 all\n",
		"pieces, pressed: 'd'");
	Check(OwnerDraw::Dialogs.Find(button)->CacheSurface == picture && OwnerDraw::CacheSurfaceCount == count + 1,
		"pieces, pressed: the picture kept");
	DrawPiecesTwin(twin, *picture, under, 'd', 24, 10, 24, 60);
	Check(Same(screen, twin), "pieces, pressed: the screen as the twin");
	Check(PixelAt(screen, 10, 23) == 0x7BEF && PixelAt(screen, 10, 24) == 0x4444 && PixelAt(screen, 17, 47) == 0x5555
			&& PixelAt(screen, 60, 24) == 0x6666 && PixelAt(screen, 69, 47) == 0x6666 && PixelAt(screen, 69, 48) == 0x7BEF,
		"pieces, pressed: the places (the picture put back first)");
	Check(Bounds(font, 12, 29, 68, 48) && font.Color == 0xFFFF, "pieces, pressed: the text's box");

	// Pressed and disabled: drawn up (the 'u' pieces) but still 2 lower,
	// the text as pressed in the text colour, then the box blended 0x80
	// dark.
	Platform::Set_Window_Long(button, -16, 0x0800000B);
	W19a::Log.clear();
	Send(button, 0xF, 0, 0);
	Check(OwnerDraw::ButtonSliceVariant == 'u' && W19a::Since(0) == "invalidate w1 all 0\nvalidate w1 all\n",
		"pieces, disabled: 'u'");
	DrawPiecesTwin(twin, *picture, under, 'u', 24, 10, 24, 60);
	RectangleStruct const whole{10, 20, 60, 28};
	OwnerDraw::BlendRect(&whole, &twin, 0, 0x80);
	Check(Same(screen, twin), "pieces, disabled: the screen as the twin, blended");
	Check(PixelAt(screen, 10, 24) != 0x2222 && PixelAt(screen, 70, 30) == 0x7BEF && PixelAt(screen, 69, 47) != 0x3333,
		"pieces, disabled: the box blended, not past it");
	Check(Bounds(font, 12, 29, 68, 44) && font.Color == 0xFFFF, "pieces, disabled: the text in the text colour");
	Platform::Set_Window_Long(button, -16, 0xB);
	element->SetDrawItemState(0);

	// 30 high: the 30-high art at the box's top; the text's box 30 down.
	W19a::Log.clear();
	Send(tall, 0xF, 0, 0);
	Check(W19a::Since(0) == "invalidate w2 all 0\nvalidate w2 all\n" && OwnerDraw::CacheSurfaceCount == count + 2,
		"pieces, 30 high: a picture of its own");
	Check(PixelAt(screen, 100, 10) == 0x0707 && PixelAt(screen, 106, 39) == 0x0707 && PixelAt(screen, 107, 10) == 0x0808
			&& PixelAt(screen, 169, 39) == 0x0808 && PixelAt(screen, 170, 10) == 0x0909 && PixelAt(screen, 179, 39) == 0x0909
			&& PixelAt(screen, 100, 9) == 0x7BEF && PixelAt(screen, 180, 20) == 0x7BEF,
		"pieces, 30 high: the 30-high art");
	Check(Bounds(font, 100, 11, 178, 40), "pieces, 30 high: the text's box");

	// 21 high: the 24-high art, (21 - 24) / 2 toward zero: one up (59).
	Send(low, 0xF, 0, 0);
	Check(PixelAt(screen, 100, 59) == 0x2222 && PixelAt(screen, 100, 58) == 0x7BEF && PixelAt(screen, 107, 82) == 0x1111
			&& PixelAt(screen, 140, 59) == 0x3333,
		"pieces, 21 high: one up");
	Check(Bounds(font, 100, 60, 148, 79), "pieces, 21 high: the text's box");

	// No text: nothing drawn for it.
	font.Bounds = LTRBStruct{1, 2, 3, 4};
	OwnerDraw::Dialogs.Find(low)->SetTextBuffer(nullptr);
	Send(low, 0xF, 0, 0);
	Check(Bounds(font, 1, 2, 3, 4), "pieces, no text: none drawn");

	if constexpr (Fixes::Enabled) {
		// FIX ButtonNoPicture: a missing piece is left out.
		PCX::Entry out;
		PCX::Instance.Pictures.Remove(Wstring("bue_li24.pcx"), &out);
		PCX::Instance.Pictures.Remove(Wstring("bue_mi24.pcx"), &out);
		PCX::Instance.Pictures.Remove(Wstring("bue_ri24.pcx"), &out);
		W19a::Log.clear();
		Check(Send(low, 0xF, 0, 0) == 0 && W19a::Since(0) == "invalidate w3 all 0\nvalidate w3 all\n",
			"FIX ButtonNoPicture: drawn");
		Check(PixelAt(screen, 100, 60) == 0x7BEF && PixelAt(screen, 110, 60) == 0x7BEF && PixelAt(screen, 145, 60) == 0x7BEF,
			"FIX ButtonNoPicture: the pieces left out (the picture put back)");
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
	RulesClass::Instance = savedRules;
	W25wOd::Uninstall();
}

void TestImagePaint()
{
	W25wOd::Reset();
	unsigned const savedText = OwnerDraw::PrimaryTextColor;
	OwnerDraw::PrimaryTextColor = 0x00FFFFFF;
	char const savedVariant = OwnerDraw::ButtonSliceVariant;
	OwnerDraw::ButtonSliceVariant = 'x';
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
	W19a::Add(W19a::Handle(0), "Button", 0xB, W19a::Box(10, 20, 60, 28));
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
	// invalidate); no text, no piece letter.
	Check(Send(button, 0xF, 0, 0) == 0 && W19a::Since(0) == "validate w1 all\n", "image: validated only");
	Check(element->CacheSurface != nullptr && OwnerDraw::CacheSurfaceCount == count + 1, "image: the picture made");
	Check(PixelAt(screen, 10, 20) == 0x5A5A && PixelAt(screen, 69, 47) == 0x5A5A && PixelAt(screen, 70, 47) == 0x7BEF
			&& PixelAt(screen, 10, 48) == 0x7BEF && PixelAt(screen, 9, 20) == 0x7BEF,
		"image: over the box");
	Check(Bounds(font, 1, 2, 3, 4) && OwnerDraw::ButtonSliceVariant == 'x', "image: no text");
	// Pressed: the pressed image (+0x18); without one, the image.
	element->SetDrawItemState(1);
	Send(button, 0xF, 0, 0);
	Check(PixelAt(screen, 10, 20) == 0x2525 && PixelAt(screen, 69, 47) == 0x2525, "image, pressed: the pressed image");
	element->Value018 = 0;
	Send(button, 0xF, 0, 0);
	Check(PixelAt(screen, 10, 20) == 0x5A5A, "image, pressed without a pressed image: the image");
	// Disabled: the image, then blended.
	element->SetDrawItemState(0);
	Platform::Set_Window_Long(button, -16, 0x0800000B);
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
	OwnerDraw::ButtonSliceVariant = savedVariant;
	W25wOd::Uninstall();
}

Palette anim(1);
Palette side(2);
Palette mainButton(3);

void TestShapePaint()
{
	using namespace OwnerDraw;
	W25wOd::Reset();
	unsigned const savedText = PrimaryTextColor;
	PrimaryTextColor = 0x00FFFFFF;
	ColorStruct const savedColors[4] = {ButtonDisabledColor, ButtonDisabledSide0Color, ButtonDisabledSide1Color,
		ButtonDisabledSideOtherColor};
	// Colours told apart in 5-6-5 (each survives the round trip).
	ButtonDisabledColor = ColorStruct{0xF8, 0, 0};          // 0xF800
	ButtonDisabledSide0Color = ColorStruct{0, 0xFC, 0};     // 0x07E0
	ButtonDisabledSide1Color = ColorStruct{0, 0, 0xF8};     // 0x001F
	ButtonDisabledSideOtherColor = ColorStruct{8, 4, 8};    // 0x0821
	SHPStruct * const savedShapes[3] = {SmallButtonAnimShape, SideButtonShape, MainButtonShape};
	ConvertClass * const savedConverts[3] = {SmallButtonAnimConvert, SideButtonConvert, CloseButtonConvert};
	SmallButtonAnimShape = shapes[0].Shape();
	SideButtonShape = shapes[1].Shape();
	MainButtonShape = shapes[2].Shape();
	SmallButtonAnimConvert = &anim.Convert;
	SideButtonConvert = &side.Convert;
	CloseButtonConvert = &mainButton.Convert;
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	SessionClass::Instance.InGameFrameActive = false;
	char const savedVariant = ButtonSliceVariant;
	ButtonSliceVariant = 'x';

	BSurface screen(200, 100);
	Fill(screen, 0x7BEF);
	Surface * const savedAlternate = DSurface::Alternate;
	DSurface::Alternate = &screen;
	target = &screen;

	W19a::Add(nullptr, "#32770", 0, W19a::Box(0, 0, 200, 100));
	W19a::Add(W19a::Handle(0), "Button", 0xB, W19a::Box(10, 20, 60, 28));
	void * const button = W19a::Handle(1);
	OwnerDrawDialogElement * const element = W25wOd::Enter(button, 0);
	static BitFont font;
	element->Font = &font;
	element->SetTextBuffer(u"Go");
	int const count = CacheSurfaceCount;

	// Look 1: SDBTNANM, frame 2 plain, 3 flashing, 4 pressed, at the
	// display rectangle's corner; the text in the box (its own height).
	element->SetWord(0xB0, 1);
	draws.clear();
	Check(Send(button, 0xF, 0, 0) == 0 && W19a::Since(0) == "validate w1 all\n", "look 1: validated, not put back");
	Check(element->CacheSurface != nullptr && CacheSurfaceCount == count + 1, "look 1: the picture made");
	Check(draws.size() == 1 && Is(draws[0], 0, 2, 10, 20, 1), "look 1: frame 2");
	Check(Bounds(font, 10, 21, 68, 48) && font.Color == 0xFFFF && ButtonSliceVariant == 'x', "look 1: the text");
	element->SetByte(0xC5, 1);
	draws.clear();
	Send(button, 0xF, 0, 0);
	Check(draws.size() == 1 && Is(draws[0], 0, 3, 10, 20, 1), "look 1, flashing: frame 3");
	element->SetDrawItemState(1);
	draws.clear();
	Send(button, 0xF, 0, 0);
	Check(draws.size() == 1 && Is(draws[0], 0, 4, 10, 20, 1), "look 1, pressed: frame 4");
	Check(Bounds(font, 12, 25, 68, 48), "look 1, pressed: the text 2 right, 4 down");

	// Looks 2 and 3: the sidebar's button and MNBTTN, frame 0 plain, 2
	// flashing, 1 pressed.
	for (int look = 2; look <= 3; ++look) {
		element->SetWord(0xB0, look);
		element->SetDrawItemState(0);
		element->SetByte(0xC5, 0);
		draws.clear();
		Send(button, 0xF, 0, 0);
		Check(draws.size() == 1 && Is(draws[0], look - 1, 0, 10, 20, look), "looks 2, 3: frame 0");
		element->SetByte(0xC5, 1);
		draws.clear();
		Send(button, 0xF, 0, 0);
		Check(draws.size() == 1 && Is(draws[0], look - 1, 2, 10, 20, look), "looks 2, 3, flashing: frame 2");
		element->SetDrawItemState(1);
		draws.clear();
		Send(button, 0xF, 0, 0);
		Check(draws.size() == 1 && Is(draws[0], look - 1, 1, 10, 20, look), "looks 2, 3, pressed: frame 1");
	}
	element->SetDrawItemState(0);
	element->SetByte(0xC5, 0);

	// Look 4: no shape, the text all the same.
	element->SetWord(0xB0, 4);
	draws.clear();
	font.Bounds = LTRBStruct{1, 2, 3, 4};
	Send(button, 0xF, 0, 0);
	Check(draws.empty() && Bounds(font, 10, 21, 68, 48), "look 4: nothing drawn but the text");
	// No convert: no shape.
	element->SetWord(0xB0, 2);
	SideButtonConvert = nullptr;
	draws.clear();
	Send(button, 0xF, 0, 0);
	Check(draws.empty(), "look 2 without its convert: nothing drawn");
	SideButtonConvert = &side.Convert;

	// Disabled: the text in the disabled colour (out of the game's frame
	// ButtonDisabledColor, in it the side's); nothing blended.
	element->SetWord(0xB0, 1);
	Platform::Set_Window_Long(button, -16, 0x0800000B);
	draws.clear();
	Send(button, 0xF, 0, 0);
	Check(draws.size() == 1 && Is(draws[0], 0, 2, 10, 20, 1) && font.Color == 0xF800,
		"disabled, out of the frame: ButtonDisabledColor");
	Check(PixelAt(screen, 30, 30) == 0x7BEF && PixelAt(screen, 10, 20) == 0x7BEF, "disabled shape: nothing blended");
	SessionClass::Instance.InGameFrameActive = true;
	unsigned short const sideColors[4] = {0x07E0, 0x001F, 0x0821, 0x0821};
	for (int playerSide = 0; playerSide < 4; ++playerSide) {
		scenario.PlayerSideIndex = playerSide;
		Send(button, 0xF, 0, 0);
		Check(font.Color == sideColors[playerSide], "disabled, in the frame: the side's colour");
	}
	SessionClass::Instance.InGameFrameActive = false;
	// The original colours: {0, 0x52, 0x75} goes to the display as 0x028E
	// and back as 0x02705000 (the low bits of each channel lost).
	ButtonDisabledColor = savedColors[1];
	Send(button, 0xF, 0, 0);
	Check(font.Color == 0x028E, "disabled: Side0's colour through the round trip");
	Platform::Set_Window_Long(button, -16, 0xB);

	// With a control image: the shape, no text.
	BSurface image(60, 28);
	element->ControlImage = &image;
	font.Bounds = LTRBStruct{1, 2, 3, 4};
	draws.clear();
	Send(button, 0xF, 0, 0);
	Check(draws.size() == 1 && Is(draws[0], 0, 2, 10, 20, 1) && Bounds(font, 1, 2, 3, 4),
		"look 1 with an image: the shape, no text");
	element->ControlImage = nullptr;

	delete element->CacheSurface;
	element->CacheSurface = nullptr;
	CacheSurfaceCount = count;
	DSurface::Alternate = savedAlternate;
	ScenarioClass::Instance = savedScenario;
	SmallButtonAnimShape = savedShapes[0];
	SideButtonShape = savedShapes[1];
	MainButtonShape = savedShapes[2];
	SmallButtonAnimConvert = savedConverts[0];
	SideButtonConvert = savedConverts[1];
	CloseButtonConvert = savedConverts[2];
	ButtonDisabledColor = savedColors[0];
	ButtonDisabledSide0Color = savedColors[1];
	ButtonDisabledSide1Color = savedColors[2];
	ButtonDisabledSideOtherColor = savedColors[3];
	ButtonSliceVariant = savedVariant;
	PrimaryTextColor = savedText;
	W25wOd::Uninstall();
}

} // namespace

int main()
{
	TestInitialValues();
	TestMessages();
	TestPiecesPaint();
	TestImagePaint();
	TestShapePaint();
	if (W25wOd::Failures != 0) {
		std::printf("%d failure(s)\n", W25wOd::Failures);
		return 1;
	}
	std::printf("w26c08_ownerdrawbutton: ok\n");
	return 0;
}
