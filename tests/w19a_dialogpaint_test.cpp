// The owner-drawn dialogs' WM_PAINT (wave 19a): Paint's picture, its
// three layout bands and its copies, and the pieces it draws (the map
// button, the side top's lit frame, the screen's top piece, the in-game
// sidebar's art). Shapes are drawn through the converted CC_Draw_Shape
// with ConvertClasses whose blitters record where each pixel went (as
// w14u_ownerframe_test does); the surfaces' slot 2 copies are recorded by
// a test surface. The menu slide (DrawCampaignMenuTransition) is checked
// tick by tick (the sleep handler marks the ticks). Expected values by
// hand from the disassembly.
// VERIFIES 0x72E860
// VERIFIES 0x72E8C0
// VERIFIES 0x72E920
// VERIFIES 0x72F540
// VERIFIES 0x621E90
// VERIFIES 0x6071E0
#include "audio/vocclass.h"
#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "graphics/blitters.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "platform/sleep.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "ui/ownerdraw.h"
#include "ui/pcx.h"
#include "ui/wwmouseclass.h"

#include "w19a_windowworld.h"
#include "w19l_callbackprobe.h"

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(bool ok, char const * what)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Same(RectangleStruct const & rect, int x, int y, int width, int height)
{
	return rect.X == x && rect.Y == y && rect.Width == width && rect.Height == height;
}

// ---- recorded shapes ---------------------------------------------------------

constexpr int Frames = 17;
constexpr int PixelBase = 0x200;
constexpr int ShapeCount = 30;

// A shape of 17 one-pixel frames, each frame's pixel at its own offset.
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

// 0 side top, 1 button background, 2 button animation, 3 side bottom,
// 4 lower small, 5 lower large, 6 main small, 7 main large, 8 map button,
// 9 screen top, 10 the element's background, 11 its larger one; the side
// art: 12 background small, 13 medium, 14 large, 15 credits, 16 top piece,
// 17 radar, 18 SIDE1, 19 SIDE2B, 20 SIDE3, 21 ADDON, 22 left spacer,
// 23 left end cap, 24 button background, 25 right end cap; the dialog
// backgrounds 26 N, 27 A, 28 S, 29 Y.
TestShape shapes[ShapeCount];

SHPStruct * ShapeOf(int index)
{
	return shapes[index].Shape();
}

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

// ---- recorded copies ---------------------------------------------------------

struct Copy
{
	RectangleStruct To;
	Surface * Source;
	RectangleStruct From;
	bool Transparent;
	bool Unknown2;
};

// A memory surface whose slot 2 copies are recorded (not made).
struct Canvas final : BSurface
{
	Canvas(int width, int height, int bytesPerPixel) : BSurface(width, height, bytesPerPixel, nullptr) {}
	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect,
		bool transparent, bool unknown2) override
	{
		Copies.push_back(Copy{*toRect, source, *fromRect, transparent, unknown2});
		return true;
	}
	unsigned char ByteAt(int x, int y)
	{
		return static_cast<unsigned char *>(Buffer.Block)[y * GetPitch() + x * GetBytesPerPixel()];
	}
	std::vector<Copy> Copies;
};

bool IsCopy(Copy const & copy, RectangleStruct const & to, Surface * source, RectangleStruct const & from)
{
	return Same(copy.To, to.X, to.Y, to.Width, to.Height) && copy.Source == source
		&& Same(copy.From, from.X, from.Y, from.Width, from.Height) && !copy.Transparent && copy.Unknown2;
}

// ---- the art's places ------------------------------------------------------

Palette shell(1);
Palette shell2(2);
Palette anim(3);
Palette screenAnim(4);
Palette drawer(5);
Palette sideBackground(6);
Palette sideButton(7);
Palette radar(8);
Palette dialog(9);
Palette dialogY(10);
Palette dialogN(11);

RectangleStruct mainRect;
RectangleStruct sideTopRect;
RectangleStruct buttonRect;
RectangleStruct animRect;
RectangleStruct sideBottomRect;
RectangleStruct lowerRect;
RectangleStruct mapButtonRect;

RectangleStruct sideBackgroundRect;
RectangleStruct creditsRect;
RectangleStruct topPieceRect;
RectangleStruct radarRect;
RectangleStruct side1Rect;
RectangleStruct slotRect;
RectangleStruct side3Rect;
RectangleStruct addonRect;
RectangleStruct spacerRect;
RectangleStruct openCapRect;
RectangleStruct closedCapRect;
RectangleStruct barButtonRect;
RectangleStruct rightCapRect;

void UseTestArt()
{
	using namespace OwnerDraw;
	MainScreenRect = &mainRect;
	SideTopRect = &sideTopRect;
	ButtonBackgroundRect = &buttonRect;
	SmallButtonAnimRect = &animRect;
	SideBottomRect = &sideBottomRect;
	LowerScreenRect = &lowerRect;
	MapButtonRect = &mapButtonRect;
	SideTopShape = ShapeOf(0);
	ButtonBackgroundShape = ShapeOf(1);
	SmallButtonAnimShape = ShapeOf(2);
	SideBottomShape = ShapeOf(3);
	LowerScreenSmallShape = ShapeOf(4);
	LowerScreenLargeShape = ShapeOf(5);
	MainScreenSmallShape = ShapeOf(6);
	MainScreenLargeShape = ShapeOf(7);
	MapButtonShape = ShapeOf(8);
	ScreenTopShape = ShapeOf(9);
	ShellConvert = &shell.Convert;
	Shell2Convert = &shell2.Convert;
	SmallButtonAnimConvert = &anim.Convert;
	ScreenAnimConvert = &screenAnim.Convert;

	SideBackgroundRect = &sideBackgroundRect;
	CreditsRect = &creditsRect;
	SideTopPieceRect = &topPieceRect;
	RadarRect = &radarRect;
	Side1Rect = &side1Rect;
	InGameButtonSlotRect = &slotRect;
	InGameSideBottomRect = &side3Rect;
	InGameSideBaseRect = &addonRect;
	LeftSpacerRect = &spacerRect;
	TabClass::unknown_B0FC60 = &openCapRect;
	TabClass::unknown_B0FC64 = &closedCapRect;
	TabClass::unknown_B0FC68 = &barButtonRect;
	TabClass::unknown_B0FC6C = &rightCapRect;
	SideBackgroundSmallShape = ShapeOf(12);
	SideBackgroundMediumShape = ShapeOf(13);
	SideBackgroundLargeShape = ShapeOf(14);
	TabClass::unknown_B0FB08 = ShapeOf(15);
	SideTopPieceShape = ShapeOf(16);
	TabClass::unknown_B0FA68 = ShapeOf(17);
	Side1Shape = ShapeOf(18);
	Side2BShape = ShapeOf(19);
	Side3Shape = ShapeOf(20);
	AddonShape = ShapeOf(21);
	TabClass::unknown_B0FA3C = ShapeOf(22);
	TabClass::unknown_B0FA90 = ShapeOf(23);
	TabClass::unknown_B0FAA8 = ShapeOf(24);
	TabClass::unknown_B0FABC = ShapeOf(25);
	SideBackgroundConvert = &sideBackground.Convert;
	SideButtonConvert = &sideButton.Convert;
	RadarConvert = &radar.Convert;
	TabClass::unknown_B0FC0C = true; // loaded: no files read

	for (int i = 0; i < 4; ++i) {
		DialogBackgroundShapes[i] = ShapeOf(26 + i);
	}
	DialogConvert = &dialog.Convert;
	DialogYConvert = &dialogY.Convert;
	DialogNConvert = &dialogN.Convert;

	// The side art's layout: one row of pieces, the slots 7 high, the bar's
	// buttons 6 wide.
	sideBackgroundRect = RectangleStruct{0, 0, 1, 1};
	creditsRect = RectangleStruct{10, 1, 1, 1};
	topPieceRect = RectangleStruct{20, 2, 1, 1};
	radarRect = RectangleStruct{30, 3, 1, 1};
	side1Rect = RectangleStruct{40, 4, 1, 1};
	slotRect = RectangleStruct{50, 5, 1, 7};
	side3Rect = RectangleStruct{60, 20, 1, 1};
	addonRect = RectangleStruct{70, 21, 1, 1};
	spacerRect = RectangleStruct{80, 22, 1, 1};
	openCapRect = RectangleStruct{90, 23, 1, 1};
	closedCapRect = RectangleStruct{95, 24, 1, 1};
	barButtonRect = RectangleStruct{100, 25, 6, 1};
	rightCapRect = RectangleStruct{120, 26, 1, 1};
	SideButtonSlotCount = 2;
	TabClass::unknown_B0F9E4 = 2;
}

void TestPieces()
{
	using namespace OwnerDraw;
	Canvas canvas(1000, 700, 1);
	target = &canvas;
	UseTestArt();
	RectangleStruct const bounds{0, 0, 1000, 700};
	mapButtonRect = RectangleStruct{950, 5, 1, 1};
	sideTopRect = RectangleStruct{960, 6, 1, 1};
	mainRect = RectangleStruct{100, 7, 1, 1};

	// The bounds as given: 950 and 960 are past DrawFrame's cut (900).
	draws.clear();
	DrawMapButton(&canvas, &bounds);
	DrawSideTopLit(&canvas, &bounds);
	Check(draws.size() == 2 && Is(draws[0], 8, 0, 950, 5, 1) && Is(draws[1], 0, 1, 960, 6, 1),
		"pieces: the map button, the side top's frame 1 (SHELL.PAL)");
	RectangleStruct const narrow{0, 0, 950, 700};
	draws.clear();
	DrawMapButton(&canvas, &narrow);
	Check(draws.empty(), "pieces: within the bounds");

	draws.clear();
	Drawing::RenderWidth = 799;
	DrawScreenTop(&canvas, &bounds);
	Drawing::RenderWidth = 800;
	DrawScreenTop(&canvas, &bounds);
	Check(draws.size() == 2 && Is(draws[0], 9, 0, 100, 7, 4) && Is(draws[1], 9, 0, 180, 7, 4),
		"screen top: at the main screen, 0x50 further from 800");
	target = nullptr;
}

std::vector<Draw> SideArtDraws(int renderWidth, bool open, int bytesPerPixel = 1)
{
	Canvas canvas(200, 40, bytesPerPixel);
	target = &canvas;
	std::fill_n(static_cast<unsigned char *>(canvas.Buffer.Block), 200 * 40 * bytesPerPixel, 0x55);
	Drawing::RenderWidth = renderWidth;
	RectangleStruct const bounds{0, 0, 200, 40};
	draws.clear();
	OwnerDraw::DrawSideArt(&canvas, &bounds, open);
	Check(canvas.ByteAt(199, 39) == 0 && canvas.ByteAt(150, 30) == 0, "side art: the surface filled with 0");
	target = nullptr;
	return draws;
}

void TestSideArt()
{
	UseTestArt();
	RectangleStruct const savedWindow = DSurface::WindowBounds;
	// The spacer at 80: within 81 (0xA8 + 81 - 0xA8).
	DSurface::WindowBounds = RectangleStruct{0, 0, 0xA8 + 81, 600};
	std::vector<Draw> const closed = SideArtDraws(640, false);
	Check(closed.size() == 12, "side art closed: twelve pieces");
	if (closed.size() == 12) {
		Check(Is(closed[0], 12, 0, 0, 0, 6), "side art: the small background at 640 (its convert)");
		Check(Is(closed[1], 15, 0, 10, 1, 7) && Is(closed[2], 16, 0, 20, 2, 7), "side art: credits, top piece");
		Check(Is(closed[3], 17, 0, 30, 3, 8), "side art: the radar (RadarConvert)");
		Check(Is(closed[4], 18, 0, 40, 4, 7), "side art: SIDE1");
		Check(Is(closed[5], 19, 0, 50, 5, 7) && Is(closed[6], 19, 0, 50, 12, 7), "side art: two slots down by 7");
		Check(Is(closed[7], 20, 0, 60, 20, 7) && Is(closed[8], 21, 0, 70, 21, 7), "side art: SIDE3, ADDON");
		Check(Is(closed[9], 22, 0, 80, 22, 7), "side art: the spacer");
		Check(Is(closed[10], 23, 2, 95, 24, 7), "side art closed: the end cap's frame 2 at the closed place");
		Check(Is(closed[11], 25, 0, 120, 26, 7), "side art closed: the right end cap last");
	}

	std::vector<Draw> const open = SideArtDraws(800, true);
	Check(open.size() == 14, "side art open: fourteen pieces");
	if (open.size() == 14) {
		Check(Is(open[0], 13, 0, 0, 0, 6), "side art: the medium background at 800");
		Check(Is(open[10], 23, 2, 90, 23, 7), "side art open: the end cap's frame 2 at the open place");
		Check(Is(open[11], 24, 0, 100, 25, 7) && Is(open[12], 24, 0, 106, 25, 7),
			"side art open: two bar buttons rightward by 6");
		Check(Is(open[13], 25, 0, 120, 26, 7), "side art: the right end cap last");
	}

	// The spacer's bounds are WindowBounds' width less 0xA8 wide: at 80 it
	// is out of 80.
	DSurface::WindowBounds = RectangleStruct{0, 0, 0xA8 + 80, 600};
	std::vector<Draw> const cut = SideArtDraws(1024, false);
	Check(cut.size() == 11 && Is(cut[0], 14, 0, 0, 0, 6) && Is(cut[8], 21, 0, 70, 21, 7) && Is(cut[9], 23, 2, 95, 24, 7),
		"side art: the large background past 800, the spacer cut off");
	DSurface::WindowBounds = savedWindow;
}

// ---- Paint ----------------------------------------------------------------------

OwnerDrawDialogElement * Enter(void * window)
{
	OwnerDraw::Dialogs.Insert(window, OwnerDrawDialogElement{});
	return OwnerDraw::Dialogs.Find(window);
}

void TestPaintPicture()
{
	using namespace OwnerDraw;
	W19a::Reset();
	W19a::Clear(Dialogs);
	Canvas screen(200, 100, 2);
	Surface * const savedAlternate = DSurface::Alternate;
	DSurface::Alternate = &screen;
	// At (30, 20), 40 x 10; its client area 50 x 8: the dialog's place is
	// 50 x 10.
	W19a::Win & window = W19a::Add(nullptr, "#32770", 0, W19a::Box(30, 20, 40, 10));
	window.Client = LTRBStruct{0, 0, 50, 8};
	void * const handle = W19a::Handle(0);
	RectangleStruct const place{30, 20, 50, 10};
	RectangleStruct const whole{0, 0, 50, 10};

	Paint(handle);
	Check(screen.Copies.empty(), "paint: nothing for a window not in Dialogs");

	OwnerDrawDialogElement * element = Enter(handle);
	element->NeedsControlImage = 1;
	Paint(handle);
	Check(screen.Copies.empty() && element->CacheSurface == nullptr, "paint: nothing while NeedsControlImage is set");

	// The picture made (16-bit, the client area's size); band 0 without
	// the background picture copies nothing in (FIX PaintNoPicture: the
	// executable asks the missing picture its size through null, so the
	// default build is lent one); the picture onto the screen at the
	// dialog's place.
	auto * const lent = new BSurface(300, 200);
	if constexpr (!Fixes::Enabled) {
		PCX::Entry lentEntry;
		lentEntry.Surface = lent;
		PCX::Instance.Pictures.Insert(Wstring("dbak6440.pcx"), lentEntry);
	}
	element->NeedsControlImage = 0;
	int const made = CacheSurfaceCount;
	Paint(handle);
	element = Dialogs.Find(handle);
	Surface * const picture = element->CacheSurface;
	Check(picture != nullptr && picture->GetWidth() == 50 && picture->GetHeight() == 8
			&& picture->GetBytesPerPixel() == 2 && CacheSurfaceCount == made + 1,
		"paint: the picture made at the client area's size");
	Check(screen.Copies.size() == 1 && IsCopy(screen.Copies[0], place, picture, whole),
		"paint: the picture copied onto the screen at the dialog's place");
	Paint(handle);
	Check(Dialogs.Find(handle)->CacheSurface == picture && CacheSurfaceCount == made + 1, "paint: the picture kept");
	FreeCacheSurface(handle);
	if constexpr (!Fixes::Enabled) {
		PCX::Entry lentOut;
		PCX::Instance.Pictures.Remove(Wstring("dbak6440.pcx"), &lentOut);
	}
	delete lent;

	// The background picture: its corner moved by half of what the screen
	// is larger (323 - 300 = 23: 11; 190 is not larger than 200).
	Canvas cache(50, 8, 2);
	element = Dialogs.Find(handle);
	element->CacheSurface = &cache;
	auto * const background = new BSurface(300, 200);
	PCX::Entry entry;
	entry.Surface = background;
	PCX::Instance.Pictures.Insert(Wstring("dbak6440.pcx"), entry);
	Drawing::RenderWidth = 323;
	Drawing::RenderHeight = 190;
	screen.Copies.clear();
	Paint(handle);
	Check(cache.Copies.size() == 1 && IsCopy(cache.Copies[0], whole, background, RectangleStruct{19, 20, 50, 10}),
		"paint band 0: the background picture, moved 11 left");
	Drawing::RenderHeight = 205;
	cache.Copies.clear();
	Paint(handle);
	Check(cache.Copies.size() == 1 && IsCopy(cache.Copies[0], whole, background, RectangleStruct{19, 18, 50, 10}),
		"paint band 0: and 2 up at 205");
	Check(screen.Copies.size() == 2 && IsCopy(screen.Copies[1], place, &cache, whole), "paint band 0: onto the screen");
	PCX::Entry out;
	PCX::Instance.Pictures.Remove(Wstring("dbak6440.pcx"), &out);
	delete background;

	Dialogs.Find(handle)->CacheSurface = nullptr;
	W19a::Clear(Dialogs);
	DSurface::Alternate = savedAlternate;
	W19a::Uninstall();
}

void TestPaintBands()
{
	using namespace OwnerDraw;
	W19a::Reset();
	W19a::Clear(Dialogs);
	UseTestArt();
	Canvas screen(200, 100, 2);
	Surface * const savedAlternate = DSurface::Alternate;
	DSurface::Alternate = &screen;
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	W19a::Add(nullptr, "#32770", 0, W19a::Box(0, 0, 200, 40));
	void * const handle = W19a::Handle(0);
	RectangleStruct const place{0, 0, 200, 40};
	Canvas cache(200, 40, 2);
	target = &cache;
	OwnerDrawDialogElement * element = Enter(handle);
	element->CacheSurface = &cache;

	// Band 2 out of game: the screen under the dialog copied in, then the
	// neutral background through its convert at the corner.
	element->SetLayoutBand(2);
	SessionClass::Instance.InGameFrameActive = false;
	draws.clear();
	Paint(handle);
	Check(cache.Copies.size() == 1 && IsCopy(cache.Copies[0], place, &screen, place), "band 2: the screen copied in");
	Check(draws.size() == 1 && Is(draws[0], 26, 0, 0, 0, 11), "band 2 out of game: the neutral background");
	Check(screen.Copies.size() == 1 && IsCopy(screen.Copies[0], place, &cache, place), "band 2: onto the screen");

	// In game by the player's side.
	SessionClass::Instance.InGameFrameActive = true;
	int const expected[3][2] = {{27, 9}, {28, 9}, {29, 10}};
	for (int side = 0; side < 3; ++side) {
		scenario.PlayerSideIndex = side;
		draws.clear();
		Paint(handle);
		Check(draws.size() == 1 && Is(draws[0], expected[side][0], 0, 0, 0, expected[side][1]),
			"band 2 in game: the side's background and convert");
	}
	// No convert: nothing drawn.
	DialogYConvert = nullptr;
	draws.clear();
	Paint(handle);
	Check(draws.empty(), "band 2: nothing without the convert");
	DialogYConvert = &dialogY.Convert;

	// Band 1 in game: the side art (the command bar closed).
	element = Dialogs.Find(handle);
	element->SetLayoutBand(1);
	Drawing::RenderWidth = 640;
	RectangleStruct const savedWindow = DSurface::WindowBounds;
	DSurface::WindowBounds = RectangleStruct{0, 0, 0xA8 + 81, 600};
	draws.clear();
	cache.Copies.clear();
	Paint(handle);
	Check(draws.size() == 12 && Is(draws[0], 12, 0, 0, 0, 6) && Is(draws[9], 22, 0, 80, 22, 7)
			&& Is(draws[10], 23, 2, 95, 24, 7),
		"band 1 in game: the side art, closed");
	Check(cache.Copies.empty(), "band 1: nothing copied in");
	DSurface::WindowBounds = savedWindow;

	// Band 1 out of game, the frame not loaded: nothing drawn.
	SessionClass::Instance.InGameFrameActive = false;
	FrameLoaded = false;
	draws.clear();
	screen.Copies.clear();
	Paint(handle);
	Check(draws.empty() && screen.Copies.size() == 1, "band 1: nothing drawn without the frame, the copy still made");

	// The frame loaded: the frame without its buttons' animation, the main
	// screen with the element's art, then the three flagged pieces.
	FrameLoaded = true;
	ButtonBackgroundCount = 1;
	sideTopRect = RectangleStruct{190, 0, 1, 1};
	buttonRect = RectangleStruct{180, 10, 1, 5};
	animRect = RectangleStruct{170, 10, 1, 5};
	sideBottomRect = RectangleStruct{190, 30, 1, 1};
	lowerRect = RectangleStruct{10, 35, 1, 1};
	mainRect = RectangleStruct{5, 5, 1, 1};
	mapButtonRect = RectangleStruct{60, 1, 1, 1};
	element = Dialogs.Find(handle);
	element->StaticShapeDrawer = &drawer.Convert;
	element->DialogBackground = ShapeOf(10);
	element->DialogBackgroundEx = ShapeOf(11);
	element->SetHasTopPanelAnimation(true);
	element->SetHasButtonAnimation(true);
	element->SetHasMainScreenAnimation(true);
	draws.clear();
	Paint(handle);
	Check(draws.size() == 8, "band 1 frame: eight pieces");
	if (draws.size() == 8) {
		Check(Is(draws[0], 0, 0, 190, 0, 1) && Is(draws[1], 1, 0, 180, 10, 2) && Is(draws[2], 3, 0, 190, 30, 1)
				&& Is(draws[3], 4, 0, 10, 35, 1),
			"band 1 frame: the frame without the buttons' animation");
		Check(Is(draws[4], 10, 0, 5, 5, 5), "band 1 frame: the element's background with its drawer at 640");
		Check(Is(draws[5], 0, 1, 190, 0, 1), "band 1 frame: the side top lit");
		Check(Is(draws[6], 8, 0, 60, 1, 1), "band 1 frame: the map button");
		Check(Is(draws[7], 9, 0, 5, 5, 4), "band 1 frame: the screen top");
	}

	// Unknown0D4: the buttons' animation too; the flags clear: no pieces;
	// at 800 the larger background.
	element = Dialogs.Find(handle);
	element->SetUnknown0D4(true);
	element->SetHasTopPanelAnimation(false);
	element->SetHasButtonAnimation(false);
	element->SetHasMainScreenAnimation(false);
	Drawing::RenderWidth = 800;
	draws.clear();
	Paint(handle);
	Check(draws.size() == 6 && Is(draws[2], 2, 10, 170, 10, 3) && Is(draws[4], 5, 0, 10, 35, 1)
			&& Is(draws[5], 11, 0, 5, 5, 5),
		"band 1 frame: with the buttons' animation, the larger art at 800");

	Dialogs.Find(handle)->CacheSurface = nullptr;
	W19a::Clear(Dialogs);
	target = nullptr;
	FrameLoaded = false;
	SessionClass::Instance.InGameFrameActive = false;
	ScenarioClass::Instance = savedScenario;
	DSurface::Alternate = savedAlternate;
	W19a::Uninstall();
}

// ---- the menu slide ---------------------------------------------------------

// A mouse whose shows are counted (slot 4: one hide less).
struct CountingMouse final : WWMouseClass
{
	void ShowCursor() override
	{
		++Shows;
		++RefCount;
	}
	int Shows = 0;
};

int rowsA = 0;
int rowsB = 0;
std::vector<std::size_t> tickEnds;

struct Slide
{
	std::vector<std::vector<Draw>> Ticks;
	std::vector<Copy> Copies;
	int Idles = 0;
	std::string Log;
};

Slide RunSlide(void * handle, bool opening, int renderWidth)
{
	Canvas alternate(200, 100, 1);
	Canvas primary(200, 100, 1);
	Surface * const savedAlternate = DSurface::Alternate;
	Surface * const savedPrimary = DSurface::Primary;
	DSurface::Alternate = &alternate;
	DSurface::Primary = &primary;
	target = &alternate;
	Drawing::RenderWidth = renderWidth;
	// The counters start dirty: the slide clears them before it counts.
	OwnerDraw::LayoutButtonCountA = 50;
	OwnerDraw::LayoutButtonCountB = 50;
	Platform::EnumChildWindowsHandler = [](void * parent, Platform::EnumChildProc proc, std::intptr_t param) {
		W19a::Log.push_back("enum " + W19a::Name(parent) + " " + std::to_string(param));
		if (proc == &OwnerDraw::CountLayoutButtonA) {
			OwnerDraw::LayoutButtonCountA += rowsA;
		} else if (proc == &OwnerDraw::CountLayoutButtonB) {
			OwnerDraw::LayoutButtonCountB += rowsB;
		}
		return 1;
	};
	Platform::SleepHandler = [](unsigned milliseconds) {
		W19a::Log.push_back("sleep " + std::to_string(milliseconds));
		tickEnds.push_back(draws.size());
	};
	Slide slide;
	// The sound service each tick (Audio::Service, 0x406F70, real since
	// wave 19b) seen through its clock (tests/w19l_callbackprobe.h).
	CallBackProbe::ClockProbe idle([&slide]() { ++slide.Idles; });
	draws.clear();
	tickEnds.clear();
	std::size_t const from = W19a::Log.size();
	OwnerDraw::DrawCampaignMenuTransition(handle, opening);
	std::size_t start = 0;
	for (std::size_t const end : tickEnds) {
		slide.Ticks.emplace_back(draws.begin() + static_cast<std::ptrdiff_t>(start),
			draws.begin() + static_cast<std::ptrdiff_t>(end));
		start = end;
	}
	slide.Copies = primary.Copies;
	Check(alternate.Copies.empty(), "slide: nothing copied onto the back screen");
	Check(!primary.IsLocked() && !alternate.IsLocked(), "slide: both screens unlocked");
	// The log without the sleeps and the enumerations' repeats.
	for (std::size_t i = from; i < W19a::Log.size(); ++i) {
		if (W19a::Log[i] != "sleep 30") {
			slide.Log += W19a::Log[i] + "\n";
		}
	}
	Platform::SleepHandler = nullptr;
	DSurface::Alternate = savedAlternate;
	DSurface::Primary = savedPrimary;
	target = nullptr;
	return slide;
}

bool Draws(std::vector<Draw> const & tick, std::vector<Draw> const & expected)
{
	if (tick.size() != expected.size()) {
		return false;
	}
	for (std::size_t i = 0; i < tick.size(); ++i) {
		Draw const & e = expected[i];
		if (!Is(tick[i], e.Shape, e.Frame, e.X, e.Y, e.Convert)) {
			return false;
		}
	}
	return true;
}

void TestMenuSlide()
{
	using namespace OwnerDraw;
	W19a::Reset();
	UseTestArt();
	static RectangleStruct warningRect;
	WarningTemplateRect = &warningRect;
	WarningTemplateShape = ShapeOf(10);
	ScreenBackgroundShape = ShapeOf(11);
	animRect = RectangleStruct{170, 10, 1, 5};
	mapButtonRect = RectangleStruct{60, 1, 1, 1};
	sideTopRect = RectangleStruct{190, 0, 1, 1};
	warningRect = RectangleStruct{150, 2, 30, 1};
	sideBottomRect = RectangleStruct{190, 30, 1, 1};
	mainRect = RectangleStruct{5, 5, 20, 8};
	// Three rows: row i waits i + 1 ticks, the map button and the screen
	// none, the top panel 6; 6 + 6 ticks.
	ButtonBackgroundCount = 3;
	static RulesClass rules;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	VocClass::SetVoicesEnabled(false);
	CountingMouse mouse;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;

	// The window 3 right and 4 down of its display rectangle (the game
	// window's client corner).
	W19a::Add(nullptr, "#32770", 0, W19a::Box(30, 20, 40, 10));
	void * const handle = W19a::Handle(0);
	Platform::ClientToScreenHandler = [](void *, Point2D * point) {
		point->X += 3;
		point->Y += 4;
		return 1;
	};
	OwnerDrawDialogElement * const element = Enter(handle);
	element->SetHasTopPanelAnimation(true);
	element->SetHasButtonAnimation(true);
	element->SetHasMainScreenAnimation(true);

	// Closing, all three flags, one counted row and the bottom row: rows
	// 0 (counted) at 15 (one row under the map button's), 1 at 20, the
	// bottom one at 25 (a row above SideBottomRect).
	rowsA = 1;
	rowsB = 1;
	Slide const closing = RunSlide(handle, false, 800);
	Check(closing.Ticks.size() == 12 && closing.Idles == 12, "slide: 12 ticks, the sound serviced each");
	if (closing.Ticks.size() == 12) {
		Check(Draws(closing.Ticks[0], {{0, 1, 150, 2, 1}, {8, 1, 60, 1, 1}, {2, 1, 170, 15, 3}, {2, 0, 170, 20, 3},
				{2, 1, 170, 25, 3}, {9, 0, 85, 5, 4}}),
			"slide closing tick 0: the top panel lit at the warning's place, the map button's frame 1, rows before"
			" (1, 0, 1), the screen top moved 0x50");
		Check(Draws(closing.Ticks[3], {{0, 1, 150, 2, 1}, {8, 4, 60, 1, 1}, {2, 7, 170, 15, 3}, {2, 12, 170, 20, 3},
				{2, 5, 170, 25, 3}, {9, 3, 85, 5, 4}}),
			"slide closing tick 3: frames 5 + d, 11 + d, the map button 1 + d, the screen d");
		Check(Draws(closing.Ticks[7], {{8, 6, 60, 1, 1}, {0, 1, 190, 0, 1}, {10, 1, 150, 2, 1}, {2, 10, 170, 15, 3},
				{2, 16, 170, 20, 3}, {2, 9, 170, 25, 3}, {11, 0, 5, 5, 4}}),
			"slide closing tick 7: the map button's 6 first, the side top and the warning frame, the background");
		Check(Draws(closing.Ticks[11], {{8, 6, 60, 1, 1}, {0, 1, 190, 0, 1}, {10, 5, 150, 2, 1}, {2, 10, 170, 15, 3},
				{2, 10, 170, 20, 3}, {2, 10, 170, 25, 3}, {11, 0, 5, 5, 4}}),
			"slide closing tick 11: the rows at 10");
	}
	// Each tick: the column from the warning's corner (its height the rows'
	// bottom: 3 x 5 + 10) and the main screen, moved by (3, 4).
	Check(closing.Copies.size() == 24, "slide: two copies a tick");
	if (closing.Copies.size() == 24) {
		Check(Same(closing.Copies[0].To, 153, 6, 30, 25) && Same(closing.Copies[0].From, 150, 2, 30, 25)
				&& !closing.Copies[0].Transparent && closing.Copies[0].Unknown2,
			"slide: the column copied, moved by the window's offset");
		Check(Same(closing.Copies[23].To, 8, 9, 20, 8) && Same(closing.Copies[23].From, 5, 5, 20, 8)
				&& !closing.Copies[23].Transparent && closing.Copies[23].Unknown2,
			"slide: the main screen copied last");
	}
	Check(closing.Log == "enum w0 0\nenum w0 0\nsend w0 0x4ED 0x0 0\n" && mouse.Shows == 0,
		"slide closing: the two counts, then 0x4ED; the cursor left alone");

	// Opening, no top panel, no bottom row (three rows: one counted, two
	// more), below 800: the column is the rows'.
	element->SetHasTopPanelAnimation(false);
	rowsB = 0;
	mouse.RefCount = -2;
	Slide const opening = RunSlide(handle, true, 799);
	Check(opening.Ticks.size() == 12, "slide opening: 12 ticks");
	if (opening.Ticks.size() == 12) {
		Check(Draws(opening.Ticks[0], {{8, 6, 60, 1, 1}, {2, 10, 170, 15, 3}, {2, 10, 170, 20, 3},
				{2, 10, 170, 25, 3}, {9, 5, 5, 5, 4}}),
			"slide opening tick 0: the map button's 6, rows before at 10, the screen top's 5 not moved");
		Check(Draws(opening.Ticks[2], {{8, 4, 60, 1, 1}, {2, 9, 170, 15, 3}, {2, 16, 170, 20, 3},
				{2, 10, 170, 25, 3}, {9, 3, 5, 5, 4}}),
			"slide opening tick 2: frames 10 - d, 16 - d, 6 - d, 5 - d");
		Check(Draws(opening.Ticks[8], {{8, 0, 60, 1, 1}, {2, 1, 170, 15, 3}, {2, 0, 170, 20, 3},
				{2, 11, 170, 25, 3}, {9, 0, 5, 5, 4}}),
			"slide opening tick 8: after the slide the map button's 0, rows 1 and 0, the screen top's 0");
	}
	Check(opening.Copies.size() == 24 && Same(opening.Copies[0].To, 173, 14, 1, 15)
			&& Same(opening.Copies[0].From, 170, 10, 1, 15),
		"slide opening: the column is the rows' (3 x 5 tall)");
	Check(opening.Log == "enum w0 0\nenum w0 0\nsend w0 0x4EC 0x0 0\n" && mouse.Shows == 2 && mouse.RefCount == 0,
		"slide opening: the cursor shown until its count is 0, then 0x4EC");

	Platform::ClientToScreenHandler = nullptr;
	WWMouseClass::Instance = savedMouse;
	RulesClass::Instance = savedRules;
	ButtonBackgroundCount = 0;
	W19a::Clear(Dialogs);
	W19a::Uninstall();
}

} // namespace

int main()
{
	TestPieces();
	TestSideArt();
	TestPaintPicture();
	TestPaintBands();
	TestMenuSlide();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w19a_dialogpaint: ok\n");
	return 0;
}
