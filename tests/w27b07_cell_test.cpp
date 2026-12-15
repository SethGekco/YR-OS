// CellClass members of wave 27, batch b07. Expected values by hand from
// the disassembly:
// - 0x487E60 (slot 11): `mov eax, 0xB`, Cell.
// - 0x484A80: the convert's RefCount (+0x194) up one; `this` unused.
// - 0x454D70: each object of the chain (FirstObject +0xE4, NextObject
//   +0x30) asked its kind (slot 11); a Unit (1), Infantry (0xF) or
//   Aircraft (2) is told slot 264 (+0x420, Sensed), anything else nothing.
// - 0x47C5A0: in a running game (0xA8E9A0) the first Aircraft of the chain
//   (slot 11 == 2) is answered; else 0x47C3D0 (FindTechnoNearestTo,
//   separately verified) with the position's X and Y, `alt` and no
//   exception; nothing from it: in a running game the first Terrain (0x24)
//   of the main chain (also with `alt`), else null.
// - 0x485250: an old tag's InstanceCount (+0x2C) down one; the new one
//   stored (+0x3C); a new non-null tag: MapCoords (+0x24) appended to the
//   DynamicVectorClass at 0x880944 (inlined: Count < Capacity, or a vector
//   whose storage is its own or that has none, with an increment above 0,
//   grown through slot 2; else not added, no duplicate check) and its
//   InstanceCount up one, whether or not the cell was added.
// - 0x486890 (slot 22): slot 18 into a local; its answer copied out, Z
//   plus the dword at 0x89E7B4 (416) when Flags (+0x140) has 0x100
//   (BridgeHead); the argument answered.
// - 0x487D70: a null jumpjet: an old occupant (+0xE0) that is a foot
//   (+0x14 bit 2) told 0x4E00B0 (Jumpjet_OccupyCell) the zero cell
//   (0x89E748), the occupant cleared, true. A non-null one: false while
//   another occupies the cell; else stored and, being a foot, told the
//   cell's MapCoords; true.
// - 0x47F510: the shadow of the overlay (type 0xA83D84[+0x44], picture
//   slot 39) through the cell's LightConvert (+0x34) on DSurface::Temp at
//   the point plus GetOverlayDrawOffset (0x480110, separately verified)
//   less the bounds' corner, 15 left and 7 down for a BridgeOwner (0x80)
//   cell whose OverlayData (+0x11E) is 9..17 (unsigned); flags 0x4601, no
//   remap, depth adjustment -2 - Level (+0x11B, signed) * 15, gradient 0,
//   brightness 1000, no depth shape. The frame: half the frames (signed,
//   toward zero) for a crate (+0x2AA), that plus OverlayData for anything
//   but rubble (+0x2B4); rubble draws nothing without Rubble (+0x40) or
//   when 0x45F1D0 answers false, else its picture and frame as given.
// - 0x47F6A0: nothing for overlay 0xA7 or 0xB2. The point as in 0x47F510;
//   the level counts four higher on a BridgeOwner cell (height *15).
//   - BridgeOwner: nothing when RedrawFrame (+0x64) is this frame, the
//     byte +0x118 equals the byte at 0x880940 (0) and InViewportRect
//     (+0x68) the bounds; else OverlayData plus, for 0 or 9, the int at
//     0x81CC30[((Y & 3) << 2) | (X & 3)] (read from the executable), flags
//     0x4E00, adjustment -2 - height, gradient 0, brightness Color1_Blue
//     (+0x10E, signed); then RedrawFrame the frame, InViewportRect the
//     view (0x886FA0) and +0x118 the mark.
//   - Tiberium (+0x2A9): 0x5FDD20's ore (none: nothing); the picture of
//     overlay Image->ArrayIndex + (Y * X) % NumImages (+0xE0, +0xE8), on a
//     ramp (+0x11C) of NumSlopes / 4 (+0xEC) per ramp after the plain ones;
//     x_PAL (0x87F6B8), OverlayData, 0x4E00, -2 - height, 0, 1000, the
//     ramp's depth shape (0xAA105C[slope]).
//   - Wall (+0x2A8): the player's colour scheme's LightConvert (0xA83D4C
//     +0x16054, 0xB054D4, +0x30C), gradient 2, brightness
//     Intensity_Normal (+0x10A).
//   - Veins (ArrayIndex +0x294 == 0x7E): x_PAL, brightness
//     Intensity_Terrain (+0x10C); on a ramp its depth shape, offset
//     (0x1E, -2).
//   - Else through the cell's LightConvert, brightness Intensity_Terrain:
//     adjustment -2 - height, less 15 unless DrawFlat (+0x2B3) or IsARock
//     (+0x2B5); gradient 2 unless DrawFlat; a crate frame 0; rubble (as in
//     0x47F510 with 0x45F160) its picture and frame; else OverlayData.
// VERIFIES 0x487E60
// VERIFIES 0x484A80
// VERIFIES 0x454D70
// VERIFIES 0x47C5A0
// VERIFIES 0x485250
// VERIFIES 0x486890
// VERIFIES 0x487D70
// VERIFIES 0x47F510
// VERIFIES 0x47F6A0
#include "w10a_world.h"
#include "w12a_typerules.h"
#include "w12u_shapespy.h"

#include "buildingtype/buildingtypeclass.h"
#include "convert/colorscheme.h"
#include "file/filesystem.h"
#include "foot/footclass.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "library/library.h"
#include "overlaytype/overlaytypeclass.h"
#include "trigger/tagclass.h"
#include "types/tiberiumclass.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace W10a;

namespace {

std::vector<std::string> sensed;

class Sensor : public FakeTechno
{
public:
	Sensor(AbstractType kind, char const * name) : FakeTechno(kind), Name(name) {}
	void Sensed() override { sensed.push_back(Name); }
	std::string Name;
};

void TestSmall()
{
	CellClass cell;
	CheckIs("WhatAmI: 11", static_cast<int>(cell.CellClass::WhatAmI()), 11);
	CheckIs("WhatAmI through the slot", static_cast<int>(static_cast<AbstractClass &>(cell).WhatAmI()), 11);

	ShapeSpy::Palette palette;
	palette.Get()->RefCount = 4;
	cell.ReferenceLightConvert(palette.Get());
	CheckIs("ReferenceLightConvert: one more", palette.Get()->RefCount, 5);
	palette.Get()->RefCount = -1;
	cell.ReferenceLightConvert(palette.Get());
	CheckIs("ReferenceLightConvert: from -1", palette.Get()->RefCount, 0);
}

void TestSense()
{
	CellClass cell;
	Sensor unit(AbstractType::Unit, "unit");
	Sensor building(AbstractType::Building, "building");
	Sensor infantry(AbstractType::Infantry, "infantry");
	FakeObject terrain(AbstractType::Terrain);
	Sensor aircraft(AbstractType::Aircraft, "aircraft");
	Sensor alt(AbstractType::Unit, "alt");
	cell.FirstObject = &unit;
	unit.NextObject = &building;
	building.NextObject = &infantry;
	infantry.NextObject = &terrain;
	terrain.NextObject = &aircraft;
	cell.AltObject = &alt;
	sensed.clear();
	cell.SenseTechnosHere();
	Check("SenseTechnosHere: unit, infantry and aircraft in chain order, not the building, terrain or alt chain",
		sensed == std::vector<std::string>{"unit", "infantry", "aircraft"});
	cell.FirstObject = nullptr;
	sensed.clear();
	cell.SenseTechnosHere();
	Check("SenseTechnosHere: an empty cell", sensed.empty());
	unit.NextObject = building.NextObject = infantry.NextObject = terrain.NextObject = nullptr;
	cell.AltObject = nullptr;
}

void TestSomeObject()
{
	bool const savedActive = Game::IsActive;
	CellClass cell;
	// The point (10, 20) is compared with 7 times itself, (70, 140), in the
	// low bytes of the technos' coordinates.
	FakeTechno near(AbstractType::Infantry);
	near.Location = CoordStruct{0x300 + 72, 0x500 + 141, 0};
	FakeTechno far(AbstractType::Unit);
	far.Location = CoordStruct{0x300 + 10, 0x500 + 10, 0};
	FakeObject terrain(AbstractType::Terrain);
	FakeObject terrain2(AbstractType::Terrain);
	FakeTechno aircraft(AbstractType::Aircraft);
	aircraft.Location = CoordStruct{0x300 + 250, 0x500 + 250, 0};
	FakeTechno aircraft2(AbstractType::Aircraft);
	aircraft2.Location = CoordStruct{0x300 + 70, 0x500 + 140, 0};
	CoordStruct const point{10, 20, 999};

	// far, terrain, near, aircraft, aircraft2.
	cell.FirstObject = &far;
	far.NextObject = &terrain;
	terrain.NextObject = &near;
	near.NextObject = &aircraft;
	aircraft.NextObject = &aircraft2;
	Game::IsActive = true;
	Check("GetSomeObject: running, the first aircraft though farther", cell.GetSomeObject(point, false) == &aircraft);
	Game::IsActive = false;
	// aircraft2 is nearest (distance 0) among the technos.
	Check("GetSomeObject: not running, the nearest techno", cell.GetSomeObject(point, false) == &aircraft2);
	near.NextObject = nullptr;
	Check("GetSomeObject: not running, without aircraft, the nearest", cell.GetSomeObject(point, false) == &near);
	Game::IsActive = true;
	Check("GetSomeObject: running, no aircraft, the nearest techno before terrain",
		cell.GetSomeObject(point, false) == &near);

	// Terrain only.
	cell.FirstObject = &terrain;
	terrain.NextObject = &terrain2;
	Check("GetSomeObject: running, the first terrain", cell.GetSomeObject(point, false) == &terrain);
	Game::IsActive = false;
	Check("GetSomeObject: not running, no terrain looked for", cell.GetSomeObject(point, false) == nullptr);

	// `alt` picks the techno chain only; aircraft and terrain come from the
	// main chain.
	Game::IsActive = true;
	cell.AltObject = &far;
	far.NextObject = nullptr;
	Check("GetSomeObject: alt, the alt chain's techno", cell.GetSomeObject(point, true) == &far);
	cell.AltObject = nullptr;
	Check("GetSomeObject: alt without technos, the main chain's terrain", cell.GetSomeObject(point, true) == &terrain);
	cell.AltObject = &aircraft;
	aircraft.NextObject = nullptr;
	cell.FirstObject = nullptr;
	Check("GetSomeObject: an alt aircraft is no aircraft of the cell, but a techno",
		cell.GetSomeObject(point, true) == &aircraft);
	cell.FirstObject = nullptr;
	cell.AltObject = nullptr;
	Check("GetSomeObject: empty", cell.GetSomeObject(point, false) == nullptr);

	terrain.NextObject = nullptr;
	aircraft.NextObject = nullptr;
	Game::IsActive = savedActive;
}

void TestReplaceTag()
{
	DynamicVectorClass<CellStruct> & list = CellClass::TaggedCells;
	DynamicVectorClass<CellStruct> saved;
	saved.Items = list.Items;
	saved.Count = list.Count;
	saved.Capacity = list.Capacity;
	saved.IsAllocated = list.IsAllocated;
	saved.CapacityIncrement = list.CapacityIncrement;
	list.Items = nullptr;
	list.Count = 0;
	list.Capacity = 0;
	list.IsAllocated = false;
	list.CapacityIncrement = 10;

	TagClass & first = *new TagClass();
	TagClass & second = *new TagClass();
	first.InstanceCount = 3;
	second.InstanceCount = 0;
	CellClass cell;
	cell.MapCoords = CellStruct{7, 9};
	cell.ReplaceTag(&first);
	Check("ReplaceTag: stored", cell.AttachedTag == &first);
	CheckIs("ReplaceTag: one more instance", first.InstanceCount, 4);
	Check("ReplaceTag: an empty list grows by its increment and takes the cell",
		list.Count == 1 && list.Capacity == 10 && list.IsAllocated && list.Items[0].X == 7 && list.Items[0].Y == 9);

	cell.ReplaceTag(&second);
	CheckIs("ReplaceTag: the old one less", first.InstanceCount, 3);
	CheckIs("ReplaceTag: the new one more", second.InstanceCount, 1);
	Check("ReplaceTag: appended again (no duplicate check)", list.Count == 2 && list.Items[1].X == 7);

	cell.ReplaceTag(&second);
	CheckIs("ReplaceTag: the same tag down and up", second.InstanceCount, 1);
	CheckIs("ReplaceTag: a third entry", list.Count, 3);

	cell.ReplaceTag(nullptr);
	Check("ReplaceTag: null clears, the old one less, nothing added",
		cell.AttachedTag == nullptr && second.InstanceCount == 0 && list.Count == 3);
	cell.ReplaceTag(nullptr);
	CheckIs("ReplaceTag: null on null", list.Count, 3);

	// A full list on storage not its own: the cell is not added, the tag
	// still counts it.
	::operator delete(list.Items);
	CellStruct block[2] = {{1, 1}, {2, 2}};
	list.Items = block;
	list.Count = 2;
	list.Capacity = 2;
	list.IsAllocated = false;
	cell.ReplaceTag(&first);
	Check("ReplaceTag: a full borrowed list keeps its size", list.Count == 2 && list.Items == block);
	CheckIs("ReplaceTag: counted anyway", first.InstanceCount, 4);
	// Room left in it: written.
	list.Count = 1;
	cell.ReplaceTag(&second);
	Check("ReplaceTag: room in a borrowed list", list.Count == 2 && block[1].X == 7 && block[1].Y == 9);
	// An empty list with no increment.
	list.Items = nullptr;
	list.Count = 0;
	list.Capacity = 0;
	list.CapacityIncrement = 0;
	cell.ReplaceTag(&first);
	Check("ReplaceTag: no increment, not added", list.Count == 0 && list.Items == nullptr);
	CheckIs("ReplaceTag: counted", first.InstanceCount, 4);

	cell.AttachedTag = nullptr;
	list.Items = saved.Items;
	list.Count = saved.Count;
	list.Capacity = saved.Capacity;
	list.IsAllocated = saved.IsAllocated;
	list.CapacityIncrement = saved.CapacityIncrement;
	saved.Items = nullptr;
	saved.IsAllocated = false;
}

class CoordsCell : public CellClass
{
public:
	CoordStruct * GetCoords(CoordStruct * result) const override
	{
		++Asked;
		*result = Answer;
		return result;
	}
	CoordStruct Answer{0, 0, 0};
	mutable int Asked = 0;
};

void TestCenterCoords()
{
	CheckIs("the bridge height at 0x89E7B4", InitialValues::g_89e7b4, 416);
	CoordsCell cell;
	cell.Answer = CoordStruct{1000, -2000, 33};
	cell.Flags = 0;
	CoordStruct result{-1, -1, -1};
	Check("GetCenterCoords: answers the argument", cell.CellClass::GetCenterCoords(&result) == &result);
	Check("GetCenterCoords: slot 18's answer", result.X == 1000 && result.Y == -2000 && result.Z == 33
		&& cell.Asked == 1);
	cell.Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	cell.CellClass::GetCenterCoords(&result);
	Check("GetCenterCoords: a bridge head is raised", result.X == 1000 && result.Y == -2000
		&& result.Z == 33 + InitialValues::g_89e7b4 && cell.Asked == 2);
	cell.Flags = ~static_cast<unsigned>(CellFlag::BridgeHead);
	cell.CellClass::GetCenterCoords(&result);
	CheckIs("GetCenterCoords: other flags", result.Z, 33);
}

void TestJumpjet()
{
	CellClass cell;
	cell.MapCoords = CellStruct{12, 3};
	FakeFoot & first = *new FakeFoot; // never deleted
	FakeFoot & second = *new FakeFoot;
	Check("feet carry the Foot flag", (first.AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0);
	first.CurrentJumpjetMapCoords = CellStruct{0, 0};
	Check("TryAssignJumpjet: a free cell takes it", cell.TryAssignJumpjet(&first) && cell.Jumpjet == &first);
	Check("TryAssignJumpjet: the foot is told the cell", first.CurrentJumpjetMapCoords.X == 12
		&& first.CurrentJumpjetMapCoords.Y == 3);
	second.CurrentJumpjetMapCoords = CellStruct{5, 5};
	Check("TryAssignJumpjet: taken by another, false", !cell.TryAssignJumpjet(&second) && cell.Jumpjet == &first);
	Check("TryAssignJumpjet: the other is told nothing", second.CurrentJumpjetMapCoords.X == 5
		&& second.CurrentJumpjetMapCoords.Y == 5);
	// The same one again: told again (its cell is (12, 3) now, so the
	// cell it occupied is looked up: none here occupied by it, as it is not
	// on the map, so only the cell is written). Kept off the map: it is
	// told the no-cell first.
	first.CurrentJumpjetMapCoords = CellStruct{0, 0};
	Check("TryAssignJumpjet: the occupant again", cell.TryAssignJumpjet(&first) && cell.Jumpjet == &first
		&& first.CurrentJumpjetMapCoords.X == 12);
	// Null: the occupant is told the zero cell.
	first.CurrentJumpjetMapCoords = CellStruct{4, 6};
	Check("TryAssignJumpjet: null clears", cell.TryAssignJumpjet(nullptr) && cell.Jumpjet == nullptr);
	Check("TryAssignJumpjet: the old occupant told (0, 0)", first.CurrentJumpjetMapCoords.X == 0
		&& first.CurrentJumpjetMapCoords.Y == 0);
	Check("TryAssignJumpjet: null on an empty cell", cell.TryAssignJumpjet(nullptr) && cell.Jumpjet == nullptr);
	// An occupant without the Foot flag is told nothing, either way.
	second.AbstractFlags = static_cast<unsigned char>(second.AbstractFlags & ~static_cast<unsigned char>(AbstractFlag::Foot));
	second.CurrentJumpjetMapCoords = CellStruct{0, 0};
	Check("TryAssignJumpjet: no Foot flag, stored", cell.TryAssignJumpjet(&second) && cell.Jumpjet == &second);
	Check("TryAssignJumpjet: no Foot flag, not told", second.CurrentJumpjetMapCoords.X == 0
		&& second.CurrentJumpjetMapCoords.Y == 0);
	second.CurrentJumpjetMapCoords = CellStruct{8, 8};
	Check("TryAssignJumpjet: no Foot flag, null clears", cell.TryAssignJumpjet(nullptr) && cell.Jumpjet == nullptr);
	Check("TryAssignJumpjet: no Foot flag, not told on null", second.CurrentJumpjetMapCoords.X == 8);
}

// The overlay drawing: one run per call (a sprite of one-pixel frames).
RectangleStruct const Bounds{8, 4, 1000, 700};
Point2D const Spot{300, 200};

bool OneDraw(ShapeSpy::Spy & spy, ShapeSpy::Palette & convert, SHPStruct * shape, int frame, int x, int y,
	unsigned flags, int zAdjust, int zGradient, int brightness)
{
	std::vector<ShapeSpy::Drawn> const draws = spy.Draws(Point2D{Bounds.X, Bounds.Y});
	spy.Clear();
	if (draws.size() != 1) {
		std::printf("  %d draws\n", static_cast<int>(draws.size()));
		return false;
	}
	ShapeSpy::Drawn const & d = draws[0];
	bool const ok = d.Target == DSurface::Temp && d.Convert == convert.Get() && d.Shape == shape && d.Frame == frame
		&& d.Where.X == x && d.Where.Y == y && d.Entry == convert.EntryFor(flags) && d.Remap == nullptr
		&& d.Tint == 0 && d.Depth == ShapeSpy::Spy::DepthAt(d.Pixel.Y, zAdjust, zGradient)
		&& d.Brightness == brightness;
	if (!ok) {
		std::printf("  at (%d, %d), frame %d, entry %d (%d), depth %d (%d), brightness %d\n", d.Where.X, d.Where.Y,
			d.Frame, d.Entry, convert.EntryFor(flags), d.Depth, ShapeSpy::Spy::DepthAt(d.Pixel.Y, zAdjust, zGradient),
			d.Brightness);
	}
	return ok;
}

struct OverlayStage
{
	ShapeSpy::Spy Spy;
	ShapeSpy::Palette CellLight;
	ShapeSpy::Palette Pal;
	ShapeSpy::Palette PlayerLight;
	ShapeSpy::Sprite Picture{4, 2, 40};
	ShapeSpy::Sprite OrePicture{4, 2, 20};
	ShapeSpy::Sprite RubblePicture{4, 2, 20};
	OverlayTypeClass * Items[200] = {};
	OverlayTypeClass & Type = *new OverlayTypeClass();
	CellClass Cell;
	Point2D Offset{0, 0};
	ConvertClass * SavedPal = FileSystem::x_PAL;
	LentArray<OverlayTypeClass *> Lent{OverlayTypeClass::Array, Items, 200};

	OverlayStage()
	{
		Spy.Watch(Picture);
		Spy.Watch(OrePicture);
		Spy.Watch(RubblePicture);
		FileSystem::x_PAL = Pal.Get();
		Type.Image = Picture.Get();
		Type.ArrayIndex = 50;
		Items[50] = &Type;
		Cell.OverlayTypeIndex = 50;
		Cell.MapCoords = CellStruct{6, 7};
		Cell.LightConvert = CellLight.Get();
		Cell.Level = 3;
		Cell.Flags = 0;
		Cell.OverlayData = 4;
		Cell.Intensity_Normal = 800;
		Cell.Intensity_Terrain = 700;
		Cell.Color1_Blue = 600;
	}
	~OverlayStage()
	{
		FileSystem::x_PAL = SavedPal;
		Cell.LightConvert = nullptr;
		Cell.Rubble = nullptr;
	}
	// GetOverlayDrawOffset (separately verified) asked as the cell is now.
	int X()
	{
		Cell.GetOverlayDrawOffset(&Offset);
		return Spot.X + Offset.X - Bounds.X;
	}
	int Y()
	{
		Cell.GetOverlayDrawOffset(&Offset);
		return Offset.Y + Spot.Y - Bounds.Y;
	}
};

void TestOverlayShadow()
{
	OverlayStage s;
	// Plain: half the 40 frames plus 4.
	s.Cell.DrawOverlayShadow(Spot, Bounds);
	Check("shadow: half the frames plus OverlayData, 0x4601, -2 - 45",
		OneDraw(s.Spy, s.CellLight, s.Picture.Get(), 24, s.X(), s.Y(), 0x4601, -47, 0, 1000));
	// A negative level counts down; an odd frame count halves toward zero.
	ShapeSpy::Sprite odd(4, 2, 7);
	s.Spy.Watch(odd);
	s.Type.Image = odd.Get();
	s.Cell.Level = -2;
	s.Cell.OverlayData = 2;
	s.Cell.DrawOverlayShadow(Spot, Bounds);
	Check("shadow: 7 / 2 + 2, -2 + 30", OneDraw(s.Spy, s.CellLight, odd.Get(), 5, s.X(), s.Y(), 0x4601, 28, 0, 1000));
	s.Type.Image = s.Picture.Get();
	s.Cell.Level = 3;
	// A crate: half the frames only.
	s.Type.Crate = true;
	s.Cell.OverlayData = 4;
	s.Cell.DrawOverlayShadow(Spot, Bounds);
	Check("shadow: a crate's frame 20", OneDraw(s.Spy, s.CellLight, s.Picture.Get(), 20, s.X(), s.Y(), 0x4601, -47, 0,
		1000));
	s.Type.Crate = false;
	// BridgeOwner with OverlayData 9 .. 17: 15 left, 7 down.
	s.Cell.Flags = static_cast<unsigned>(CellFlag::BridgeOwner);
	for (int data : {8, 9, 17, 18}) {
		s.Cell.OverlayData = static_cast<unsigned char>(data);
		bool const moved = data >= 9 && data <= 17;
		s.Cell.DrawOverlayShadow(Spot, Bounds);
		std::string const what = "shadow: bridge owner, data " + std::to_string(data);
		Check(what.c_str(), OneDraw(s.Spy, s.CellLight, s.Picture.Get(), 20 + data, s.X() - (moved ? 15 : 0),
			s.Y() + (moved ? 7 : 0), 0x4601, -47, 0, 1000));
	}
	s.Cell.OverlayData = 9;
	s.Cell.Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	s.Cell.DrawOverlayShadow(Spot, Bounds);
	Check("shadow: another flag does not move it", OneDraw(s.Spy, s.CellLight, s.Picture.Get(), 29, s.X(), s.Y(),
		0x4601, -47, 0, 1000));
	s.Cell.Flags = 0;
	// Rubble: nothing without a building type; with one whose 0x45F1D0
	// answers false, nothing; with one that answers true, its picture and
	// frame (half its 20 frames plus 3) as given.
	s.Type.IsRubble = true;
	s.Cell.OverlayData = 4;
	s.Cell.DrawOverlayShadow(Spot, Bounds);
	Check("shadow: rubble without a type draws nothing", s.Spy.Count() == 0);
	BuildingTypeClass & rubble = *new BuildingTypeClass();
	s.Cell.Rubble = &rubble;
	rubble.LeaveRubble = false;
	s.Cell.DrawOverlayShadow(Spot, Bounds);
	Check("shadow: rubble that gives no picture draws nothing", s.Spy.Count() == 0);
	rubble.LeaveRubble = true;
	rubble.Image = s.RubblePicture.Get();
	s.Cell.DrawOverlayShadow(Spot, Bounds);
	Check("shadow: rubble's damaged picture and frame", OneDraw(s.Spy, s.CellLight, s.RubblePicture.Get(), 13, s.X(),
		s.Y(), 0x4601, -47, 0, 1000));
	s.Type.IsRubble = false;
}

void TestOverlay()
{
	OverlayStage s;
	int const frame = Unsorted::CurrentFrame;
	// Overlays 0xA7 and 0xB2 draw nothing.
	for (int index : {0xA7, 0xB2}) {
		s.Items[index] = &s.Type;
		s.Cell.OverlayTypeIndex = index;
		s.Cell.DrawOverlay(Spot, Bounds);
		Check("overlay: 0xA7 and 0xB2 draw nothing", s.Spy.Count() == 0);
	}
	s.Cell.OverlayTypeIndex = 50;

	// Anything else: the cell's light, -15 more, gradient 2,
	// Intensity_Terrain, OverlayData.
	s.Cell.DrawOverlay(Spot, Bounds);
	Check("overlay: plain", OneDraw(s.Spy, s.CellLight, s.Picture.Get(), 4, s.X(), s.Y(), 0x4E00, -15 - 45 - 2, 2, 700));
	// Library Delta 4: the art's ZAdjust=-10 on top.
	std::strcpy(s.Type.ImageFile, "W27OVERLAYZ");
	CCINIClass::INI_Art.WriteString("W27OVERLAYZ", "ZAdjust", "-10");
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	s.Cell.DrawOverlay(Spot, Bounds);
	Check("delta4 overlay: art ZAdjust=-10", OneDraw(s.Spy, s.CellLight, s.Picture.Get(), 4, s.X(), s.Y(), 0x4E00,
		-15 - 45 - 2 - 10, 2, 700));
	Library::Clear();
	s.Cell.DrawOverlay(Spot, Bounds);
	Check("overlay: out of the series, no ZAdjust", OneDraw(s.Spy, s.CellLight, s.Picture.Get(), 4, s.X(), s.Y(), 0x4E00,
		-15 - 45 - 2, 2, 700));
	CCINIClass::INI_Art.WriteString("W27OVERLAYZ", "ZAdjust", "0");
	s.Type.ImageFile[0] = 0;
	s.Type.DrawFlat = true;
	s.Cell.DrawOverlay(Spot, Bounds);
	Check("overlay: flat, no -15, gradient 0", OneDraw(s.Spy, s.CellLight, s.Picture.Get(), 4, s.X(), s.Y(), 0x4E00, -47,
		0, 700));
	s.Type.DrawFlat = false;
	s.Type.IsARock = true;
	s.Cell.DrawOverlay(Spot, Bounds);
	Check("overlay: a rock, no -15, gradient 2", OneDraw(s.Spy, s.CellLight, s.Picture.Get(), 4, s.X(), s.Y(), 0x4E00,
		-47, 2, 700));
	s.Type.IsARock = false;
	s.Type.Crate = true;
	s.Cell.DrawOverlay(Spot, Bounds);
	Check("overlay: a crate, frame 0", OneDraw(s.Spy, s.CellLight, s.Picture.Get(), 0, s.X(), s.Y(), 0x4E00, -62, 2,
		700));
	s.Type.Crate = false;
	s.Cell.Level = -1;
	s.Cell.DrawOverlay(Spot, Bounds);
	Check("overlay: a negative level", OneDraw(s.Spy, s.CellLight, s.Picture.Get(), 4, s.X(), s.Y(), 0x4E00, -15 + 15 - 2,
		2, 700));
	s.Cell.Level = 3;

	// Rubble through 0x45F160 (Rubble: its LeaveRubble picture, the frame
	// half its 20 frames plus 3? see the building type's own tests): its
	// picture and frame as it answers.
	s.Type.IsRubble = true;
	s.Cell.DrawOverlay(Spot, Bounds);
	Check("overlay: rubble without a type draws nothing", s.Spy.Count() == 0);
	BuildingTypeClass & rubble = *new BuildingTypeClass();
	s.Cell.Rubble = &rubble;
	rubble.LeaveRubble = false;
	s.Cell.DrawOverlay(Spot, Bounds);
	Check("overlay: rubble that gives no picture draws nothing", s.Spy.Count() == 0);
	rubble.LeaveRubble = true;
	rubble.Image = s.RubblePicture.Get();
	SHPStruct * rubbleImage = nullptr;
	int rubbleFrame = -1;
	bool const gives = rubble.GetRubbleImage(&rubbleImage, &rubbleFrame);
	s.Cell.DrawOverlay(Spot, Bounds);
	Check("overlay: rubble's picture and frame", gives && OneDraw(s.Spy, s.CellLight, s.RubblePicture.Get(),
		rubbleFrame, s.X(), s.Y(), 0x4E00, -62, 2, 700));
	s.Type.IsRubble = false;

	// Veins: x_PAL, Intensity_Terrain, gradient 0, no -15; on a ramp the
	// depth shape (none lent here) and the offset.
	s.Type.ArrayIndex = 0x7E;
	s.Cell.DrawOverlay(Spot, Bounds);
	Check("overlay: veins", OneDraw(s.Spy, s.Pal, s.Picture.Get(), 4, s.X(), s.Y(), 0x4E00, -47, 0, 700));
	s.Type.ArrayIndex = 50;

	// A wall: the player's colour, gradient 2, Intensity_Normal.
	ColorScheme none;
	ColorScheme playerScheme;
	playerScheme.LightConvert = s.PlayerLight.Get();
	ColorScheme * schemes[2] = {&none, &playerScheme};
	LentArray<ColorScheme *> lentSchemes(ColorScheme::Array, schemes, 2);
	static HouseTypeClass country;
	static HouseClass player;
	player.Type = &country;
	player.ColorSchemeIndex = 1;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &player;
	s.Type.Wall = true;
	s.Cell.DrawOverlay(Spot, Bounds);
	Check("overlay: a wall", OneDraw(s.Spy, s.PlayerLight, s.Picture.Get(), 4, s.X(), s.Y(), 0x4E00, -47, 2, 800));
	s.Type.Wall = false;
	playerScheme.LightConvert = nullptr;
	HouseClass::CurrentPlayer = savedPlayer;

	// Ore: the ore's picture by (Y * X) % NumImages after its first image;
	// on a ramp among NumSlopes / 4 per ramp after the plain ones.
	OverlayTypeClass & ore0 = *new OverlayTypeClass();
	ore0.Tiberium = true;
	ore0.ArrayIndex = 60;
	s.Type.Tiberium = true;
	s.Type.ArrayIndex = 50;
	for (int i = 60; i < 80; ++i) {
		s.Items[i] = &ore0;
	}
	s.Items[50] = &s.Type;
	ShapeSpy::Sprite oreA(4, 2, 20);
	s.Spy.Watch(oreA);
	OverlayTypeClass & picked = *new OverlayTypeClass();
	picked.Image = oreA.Get();
	TiberiumClass & ore = *new TiberiumClass();
	ore.ArrayIndex = 0;
	ore.Image = &ore0;
	ore.NumImages = 5;
	ore.NumSlopes = 8;
	TiberiumClass * ores[1] = {&ore};
	LentArray<TiberiumClass *> lentOres(TiberiumClass::Array, ores, 1);
	// The cell's overlay must be one of the ore's: index 62.
	s.Items[62] = &s.Type;
	s.Cell.OverlayTypeIndex = 62;
	// (6, 7): 42 % 5 = 2: overlay 62.
	s.Cell.DrawOverlay(Spot, Bounds);
	Check("overlay: ore, plain", OneDraw(s.Spy, s.Pal, s.Picture.Get(), 4, s.X(), s.Y(), 0x4E00, -47, 0, 1000));
	s.Items[62] = &s.Type;
	// Picture 61 differs: (6, 6) gives 36 % 5 = 1.
	s.Items[61] = &picked;
	s.Cell.MapCoords = CellStruct{6, 6};
	s.Cell.DrawOverlay(Spot, Bounds);
	Check("overlay: ore, the picture of 60 + 1", OneDraw(s.Spy, s.Pal, oreA.Get(), 4, s.X(), s.Y(), 0x4E00, -47, 0,
		1000));
	// A ramp (slope 3, its depth shape null): 36 % 2 = 0, + (3 - 1) * 2,
	// + 60 + 5: overlay 69.
	SHPStruct * const savedDepth = IsometricTileTypeClass::SlopeDepthShapes[2];
	IsometricTileTypeClass::SlopeDepthShapes[2] = nullptr;
	s.Items[69] = &picked;
	s.Items[61] = &ore0;
	s.Cell.SlopeIndex = 3;
	s.Cell.DrawOverlay(Spot, Bounds);
	Check("overlay: ore on a ramp, overlay 69", OneDraw(s.Spy, s.Pal, oreA.Get(), 4, s.X(), s.Y(), 0x4E00, -47, 0, 1000));
	// (-3, 7): -21 % 2 = -1 (idiv): overlay 68.
	s.Cell.MapCoords = CellStruct{-3, 7};
	s.Items[68] = &picked;
	s.Items[69] = &ore0;
	s.Cell.DrawOverlay(Spot, Bounds);
	Check("overlay: ore on a ramp, a negative remainder", OneDraw(s.Spy, s.Pal, oreA.Get(), 4, s.X(), s.Y(), 0x4E00, -47,
		0, 1000));
	IsometricTileTypeClass::SlopeDepthShapes[2] = savedDepth;
	s.Cell.SlopeIndex = 0;
	s.Cell.MapCoords = CellStruct{6, 7};
	// An overlay of no ore is taken for ore 0 (0x5FDD20 answers 0 then;
	// its -1, for no index or no Tiberium, cannot reach here): (6, 7)
	// gives overlay 62.
	s.Items[90] = &s.Type;
	s.Cell.OverlayTypeIndex = 90;
	s.Cell.DrawOverlay(Spot, Bounds);
	Check("overlay: tiberium of no ore is ore 0's", OneDraw(s.Spy, s.Pal, s.Picture.Get(), 4, s.X(), s.Y(), 0x4E00, -47,
		0, 1000));
	s.Type.Tiberium = false;
	s.Cell.OverlayTypeIndex = 50;

	// A bridge owner: four levels higher; OverlayData 0 or 9 adds the
	// pattern's frame; Color1_Blue; then the frame, the view and the mark
	// are kept and the same bounds draw nothing again this frame.
	RectangleStruct const savedView = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{1, 2, 3, 4};
	s.Cell.Flags = static_cast<unsigned>(CellFlag::BridgeOwner);
	s.Cell.RedrawFrame = frame - 1;
	s.Cell.unknown_118 = 5;
	s.Cell.OverlayData = 9;
	// (6, 7): ((7 & 3) << 2) | (6 & 3) = 14: 3.
	s.Cell.DrawOverlay(Spot, Bounds);
	Check("overlay: bridge owner, 9 + 3, seven levels", OneDraw(s.Spy, s.CellLight, s.Picture.Get(), 12, s.X(), s.Y(),
		0x4E00, -2 - 105, 0, 600));
	Check("overlay: bridge owner keeps the frame, the view and the mark", s.Cell.RedrawFrame == frame
		&& s.Cell.InViewportRect.X == 1 && s.Cell.InViewportRect.Y == 2 && s.Cell.InViewportRect.Width == 3
		&& s.Cell.InViewportRect.Height == 4 && s.Cell.unknown_118 == 0);
	// The kept rectangle is the view's: these bounds still draw.
	s.Cell.DrawOverlay(Spot, Bounds);
	Check("overlay: bridge owner, other bounds than the view's draw again", s.Spy.Count() == 1);
	s.Spy.Clear();
	// With the view as the bounds: drawn already this frame, nothing; a
	// mark, frame or rectangle field that differs draws.
	DSurface::ViewBounds = Bounds;
	s.Cell.RedrawFrame = -1;
	s.Cell.DrawOverlay(Spot, Bounds);
	s.Spy.Clear();
	s.Cell.DrawOverlay(Spot, Bounds);
	Check("overlay: bridge owner, drawn already this frame", s.Spy.Count() == 0);
	s.Cell.unknown_118 = 1;
	s.Cell.DrawOverlay(Spot, Bounds);
	Check("overlay: bridge owner, another mark draws and is reset", s.Spy.Count() == 1 && s.Cell.unknown_118 == 0);
	s.Spy.Clear();
	s.Cell.RedrawFrame = frame + 1;
	s.Cell.DrawOverlay(Spot, Bounds);
	Check("overlay: bridge owner, another frame draws", s.Spy.Count() == 1 && s.Cell.RedrawFrame == frame);
	s.Spy.Clear();
	for (int field = 0; field < 4; ++field) {
		RectangleStruct other = Bounds;
		(field == 0 ? other.X : field == 1 ? other.Y : field == 2 ? other.Width : other.Height) += 1;
		s.Cell.InViewportRect = other;
		s.Cell.DrawOverlay(Spot, Bounds);
		Check("overlay: bridge owner, another kept rectangle draws", s.Spy.Count() == 1);
		s.Spy.Clear();
	}
	// The pattern for each of the 16 places, and OverlayData 0 and 3.
	static int const pattern[16] = {0, 1, 2, 3, 3, 2, 1, 0, 2, 3, 0, 1, 1, 0, 3, 2}; // 0x81CC30
	for (int y = 0; y < 4; ++y) {
		for (int x = 0; x < 4; ++x) {
			for (int data : {0, 3, 9}) {
				s.Cell.MapCoords = CellStruct{static_cast<short>(x + 8), static_cast<short>(y + 4)};
				s.Cell.OverlayData = static_cast<unsigned char>(data);
				s.Cell.RedrawFrame = -1;
				s.Cell.DrawOverlay(Spot, Bounds);
				int const expected = data + (data == 0 || data == 9 ? pattern[y * 4 + x] : 0);
				std::string const what = "overlay: bridge piece " + std::to_string(x) + "," + std::to_string(y) + " data "
					+ std::to_string(data);
				Check(what.c_str(), OneDraw(s.Spy, s.CellLight, s.Picture.Get(), expected, s.X(), s.Y(), 0x4E00, -107, 0,
					600));
			}
		}
	}
	DSurface::ViewBounds = savedView;
	s.Cell.Flags = 0;
}

} // namespace

int main()
{
	RulesToTheEnd();
	TestSmall();
	TestSense();
	TestSomeObject();
	TestReplaceTag();
	TestCenterCoords();
	TestJumpjet();
	TestOverlayShadow();
	TestOverlay();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
