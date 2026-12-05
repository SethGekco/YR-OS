// The World Domination Tour map (wave 23w): the map screen's layout and art
// read from the tour's INI (WorldDominationTour::Map, its stand-in
// SelectionLayout in wol/wdt.h) and its territories.

#include "wol/wdt.h"

#include <new>

#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "file/ccfileclass.h"
#include "graphics/readpcx.h"
#include "graphics/surface.h"
#include "ini/iniclass.h"
#include "runtime/fixes.h"
#include "shell/msanim.h"
#include "shell/msfont.h"
#include "text/stringtable.h"
#include "wol/wdtvoices.h"

using WorldDominationTour::SelectionLayout;
using WorldDominationTour::Territory;

// ---------------------------------------------------------------------------
// Territories.

// gamemd 0x76F970 WorldDominationTour::Territory::Territory(int, INIClass &, Wstring &, Wstring &, Wstring &) (?)
Territory::Territory(int index, INIClass & ini, Wstring & section, Wstring & overlayPrefix, Wstring & nameKeyPrefix)
	: Index(index)
{
	Wstring digits;
	digits.FromInteger(index, 2); // 0x7B6320
	unknown_20 = (overlayPrefix + digits) + ".shp"; // 0x7B64E0, 0x7B4DA0 (0x849198), 0x7B4940

	Wstring number;
	number.FromInteger(index, 2);
	Wstring const label = nameKeyPrefix + number; // 0x7B64E0
	unknown_0C = StringTable::LoadString(label.PeekBuffer(), nullptr, "D:\\ra2mdpost\\WDTTerr.cpp", 0x27); // 0x734E60, 0x7B6880

	Wstring width;
	width.FromInteger(Drawing::RenderWidth); // 0x7B6290, 0x8A00A4
	Wstring targetKey = "Target_" + width; // 0x7B63C0 (0x848BDC)
	Point2D read;
	Target = ini.ReadPoint2D(read, section, targetKey, Target); // 0x529A30, the default the zeros above
	Wstring originKey = "Origin_" + width; // 0x849174
	Origin = ini.ReadPoint2D(read, section, originKey, Origin);

	if (Drawing::RenderWidth > 800) {
		if (Target.X == 0 && Target.Y == 0) {
			Wstring key("Target_800"); // 0x849168
			Target = ini.ReadPoint2D(read, section, key, Target);
		}
		if (Origin.X == 0 && Origin.Y == 0) {
			Wstring key("Origin_800"); // 0x84915C
			Origin = ini.ReadPoint2D(read, section, key, Origin);
		}
	}
}

// gamemd 0x76F910 WorldDominationTour::Territory::Make(rc_ptr<WorldDominationTour::Territory> *, int, INIClass &, Wstring &, Wstring &, Wstring &) (?)
rc_ptr<Territory> * Territory::Make(rc_ptr<Territory> * result, int index, INIClass & ini, Wstring & section,
	Wstring & overlayPrefix, Wstring & nameKeyPrefix)
{
	Territory * const territory = new (std::nothrow) Territory(index, ini, section, overlayPrefix, nameKeyPrefix); // 0x7C8E17, 0x30 bytes
	result->Assign(territory); // 0x65D430, 0x7F71C4, 0x65D480
	return result;
}

namespace {

// The shared steps of Load_Overlay and Load_Highlight: when the shape file
// is there, the overlay of it at `frame` put in `field`, hidden and added
// to the engine (the field kept otherwise). A failed allocation is stored
// as null and the executable calls through it (see FIX
// WDTOverlayAllocNull).
void Load_Territory_Overlay(Territory & territory, MSOverlayAnim * & field, MSEngine * engine,
	ConvertClass * palette, Point2D const * origin, int frame)
{
	int const x = territory.Origin.X + origin->X; // +0x18
	int const y = territory.Origin.Y + origin->Y; // +0x1C
	CCFileClass file(territory.unknown_20); // 0x473A30; destroyed at the end (0x43AE50, 0x431B80)
	if (!file.Exists(false)) { // 0x473C50
		return;
	}
	field = new (std::nothrow) MSOverlayAnim(territory.unknown_20, x, y, palette, 0, &engine->Anims, true, frame,
		false); // 0x7C8E17, 0x4C bytes; 0x5CC250
	bool made = true;
	if constexpr (Fixes::Enabled) {
		made = field != nullptr; // (see FIX WDTOverlayAllocNull)
	}
	if (made) {
		field->SetVisible(false); // slot 1
		engine->Add(field);       // 0x5D1C20
	}
}

} // namespace

// gamemd 0x76FB90 WorldDominationTour::Territory::Load_Overlay(MSEngine *, ConvertClass *, Point2D const *) (?)
void Territory::Load_Overlay(MSEngine * engine, ConvertClass * palette, Point2D const * origin)
{
	// FIX WDTOverlayAllocNull: when the overlay's allocation fails the
	// executable calls through the null animation (hidden, added to the
	// engine); this leaves it out (in Load_Territory_Overlay, shared with
	// Load_Highlight 0x76FC50).
	Load_Territory_Overlay(*this, Overlay, engine, palette, origin, -1); // +0x24
}

// gamemd 0x76FC50 WorldDominationTour::Territory::Load_Highlight(MSEngine *, ConvertClass *, Point2D const *) (?)
void Territory::Load_Highlight(MSEngine * engine, ConvertClass * palette, Point2D const * origin)
{
	Load_Territory_Overlay(*this, Highlight, engine, palette, origin, 0); // +0x28
}

// ---------------------------------------------------------------------------
// The map.

// gamemd 0x768000 WorldDominationTour::Map::Map(int, int, int) (?)
SelectionLayout::SelectionLayout(int key, int unknown, int side) : unknown_08(key), unknown_0C(unknown), Side(side)
{
	// HelpBarPosition, BackButtonRect and the four boxes are left as the
	// heap left them.
	if constexpr (Fixes::Enabled) {
		// FIX WDTMapLayoutUnset: the executable leaves the help bar's
		// position, the back button's rectangle and the four boxes as the
		// heap left them, and Load reads the boxes with themselves as the
		// defaults (garbage C++ cannot reproduce for keys the art section
		// lacks); this zeroes them.
		HelpBarPosition = Point2D{0, 0};
		BackButtonRect = RectangleStruct{0, 0, 0, 0};
		NameBox = RectangleStruct{0, 0, 0, 0};
		HintBox = RectangleStruct{0, 0, 0, 0};
		TitleBox = RectangleStruct{0, 0, 0, 0};
		BackTextBox = RectangleStruct{0, 0, 0, 0};
	}
}

// gamemd 0x767FB0 WorldDominationTour::Map::Make(rc_ptr<WorldDominationTour::Map> *, int, int, int) (?)
rc_ptr<WorldDominationTour::Map> * SelectionLayout::Make(rc_ptr<Map> * result, int key, int unknown, int side)
{
	SelectionLayout * const map = new (std::nothrow) SelectionLayout(key, unknown, side); // 0x7C8E17, 0xD4 bytes; 0x768000
	result->Assign(map); // 0x65D430, 0x7F712C, 0x65D480
	return result;
}

// gamemd 0x769330 WorldDominationTour::Map::Territory_At(Point2D const *) const (?)
int SelectionLayout::Territory_At(Point2D const * point) const
{
	Point2D local{point->X - Origin.X, point->Y - Origin.Y}; // +0x44, +0x48
	if constexpr (Fixes::Enabled) {
		// FIX WDTClickMapNull: the executable reads the click map's size
		// through a null ClickMap (+0x24); this answers -1 then.
		if (ClickMap == nullptr) {
			return -1;
		}
	}
	if (local.X >= 0 && local.X < ClickMap->GetWidth() && local.Y >= 0 && local.Y < ClickMap->GetHeight()) { // slots 31, 32
		return static_cast<int>(ClickMap->GetPixel(&local)); // slot 10
	}
	return -1;
}

// gamemd 0x7692D0 WorldDominationTour::Map::AnimationPalette::~AnimationPalette() (?)
WorldDominationTour::MapAnimationPalette::~MapAnimationPalette()
{
	delete Palette; // slot 0 (1), when not null
	// Name by its own destructor (0x7B46F0).
}

// gamemd 0x7680C0 WorldDominationTour::Map::~Map() (?)
// gamemd 0x769C00 WorldDominationTour::Map::~Map() (deleting) (?)
SelectionLayout::~SelectionLayout()
{
	delete ClickMap;       // slot 0 (1), when not null
	delete OverlayPalette; // the same
	for (int i = 0; i < Palettes.Count; ++i) {
		MapAnimationPalette * const entry = Palettes.Items[i];
		if (entry != nullptr) {
			delete entry; // the entry's destructor in line (0x7692D0: its palette, its name), operator delete 0x7C8B3D
		}
	}
	if constexpr (Fixes::Enabled) {
		// FIX WDTMapSurfacesNull: the executable fills and copies through
		// DSurface::Alternate, Hidden and Primary without a test (always
		// there on the tour screens); this skips a missing one.
		if (DSurface::Alternate != nullptr) {
			DSurface::Alternate->Fill(0); // 0x887310 slot 6
		}
		if (DSurface::Hidden != nullptr) {
			DSurface::Hidden->Fill(0); // 0x88730C slot 6
			if (DSurface::Primary != nullptr) {
				DSurface::Primary->CopyFromWhole(DSurface::Hidden, false, true); // 0x887308 slot 1
			}
		}
	} else {
		DSurface::Alternate->Fill(0); // 0x887310 slot 6
		DSurface::Hidden->Fill(0);    // 0x88730C slot 6
		DSurface::Primary->CopyFromWhole(DSurface::Hidden, false, true); // 0x887308 slot 1
	}
	delete BackButtonPalette;
	// Then the palettes' vector (0x7F71A4: its block freed when owned), the
	// territories' (0x7F7184: delete[] of the items), OverlayPrefix and
	// RefCounted's destructor, as the members go.
}

// gamemd 0x7681E0 WorldDominationTour::Map::Load(INIClass &, MSEngine *, int) (?)
void SelectionLayout::Load(INIClass & ini, MSEngine * engine, int unused)
{
	(void)unused;
	Wstring mapSection; // 0x48
	{
		Wstring empty("");
		Wstring maps("MAPS"); // 0x848B34
		Wstring key;
		key.FromInteger(unknown_08); // 0x7B6290
		ini.ReadString(maps, key, empty, mapSection); // 0x528C00
	}
	Wstring sideSection; // 0x2C
	{
		Wstring empty("");
		Wstring side = WOL::WDT_Side_Code(Side); // 0x7AF2A0 (copied: ReadString takes the key non-const)
		ini.ReadString(mapSection, side, empty, sideSection);
	}
	Wstring art; // 0x20
	{
		Wstring empty("");
		Wstring width;
		width.FromInteger(Drawing::RenderWidth); // 0x8A00A4
		Wstring key = "Art_" + width; // 0x7B63C0 (0x848B2C)
		bool const found = ini.ReadString(sideSection, key, empty, art) > 0;
		if (Drawing::RenderWidth > 800 && !found) {
			Wstring empty800("");
			Wstring key800("Art_800"); // 0x848B24
			ini.ReadString(sideSection, key800, empty800, art);
		}
	}

	Point2D read;
	Point2D size{640, 400};
	{
		Wstring key("Size"); // 0x820178
		size = ini.ReadPoint2D(read, art, key, size); // 0x529A30
	}
	Point2D sideBarSize{0, 0};
	{
		Wstring key("SideBarSize"); // 0x848B18
		sideBarSize = ini.ReadPoint2D(read, art, key, sideBarSize);
	}
	Point2D helpBarSize{0, 0};
	{
		Wstring key("HelpBarSize"); // 0x848B0C
		helpBarSize = ini.ReadPoint2D(read, art, key, helpBarSize);
	}
	// The map centred on the hidden surface (slots 32 and 31; `cdq; sub;
	// sar`: halves rounded toward zero).
	int const height = DSurface::Hidden->GetHeight() - helpBarSize.Y - size.Y;
	int const width = DSurface::Hidden->GetWidth() - sideBarSize.X - size.X;
	Origin.X = width / 2;
	Origin.Y = height / 2;
	HelpBarPosition.X = Origin.X;
	HelpBarPosition.Y = Origin.Y + size.Y;

	// The four boxes, each with itself as the default, moved by Origin.
	struct Box
	{
		char const * Key;
		RectangleStruct * Rect;
	};
	Box const boxes[] = {
		{"TextRect", &NameBox},        // 0x8302F0, +0x7C
		{"TooltipRect", &HintBox},     // 0x848B00, +0x8C
		{"TitleRect", &TitleBox},      // 0x848AF4, +0x9C
		{"BackTextRect", &BackTextBox} // 0x848AE4, +0xAC
	};
	for (Box const & box : boxes) {
		Wstring key(box.Key);
		int rect[4];
		int const * const got = ini.Read4Integers(rect, art, key, &box.Rect->X); // 0x527F20
		box.Rect->X = got[0];
		box.Rect->Y = got[1];
		box.Rect->Width = got[2];
		box.Rect->Height = got[3];
		box.Rect->X += Origin.X;
		box.Rect->Y += Origin.Y;
	}

	Wstring file; // 0x1C
	{
		Wstring empty("");
		Wstring key("Opening"); // 0x848ADC
		ini.ReadString(art, key, empty, file);
	}
	if (file.Length() != 0) {
		RectangleStruct const area(Origin.X, Origin.Y, size.X, size.Y);
		Opening = new (std::nothrow) MSBinkAnim(file, DSurface::Alternate, &engine->Anims, area, false); // 0x3C bytes, 0x5CC760
		engine->Add(Opening); // 0x5D1C20, also when not made
	}

	{
		Wstring empty("");
		Wstring key("Background"); // 0x8241B4
		ini.ReadString(art, key, empty, file);
	}
	Background = new (std::nothrow) MSPCXAnim(file, &engine->Anims, Origin, true); // 0x3C bytes, 0x5CE640
	if (Opening != nullptr && Background != nullptr) {
		Background->SetVisible(false); // slot 1: hidden under the movie
	}
	engine->Add(Background);

	{
		Wstring none(static_cast<char const *>(nullptr));
		Wstring key("ClickMap"); // 0x8304B4
		ini.ReadString(art, key, none, file);
	}
	CCFileClass clickMap(file); // 0x473A30; destroyed at the end, as the executable's
	ClickMap = Read_PCX_File(&clickMap, nullptr, nullptr, 0); // 0x630310
	clickMap.Close(); // 0x473CE0

	MSPCXAnim * sideBar = nullptr; // 0x24
	{
		Wstring empty("");
		Wstring key("SideBar"); // 0x848AD4
		ini.ReadString(art, key, empty, file);
	}
	if (file.Length() != 0) {
		Point2D const at{size.X + Origin.X, (DSurface::Hidden->GetHeight() - sideBarSize.Y) / 2};
		sideBar = new (std::nothrow) MSPCXAnim(file, &engine->Anims, at, true);
	}
	engine->Add(sideBar); // not kept

	{
		Wstring empty("");
		Wstring key("HelpBar"); // 0x848ACC
		ini.ReadString(art, key, empty, file);
	}
	if (file.Length() != 0) {
		HelpBar = new (std::nothrow) MSPCXAnim(file, &engine->Anims, HelpBarPosition, true);
	}
	engine->Add(HelpBar); // the old one again when none is named

	{
		Wstring key("BackButtonRectangle"); // 0x848AB8
		int rect[4];
		int const * const got = ini.Read4Integers(rect, art, key, &BackButtonRect.X);
		BackButtonRect.X = got[0];
		BackButtonRect.Y = got[1];
		BackButtonRect.Width = got[2];
		BackButtonRect.Height = got[3];
	}
	Point2D buttonOrigin;
	{
		Wstring key("BackButtonOrigin"); // 0x848AA4
		Point2D corner{BackButtonRect.X, BackButtonRect.Y};
		buttonOrigin = ini.ReadPoint2D(read, art, key, corner);
	}
	BackButtonRect.X += Origin.X;
	BackButtonRect.Y += Origin.Y;
	buttonOrigin.X += Origin.X;
	buttonOrigin.Y += Origin.Y;

	{
		Wstring palette("sdbtnanm.pal"); // 0x848A94
		Wstring key("BackButtonPalette"); // 0x848A80
		ini.ReadString(art, key, palette, file);
	}
	delete BackButtonPalette; // slot 0 (1), when not null
	BackButtonPalette = MSFont::Load_Palette(file); // 0x5CB590
	{
		Wstring key("BackButtonNormalFrame"); // 0x848A68
		NormalFrame = ini.ReadInteger(art, key, NormalFrame); // 0x5278F0
	}
	{
		Wstring key("BackButtonDepressedFrame"); // 0x848A4C
		DepressedFrame = ini.ReadInteger(art, key, DepressedFrame);
	}
	{
		Wstring empty("");
		Wstring key("BackButton"); // 0x848A40
		ini.ReadString(art, key, empty, file);
	}
	if (file.Length() != 0) {
		BackButton = new (std::nothrow) MSOverlayAnim(file, buttonOrigin.X, buttonOrigin.Y, BackButtonPalette, 0,
			&engine->Anims, true, NormalFrame, false); // 0x4C bytes, 0x5CC250
		engine->Add(BackButton);
	}
	{
		// Quirk kept: read and not used (the name is overwritten below).
		Wstring empty("");
		Wstring key("BackButtonHighlighted"); // 0x848A28
		ini.ReadString(art, key, empty, file);
	}
	{
		Wstring none(static_cast<char const *>(nullptr));
		Wstring key("OverlayPrefix"); // 0x848A18
		ini.ReadString(art, key, none, OverlayPrefix);
	}
	{
		Wstring none(static_cast<char const *>(nullptr));
		Wstring key("OverlayPalette"); // 0x848A08
		ini.ReadString(art, key, none, file);
	}
	OverlayPalette = MSFont::Load_Palette(file); // the old one not freed

	Wstring nameKeyPrefix = Wstring("WDT:") + mapSection; // 0x848A00, 0x7B4ED0
	{
		Wstring key("NameKeyPrefix"); // 0x8489F0
		ini.ReadString(sideSection, key, nameKeyPrefix, nameKeyPrefix); // itself the default
	}

	ConvertClass * defaultPalette = nullptr;
	{
		Wstring none(static_cast<char const *>(nullptr));
		Wstring key("DefaultPalette"); // 0x8489E0
		if (ini.ReadString(art, key, none, file) > 0) {
			defaultPalette = Find_Palette(file);
		}
	}
	{
		Wstring key("Logo"); // 0x8489D8
		MSShapeAnim * const logo = Load_Animation(ini, art, key, defaultPalette);
		if (logo != nullptr) {
			engine->Add(logo);
		}
	}
	for (int i = 0; i < 10; ++i) {
		Wstring number;
		number.FromInteger(i);
		file = "Animation" + number; // 0x8489CC
		MSShapeAnim * const anim = Load_Animation(ini, art, file, defaultPalette);
		if (anim != nullptr) {
			engine->Add(anim);
		}
	}

	for (int i = 0; i < 100; ++i) {
		Wstring none(static_cast<char const *>(nullptr));
		Wstring digits;
		digits.FromInteger(i, 2); // 0x7B6320
		Wstring key = "Territory" + digits; // 0x8489C0
		if (ini.ReadString(sideSection, key, none, file) <= 0) {
			continue;
		}
		rc_ptr<Territory> territory;
		Territory::Make(&territory, i, ini, file, OverlayPrefix, nameKeyPrefix); // 0x76F910
		// AddItem in line: a full vector grows (slot 2) only when its
		// storage is its own or it has none, and by a positive increment;
		// a territory it cannot take is dropped with the reference.
		int const capacity = Territories.Capacity;
		if (Territories.Count < capacity
			|| ((Territories.IsAllocated || capacity == 0) && Territories.CapacityIncrement > 0
				&& Territories.SetCapacity(capacity + Territories.CapacityIncrement, nullptr))) {
			Territories.Items[Territories.Count++].Assign(territory.Pointer); // 0x65D480
		}
	} // the reference released (0x7F71C4 stored, 0x65D460)

	for (int i = 0; i < Territories.Count; ++i) {
		static_cast<Territory *>(Territories.Items[i].Pointer)->Load_Overlay(engine, OverlayPalette, &Origin); // 0x76FB90
	}
	for (int i = 0; i < Territories.Count; ++i) {
		static_cast<Territory *>(Territories.Items[i].Pointer)->Load_Highlight(engine, OverlayPalette, &Origin); // 0x76FC50
	}
}

// gamemd 0x768F50 WorldDominationTour::Map::Load_Animation(INIClass &, Wstring &, Wstring &, ConvertClass *) (?)
MSShapeAnim * SelectionLayout::Load_Animation(INIClass & ini, Wstring & section, Wstring & key, ConvertClass * palette)
{
	Wstring value;
	{
		Wstring none(static_cast<char const *>(nullptr));
		if (ini.ReadString(section, key, none, value) <= 0) {
			return nullptr;
		}
	}
	Wstring shape;
	Wstring x;
	Wstring y;
	Wstring delayText;
	Wstring paletteName;
	int at = value.GetToken(0, ",", shape); // 0x7B5F10 (0x817F70)
	at = value.GetToken(at, ",", x);
	at = value.GetToken(at, ",", y);
	at = value.GetToken(at, ",", delayText);
	value.GetToken(at, ",", paletteName);
	if (!(y != static_cast<char const *>(nullptr))) { // 0x7B47F0: no y token
		return nullptr;
	}
	int const left = x.ToInteger() + Origin.X; // 0x7B6280, +0x44
	int const top = y.ToInteger() + Origin.Y;  // +0x48
	int delay = 5;
	if (delayText != static_cast<char const *>(nullptr) && delayText.Length() != 0) {
		delay = delayText.ToInteger();
	}
	ConvertClass * used = nullptr;
	if (paletteName != static_cast<char const *>(nullptr) && paletteName.Length() != 0) {
		used = Find_Palette(paletteName);
	}
	if (used == nullptr) {
		used = palette;
	}
	bool available;
	{
		CCFileClass file(shape); // 0x473A30
		available = file.Exists(false); // slot 5
	}
	if (!available || used == nullptr) {
		return nullptr;
	}
	return new (std::nothrow) MSShapeAnim(shape, left, top, used, delay, true, 0); // 0x40 bytes, 0x5CB6D0
}

// gamemd 0x7691E0 WorldDominationTour::Map::Find_Palette(Wstring const &) (?)
ConvertClass * SelectionLayout::Find_Palette(Wstring const & name)
{
	for (int i = 0; i < Palettes.Count; ++i) {
		if (Palettes.Items[i]->Name == name) { // 0x7B4780
			return Palettes.Items[i]->Palette;
		}
	}
	ConvertClass * const palette = MSFont::Load_Palette(name); // 0x5CB590
	if (palette == nullptr) {
		return nullptr;
	}
	MapAnimationPalette * const entry = new (std::nothrow) MapAnimationPalette; // 8 bytes
	if (entry != nullptr) {
		entry->Name = name; // the copy (0x7B4690)
		entry->Palette = palette;
	}
	Palettes.AddItem(entry); // in line; an entry it cannot take leaks
	return palette;
}

namespace {

// The shared steps of Set_Pressed and Set_Hover once the flag changed.
// Without a back button (BackButton null) the executable writes through
// the null pointer (see FIX WDTBackButtonNull).
void Show_Back_Button(SelectionLayout & map, MSEngine * engine, bool depressed)
{
	bool button = true;
	if constexpr (Fixes::Enabled) {
		button = map.BackButton != nullptr; // (see FIX WDTBackButtonNull)
	}
	if (button) {
		map.BackButton->Restart(depressed ? map.DepressedFrame : map.NormalFrame); // 0x5CC6A0
	}
	// The executable passes the button's rectangle (+0x54) as the word
	// DrawToBackground_All hands every animation; the converted bodies do
	// not read it.
	engine->DrawToBackground_All(0); // 0x5D26C0
	engine->Redraw_All();            // 0x5D1E50
}

} // namespace

// gamemd 0x7693A0 WorldDominationTour::Map::Set_Pressed(MSEngine *, bool) (?)
void SelectionLayout::Set_Pressed(MSEngine * engine, bool pressed)
{
	if (Pressed == pressed) {
		return;
	}
	Pressed = pressed;
	// FIX WDTBackButtonNull: without a back button (BackButton null) the
	// executable restarts the animation through the null pointer; this
	// sets no frame then (in Show_Back_Button, shared with Set_Hover
	// 0x7693F0).
	Show_Back_Button(*this, engine, pressed && Hover);
}

// gamemd 0x7693F0 WorldDominationTour::Map::Set_Hover(MSEngine *, bool) (?)
void SelectionLayout::Set_Hover(MSEngine * engine, bool hover)
{
	if (Hover == hover) {
		return;
	}
	Hover = hover;
	Show_Back_Button(*this, engine, Pressed && hover);
}

// gamemd 0x769440 WorldDominationTour::Map::Is_Over_Back_Button(Point2D const *) const (?)
bool SelectionLayout::Is_Over_Back_Button(Point2D const * point) const
{
	return point->X >= BackButtonRect.X && point->X < BackButtonRect.X + BackButtonRect.Width
		&& point->Y >= BackButtonRect.Y && point->Y < BackButtonRect.Y + BackButtonRect.Height;
}

// gamemd 0x7692F0 WorldDominationTour::Map::Play_Opening(MSEngine *, WorldDominationTour::Voices *) (?)
void SelectionLayout::Play_Opening(MSEngine * engine, Voices * voices)
{
	if (Opening != nullptr) { // +0x18
		voices->Say(0, true, 0); // 0x7714B0: the Startup voices
		engine->Wait_For(Opening, 300000); // 0x5D1DF0
	}
	if (Background != nullptr) { // +0x1C
		Background->SetVisible(true); // slot 1
	}
}

// gamemd 0x76F000 WorldDominationTour::Map::Find_Territory(rc_ptr<WorldDominationTour::Territory> *, int) (?)
rc_ptr<Territory> * SelectionLayout::Find_Territory(rc_ptr<Territory> * result, int index)
{
	Territory::Find(result, Territories, index); // 0x76FF40 over +0x2C
	return result;
}

// gamemd 0x76FD40 WorldDominationTour::Territory::Show_Owner(int, MSEngine *, int) (?)
void Territory::Show_Owner(int owner, MSEngine * engine, int unused)
{
	(void)unused; // `ret 0xC`
	if (Overlay == nullptr) { // +0x24
		return;
	}
	int frame = -1;
	if (owner == 1) {
		frame = 3;
	} else if (owner == 2) {
		frame = 2;
	} else if (owner == 3) {
		frame = 1;
	}
	if (frame >= 0) {
		Overlay->Restart(frame);    // 0x5CC6A0
		Overlay->SetVisible(true);  // slot 1
		Overlay->Restart();         // 0x5CC690
	} else {
		Overlay->SetVisible(false);
	}
	engine->DrawToBackground_All(0); // 0x5D26C0; the rectangles' union is passed and not read
	engine->Redraw_All();            // 0x5D1E50
	engine->Run(1);                  // 0x5D2410
}

// gamemd 0x76FEB0 WorldDominationTour::Territory::Show_Highlight(bool, MSEngine *) (?)
void Territory::Show_Highlight(bool visible, MSEngine * engine)
{
	if (Highlight == nullptr) { // +0x28
		return;
	}
	Highlight->SetVisible(visible); // slot 1
	engine->DrawToBackground_All(0); // 0x5D26C0; the highlight's rectangle (slot 6) is passed and not read
	engine->Redraw_All();            // 0x5D1E50
	engine->Wait_For(Highlight, 300000); // 0x5D1DF0
}

// gamemd 0x76FF20 WorldDominationTour::Territory::Set_Label(MSShapeAnim *) (?)
void Territory::Set_Label(MSShapeAnim * label)
{
	Label = label; // +0x2C
}

// gamemd 0x76FF30 WorldDominationTour::Territory::Take_Label() (?)
MSShapeAnim * Territory::Take_Label()
{
	MSShapeAnim * const label = Label;
	Label = nullptr;
	return label;
}

// gamemd 0x76FF40 WorldDominationTour::Territory::Find(rc_ptr<WorldDominationTour::Territory> *, DynamicVectorClass<rc_ptr<WorldDominationTour::Territory>> &, int) (?)
rc_ptr<Territory> * Territory::Find(rc_ptr<Territory> * result, DynamicVectorClass<rc_ptr<Territory>> & territories,
	int index)
{
	TerritoryCursor cursor(&territories, 0); // vtable 0x7F72D8, in line
	while (cursor.IsValid()) { // 0x76F0E0, then slot 1
		RefCounted * const item = cursor.Vector->Items[cursor.Index].Pointer;
		if constexpr (Fixes::Enabled) {
			// FIX WDTFindEmptyTerritory: the executable reads an empty
			// item's Index through null; this skips the item.
			if (item == nullptr) {
				cursor.Next();
				continue;
			}
		}
		if (static_cast<Territory *>(item)->Index == index) { // +0x08
			break;
		}
		cursor.Next(); // slot 2
	}
	// Found: the cursor's item; else an empty pointer (0x65D430, 0x7F71C4)
	// made, Assigned from and destroyed.
	result->Assign(cursor.IsValid() ? cursor.Vector->Items[cursor.Index].Pointer : nullptr); // 0x65D480
	return result;
}

// gamemd 0x7692B0 WorldDominationTour::Map::AnimationPalette::AnimationPalette(Wstring const &, ConvertClass *) (?)
WorldDominationTour::MapAnimationPalette::MapAnimationPalette(Wstring const & name, ConvertClass * palette)
	: Name(name), Palette(palette) // 0x7B4690; +0x04
{
}

// gamemd 0x769540 WorldDominationTour::Territory_Or_None(unsigned) (?)
unsigned WorldDominationTour::Territory_Or_None(unsigned index)
{
	return index <= 0x1D ? index : 0xFF; // cmp / jbe
}

namespace {

// Modelling: the executable hands Read_PCX_File (declared here for a
// CCFileClass) a CDFileClass. This CCFileClass answers every slot the
// archive file overrides with CDFileClass's own, so the picture is read
// from disk exactly as that CDFileClass reads it.
class DiskFile : public CCFileClass
{
public:
	explicit DiskFile(Wstring const & name) : CCFileClass(name) {}
	char const * SetFileName(char const * fileName) override { return CDFileClass::SetFileName(fileName); }
	bool Exists(bool writeShared = false) override { return CDFileClass::Exists(writeShared); }
	bool HasHandle() const override { return CDFileClass::HasHandle(); }
	int GetFileSize() override { return CDFileClass::GetFileSize(); }
	bool OpenEx(char const * fileName, FileAccessMode access) override { return CDFileClass::OpenEx(fileName, access); }
	bool Open(FileAccessMode access) override { return CDFileClass::Open(access); }
	int ReadBytes(void * buffer, int count) override { return CDFileClass::ReadBytes(buffer, count); }
	int Seek(int offset, FileSeekMode mode) override { return CDFileClass::Seek(offset, mode); }
	int WriteBytes(void const * buffer, int count) override { return CDFileClass::WriteBytes(buffer, count); }
	void Close() override { CDFileClass::Close(); }
	unsigned GetFileTime() override { return CDFileClass::GetFileTime(); }
	bool SetFileTime(unsigned fileTime) override { return CDFileClass::SetFileTime(fileTime); }
	void CDCheck(unsigned errorCode, bool canRetry, char const * fileName) override
	{
		CDFileClass::CDCheck(errorCode, canRetry, fileName);
	}
};

} // namespace

// gamemd 0x769550 WorldDominationTour::Write_Map_Targets(Wstring const &, Wstring const &) (?)
// gamemd 0x7697BF WorldDominationTour::Write_Map_Targets(Wstring const &, Wstring const &) (?) (no function starts there: part of 0x769550)
// gamemd 0x7697C0 WorldDominationTour::Write_Map_Targets(Wstring const &, Wstring const &) (?) (no function starts there: part of 0x769550)
void WorldDominationTour::Write_Map_Targets(Wstring const & prefix, Wstring const & picture)
{
	CDFileClass file;                                   // 0x47AA30
	file.OpenEx("WDTMapMD.ini", FileAccessMode::Read);  // 0x47AF10; 0x848BE4
	INIClass ini;                                       // in line (vtable 0x7EA5F4)
	ini.Load(file, false);                              // 0x525A10
	file.BufferIOFileClass::Close();                    // 0x4325C0
	DiskFile pictureFile(picture);                      // 0x47AA00
	Surface * const map = Read_PCX_File(&pictureFile, nullptr, nullptr, 0); // 0x630310
	if constexpr (Fixes::Enabled) {
		// FIX WDTMapTargetsNoPicture: the executable reads the size of a
		// picture it could not read through null; this writes nothing then.
		if (map == nullptr) {
			return;
		}
	}
	int const height = map->GetHeight(); // slot 32
	int const width = map->GetWidth();   // slot 31

	// Both vectors in line: 30 rectangles (TRect's constructor 0x769C40
	// does nothing; vtable 0x7ED970) and 30 centroids, each zeroed
	// (0x769480 through 0x4068F0; vtable 0x7F71E0).
	VectorClass<RectangleStruct> rects(30);
	VectorClass<Centroid> centroids(30);
	if (centroids.Items != nullptr) {
		for (int i = 0; i < 30; ++i) {
			new (&centroids.Items[i]) Centroid();
		}
	}
	RectCursor cursor(&rects, 0); // in line (vtable 0x7F71CC)
	while (cursor.IsValid()) {     // slot 1, 0x7F71D0
		cursor.Vector->Items[cursor.Index] = RectangleStruct{0, 0, 0, 0};
		cursor.Next(); // slot 2
	}

	Point2D at{0, 0};
	for (at.Y = 0; at.Y < height; ++at.Y) {
		for (at.X = 0; at.X < width; ++at.X) {
			unsigned const territory = Territory_Or_None(map->GetPixel(&at)); // slot 10; in line
			if (territory >= 0xFF) {
				continue;
			}
			unsigned const needed = territory + 1;
			if (static_cast<unsigned>(centroids.Capacity) < needed) {
				centroids.SetCapacity(static_cast<int>(needed)); // in line: 0x76A3F0's body
			}
			centroids.Items[territory].Add(at); // in line: 0x769490's body
			int const known = rects.Capacity;
			if (static_cast<unsigned>(known) < needed) {
				rects.SetCapacity(static_cast<int>(needed)); // in line: 0x5ACD30's body
				// The new rectangles zeroed (whatever the growth did).
				RectCursor fresh(&rects, static_cast<unsigned>(known)); // in line
				while (fresh.IsValid()) {
					fresh.Vector->Items[fresh.Index] = RectangleStruct{0, 0, 0, 0};
					fresh.Next();
				}
			}

			RectangleStruct & rect = rects.Items[territory];
			if (rect.Width == 0) {
				rect.Height = 0;
			}
			if (at.X >= rect.X && at.X < rect.X + rect.Width && at.Y >= rect.Y && at.Y < rect.Y + rect.Height) {
				continue;
			}
			RectangleStruct grown{at.X, at.Y, 1, 1};
			if (rect.Width > 0 && rect.Height > 0) {
				grown = rect;
				if (grown.X > at.X) {
					grown.Width += grown.X - at.X;
					grown.X = at.X;
				}
				if (grown.Y > at.Y) {
					grown.Height += grown.Y - at.Y;
					grown.Y = at.Y;
				}
				// Quirk kept: one more than the pixel needs (+ 2, not + 1).
				if (grown.X + grown.Width < at.X + 1) {
					grown.Width = at.X - grown.X + 2;
				}
				if (grown.Y + grown.Height < at.Y + 1) {
					grown.Height = at.Y - grown.Y + 2;
				}
			}
			rect = grown;
		}
	}

	// Each rectangle's index names a section; the rectangles themselves
	// are not read.
	cursor = RectCursor(&rects); // 0x769D70, 0x769C20
	int index = 0;
	while (cursor.IsValid()) {
		Wstring digits;
		digits.FromInteger(index, 2);             // 0x7B6320
		Wstring section = prefix + digits;         // 0x7B64E0
		Wstring renderWidth;
		renderWidth.FromInteger(Drawing::RenderWidth); // 0x7B6290; 0x8A00A4
		Point2D center = centroids.Items[index].Center(); // 0x7694C0
		Wstring key = Wstring("Target_") + renderWidth;   // 0x7B4630 (0x848BDC), 0x7B4ED0
		ini.Write2Integers(section, key, &center.X);      // 0x529820
		cursor.Next();
		++index;
	}
	file.OpenEx("WDTMapMD.ini", FileAccessMode::Write); // 0x848BE4
	ini.Save(file);                                     // 0x526420
	file.OpenEx("..\\code\\wdtmapMD.ini", FileAccessMode::Write); // 0x848BC4
	ini.Save(file);
	if constexpr (Fixes::Enabled) {
		// FIX WDTMapTargetsPictureLeak: the executable never deletes the
		// picture's surface; this does.
		delete map;
	}
}
