// Library Alpha 2's rail bridges (RockPatch 1.05, TrainBridgeSet): the
// helpers of src/library/alpha2bridge.cpp on the wave 10a world. The game
// functions that use them have their rail cases in their own tests
// (w11a_bridge, w11a_damage, w14a_bridgedestroy, w19g_bridgerepair,
// w19l_loadtiles, w15g_overlaymark, w17a_overlayini, w15u_unitcell,
// cellclass, w7u_techno, w12n_state, mapzone, w11m_map, w14m_bridgelink,
// w9m_zones, w13l_bombdetonate, w18l_buildingupdate).
//
// Expected values from the RockPatch 1.05 help (TrainBridgeSet= in a
// theater INI's [General]; overlays RAILBRDG1 0x3B and RAILBRDG2 0x3C) and
// the modelled choices in docs/LIBRARIES.md. The test theater: concrete
// set 40, wood set 20, rail set 60; BridgeMiddle1 3, BridgeMiddle2 8.
#include "alpha2_rail.h"
#include "w10a_world.h"

#include "overlaytype/overlaytypeclass.h"

#include <cstdio>

using namespace W10a;

namespace {

World * world = nullptr;

constexpr int WoodSet = 20;
constexpr int ConcreteSet = 40;
constexpr int RailSet = 60;
constexpr int M1 = 3;
constexpr int M2 = 8;

CellClass & At(int x, int y)
{
	return world->At(x, y);
}

// The theater INI read, the sets placed in turn: only the set named by
// TrainBridgeSet gives the rail set, only under series 2 or later.
void TestTheater()
{
	using namespace Library::Alpha2;
	CCINIClass ini;
	ini.WriteString("General", "TrainBridgeSet", "5");

	Library::Clear();
	Read_Theater_Sets(ini);
	Place_Theater_Set(5, 300);
	Check("no library: no rail set", Rail_Bridge_Set() == -1);
	Library::Select(Library::Id::Alpha2);
	Check("no library when read: none afterwards either", Rail_Bridge_Set() == -1);

	Library::Clear();
	Library::Select(Library::Id::Alpha1);
	Read_Theater_Sets(ini);
	Place_Theater_Set(5, 300);
	Check("Alpha1: no rail set (a 1.05 key)", Rail_Bridge_Set() == -1);

	Library::Clear();
	Library::Select(Library::Id::Alpha2);
	Read_Theater_Sets(ini);
	Check("Alpha2: read, no set placed yet", Rail_Bridge_Set() == -1);
	Place_Theater_Set(4, 280);
	Check("Alpha2: another set", Rail_Bridge_Set() == -1);
	Place_Theater_Set(5, 300);
	Check("Alpha2: the set named", Rail_Bridge_Set() == 300);
	Place_Theater_Set(6, 316);
	Check("Alpha2: a later set leaves it", Rail_Bridge_Set() == 300);
	Library::Select(Library::Id::Alpha1);
	Check("Alpha2 then Alpha1: not answered", Rail_Bridge_Set() == -1);
	Library::Select(Library::Id::Alpha2);
	Check("Alpha2 again: answered", Rail_Bridge_Set() == 300);
	Clear_Theater_Sets();
	Check("cleared (the lunar theater)", Rail_Bridge_Set() == -1);

	// Read again: what was placed goes; no key, none.
	Place_Theater_Set(5, 300);
	CCINIClass none;
	Read_Theater_Sets(none);
	Place_Theater_Set(5, 300);
	Place_Theater_Set(-1, 400);
	Check("no key: no rail set (nor for a set numbered -1)", Rail_Bridge_Set() == -1);

	// Library::Clear resets the library's state (Alpha2::Reset).
	Read_Theater_Sets(ini);
	Place_Theater_Set(5, 300);
	Library::Clear();
	Library::Select(Library::Id::Alpha2);
	Check("Library::Clear forgets the rail set", Rail_Bridge_Set() == -1);
	Library::Clear();
}

void TestTiles()
{
	using namespace Library::Alpha2;
	world->Reset();
	CellClass & cell = At(5, 5);
	Alpha2Rail::Choose(RailSet);
	cell.IsoTileTypeIndex = RailSet - 1;
	Check("before the rail set", Rail_Set_Of(&cell) == -1 && !Tile_Is_Rail_Bridge(&cell));
	cell.IsoTileTypeIndex = RailSet;
	Check("the rail set's first", Rail_Set_Of(&cell) == RailSet && Tile_Is_Rail_Bridge(&cell));
	cell.IsoTileTypeIndex = RailSet + 15;
	Check("the rail set's last", Rail_Set_Of(&cell) == RailSet);
	cell.IsoTileTypeIndex = RailSet + 16;
	Check("past the rail set", Rail_Set_Of(&cell) == -1);
	Check("no cell", Rail_Set_Of(nullptr) == -1);
	cell.IsoTileTypeIndex = RailSet;
	Library::Clear();
	Check("without the library", Rail_Set_Of(&cell) == -1 && !Tile_Is_Rail_Bridge(&cell));

	Check("overlays without the library", !Is_Rail_Overlay(0x3B) && !Is_Rail_Overlay(0x3C));
	Alpha2Rail::Choose(-1);
	Check("the rail overlays", Is_Rail_Overlay(0x3B) && Is_Rail_Overlay(0x3C));
	Check("their neighbours are not", !Is_Rail_Overlay(0x3A) && !Is_Rail_Overlay(0x3D) && !Is_Rail_Overlay(0x18)
		&& !Is_Rail_Overlay(0xED) && !Is_Rail_Overlay(-1));
	Check("no rail set: no rail tile", !Tile_Is_Rail_Bridge(&cell));
	Library::Clear();
	world->Reset();
}

// A high bridge of the rail kind: the owner cell's rail overlay, or a
// middle piece of the rail set; it takes a hit of its own only where
// gamemd's two kinds do not.
void TestHighBridge()
{
	using namespace Library::Alpha2;
	world->Reset();
	CellClass & owner = At(6, 6);
	CellClass & at = At(6, 7);
	Alpha2Rail::Choose(RailSet);
	struct Piece
	{
		int Offset; // from 1
		bool Middle;
	};
	for (Piece const & piece : {Piece{1, false}, Piece{M1 - 1, false}, Piece{M1, true}, Piece{M1 + 3, true},
			Piece{M1 + 4, false}, Piece{M2, true}, Piece{M2 + 3, true}, Piece{M2 + 4, false}, Piece{16, false}}) {
		at.IsoTileTypeIndex = RailSet + piece.Offset - 1;
		char what[64];
		std::snprintf(what, sizeof what, "rail piece %d", piece.Offset);
		Check(what, Is_Rail_High_Bridge(nullptr, &at) == piece.Middle && Rail_Takes_Hit(nullptr, &at) == piece.Middle);
	}
	at.IsoTileTypeIndex = 0xFFFF;
	for (int overlay : {0x3B, 0x3C}) {
		owner.OverlayTypeIndex = overlay;
		Check("the owner's rail overlay", Is_Rail_High_Bridge(&owner, &at) && Rail_Takes_Hit(&owner, &at));
	}
	// gamemd's kinds first: a concrete or wood overlay on the owner, or a
	// middle piece of their sets, is theirs.
	at.IsoTileTypeIndex = RailSet + M1 - 1;
	for (int overlay : {0x18, 0x19, 0xED, 0xEE}) {
		owner.OverlayTypeIndex = overlay;
		Check("a rail piece under gamemd's overlay: not a rail hit", Is_Rail_High_Bridge(&owner, &at)
			&& !Rail_Takes_Hit(&owner, &at));
	}
	owner.OverlayTypeIndex = 0x3B;
	for (int set : {ConcreteSet, WoodSet}) {
		at.IsoTileTypeIndex = set + M2 - 1;
		Check("gamemd's middle piece under a rail overlay: not a rail hit", Is_Rail_High_Bridge(&owner, &at)
			&& !Rail_Takes_Hit(&owner, &at));
	}
	owner.OverlayTypeIndex = -1;
	at.IsoTileTypeIndex = ConcreteSet + M1 - 1;
	Check("a concrete piece alone: not rail", !Is_Rail_High_Bridge(&owner, &at));
	at.IsoTileTypeIndex = RailSet + M1 - 1;
	Alpha2Rail::Choose(-1);
	Check("no rail set: no rail middle piece", !Is_Rail_High_Bridge(nullptr, &at));
	owner.OverlayTypeIndex = 0x3C;
	Check("no rail set: the rail overlay", Is_Rail_High_Bridge(&owner, &at) && Rail_Takes_Hit(&owner, &at));
	Library::Clear();
	Check("without the library: nothing", !Is_Rail_High_Bridge(&owner, &at) && !Rail_Takes_Hit(&owner, &at));
	world->Reset();
}

// The 5 x 5 around a hut: a rail tile and no concrete one. (The wood test
// comes first at the callers.)
void TestNear()
{
	using namespace Library::Alpha2;
	world->Reset();
	CellStruct const hut{7, 7};
	At(5, 5).IsoTileTypeIndex = RailSet + 4;
	Check("without the library", !Rail_Bridge_Near(hut));
	Alpha2Rail::Choose(RailSet);
	Check("a rail tile two away (corner)", Rail_Bridge_Near(hut));
	At(5, 5).IsoTileTypeIndex = 0xFFFF;
	At(9, 9).IsoTileTypeIndex = RailSet + 15;
	Check("the other corner", Rail_Bridge_Near(hut));
	At(9, 9).IsoTileTypeIndex = 0xFFFF;
	At(10, 7).IsoTileTypeIndex = RailSet;
	At(7, 4).IsoTileTypeIndex = RailSet;
	Check("three away: not near", !Rail_Bridge_Near(hut));
	At(7, 7).IsoTileTypeIndex = RailSet + 7;
	Check("the hut's own cell", Rail_Bridge_Near(hut));
	At(8, 6).IsoTileTypeIndex = ConcreteSet + 2;
	Check("a concrete tile near too: not rail", !Rail_Bridge_Near(hut));
	At(8, 6).IsoTileTypeIndex = WoodSet + 2;
	Check("a wood tile near: still rail here (the callers test wood first)", Rail_Bridge_Near(hut));
	Alpha2Rail::Choose(-1);
	Check("no rail set", !Rail_Bridge_Near(hut));
	Library::Clear();
	world->Reset();
}

// The rail bridge in hand: a stack, the newest deciding; only the concrete
// functions take it.
void TestWork()
{
	using namespace Library::Alpha2;
	static OverlayTypeClass plain;
	static OverlayTypeClass alongX;
	static OverlayTypeClass alongY;
	static OverlayTypeClass * items[0x3D];
	for (OverlayTypeClass *& entry : items) {
		entry = &plain;
	}
	items[0x3B] = &alongX;
	items[0x3C] = &alongY;
	LentArray<OverlayTypeClass *> lent(OverlayTypeClass::Array, items, 0x3D);

	Alpha2Rail::Choose(RailSet);
	Check("none in hand", Work_Set(true, ConcreteSet) == ConcreteSet && Work_Overlay(true, 2) == nullptr);
	{
		Alpha2Rail::InHand const rail;
		Check("in hand: the concrete functions take the rail set", Work_Set(true, ConcreteSet) == RailSet);
		Check("in hand: the wood functions keep theirs", Work_Set(false, WoodSet) == WoodSet);
		Check("in hand: the rail overlays, along X then Y", Work_Overlay(true, 2) == &alongX
			&& Work_Overlay(true, 4) == &alongY && Work_Overlay(false, 2) == nullptr);
		{
			Alpha2Rail::InHand const other(false);
			Check("another bridge on top: not rail", Work_Set(true, ConcreteSet) == ConcreteSet
				&& Work_Overlay(true, 2) == nullptr);
			{
				Alpha2Rail::InHand const again;
				Check("and a rail one on that", Work_Set(true, ConcreteSet) == RailSet);
			}
			Check("popped: not rail", Work_Set(true, ConcreteSet) == ConcreteSet);
		}
		Check("popped: rail again", Work_Set(true, ConcreteSet) == RailSet);
	}
	Check("popped: none", Work_Set(true, ConcreteSet) == ConcreteSet);
	// The overlay list too short for 0x3C: none (the concrete type is laid).
	{
		Alpha2Rail::InHand const rail;
		OverlayTypeClass::Array.Count = 0x3C;
		Check("0x3C past the list: none, 0x3B there", Work_Overlay(true, 4) == nullptr && Work_Overlay(true, 2) == &alongX);
		OverlayTypeClass::Array.Count = 0x3D;
		// No rail set (the theater has none): -1, as gamemd's missing sets.
		Library::Alpha2::Clear_Theater_Sets();
		Check("in hand without a rail set: -1", Work_Set(true, ConcreteSet) == -1);
		// Library::Clear resets the hand too (a new game).
		Library::Clear();
		Library::Select(Library::Id::Alpha2);
		Check("Library::Clear empties the hand", Work_Set(true, ConcreteSet) == ConcreteSet);
	}
	Library::Clear();
}

} // namespace

int main()
{
	static World theWorld;
	world = &theWorld;
	int const savedWood = IsometricTileTypeClass::WoodBridgeSet;
	int const savedConcrete = IsometricTileTypeClass::BridgeSet;
	int const savedMiddle1 = IsometricTileTypeClass::BridgeMiddle1;
	int const savedMiddle2 = IsometricTileTypeClass::BridgeMiddle2;
	IsometricTileTypeClass::WoodBridgeSet = WoodSet;
	IsometricTileTypeClass::BridgeSet = ConcreteSet;
	IsometricTileTypeClass::BridgeMiddle1 = M1;
	IsometricTileTypeClass::BridgeMiddle2 = M2;

	TestTheater();
	TestTiles();
	TestHighBridge();
	TestNear();
	TestWork();

	IsometricTileTypeClass::WoodBridgeSet = savedWood;
	IsometricTileTypeClass::BridgeSet = savedConcrete;
	IsometricTileTypeClass::BridgeMiddle1 = savedMiddle1;
	IsometricTileTypeClass::BridgeMiddle2 = savedMiddle2;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
