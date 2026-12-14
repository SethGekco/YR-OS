// The owner-drawn dialogs' WM_PAINT (wave 19a, foundation pass): Paint,
// which keeps a picture of each dialog and copies it onto the screen, and
// the frame and sidebar pieces it draws on that picture.
#include "ui/ownerdraw.h"

#include "audio/vocclass.h"
#include "drawing/shapedraw.h"
#include "game/gameoptionsclass.h"
#include "graphics/surface.h"
#include "library/alpha8.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "pending/seams_net.h"
#include "platform/sleep.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/windowtree.h"
#include "runtime/fixes.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "ui/pcx.h"
#include "ui/ui.h"
#include "ui/wwmouseclass.h"

#include <vector>

SHPStruct * OwnerDraw::ScreenTopShape = nullptr; // 0xB0FB00

namespace {

// One piece: frame `frame` of `shape` at `where` within `bounds`, flag
// 0x400, brightness 1000, nothing else.
void Draw_Piece(Surface * surface, ConvertClass * convert, SHPStruct * shape, int frame, Point2D const & where,
	RectangleStruct const * bounds)
{
	CC_Draw_Shape(surface, convert, shape, frame, &where, bounds, 0x400, nullptr, 0, 0, 1000, 0, nullptr, 0, 0, 0); // 0x4AED70
}

// A rectangle's corner, through CopyPoint (0x72A9C0) as the executable
// takes it.
Point2D Corner(RectangleStruct const & rect)
{
	Point2D const from{rect.X, rect.Y}; // +0x00, +0x04
	Point2D where{};
	OwnerDraw::CopyPoint(&where, &from);
	return where;
}

// A piece's frame from where `tick` is against its entry: `before` until
// the entry, `first` + d * `step` for the six ticks d from it, `after`.
int Slide_Frame(int d, int before, int first, int step, int after)
{
	if (d < 0) {
		return before;
	}
	if (d >= 6) {
		return after;
	}
	return d * step + first;
}

} // namespace

// gamemd 0x72E860 OwnerDraw::DrawMapButton(Surface *, RectangleStruct const *) (?)
void OwnerDraw::DrawMapButton(Surface * surface, RectangleStruct const * bounds)
{
	Point2D const where{MapButtonRect->X, MapButtonRect->Y}; // 0xB0FC14; +0x00, +0x04
	Draw_Piece(surface, ShellConvert, MapButtonShape, 0, where, bounds); // 0xB0FBCC, 0xB0F9DC
}

// gamemd 0x72E8C0 OwnerDraw::DrawSideTopLit(Surface *, RectangleStruct const *) (?)
void OwnerDraw::DrawSideTopLit(Surface * surface, RectangleStruct const * bounds)
{
	Point2D const where{SideTopRect->X, SideTopRect->Y}; // 0xB0FC20
	Draw_Piece(surface, ShellConvert, SideTopShape, 1, where, bounds); // 0xB0FBCC, 0xB0FAF8
}

// gamemd 0x72E920 OwnerDraw::DrawScreenTop(Surface *, RectangleStruct const *) (?)
void OwnerDraw::DrawScreenTop(Surface * surface, RectangleStruct const * bounds)
{
	Point2D where{MainScreenRect->X, MainScreenRect->Y}; // 0xB0FC1C
	if (Drawing::RenderWidth >= 800) { // 0x8A00A4
		where.X += 0x50;
	}
	Draw_Piece(surface, ScreenAnimConvert, ScreenTopShape, 0, where, bounds); // 0xB0FBA8, 0xB0FB00
}

// gamemd 0x72F540 OwnerDraw::DrawSideArt(Surface *, RectangleStruct const *, bool) (?)
void OwnerDraw::DrawSideArt(Surface * surface, RectangleStruct const * bounds, bool commandBarOpen)
{
	if (!TabClass::unknown_B0FC0C) { // 0xB0FC0C
		LoadSideShapes();   // 0x72FA10
		LoadSidePalettes(); // 0x72FBC0
		LayoutSideArt(GameOptionsClass::Instance.ScreenWidth, GameOptionsClass::Instance.ScreenHeight); // 0x72FC60; 0xA8EB84, 0xA8EB88
		TabClass::unknown_B0FC0C = true;
	}
	surface->Fill(0); // slot 6

	// One point on the stack, rewritten for each piece.
	Point2D where{SideBackgroundRect->X, SideBackgroundRect->Y}; // 0xB0FC30
	SHPStruct * const background = Drawing::RenderWidth == 640 ? SideBackgroundSmallShape // 0xB0FAD4
		: Drawing::RenderWidth == 800 ? SideBackgroundMediumShape                       // 0xB0FAC8
		: SideBackgroundLargeShape;                                                    // 0xB0FA50
	Draw_Piece(surface, SideBackgroundConvert, background, 0, where, bounds); // 0xB0FBF0

	where = Point2D{CreditsRect->X, CreditsRect->Y}; // 0xB0FC34
	Draw_Piece(surface, SideButtonConvert, static_cast<SHPStruct *>(TabClass::unknown_B0FB08), 0, where, bounds); // 0xB0FBE8
	where = Point2D{SideTopPieceRect->X, SideTopPieceRect->Y}; // 0xB0FC38
	Draw_Piece(surface, SideButtonConvert, SideTopPieceShape, 0, where, bounds); // 0xB0F9E0
	where = Point2D{RadarRect->X, RadarRect->Y}; // 0xB0FC3C
	Draw_Piece(surface, RadarConvert, static_cast<SHPStruct *>(TabClass::unknown_B0FA68), 0, where, bounds); // 0xB0FBF8
	where = Point2D{Side1Rect->X, Side1Rect->Y}; // 0xB0FC44
	Draw_Piece(surface, SideButtonConvert, Side1Shape, 0, where, bounds); // 0xB0FA70

	// The count and the slot's height read again each time.
	where = Point2D{InGameButtonSlotRect->X, InGameButtonSlotRect->Y}; // 0xB0FC48
	for (int i = 0; i < SideButtonSlotCount; ++i) { // 0xB0FADC
		Draw_Piece(surface, SideButtonConvert, Side2BShape, 0, where, bounds); // 0xB0FA00
		where.Y += InGameButtonSlotRect->Height; // +0x0C
	}

	where = Point2D{InGameSideBottomRect->X, InGameSideBottomRect->Y}; // 0xB0FC4C
	Draw_Piece(surface, SideButtonConvert, Side3Shape, 0, where, bounds); // 0xB0FA8C
	where = Point2D{InGameSideBaseRect->X, InGameSideBaseRect->Y}; // 0xB0FC50
	Draw_Piece(surface, SideButtonConvert, AddonShape, 0, where, bounds); // 0xB0FA48

	// The spacer's bounds: `bounds` with WindowBounds' width less 0xA8 (the
	// window's corner and height are stored beside it and not read).
	RectangleStruct const spacerBounds{bounds->X, bounds->Y, DSurface::WindowBounds.Width - 0xA8, bounds->Height}; // 0x886FB8
	where = Point2D{LeftSpacerRect->X, LeftSpacerRect->Y}; // 0xB0FC5C
	Draw_Piece(surface, SideButtonConvert, static_cast<SHPStruct *>(TabClass::unknown_B0FA3C), 0, where, &spacerBounds);

	auto * const endCap = static_cast<SHPStruct *>(TabClass::unknown_B0FA90); // 0xB0FA90
	if (commandBarOpen) {
		where = Point2D{TabClass::unknown_B0FC60->X, TabClass::unknown_B0FC60->Y}; // 0xB0FC60
		Draw_Piece(surface, SideButtonConvert, endCap, 2, where, bounds);
		// The count and the piece's width read again each time.
		where = Point2D{TabClass::unknown_B0FC68->X, TabClass::unknown_B0FC68->Y}; // 0xB0FC68
		for (int i = 0; i < TabClass::unknown_B0F9E4; ++i) { // 0xB0F9E4
			Draw_Piece(surface, SideButtonConvert, static_cast<SHPStruct *>(TabClass::unknown_B0FAA8), 0, where, bounds);
			where.X += TabClass::unknown_B0FC68->Width; // +0x08
		}
	} else {
		where = Point2D{TabClass::unknown_B0FC64->X, TabClass::unknown_B0FC64->Y}; // 0xB0FC64
		Draw_Piece(surface, SideButtonConvert, endCap, 2, where, bounds);
	}
	where = Point2D{TabClass::unknown_B0FC6C->X, TabClass::unknown_B0FC6C->Y}; // 0xB0FC6C
	Draw_Piece(surface, SideButtonConvert, static_cast<SHPStruct *>(TabClass::unknown_B0FABC), 0, where, bounds);
}

// gamemd 0x621E90 OwnerDraw::Paint(HWND)
void OwnerDraw::Paint(void * dialog)
{
	// The lookups of 0xAC1B00 inline throughout (the first through its
	// KeyHash, 0x625070).
	OwnerDrawDialogElement * const element = Dialogs.Find(dialog);
	if (element == nullptr) {
		return;
	}
	LTRBStruct client;
	LTRBStruct display;
	if constexpr (Fixes::Enabled) {
		// FIX PaintRectsUnset: the executable reads its stack (garbage C++
		// cannot reproduce) for the client and display rectangles when
		// GetClientRect or GetDisplayRect fails; this makes them zero.
		client = LTRBStruct{};
		display = LTRBStruct{};
	}
	Platform::Get_Client_Rect(dialog, &client); // 0x7E14C4
	UI::GetDisplayRect(dialog, &display); // 0x775690
	int width = display.Right - display.Left;
	if (width <= client.Right) {
		width = client.Right;
	}
	int height = display.Bottom - display.Top;
	if (height <= client.Bottom) {
		height = client.Bottom;
	}
	RectangleStruct const place{display.Left, display.Top, width, height};
	if (element->NeedsControlImage != 0) { // +0x20
		return;
	}

	Surface * surface = element->CacheSurface; // +0x10
	if (surface == nullptr) {
		// operator new(0x20), the BSurface constructor inline (XSurface's
		// vtable, then 2 bytes a pixel, the buffer 0x43AD00, BSurface's
		// vtable). The executable keeps a failed allocation's null.
		surface = new BSurface(client.Right, client.Bottom);
		element->CacheSurface = surface;
		++CacheSurfaceCount; // 0xAC48B4
	}

	int const band = element->LayoutBand(); // +0xB0
	if (band == 1) {
		if (SessionClass::Instance.IsInGameFrameActive()) { // 0xA8B238; 0x69BBE0
			DrawSideArt(surface, &place, false); // 0x72F540
		} else if (IsFrameLoaded()) { // 0x72E260
			DrawFrame(surface, &place, !element->Unknown0D4()); // 0x72E450; +0xD4
			OwnerDrawDialogElement const * found = Dialogs.Find(dialog);
			ConvertClass * const convert = found != nullptr ? found->StaticShapeDrawer : nullptr; // +0x74
			found = Dialogs.Find(dialog);
			SHPStruct * const small = found != nullptr ? found->DialogBackground : nullptr; // +0xE0
			found = Dialogs.Find(dialog);
			SHPStruct * const large = found != nullptr ? found->DialogBackgroundEx : nullptr; // +0xE4
			DrawMainScreen(surface, &place, convert, small, large); // 0x72E730
			if (element->HasTopPanelAnimation()) { // +0xD5
				DrawSideTopLit(surface, &place); // 0x72E8C0
			}
			if (element->HasButtonAnimation()) { // +0xD6
				DrawMapButton(surface, &place); // 0x72E860
			}
			found = Dialogs.Find(dialog);
			if (found != nullptr && found->HasMainScreenAnimation()) { // +0xD7
				DrawScreenTop(surface, &place); // 0x72E920
			}
		}
	} else if (band == 2) {
		RectangleStruct const whole{0, 0, width, height};
		// FIX PaintNoScreen: the executable copies from and onto
		// DSurface::Alternate (0x887310) unchecked, through null without
		// one; this copies nothing then.
		if (!Fixes::Enabled || DSurface::Alternate != nullptr) {
			surface->CopyFromPart(&whole, DSurface::Alternate, &place, false, true); // slot 2; 0x887310
		}
		ConvertClass * convert = nullptr;
		SHPStruct * shape = nullptr;
		if (SessionClass::Instance.IsInGameFrameActive()) { // 0x69BBE0
			int const side = ScenarioClass::Instance->PlayerSideIndex; // 0xA8B230; +0x34B8
			if (side == 0) {
				shape = DialogBackgroundShapes[1]; // 0xB0FC84
				convert = GetDialogConvert();      // 0x72AFF0
			} else if (side == 1) {
				shape = DialogBackgroundShapes[2]; // 0xB0FC88
				convert = GetDialogConvert();
			} else {
				shape = DialogBackgroundShapes[3]; // 0xB0FC8C
				convert = GetDialogYConvert();     // 0x72B010
				if constexpr (Library::Points) {
					// LIBRARY Alpha8 the fourth side's UI (1.10):
					// PUDLGBK04.SHP with DIALOG04.PAL.
					Library::Alpha8::Fourth_Dialog(side, shape, convert);
				}
			}
			if constexpr (Library::Points) {
				// LIBRARY Gamma6 DialogBackground.Image=, .Palette= (Ares
				// 0.7).
				Library::Gamma6::Side_Dialog(side, shape, convert);
			}
		} else {
			shape = DialogBackgroundShapes[0]; // 0xB0FC80
			convert = GetDialogNConvert();     // 0x72B030
		}
		Point2D const corner{0, 0};
		if (convert != nullptr && shape != nullptr) {
			CC_Draw_Shape(surface, convert, shape, 0, &corner, &whole, 0x400, nullptr, 0, 0, 1000, 0, nullptr, 0, 0, 0); // 0x4AED70
		}
	} else {
		BSurface * const picture = PCX::Instance.GetSurface(DialogBackgroundPicture, nullptr); // 0x6BA140; 0xAC4848, 0x833654
		RectangleStruct const whole{0, 0, width, height};
		RectangleStruct from{place.X, place.Y, width, height};
		// FIX PaintNoPicture: the executable asks the picture its size
		// unchecked, through null when "dbak6440.pcx" is not loaded; this
		// copies nothing then.
		if (!Fixes::Enabled || picture != nullptr) {
			int const pictureWidth = picture->GetWidth();   // slot 31
			int const pictureHeight = picture->GetHeight(); // slot 32
			// Signed halves (rounded toward zero).
			if (Drawing::RenderWidth > pictureWidth) { // 0x8A00A4
				from.X -= (Drawing::RenderWidth - pictureWidth) / 2;
			}
			if (Drawing::RenderHeight > pictureHeight) { // 0x8A00A8
				from.Y -= (Drawing::RenderHeight - pictureHeight) / 2;
			}
			surface->CopyFromPart(&whole, picture, &from, false, true); // slot 2
		}
	}

	// The surface checked (a failed allocation's null); the screen
	// unchecked (see FIX PaintNoScreen).
	if (surface != nullptr && (!Fixes::Enabled || DSurface::Alternate != nullptr)) {
		RectangleStruct const whole{0, 0, width, height};
		DSurface::Alternate->CopyFromPart(&place, surface, &whole, false, true); // slot 2
	}
}

// gamemd 0x6214B0 OwnerDraw::CopyDimmedBackground(RectangleStruct *, HWND, unsigned int)
void OwnerDraw::CopyDimmedBackground(RectangleStruct const * rect, void * window, unsigned alpha)
{
	// The lookups of 0xAC1B00 inline (through its KeyHash, 0xAC1B18).
	OwnerDrawDialogElement * const element = Dialogs.Find(window);
	// The two rectangles are what the stack held when GetClientRect or
	// GetDisplayRect fails.
	LTRBStruct client;
	LTRBStruct display;
	if constexpr (Fixes::Enabled) {
		// FIX DimmedBackgroundRectsUnset: the executable reads its stack
		// (garbage C++ cannot reproduce) for the client, display and
		// parent's display rectangles when the window calls fail; this
		// makes them zero.
		client = LTRBStruct{};
		display = LTRBStruct{};
	}
	Platform::Get_Client_Rect(window, &client); // 0x7E14C4
	UI::GetDisplayRect(window, &display); // 0x775690
	if constexpr (Fixes::Enabled) {
		// FIX DimmedBackgroundNoElement: the executable reads the picture
		// (+0x10) of the window's entry and of its parent's unchecked,
		// through null for a window or parent not in Dialogs; this does
		// nothing for such a window and takes such a parent as having no
		// picture.
		if (element == nullptr) {
			return;
		}
	}

	Surface * surface = element->CacheSurface; // +0x10
	if (surface == nullptr) {
		// operator new(0x20), the BSurface constructor inline (XSurface's
		// vtable, 2 bytes a pixel, the buffer 0x43AD00, BSurface's vtable).
		surface = new BSurface(client.Right + 1, client.Bottom + 1);
		element->CacheSurface = surface;
		++CacheSurfaceCount; // 0xAC48B4
		RectangleStruct const whole{0, 0, client.Right + 1, client.Bottom + 1};
		void * const parent = Platform::Get_Parent(window); // 0x7E14EC
		OwnerDrawDialogElement const * const above = Dialogs.Find(parent);
		Surface * const parentPicture = !Fixes::Enabled || above != nullptr ? above->CacheSurface : nullptr; // +0x10 (see FIX DimmedBackgroundNoElement)
		int const width = display.Right - display.Left + 1;
		int const height = display.Bottom - display.Top + 1;
		if (parentPicture != nullptr) {
			LTRBStruct parentDisplay; // (see FIX DimmedBackgroundRectsUnset)
			if constexpr (Fixes::Enabled) {
				parentDisplay = LTRBStruct{};
			}
			UI::GetDisplayRect(parent, &parentDisplay); // 0x775690
			RectangleStruct const from{display.Left - parentDisplay.Left, display.Top - parentDisplay.Top, width, height};
			surface->CopyFromPart(&whole, parentPicture, &from, false, true); // slot 2
		} else if (DSurface::Primary != nullptr) { // 0x887308
			RectangleStruct const from{display.Left, display.Top, width, height};
			surface->CopyFromPart(&whole, DSurface::Primary, &from, false, true); // slot 2
		}

		auto * pixel = static_cast<unsigned short *>(surface->Lock(0, 0)); // slot 23
		if (pixel != nullptr) {
			unsigned const weight = alpha & 0xFF;
			unsigned const inverse = 0xFF - weight;
			for (int i = 0; i < surface->GetHeight() * surface->GetWidth(); ++i, ++pixel) { // slots 32, 31
				unsigned const old = *pixel;
				BlendAlpha = static_cast<int>(weight);    // 0xB78834
				BlendInverse = static_cast<int>(inverse); // 0xB78838
				unsigned const green = ((ColorShiftGreen & old) * inverse >> 8) & ColorShiftGreen; // 0xAC48BA
				unsigned const red = ((ColorShiftRed & old) * inverse >> 8) & ColorShiftRed;       // 0xAC48B8
				unsigned const blue = (ColorShiftBlue & old) * inverse >> 8;                        // 0xAC48BC
				*pixel = static_cast<unsigned short>(green | red | blue);
			}
			surface->Unlock(); // slot 24
		}
	}

	// FIX DimmedBackgroundNoScreen: the executable copies onto
	// DSurface::Alternate unchecked, through null without one; this copies
	// nothing then.
	if (!Fixes::Enabled || DSurface::Alternate != nullptr) { // 0x887310
		RectangleStruct const from{rect->X - display.Left, rect->Y - display.Top, rect->Width, rect->Height};
		DSurface::Alternate->CopyFromPart(rect, surface, &from, false, true); // slot 2
	}
}

// gamemd 0x6071E0 OwnerDraw::DrawCampaignMenuTransition(HWND, bool)
void OwnerDraw::DrawCampaignMenuTransition(void * dialog, bool opening)
{
	// Each flag its own lookup of 0xAC1B00 (inline; false without an entry).
	OwnerDrawDialogElement const * found = Dialogs.Find(dialog);
	bool const screenAnimation = found != nullptr && found->HasMainScreenAnimation(); // +0xD7
	found = Dialogs.Find(dialog);
	bool const buttonAnimation = found != nullptr && found->HasButtonAnimation(); // +0xD6
	found = Dialogs.Find(dialog);
	bool const topPanelAnimation = found != nullptr && found->HasTopPanelAnimation(); // +0xD5

	// The converts, the shapes, the count and the rectangles are read once;
	// SideBottomRect and ScreenBackgroundShape every tick.
	ConvertClass * const shellConvert = GetShellConvert();            // 0x72E280
	ConvertClass * const buttonConvert = GetSmallButtonAnimConvert(); // 0x72E2C0
	SHPStruct * const buttonShape = SmallButtonAnimShape;  // 0xB0FAC4
	SHPStruct * const mapButtonShape = MapButtonShape;     // 0xB0F9DC
	SHPStruct * const sideTopShape = SideTopShape;         // 0xB0FAF8
	SHPStruct * const warningShape = WarningTemplateShape; // 0xB0FAC0
	ConvertClass * const screenConvert = GetScreenAnimConvert(); // 0x72D450
	SHPStruct * const screenTopShape = ScreenTopShape;     // 0xB0FB00
	// FIX TransitionNegativeCount: the executable sizes its table with a
	// negative count as it is (operator new of (count + 3) * 4) and writes
	// before it; this takes such a count as 0.
	int const count = Fixes::Enabled && ButtonBackgroundCount < 0 ? 0 : ButtonBackgroundCount; // 0xB0FA20

	// FIX TransitionNoScreens: the executable draws on and copies between
	// DSurface::Primary and DSurface::Alternate unchecked, through null
	// without them; this draws and copies nothing then (the ticks kept).
	bool const screens = !Fixes::Enabled || (DSurface::Primary != nullptr && DSurface::Alternate != nullptr); // 0x887308, 0x887310
	RectangleStruct screen{};
	if (screens) {
		DSurface::Alternate->GetRect(&screen); // slot 30
	}
	RectangleStruct const sideTop = *SideTopRect;         // 0xB0FC20
	RectangleStruct const mapButton = *MapButtonRect;     // 0xB0FC14
	RectangleStruct const warning = *WarningTemplateRect; // 0xB0FC18
	RectangleStruct const anim = *SmallButtonAnimRect;    // 0xB0FC10
	RectangleStruct const mainScreen = *MainScreenRect;   // 0xB0FC1C

	LTRBStruct display;
	LTRBStruct window;
	if constexpr (Fixes::Enabled) {
		// FIX TransitionRectsUnset: the executable reads its stack (garbage
		// C++ cannot reproduce) for the display and window rectangles when
		// a call fails; this makes them zero.
		display = LTRBStruct{};
		window = LTRBStruct{};
	}
	UI::GetDisplayRect(dialog, &display); // 0x775690
	Platform::Get_Window_Rect(dialog, &window); // 0x7E13BC
	int const dx = window.Left - display.Left;
	int const dy = window.Top - display.Top;

	// What is copied to the screen: the button rows' column (all the rows
	// tall), with the top panel from the warning template's corner, its
	// width; quirk kept: its height then is the rows' bottom edge (the
	// count's rows plus the first row's Y). On Primary it moves by the
	// window's offset from the display rectangle.
	RectangleStruct column{anim.X, anim.Y, anim.Width, anim.Height * count};
	if (topPanelAnimation) {
		column = RectangleStruct{warning.X, warning.Y, warning.Width, anim.Height * count + anim.Y};
	}
	RectangleStruct const columnOnScreen{column.X + dx, column.Y + dy, column.Width, column.Height};
	RectangleStruct const mainOnScreen{mainScreen.X + dx, mainScreen.Y + dy, mainScreen.Width, mainScreen.Height};

	int const step = opening ? -1 : 1;
	int const rowFirst = opening ? 10 : 5;      // the rows before the counted ones end
	int const rowOtherFirst = opening ? 16 : 11;
	int const mapFirst = opening ? 6 : 1;
	int const warningFirst = opening ? 5 : 0;
	int const screenFirst = opening ? 5 : 0;

	LayoutButtonCountA = 0; // 0xAC1CAC
	Platform::Enum_Child_Windows(dialog, &CountLayoutButtonA, 0); // 0x7E14E4; 0x60A180
	int const countedRows = LayoutButtonCountA;
	int top = anim.Y;
	if (buttonAnimation) {
		top += anim.Height;
	}
	LayoutButtonCountB = 0; // 0xAC4894
	Platform::Enum_Child_Windows(dialog, &CountLayoutButtonB, 0); // 0x60A250
	bool const bottomRow = LayoutButtonCountB >= 1;
	int rows = count - 1;
	if (!bottomRow) {
		++rows;
	}

	// operator new((count + 3) * 4): row i waits i + 1 ticks, the map
	// button and the screen none, the top panel count + 3 (written in this
	// order; row `count`'s entry is the map button's 0).
	// (A count below -3 sizes it past any allocation, a fault as in the
	// executable's operator new; see FIX TransitionNegativeCount.)
	std::vector<int> entries(static_cast<std::size_t>(count + 3));
	int * const table = entries.data();
	for (int i = 0; i <= count; ++i) {
		table[i] = i + 1;
	}
	table[count + 2] = 0;
	table[count + 1] = count + 3;
	table[count] = 0;
	// FIX TransitionEntryBound: the executable reads an entry outside its
	// table (counted rows beyond it, the bottom row with no rows) past its
	// end (heap garbage C++ cannot reproduce); this reads such an entry as
	// 0.
	auto const entry = [&entries, table](int index) {
		if constexpr (Fixes::Enabled) {
			if (index < 0 || index >= static_cast<int>(entries.size())) {
				return 0;
			}
		}
		return table[index];
	};
	int longest = 0;
	for (int i = 0; i < count + 3; ++i) {
		if (table[i] >= longest) {
			longest = table[i];
		}
	}
	int const ticks = longest + 6;

	auto const draw = [&](ConvertClass * convert, SHPStruct * shape, int frame, Point2D const & where) {
		if (screens) {
			Draw_Piece(DSurface::Alternate, convert, shape, frame, where, &screen); // 0x4AED70
		}
	};

	for (int tick = 0; tick < ticks; ++tick) {
		if (buttonAnimation) {
			// The map button before its slide, and after it when closing.
			int const d = tick - entry(count);
			if (d < 0) {
				draw(shellConvert, mapButtonShape, opening ? 6 : 0, Corner(mapButton));
			} else if (d >= 6 && !opening) {
				draw(shellConvert, mapButtonShape, 6, Corner(mapButton));
			}
		}
		if (topPanelAnimation) {
			Point2D const warningCorner = Corner(warning);
			int const d = tick - entry(count + 1);
			if (d < 0) {
				draw(shellConvert, sideTopShape, opening ? 0 : 1, warningCorner);
			} else if (d >= 6) {
				draw(shellConvert, sideTopShape, opening ? 1 : 0, warningCorner);
			} else {
				draw(shellConvert, sideTopShape, 1, Corner(sideTop));
				draw(shellConvert, warningShape, d * step + warningFirst, warningCorner);
			}
		}
		if (buttonAnimation) {
			// The map button's slide, and after it when opening. Its entry is
			// always 0: the two pieces' "before" frames (opening 6 and then 7)
			// are never drawn; kept as the executable has them.
			int const d = tick - entry(count);
			if (d < 6) {
				int const from = d < 0 ? -1 : d;
				draw(shellConvert, mapButtonShape, from * step + mapFirst, Corner(mapButton));
			} else if (opening) {
				draw(shellConvert, mapButtonShape, 0, Corner(mapButton));
			}
		}

		int y = top;
		for (int i = 0; i < countedRows; ++i) {
			int const frame = Slide_Frame(tick - entry(i), opening ? 10 : 1, rowFirst, step, opening ? 1 : 10);
			draw(buttonConvert, buttonShape, frame, Point2D{anim.X, y});
			y += anim.Height;
		}
		y = countedRows * anim.Height + top;
		for (int k = countedRows; k < rows; ++k) {
			int const frame = Slide_Frame(tick - entry(k), opening ? 10 : 0, rowOtherFirst, step, opening ? 0 : 10);
			draw(buttonConvert, buttonShape, frame, Point2D{anim.X, y});
			y += anim.Height;
		}
		if (bottomRow) {
			// One row up from the side's bottom piece (read every tick).
			Point2D const where{anim.X, SideBottomRect->Y - anim.Height}; // 0xB0FC28
			int const frame = Slide_Frame(tick - entry(count - 1), opening ? 10 : 1, rowFirst, step, opening ? 1 : 10);
			draw(buttonConvert, buttonShape, frame, where);
		}

		if (screenAnimation) {
			// The screen's top piece moves 0x50 right on a screen 800 wide or
			// more (0x7F5BE4); the background piece does not.
			Point2D where = Corner(mainScreen);
			int const d = tick - entry(count + 2);
			bool const topPiece = d < 0 ? !opening : d >= 6 ? opening : true;
			SHPStruct * const shape = topPiece ? screenTopShape : ScreenBackgroundShape; // 0xB0FB34
			if (topPiece && Drawing::RenderWidth >= 800) { // 0x8A00A4
				where.X += 0x50;
			}
			int const frame = d >= 0 && d < 6 ? d * step + screenFirst : 0;
			draw(screenConvert, shape, frame, where);
		}

		if (screens) {
			DSurface::Primary->Lock(0, 0);   // slot 23
			DSurface::Alternate->Lock(0, 0);
			DSurface::Primary->CopyFromPart(&columnOnScreen, DSurface::Alternate, &column, false, true); // slot 2
			if (screenAnimation) {
				DSurface::Primary->CopyFromPart(&mainOnScreen, DSurface::Alternate, &mainScreen, false, true);
			}
			DSurface::Alternate->Unlock(); // slot 24
			DSurface::Primary->Unlock();
		}
		Seam::Audio_Service();  // 0x406F70
		Platform::Sleep_For(30); // 0x7E11F0
	}
	// The table's operator delete (0x7C8B3D).

	if (opening) {
		VocClass::PlayGlobal(RulesClass::Instance->ShellButtonSlideSound, 0x2000, 1.0f, nullptr); // 0x750920; 0x8871E0 +0x750
		while (WWMouseClass::Instance->GetRefCount() != 0) { // 0x887640; slot 10
			WWMouseClass::Instance->ShowCursor(); // slot 4
		}
		Platform::Send_Message(dialog, 0x4EC, 0, 0); // 0x7E14A4
	} else {
		Platform::Send_Message(dialog, 0x4ED, 0, 0);
	}
}
