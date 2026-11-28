// Wave 23w: the World Domination Tour map (WorldDominationTour::Map, its
// stand-in SelectionLayout), its territories, the vectors of their
// reference pointers and the campaign properties.
// Expected values by hand from the disassembly (the centring halves by hand:
// `cdq; sub; sar 1` rounds toward zero).
//
// VERIFIES 0x76F030
// VERIFIES 0x76A7E0
// VERIFIES 0x76A5C0
// VERIFIES 0x76A680
// VERIFIES 0x769DE0
// VERIFIES 0x769E30
// VERIFIES 0x769F50
// VERIFIES 0x769F80
// VERIFIES 0x769CA0
// VERIFIES 0x769FE0
// VERIFIES 0x769C50
// VERIFIES 0x76A100
// VERIFIES 0x76F970
// VERIFIES 0x76F910
// VERIFIES 0x76FB90
// VERIFIES 0x76FC50
// VERIFIES 0x768000
// VERIFIES 0x7680C0
// VERIFIES 0x769C00
// VERIFIES 0x7681E0
// VERIFIES 0x768F50
// VERIFIES 0x7691E0
// VERIFIES 0x7693A0
// VERIFIES 0x7693F0
// VERIFIES 0x769440
// VERIFIES 0x76BF00
// VERIFIES 0x76BED0
// VERIFIES 0x76C030
// VERIFIES 0x76BE90
// VERIFIES 0x76BFA0
// VERIFIES 0x76BFB0
// VERIFIES 0x76BFC0
// VERIFIES 0x76BFE0
// VERIFIES 0x764FA0
// VERIFIES 0x764FC0
// VERIFIES 0x764FF0
// VERIFIES 0x765C90
// VERIFIES 0x765B60
// VERIFIES 0x7657F0
// VERIFIES 0x765840
// VERIFIES 0x765960
// VERIFIES 0x765990
// VERIFIES 0x7656D0
// VERIFIES 0x765C20
// VERIFIES 0x7659F0
// VERIFIES 0x765680
// VERIFIES 0x765B10
// VERIFIES 0x766FC0
// VERIFIES 0x766BC0
// VERIFIES 0x766C10
// VERIFIES 0x766D30
// VERIFIES 0x766D60
// VERIFIES 0x766850
// VERIFIES 0x767080
// VERIFIES 0x766DC0
// VERIFIES 0x766800
// VERIFIES 0x766F40
// VERIFIES 0x76BBC0
// VERIFIES 0x76B870
// VERIFIES 0x76B8C0
// VERIFIES 0x76B9E0
// VERIFIES 0x76BA10
// VERIFIES 0x76B760
// VERIFIES 0x76BC10
// VERIFIES 0x76BA70
// VERIFIES 0x76B710
// VERIFIES 0x76BB90

#include "graphics/surface.h"
#include "ini/iniclass.h"
#include "runtime/fixes.h"
#include "shell/msanim.h"
#include "shell/msengine.h"
#include "text/stringtable.h"
#include "wol/wdt.h"

#include <cstdio>
#include <string>
#include <vector>

// A shape file of no frames (8 bytes: no size, 0 frames) for the stand-in
// overlay animations: the executable reads a missing file's frame count
// through null (FIX MSShapeAnimNoShape); the file is read whole and
// removed again.
static MSOverlayAnim * NoFramesOverlay()
{
	unsigned char const bytes[8] = {};
	if (std::FILE * const file = std::fopen("none.shp", "wb")) {
		std::fwrite(bytes, 1, sizeof bytes, file);
		std::fclose(file);
	}
	MSOverlayAnim * const anim = new MSOverlayAnim(Wstring("none.shp"), 0, 0, nullptr, 0, nullptr, true, 0, false);
	std::remove("none.shp");
	return anim;
}

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

// A surface that records fills and whole copies (no pixels).
struct Recorder : Surface
{
	Recorder(int width, int height) : Surface(width, height) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool Fill(unsigned color) override
	{
		Fills.push_back(color);
		return true;
	}
	bool CopyFromWhole(Surface * source, bool unknown1, bool unknown2) override
	{
		Wholes.push_back(Whole{source, unknown1, unknown2});
		return true;
	}
	bool CopyFromPart(RectangleStruct const *, Surface *, RectangleStruct const *, bool, bool) override
	{
		return true;
	}
	struct Whole
	{
		Surface * Source;
		bool Unknown1;
		bool Unknown2;
	};
	std::vector<unsigned> Fills;
	std::vector<Whole> Wholes;
};

int destroyed = 0;

// A territory that counts its destruction.
struct Probe : WorldDominationTour::Territory
{
	~Probe() override { ++destroyed; }
};

bool Same(RectangleStruct const & rect, int x, int y, int width, int height)
{
	return rect.X == x && rect.Y == y && rect.Width == width && rect.Height == height;
}

std::u16string Text(WideWstring const & text)
{
	return text.PeekBuffer() != nullptr ? std::u16string(text.PeekBuffer()) : std::u16string();
}

void TestVectors()
{
	auto * const one = new Probe;
	auto * const two = new Probe;
	TerritoryPointer holder;
	holder.Assign(one);
	Check("held: one reference", one->RefCount == 1);
	{
		TerritoryPointer copy(holder); // 0x76F030
		Check("copy: the same pointee, one more reference", copy.Pointer == one && one->RefCount == 2);
	}
	Check("copy gone: released", one->RefCount == 1 && destroyed == 0);

	VectorClass<TerritoryPointer> empty;
	Check("vector(0): nothing made", empty.Items == nullptr && empty.Capacity == 0 && empty.IsInitialized
		&& !empty.IsAllocated);
	VectorClass<TerritoryPointer> vector(3, nullptr); // 0x76A7E0
	Check("vector(3): owned, empty items", vector.Items != nullptr && vector.Capacity == 3 && vector.IsAllocated
		&& vector.IsInitialized && vector.Items[0].Pointer == nullptr && vector.Items[2].Pointer == nullptr);
	vector.Items[0].Assign(one);
	vector.Items[1].Assign(two);
	Check("items held", one->RefCount == 2 && two->RefCount == 1);

	Check("grow to 5", vector.SetCapacity(5, nullptr)); // 0x769E30
	Check("grow: pointers kept, old block released", vector.Capacity == 5 && vector.Items[0].Pointer == one
		&& vector.Items[1].Pointer == two && vector.Items[4].Pointer == nullptr && one->RefCount == 2
		&& two->RefCount == 1 && vector.IsAllocated);
	Check("shrink to 1", vector.SetCapacity(1, nullptr));
	Check("shrink: the second dropped", vector.Capacity == 1 && vector.Items[0].Pointer == one && destroyed == 1);

	TerritoryPointer find;
	find.Assign(one);
	Check("find: index 0", vector.FindItemIndex(find) == 0); // 0x769F80
	vector.IsInitialized = false;
	Check("find: not initialized answers 0", vector.FindItemIndex(holder) == 0);
	vector.IsInitialized = true;
	TerritoryPointer none;
	Check("find: missing -1", vector.FindItemIndex(none) == -1);

	VectorClass<TerritoryPointer> other(1, nullptr);
	Check("compare: other pointer", !(vector == other)); // 0x769DE0
	other.Items[0].Assign(one);
	Check("compare: same pointers", vector == other);
	VectorClass<TerritoryPointer> wider(2, nullptr);
	wider.Items[0].Assign(one);
	Check("compare: other capacity", !(vector == wider));

	{
		TerritoryPointer item = vector.GetItem(0); // 0x769CA0
		Check("get item: a new reference", item.Pointer == one && one->RefCount == 6);
	}
	Check("get item gone", one->RefCount == 5);

	vector.Clear(); // 0x769F50
	Check("clear: freed", vector.Items == nullptr && vector.Capacity == 0 && !vector.IsAllocated
		&& one->RefCount == 4);
	Check("set capacity 0: cleared", other.SetCapacity(0, nullptr) && other.Items == nullptr && one->RefCount == 3);

	DynamicVectorClass<TerritoryPointer> dynamic;
	Check("dynamic: empty", dynamic.Items == nullptr && dynamic.Count == 0 && dynamic.CapacityIncrement == 10);
	Check("dynamic: grow to 3", dynamic.SetCapacity(3, nullptr) && dynamic.Capacity == 3); // 0x769FE0
	dynamic.Items[0].Assign(one);
	auto * const three = new Probe;
	dynamic.Items[2].Assign(three);
	dynamic.Count = 3;
	TerritoryPointer findThree;
	findThree.Assign(three);
	Check("dynamic find: index 2", dynamic.FindItemIndex(findThree) == 2); // 0x76A100
	Check("dynamic: shrink to 2", dynamic.SetCapacity(2, nullptr) && dynamic.Capacity == 2 && dynamic.Count == 2);
	Check("dynamic find: past Count", dynamic.FindItemIndex(findThree) == -1 && three->RefCount == 1);
	findThree.Assign(nullptr);
	Check("third released", destroyed == 2);
	dynamic.Clear(); // 0x769C50
	Check("dynamic clear", dynamic.Count == 0 && dynamic.Items == nullptr && dynamic.Capacity == 0
		&& one->RefCount == 3);

	auto * const heap = new DynamicVectorClass<TerritoryPointer>;
	heap->SetCapacity(1, nullptr);
	heap->Items[0].Assign(one);
	heap->Count = 1;
	Check("heap vector holds", one->RefCount == 4);
	delete heap; // 0x76A680 around 0x76A5C0
	Check("deleted vector: released", one->RefCount == 3);

	wider.Items[0].Assign(nullptr);
	find.Assign(nullptr);
	holder.Assign(nullptr);
	Check("all released", destroyed == 3);
}

// A game option that can be made (the class's slots 3 and 4 are pure).
// (Its two pure slots are named Value and Text since wave 23b.)
struct OptionProbe : WorldDominationTour::GameOption
{
	int Value(rc_ptr<WDTTerritory> const &) const override { return 0; }
	WideWstring Text(rc_ptr<WDTTerritory> const &, WideWstring const & prefix) const override { return prefix; }
};

// The same vector bodies for the other three item types (Conflict,
// GameOption, WDTTerritory), by their reference counts.
template<class Item, class P>
void Family(char const * name)
{
	std::string const prefix = std::string(name) + ": ";
	auto check = [&](char const * what, bool ok) { Check((prefix + what).c_str(), ok); };
	auto * const one = new Item;
	auto * const two = new Item;
	P hold;
	hold.Assign(one);
	{
		P copy(hold);
		check("copy", copy.Pointer == one && one->RefCount == 2);
	}
	VectorClass<P> vector(2, nullptr);
	check("constructed", vector.Items != nullptr && vector.Capacity == 2 && vector.IsAllocated && vector.IsInitialized);
	vector.Items[0].Assign(one);
	vector.Items[1].Assign(two);
	check("grow", vector.SetCapacity(4, nullptr) && vector.Capacity == 4 && vector.Items[1].Pointer == two
		&& one->RefCount == 2 && two->RefCount == 1);
	check("find", vector.FindItemIndex(hold) == 0);
	VectorClass<P> other(4, nullptr);
	other.Items[0].Assign(one);
	other.Items[1].Assign(two);
	check("compare", vector == other);
	{
		P item = vector.GetItem(1);
		check("get item", item.Pointer == two && two->RefCount == 3);
	}
	vector.Clear();
	check("clear", vector.Items == nullptr && vector.Capacity == 0 && one->RefCount == 2 && two->RefCount == 1);
	check("set capacity 0", vector.SetCapacity(0, nullptr) && vector.Items == nullptr);

	auto * const dynamic = new DynamicVectorClass<P>;
	check("dynamic grow", dynamic->SetCapacity(2, nullptr) && dynamic->Capacity == 2);
	dynamic->Items[0].Assign(one);
	dynamic->Items[1].Assign(two);
	dynamic->Count = 2;
	P findTwo;
	findTwo.Assign(two);
	check("dynamic find", dynamic->FindItemIndex(findTwo) == 1);
	check("dynamic shrink: Count cut", dynamic->SetCapacity(1, nullptr) && dynamic->Count == 1 && two->RefCount == 2);
	check("dynamic find past Count", dynamic->FindItemIndex(findTwo) == -1);
	dynamic->Clear();
	check("dynamic clear", dynamic->Count == 0 && dynamic->Items == nullptr && one->RefCount == 2);
	dynamic->SetCapacity(1, nullptr);
	dynamic->Items[0].Assign(two);
	delete dynamic;
	check("deleted: released", two->RefCount == 2);
	other.Clear();
	check("all but the holders released", one->RefCount == 1 && two->RefCount == 1);
	findTwo.Assign(nullptr);
	hold.Assign(nullptr);
}

void Write_Map(INIClass & ini)
{
	ini.WriteString("MAPS", "1", "MapA");
	ini.WriteString("MapA", "ALL", "SideA");
	ini.WriteString("SideA", "Art_640", "ArtA");
	ini.WriteString("SideA", "Territory03", "TerrA");
	ini.WriteString("SideA", "Territory07", "TerrB");
	ini.WriteString("ArtA", "Size", "400,300");
	ini.WriteString("ArtA", "SideBarSize", "100,0");
	ini.WriteString("ArtA", "HelpBarSize", "0,50");
	ini.WriteString("ArtA", "TextRect", "10,20,30,40");
	ini.WriteString("ArtA", "TooltipRect", "1,2,3,4");
	ini.WriteString("ArtA", "BackTextRect", "5,6,7,8");
	ini.WriteString("ArtA", "BackButtonRectangle", "50,60,70,80");
	ini.WriteString("ArtA", "BackButtonNormalFrame", "3");
	ini.WriteString("ArtA", "BackButtonDepressedFrame", "4");
	ini.WriteString("ArtA", "OverlayPrefix", "ovl");
	ini.WriteString("ArtA", "Logo", "logo.shp,1,2");
	ini.WriteString("ArtA", "Animation4", "anim.shp,5");
	ini.WriteString("TerrA", "Target_640", "11,12");
	ini.WriteString("TerrA", "Origin_640", "13,14");
	// The second map: 1024 wide, only Art_800.
	ini.WriteString("MAPS", "2", "MapB");
	ini.WriteString("MapB", "SOV", "SideB");
	ini.WriteString("SideB", "Art_800", "ArtB");
	ini.WriteString("SideB", "NameKeyPrefix", "Key:");
	ini.WriteString("SideB", "Territory00", "TerrC");
	ini.WriteString("TerrC", "Target_800", "21,22");
	ini.WriteString("TerrC", "Origin_1024", "1,2");
	ini.WriteString("TerrC", "Origin_800", "9,9");
}

void TestLoad(Recorder & hidden)
{
	INIClass ini;
	Write_Map(ini);
	int const savedWidth = Drawing::RenderWidth;

	Drawing::RenderWidth = 640;
	MSEngine screen;
	auto * const map = new WorldDominationTour::SelectionLayout(1, 9, 2); // 0x768000
	Check("constructed", map->unknown_08 == 1 && map->unknown_0C == 9 && map->Side == 2
		&& map->Territories.Count == 0 && map->Territories.Capacity == 0 && map->Territories.CapacityIncrement == 10
		&& map->Palettes.IsInitialized && map->Palettes.Count == 0 && map->BackButton == nullptr
		&& std::string(map->OverlayPrefix.PeekBuffer()) == "");
	map->Load(ini, &screen, 0); // 0x7681E0
	// 801 x 599: x (801 - 100 - 400) / 2 = 150, y (599 - 50 - 300) / 2 = 124.
	Check("origin centred", map->Origin.X == 150 && map->Origin.Y == 124);
	Check("help bar under the map", map->HelpBarPosition.X == 150 && map->HelpBarPosition.Y == 424);
	Check("text box moved", Same(map->NameBox, 160, 144, 30, 40));
	Check("tooltip box moved", Same(map->HintBox, 151, 126, 3, 4));
	if constexpr (Fixes::Enabled) { // FIX WDTMapLayoutUnset: otherwise as the heap left it
		Check("title box: itself (zero) moved", Same(map->TitleBox, 150, 124, 0, 0));
	}
	Check("back text box moved", Same(map->BackTextBox, 155, 130, 7, 8));
	Check("back button rectangle moved", Same(map->BackButtonRect, 200, 184, 70, 80));
	Check("frames", map->NormalFrame == 3 && map->DepressedFrame == 4);
	Check("no back button named", map->BackButton == nullptr);
	Check("overlay prefix", std::string(map->OverlayPrefix.PeekBuffer()) == "ovl");
	Check("no movie", map->Opening == nullptr);
	Check("background made and added (no file: an empty picture)",
		map->Background != nullptr && screen.Anims.Count == 1 && screen.Anims.Items[0] == map->Background);
	Check("no shapes on disk: no logo or animation", screen.Anims.Count == 1);
	Check("two territories", map->Territories.Count == 2 && map->Territories.Capacity == 10);
	auto * const first = static_cast<WorldDominationTour::Territory *>(map->Territories.Items[0].Pointer);
	auto * const second = static_cast<WorldDominationTour::Territory *>(map->Territories.Items[1].Pointer);
	Check("territory 03", first != nullptr && first->Index == 3 && first->RefCount == 1
		&& std::string(first->unknown_20.PeekBuffer()) == "ovl03.shp" && first->Target.X == 11
		&& first->Target.Y == 12 && first->Origin.X == 13 && first->Origin.Y == 14);
	Check("territory 07: zeros under 800", second != nullptr && second->Index == 7
		&& std::string(second->unknown_20.PeekBuffer()) == "ovl07.shp" && second->Target.X == 0
		&& second->Origin.Y == 0);
	Check("no overlay files: none made", first->Overlay == nullptr && first->Highlight == nullptr);
	Check("name from the string table (WDT:MapA03)",
		Text(first->unknown_0C) == Text(WideWstring(StringTable::LoadString("WDT:MapA03", nullptr, "", 0))));

	// The second map: 1024 wide, Art_800, Size 640x400 by default.
	Drawing::RenderWidth = 1024;
	hidden.Width = 499;
	MSEngine screen2;
	WorldDominationTour::SelectionLayout map2(2, 0, 3);
	map2.Load(ini, &screen2, 0);
	// (499 - 0 - 640) / 2 = -141 / 2 = -70 toward zero; (599 - 0 - 400) / 2 = 99.
	Check("toward zero", map2.Origin.X == -70 && map2.Origin.Y == 99);
	auto * const third = static_cast<WorldDominationTour::Territory *>(map2.Territories.Items[0].Pointer);
	Check("Art_800 used, Target_800 fallback, Origin_1024 kept", map2.Territories.Count == 1 && third->Index == 0
		&& third->Target.X == 21 && third->Target.Y == 22 && third->Origin.X == 1 && third->Origin.Y == 2);
	Check("name key prefix read", Text(third->unknown_0C)
		== Text(WideWstring(StringTable::LoadString("Key:00", nullptr, "", 0))));
	hidden.Width = 801;

	// Load_Overlay and Load_Highlight without the file: the fields kept.
	int marker = 0;
	auto * const kept = reinterpret_cast<MSOverlayAnim *>(&marker);
	first->Overlay = kept;
	first->Load_Overlay(&screen, nullptr, &map->Origin);     // 0x76FB90
	first->Load_Highlight(&screen, nullptr, &map->Origin);   // 0x76FC50
	Check("overlay kept, highlight none, nothing added", first->Overlay == kept && first->Highlight == nullptr
		&& screen.Anims.Count == 1);
	first->Overlay = nullptr;

	// Load_Animation: no key, no y token, no shape file.
	Wstring art("ArtA");
	Wstring missing("Animation1");
	Check("animation: no key", map->Load_Animation(ini, art, missing, nullptr) == nullptr); // 0x768F50
	Wstring shortKey("Animation4");
	Check("animation: no y", map->Load_Animation(ini, art, shortKey, nullptr) == nullptr);
	Wstring logo("Logo");
	Check("animation: no file", map->Load_Animation(ini, art, logo, nullptr) == nullptr);

	// Find_Palette: a cached entry answers; a missing file adds nothing.
	auto * const entry = new WorldDominationTour::MapAnimationPalette;
	entry->Name = Wstring("cached.pal");
	auto * const fakePalette = reinterpret_cast<ConvertClass *>(&marker);
	entry->Palette = fakePalette;
	map->Palettes.AddItem(entry);
	Check("palette: cached", map->Find_Palette(Wstring("cached.pal")) == fakePalette); // 0x7691E0
	Check("palette: missing file", map->Find_Palette(Wstring("none.pal")) == nullptr && map->Palettes.Count == 1);
	entry->Palette = nullptr; // not a real palette: not deleted below

	// The destructor: the surfaces filled with 0, Hidden copied whole to
	// Primary (false, true).
	Recorder primary(1, 1);
	Recorder alternate(1, 1);
	Surface * const savedPrimary = DSurface::Primary;
	Surface * const savedAlternate = DSurface::Alternate;
	DSurface::Primary = &primary;
	DSurface::Alternate = &alternate;
	hidden.Fills.clear();
	delete map; // 0x769C00 around 0x7680C0
	Check("destructor: fills", alternate.Fills == std::vector<unsigned>{0} && hidden.Fills == std::vector<unsigned>{0});
	Check("destructor: hidden shown", primary.Wholes.size() == 1 && primary.Wholes[0].Source == &hidden
		&& !primary.Wholes[0].Unknown1 && primary.Wholes[0].Unknown2);
	DSurface::Primary = savedPrimary;
	DSurface::Alternate = savedAlternate;
	Drawing::RenderWidth = savedWidth;
}

void TestBackButton()
{
	// MSEngine::Update (Redraw_All) draws from DSurface::Alternate.
	Recorder alternate(801, 599);
	Surface * const savedAlternate = DSurface::Alternate;
	DSurface::Alternate = &alternate;
	MSEngine screen;
	WorldDominationTour::SelectionLayout map;
	map.BackButtonRect = RectangleStruct(10, 20, 30, 40);
	Point2D const in{10, 20};
	Point2D const corner{39, 59};
	Point2D const right{40, 20};
	Point2D const left{9, 20};
	Point2D const below{10, 60};
	Point2D const above{10, 19};
	Check("inside: top left", map.Is_Over_Back_Button(&in)); // 0x769440
	Check("inside: bottom right", map.Is_Over_Back_Button(&corner));
	Check("outside", !map.Is_Over_Back_Button(&right) && !map.Is_Over_Back_Button(&left)
		&& !map.Is_Over_Back_Button(&below) && !map.Is_Over_Back_Button(&above));

	map.NormalFrame = 3;
	map.DepressedFrame = 7;
	auto * const button = NoFramesOverlay();
	map.BackButton = button;
	map.Set_Pressed(&screen, true); // 0x7693A0
	Check("pressed, not over: normal frame", map.Pressed && button->Frame == 3 && button->Step == 0);
	button->Frame = 99;
	map.Set_Pressed(&screen, true);
	Check("pressed again: nothing", button->Frame == 99);
	map.Set_Hover(&screen, true); // 0x7693F0
	Check("over while pressed: depressed frame", map.Hover && button->Frame == 7);
	map.Set_Pressed(&screen, false);
	Check("released while over: normal frame", !map.Pressed && button->Frame == 3);
	map.Set_Pressed(&screen, true);
	Check("pressed while over: depressed frame", button->Frame == 7);
	map.Set_Hover(&screen, false);
	Check("left while pressed: normal frame", !map.Hover && button->Frame == 3);
	map.BackButton = nullptr;
	if constexpr (Fixes::Enabled) { // FIX WDTBackButtonNull
		map.Set_Hover(&screen, true);
		Check("no button: only the flag", map.Hover);
	}
	delete button;
	map.Hover = false;
	DSurface::Alternate = savedAlternate;
}

void TestProperties()
{
	auto * const state = new WDTState;
	rc_ptr<WDTState> holder;
	holder.Assign(state);
	state->unknown_18 = 77;
	state->unknown_24 = 5;
	state->Europe = 0;
	auto * const properties = new WorldDominationTour::CampaignProperties(holder); // 0x76BF00
	Check("properties: state held", properties->State.Pointer == state && state->RefCount == 2);
	Check("properties: descriptions from the string table (quoted labels)",
		Text(properties->ShortDescription)
			== Text(WideWstring(StringTable::LoadString("\"WDT:DefaultShortDescription\"", nullptr, "", 0)))
		&& Text(properties->LongDescription)
			== Text(WideWstring(StringTable::LoadString("\"WDT:DefaultLongDescription\"", nullptr, "", 0))));
	Check("campaign id", properties->Campaign_ID() == 77);         // 0x76BFA0
	Check("available", properties->Is_Available());               // 0x76BFB0
	Check("europe byte", properties->Is_Europe() == 0);           // 0x76BFC0
	Check("current turn: rows less one", properties->Current_Turn() == 4); // 0x76BFE0
	delete properties; // 0x76C030 around 0x76BED0
	Check("properties gone: state released", state->RefCount == 1);

	rc_ptr<WDTState> nothing;
	WorldDominationTour::CampaignProperties empty(nothing);
	Check("no state: 0, 1, 0", empty.Campaign_ID() == 0 && empty.Is_Europe() == 1 && empty.Current_Turn() == 0
		&& empty.Is_Available());

	rc_ptr<WorldDominationTour::CampaignProperties> made;
	Check("make: answers the result",
		WorldDominationTour::CampaignProperties::Make(&made, holder) == &made); // 0x76BE90
	auto * const madeProperties = static_cast<WorldDominationTour::CampaignProperties *>(made.Pointer);
	Check("make: made and held", madeProperties != nullptr && madeProperties->RefCount == 1
		&& madeProperties->State.Pointer == state && state->RefCount == 2);
	made.Assign(nullptr);
	Check("make: released", state->RefCount == 1);

	// The campaign's checks: id 77, turn 4 (unknown_24 5).
	WorldDominationTour::Campaign campaign;
	// The executable reads through the null properties (FIX
	// WDTCampaignNoProperties).
	if constexpr (Fixes::Enabled) {
		Check("campaign: no properties, id 0", !campaign.Is_Out_Of_Date() && !campaign.Is_Out_Of_Date(0)); // 0x764FA0
	}
	WorldDominationTour::CampaignProperties::Make(&campaign.Properties, holder);
	campaign.CampaignID = 76;
	campaign.LastDay[2] = 4;
	Check("campaign: other id, out of date", campaign.Is_Out_Of_Date() && campaign.Is_Out_Of_Date(2)); // 0x764FC0
	campaign.CampaignID = 77;
	Check("campaign: same id", !campaign.Is_Out_Of_Date());
	Check("campaign: entry 2 on turn 4 current, entry 1 (0) not",
		!campaign.Is_Out_Of_Date(2) && campaign.Is_Out_Of_Date(1));
	Check("campaign: last day", campaign.Last_Day(2) == 4 && campaign.Last_Day(3) == 0); // 0x764FF0
	campaign.Properties.Assign(nullptr);
	Check("campaign: properties released", state->RefCount == 1);
	holder.Assign(nullptr);
}

void TestMake()
{
	INIClass ini;
	ini.WriteString("T", "Target_640", "3,4");
	int const savedWidth = Drawing::RenderWidth;
	Drawing::RenderWidth = 640;
	Wstring section("T");
	Wstring prefix("p");
	Wstring names("N:");
	rc_ptr<WorldDominationTour::Territory> result;
	Check("make: answers the result",
		WorldDominationTour::Territory::Make(&result, 12, ini, section, prefix, names) == &result); // 0x76F910
	auto * const made = static_cast<WorldDominationTour::Territory *>(result.Pointer);
	Check("make: built (0x76F970)", made != nullptr && made->RefCount == 1 && made->Index == 12
		&& std::string(made->unknown_20.PeekBuffer()) == "p12.shp" && made->Target.X == 3 && made->Target.Y == 4
		&& made->Overlay == nullptr && made->Highlight == nullptr && made->Label == nullptr);
	result.Assign(nullptr);
	Drawing::RenderWidth = savedWidth;
}

} // namespace

int main()
{
	Recorder hidden(801, 599);
	Surface * const savedHidden = DSurface::Hidden;
	DSurface::Hidden = &hidden;
	// The map's destructor fills and copies through all three surfaces
	// without a test (FIX WDTMapSurfacesNull): the tour screens' stand-ins
	// for every map destroyed here.
	Recorder primary(1, 1);
	Recorder alternate(1, 1);
	Surface * const savedPrimary = DSurface::Primary;
	Surface * const savedAlternate = DSurface::Alternate;
	DSurface::Primary = &primary;
	DSurface::Alternate = &alternate;
	TestVectors();
	Family<WorldDominationTour::Conflict, ConflictPointer>("conflict");
	Family<OptionProbe, OptionPointer>("option");
	Family<WDTTerritory, WDTTerritoryPointer>("wdt territory");
	TestMake();
	TestLoad(hidden);
	TestBackButton();
	TestProperties();
	DSurface::Hidden = savedHidden;
	DSurface::Primary = savedPrimary;
	DSurface::Alternate = savedAlternate;
	if (failures == 0) {
		std::printf("w23w_wdtmap: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
