// The scenario's overlays in its INI (wave 17a): OverlayClass::Write_INI
// packs a byte per cell into [OverlayPack] and [OverlayDataPack] and
// OverlayClass::Read_INI places the overlays back. Expected values by hand
// from the disassembly. The W10a world's legal cells are those with
// 4 < x + y <= 26 and x, y less than 4 apart. Not exercised: the bridge
// overlays (0x18, 0x19, 0xED, 0xEE) keeping their cell's OverlayData (their
// Mark lays bridges) and the type picture loaded from a file (the types
// here are given one).
//
// Library Alpha 2 (RockPatch 1.05, TrainBridgeSet): the rail bridge
// overlays 0x3B and 0x3C keep their cell's OverlayData as the bridge
// overlays do; seen with no [OverlayDataPack] (which would write every
// cell's data afterwards).
// VERIFIES 0x5FD2E0
// VERIFIES 0x5FD6A0
#include "alpha2_rail.h"
#include "w10a_world.h"

#include "abstract/abstractclass.h"
#include "ini/cciniclass.h"
#include "overlay/overlayclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "runtime/bufferpipe.h"
#include "runtime/bufferstraw.h"
#include "runtime/fixes.h"
#include "runtime/lcwpipe.h"
#include "session/sessionclass.h"
#include "trigger/destroyedobjects.h"

#include <cstring>
#include <vector>

using W10a::Check;

namespace {

W10a::World & TheWorld()
{
	static W10a::World world;
	return world;
}

// The 0x40000 bytes a section unpacks to.
std::vector<unsigned char> Unpacked(CCINIClass & ini, char const * section)
{
	std::vector<unsigned char> packed(0x80000);
	int const length = ini.ReadUUBlock(section, packed.data(), static_cast<int>(packed.size()));
	std::vector<unsigned char> out(0x40000, 0xEE);
	if (length <= 0) {
		return {};
	}
	BufferStraw source(packed.data(), length);
	LCWStraw unpack(1, 0x2000);
	unpack.Get_From(&source);
	int const got = unpack.Get(out.data(), static_cast<int>(out.size()));
	out.resize(static_cast<std::size_t>(got > 0 ? got : 0));
	return out;
}

std::size_t At(int x, int y)
{
	return static_cast<std::size_t>(y * 0x200 + x);
}

class Thing : public AbstractClass
{
public:
	explicit Thing(bool & deleted) : Deleted(deleted) {}
	~Thing() override { Deleted = true; }
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
	bool & Deleted;
};

} // namespace

int main()
{
	W10a::World & world = TheWorld();
	Unsorted::ScenarioInit = 1;

	// Types 0 to 5 (made once, kept: a type's destructor needs the rules
	// for the whole run). 3 has a picture, 4 none, 5 is a crate with one.
	int const before = OverlayTypeClass::Array.Count;
	char name[8];
	for (int i = 0; i < 6; ++i) {
		std::snprintf(name, sizeof name, "OV%d", i);
		new OverlayTypeClass(name);
	}
	Check("six types at 0 to 5", before == 0 && OverlayTypeClass::Array.Count == 6);
	static unsigned char picture[64] = {};
	auto * const image = reinterpret_cast<SHPStruct *>(picture);
	OverlayTypeClass::ArrayItems[3]->Image = image;
	OverlayTypeClass::ArrayItems[5]->Image = image;
	OverlayTypeClass::ArrayItems[5]->Crate = true;

	// The map as written: an overlay at (5,5) (type 3, data 7), a crate at
	// (6,6) (data 9), a type without picture at (7,7), an index past the
	// list at (8,8) (with the fix only: the executable reads the list past
	// its count, FIX OverlayReadIndexBound; without it none there), type 3
	// at the illegal (1,1) (data 5).
	world.At(5, 5).OverlayTypeIndex = 3;
	world.At(5, 5).OverlayData = 7;
	world.At(6, 6).OverlayTypeIndex = 5;
	world.At(6, 6).OverlayData = 9;
	world.At(7, 7).OverlayTypeIndex = 4;
	world.At(8, 8).OverlayTypeIndex = Fixes::Enabled ? 0xFE : -1;
	world.At(1, 1).OverlayTypeIndex = 3;
	world.At(1, 1).OverlayData = 5;

	BSurface alternate(640, 400);
	Surface * const savedAlternate = DSurface::Alternate;
	DSurface::Alternate = &alternate;
	CCINIClass ini;
	ini.WriteString("OVERLAY", "0", "stale");
	ini.WriteString("OverlayPack", "99", "stale");
	OverlayClass::Write_INI(ini);
	Check("write: [OVERLAY] cleared", ini.GetKeyCount("OVERLAY") == 0);
	Check("write: the locks taken off", alternate.LockLevel == 0);
	std::vector<unsigned char> const types = Unpacked(ini, "OverlayPack");
	std::vector<unsigned char> const data = Unpacked(ini, "OverlayDataPack");
	Check("write: the old entry gone", !ini.Exists("OverlayPack", "99"));
	Check("write: 0x40000 bytes each", types.size() == 0x40000 && data.size() == 0x40000);
	if (types.size() == 0x40000 && data.size() == 0x40000) {
		Check("write: the index bytes", types[At(5, 5)] == 3 && types[At(6, 6)] == 5 && types[At(7, 7)] == 4
			&& types[At(8, 8)] == (Fixes::Enabled ? 0xFE : 0xFF) && types[At(1, 1)] == 3 && types[At(2, 2)] == 0xFF && types[At(100, 100)] == 0xFF);
		Check("write: the data bytes", data[At(5, 5)] == 7 && data[At(6, 6)] == 9 && data[At(1, 1)] == 5
			&& data[At(2, 2)] == 0 && data[At(100, 100)] == 0);
	}
	DSurface::Alternate = savedAlternate;

	// Read back into a bare map, outside a campaign (the crate stays out).
	world.Reset();
	world.At(1, 1).OverlayData = 0;
	int const objects = OverlayClass::Array.Count;
	ScenarioClass::NewINIFormat = 4;
	SessionClass::Instance.GameMode = 5;
	Game::IsActive = true; // ObjectClass::Unlimbo places only in a game
	OverlayClass::Read_INI(ini);
	Check("read: type 3 placed", world.At(5, 5).OverlayTypeIndex == 3);
	Check("read: the crate left out of a skirmish", world.At(6, 6).OverlayTypeIndex == -1);
	Check("read: no picture, nothing placed", world.At(7, 7).OverlayTypeIndex == -1);
	Check(Fixes::Enabled ? "read: an index past the list, nothing placed (fix)" : "read: none at (8,8), nothing placed",
		world.At(8, 8).OverlayTypeIndex == -1);
	Check("read: an illegal cell, nothing placed", world.At(1, 1).OverlayTypeIndex == -1);
	Check("read: the data of the legal cells", world.At(5, 5).OverlayData == 7 && world.At(6, 6).OverlayData == 9
		&& world.At(7, 7).OverlayData == 0);
	Check("read: not of the illegal ones", world.At(1, 1).OverlayData == 0);
	Check("read: the placed overlays deleted at the end", OverlayClass::Array.Count == objects
		&& DestroyedObjects.Count == 0);

	// A campaign: the crate placed too.
	world.Reset();
	SessionClass::Instance.GameMode = 0;
	OverlayClass::Read_INI(ini);
	Check("campaign: the crate placed", world.At(6, 6).OverlayTypeIndex == 5 && world.At(5, 5).OverlayTypeIndex == 3);
	Check("campaign: deleted again", OverlayClass::Array.Count == objects && DestroyedObjects.Count == 0);

	// An old format: nothing read, the dead objects removed all the same.
	world.Reset();
	ScenarioClass::NewINIFormat = 1;
	bool deleted = false;
	DestroyedObjects.AddItem(new Thing(deleted));
	OverlayClass::Read_INI(ini);
	Check("old format: nothing placed", world.At(5, 5).OverlayTypeIndex == -1);
	Check("old format: RemoveAllInactive", deleted && DestroyedObjects.Count == 0);

	// No sections: nothing placed.
	world.Reset();
	ScenarioClass::NewINIFormat = 4;
	CCINIClass empty;
	OverlayClass::Read_INI(empty);
	Check("no sections: nothing placed", world.At(5, 5).OverlayTypeIndex == -1);

	// Library Alpha 2: the rail bridge overlays keep the data. Types up to
	// 0x3C, the two rail ones with a picture.
	for (int i = OverlayTypeClass::Array.Count; i <= 0x3C; ++i) {
		std::snprintf(name, sizeof name, "OV%d", i);
		new OverlayTypeClass(name);
	}
	OverlayTypeClass::ArrayItems[0x3B]->Image = image;
	OverlayTypeClass::ArrayItems[0x3C]->Image = image;
	world.Reset();
	world.At(9, 9).OverlayTypeIndex = 0x3B;
	world.At(10, 10).OverlayTypeIndex = 0x3C;
	DSurface::Alternate = &alternate;
	CCINIClass railIni;
	OverlayClass::Write_INI(railIni);
	DSurface::Alternate = savedAlternate;
	railIni.Clear("OverlayDataPack", nullptr);
	for (bool library : {false, true}) {
		world.Reset();
		world.At(9, 9).OverlayData = 4;
		world.At(10, 10).OverlayData = 4;
		if (library) {
			Alpha2Rail::Choose(-1);
		}
		DSurface::Alternate = &alternate;
		OverlayClass::Read_INI(railIni);
		DSurface::Alternate = savedAlternate;
		Library::Clear();
		bool const placed = world.At(9, 9).OverlayTypeIndex == 0x3B && world.At(10, 10).OverlayTypeIndex == 0x3C;
		bool const kept = world.At(9, 9).OverlayData == 4 && world.At(10, 10).OverlayData == 4;
		if (library) {
			Check("rail alpha2: placed, the data kept", placed && kept);
		} else {
			Check("rail: placed, the data not kept without the library", placed && world.At(9, 9).OverlayData == 0
				&& world.At(10, 10).OverlayData == 0);
		}
	}

	ScenarioClass::NewINIFormat = 0;
	Unsorted::ScenarioInit = 0;
	Game::IsActive = false;
	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("w17a_overlayini: all passed\n");
	return 0;
}
