// VERIFIES 0x6292B0
// VERIFIES 0x6296D0
// VERIFIES 0x6294D0
// VERIFIES 0x62AF50
// VERIFIES 0x62AF60
// VERIFIES 0x629720
// VERIFIES 0x62A8E0
// VERIFIES 0x62AB40
// ParasiteClass: the constructor, class id, checksum, size and kind, the
// grapple animation's stepping, and the two tests of a victim (CanInfect,
// CanExistOnVictimCell). Expected values by hand from the pseudocode; the
// checksum is compared with an engine fed the same values by hand.
#include "fakes.h"

#include "anim/animclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mapclass.h"
#include "parasite/parasiteclass.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <new>
#include <vector>
#include "w12a_typerules.h"

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// Whether the sixteen bytes of `id` read as these four little-endian dwords.
bool Dwords(ClassID const & id, unsigned a, unsigned b, unsigned c, unsigned d)
{
	unsigned words[4];
	std::memcpy(words, &id, sizeof words);
	return words[0] == a && words[1] == b && words[2] == c && words[3] == d;
}

} // namespace

int main()
{
	RulesToTheEnd(); // unit types die announcing themselves to the rules (0x748190)
	int const savedFrame = Unsorted::CurrentFrame;
	bool const savedActive = Game::IsActive;
	int const savedWater = IsometricTileTypeClass::WaterSet;
	Unsorted::CurrentFrame = 700;
	Game::IsActive = true;
	IsometricTileTypeClass::WaterSet = 100; // tiles 100..113

	std::vector<CellClass> storage(512 * 8);
	std::vector<CellClass *> cells(storage.size());
	for (std::size_t i = 0; i < storage.size(); ++i) {
		storage[i].MapCoords = CellStruct{short(i % 512), short(i / 512)};
		cells[i] = &storage[i];
	}
	CellClass ** const savedItems = MapClass::Instance.Cells.Items;
	int const savedCapacity = MapClass::Instance.Cells.Capacity;
	MapClass::Instance.Cells.Items = cells.data();
	MapClass::Instance.Cells.Capacity = int(cells.size());
	int const savedParasites = ParasiteClass::Array.Count;

	// 0x6292B0: every field is written, and the parasite is listed.
	{
		FakeFoot drone(AbstractType::Unit);
		alignas(ParasiteClass) static unsigned char raw[sizeof(ParasiteClass)];
		std::memset(raw, 0xEE, sizeof raw);
		int const before = ParasiteClass::Array.Count;
		ParasiteClass * const parasite = new (raw) ParasiteClass(&drone);
		Check("ParasiteClass(): owner and victim", parasite->Owner == &drone && parasite->Victim == nullptr);
		Check("ParasiteClass(): the timers start now, with no time",
			parasite->SuppressionTimer.StartTime == 700 && parasite->SuppressionTimer.TimeLeft == 0
			&& parasite->DamageDeliveryTimer.StartTime == 700 && parasite->DamageDeliveryTimer.TimeLeft == 0);
		Check("ParasiteClass(): no grapple", parasite->GrappleAnim == nullptr && parasite->GrappleState == 0
			&& parasite->GrappleAnimFrame == 0 && parasite->GrappleAnimDelay == 0 && !parasite->GrappleAnimGotInvalid);
		Check("ParasiteClass(): listed", ParasiteClass::Array.Count == before + 1
			&& ParasiteClass::Array.Items[before] == parasite);
		// 0x62AF60 and 0x62AF50
		Check("ParasiteClass::WhatAmI", parasite->WhatAmI() == AbstractType::Parasite
			&& static_cast<int>(parasite->WhatAmI()) == 67);
		Check("ParasiteClass::Size", parasite->Size() == 0x58);
		// 0x6296D0
		ClassID id{};
		Check("ParasiteClass::GetClassID", parasite->GetClassID(&id) == 0
			&& Dwords(id, 0x1D016B81, 0x11D3B24B, 0x100016BE, 0x6CA1624B));
		Check("ParasiteClass::GetClassID without a place",
			parasite->GetClassID(nullptr) == static_cast<long>(0x80004003u));
		parasite->Owner = nullptr;

		// The default is a parasite of nobody.
		static ParasiteClass nobody;
		Check("ParasiteClass(): no owner", nobody.Owner == nullptr && ParasiteClass::Array.Count == before + 2);
	}

	// 0x6294D0
	{
		static ParasiteClass parasite;
		parasite.UniqueID = 31;
		parasite.GrappleState = 2;
		parasite.GrappleAnimFrame = 7;
		parasite.GrappleAnimDelay = 3;
		parasite.GrappleAnimGotInvalid = true;
		{
			CRCEngine own;
			parasite.ComputeCRC(own);
			CRCEngine model;
			parasite.AbstractClass::ComputeCRC(model);
			model(2);
			model(7);
			model(3);
			model(true);
			Check("ParasiteClass::ComputeCRC without an animation", own() == model());
		}
		FakeAnim anim;
		anim.UniqueID = 0x55;
		parasite.GrappleAnim = &anim;
		{
			CRCEngine own;
			parasite.ComputeCRC(own);
			CRCEngine model;
			parasite.AbstractClass::ComputeCRC(model);
			model(0x55);
			model(2);
			model(7);
			model(3);
			model(true);
			Check("ParasiteClass::ComputeCRC with an animation", own() == model());
		}
		parasite.GrappleAnim = nullptr;
	}

	// 0x629720: one picture every 3 frames (4 from state 2 on), ten
	// pictures per direction, three blocks of 80.
	{
		FakeFoot victim(AbstractType::Unit);
		static ParasiteClass parasite;
		parasite.Victim = &victim;
		FakeAnim anim;
		anim.Animation.Value = 999;
		parasite.GrappleAnim = &anim;
		parasite.GrappleState = 0;
		victim.PrimaryFacing.DesiredFacing.Raw = 0x3000; // (3 + 1) / 2 = direction 2

		Check("UpdateGrapple: the first frame only counts", !parasite.UpdateGrapple()
			&& parasite.GrappleAnimDelay == 1 && parasite.GrappleAnimFrame == 0 && anim.Animation.Value == 999);
		Check("UpdateGrapple: so does the second", !parasite.UpdateGrapple()
			&& parasite.GrappleAnimDelay == 2 && parasite.GrappleAnimFrame == 0 && anim.Animation.Value == 999);
		Unsorted::CurrentFrame = 712;
		Check("UpdateGrapple: the third steps the picture", !parasite.UpdateGrapple()
			&& parasite.GrappleAnimDelay == 0 && parasite.GrappleAnimFrame == 1);
		Check("UpdateGrapple: picture 1 of direction 2", anim.Animation.Value == 21);
		Check("UpdateGrapple: the animation is held", anim.Animation.Timer.StartTime == 712
			&& anim.Animation.Timer.TimeLeft == 128 && anim.Animation.Rate == 128);

		// State 1 is state 0's block and pace.
		parasite.GrappleState = 1;
		parasite.GrappleAnimDelay = 2;
		parasite.GrappleAnimFrame = 4;
		victim.PrimaryFacing.DesiredFacing.Raw = 0x0FFF; // direction 0
		Check("UpdateGrapple: state 1", !parasite.UpdateGrapple() && parasite.GrappleAnimFrame == 5
			&& anim.Animation.Value == 5);

		// State 2: the second block, 4 frames a picture.
		parasite.GrappleState = 2;
		parasite.GrappleAnimDelay = 2;
		parasite.GrappleAnimFrame = 4;
		victim.PrimaryFacing.DesiredFacing.Raw = 0xE000; // (14 + 1) / 2 = direction 7
		anim.Animation.Value = 999;
		Check("UpdateGrapple: state 2 waits a frame longer", !parasite.UpdateGrapple()
			&& parasite.GrappleAnimDelay == 3 && parasite.GrappleAnimFrame == 4 && anim.Animation.Value == 999);
		Check("UpdateGrapple: state 2 steps on the fourth", !parasite.UpdateGrapple()
			&& parasite.GrappleAnimDelay == 0 && parasite.GrappleAnimFrame == 5 && anim.Animation.Value == 155);

		// State 3 and every other: the third block.
		parasite.GrappleState = 3;
		parasite.GrappleAnimDelay = 3;
		parasite.GrappleAnimFrame = 0;
		victim.PrimaryFacing.DesiredFacing.Raw = 0xF000; // (15 + 1) / 2 = 8, wraps to direction 0
		Check("UpdateGrapple: state 3", !parasite.UpdateGrapple() && anim.Animation.Value == 161);
		parasite.GrappleState = -1;
		parasite.GrappleAnimDelay = 2;
		parasite.GrappleAnimFrame = 0;
		victim.PrimaryFacing.DesiredFacing.Raw = 0x8000; // (8 + 1) / 2 = direction 4
		anim.Animation.Value = 999;
		Check("UpdateGrapple: a negative state paces as state 3", !parasite.UpdateGrapple()
			&& parasite.GrappleAnimDelay == 3 && anim.Animation.Value == 999);
		Check("UpdateGrapple: and uses its block", !parasite.UpdateGrapple() && anim.Animation.Value == 201);

		// Odd sixteenths round up to the next direction.
		parasite.GrappleState = 0;
		parasite.GrappleAnimDelay = 2;
		parasite.GrappleAnimFrame = 0;
		victim.PrimaryFacing.DesiredFacing.Raw = 0x1000; // (1 + 1) / 2 = direction 1
		Check("UpdateGrapple: the facing is rounded", !parasite.UpdateGrapple() && anim.Animation.Value == 11);

		// The tenth picture ends it: true, and the animation is left alone.
		parasite.GrappleAnimDelay = 2;
		parasite.GrappleAnimFrame = 9;
		anim.Animation.Value = 999;
		anim.Animation.Timer.TimeLeft = 5;
		Check("UpdateGrapple: after the last picture", parasite.UpdateGrapple() && parasite.GrappleAnimFrame == 10
			&& parasite.GrappleAnimDelay == 0 && anim.Animation.Value == 999 && anim.Animation.Timer.TimeLeft == 5);

		// Without an animation the counting is the same.
		parasite.GrappleAnim = nullptr;
		parasite.GrappleAnimDelay = 2;
		parasite.GrappleAnimFrame = 3;
		Check("UpdateGrapple: without an animation", !parasite.UpdateGrapple() && parasite.GrappleAnimFrame == 4
			&& parasite.GrappleAnimDelay == 0);
		parasite.GrappleAnimDelay = 2;
		parasite.GrappleAnimFrame = 9;
		Check("UpdateGrapple: without an animation, the end", parasite.UpdateGrapple());
		parasite.Victim = nullptr;
		Unsorted::CurrentFrame = 700;
	}

	// 0x62A8E0
	{
		UnitTypeClass droneType;
		UnitTypeClass victimType;
		victimType.Parasiteable = true;
		FakeFoot drone(AbstractType::Unit);
		drone.TypePtr = &droneType;
		FakeFoot victim(AbstractType::Unit);
		victim.TypePtr = &victimType;
		victim.InLimbo = false;
		victim.IsAlive = true;
		victim.Health = 100;
		victim.Location = CoordStruct{20 * 256 + 128, 3 * 256 + 128, 0};
		static ParasiteClass parasite;
		parasite.Owner = &drone;

		Check("CanInfect: nothing", !parasite.CanInfect(nullptr));
		Check("CanInfect: a sound victim", parasite.CanInfect(&victim));
		victim.InLimbo = true;
		Check("CanInfect: in limbo", !parasite.CanInfect(&victim));
		victim.InLimbo = false;
		victim.IsAlive = false;
		Check("CanInfect: dead", !parasite.CanInfect(&victim));
		victim.IsAlive = true;
		victim.Health = 0;
		Check("CanInfect: no health", !parasite.CanInfect(&victim));
		victim.Health = 1;
		Check("CanInfect: one point of health", parasite.CanInfect(&victim));
		FakeFoot other(AbstractType::Unit);
		victim.ParasiteEatingMe = &other;
		Check("CanInfect: taken", !parasite.CanInfect(&victim));
		victim.ParasiteEatingMe = nullptr;
		victimType.Parasiteable = false;
		Check("CanInfect: a type that cannot be", !parasite.CanInfect(&victim));
		victimType.Parasiteable = true;
		victim.BunkerLinkedItem = &other;
		Check("CanInfect: in a bunker", !parasite.CanInfect(&victim));
		victim.BunkerLinkedItem = nullptr;

		// A naval parasite needs its victim on a water tile.
		CellClass & cell = storage[3 * 512 + 20];
		droneType.Naval = true;
		cell.IsoTileTypeIndex = 5;
		Check("CanInfect: naval, the victim on land", !parasite.CanInfect(&victim));
		cell.IsoTileTypeIndex = 100;
		Check("CanInfect: naval, the first water tile", parasite.CanInfect(&victim));
		cell.IsoTileTypeIndex = 113;
		Check("CanInfect: naval, the last water tile", parasite.CanInfect(&victim));
		cell.IsoTileTypeIndex = 114;
		Check("CanInfect: naval, past the water tiles", !parasite.CanInfect(&victim));
		droneType.Naval = false;
		Check("CanInfect: not naval, any tile", parasite.CanInfect(&victim));
		// Nobody's parasite does not ask about water.
		parasite.Owner = nullptr;
		Check("CanInfect: no owner", parasite.CanInfect(&victim));
		cell.IsoTileTypeIndex = 0;
	}

	// 0x62AB40
	{
		UnitTypeClass droneType;
		FakeFoot drone(AbstractType::Infantry);
		drone.TypePtr = &droneType;
		FakeFoot victim(AbstractType::Unit);
		victim.InLimbo = false;
		victim.IsOnMap = true;
		victim.Location = CoordStruct{20 * 256 + 128, 3 * 256 + 128, 0};
		CellClass & cell = storage[3 * 512 + 20];
		static ParasiteClass parasite;
		parasite.Owner = &drone;
		parasite.Victim = nullptr;

		Check("CanExistOnVictimCell: no victim", !parasite.CanExistOnVictimCell());
		parasite.Victim = &victim;
		Check("CanExistOnVictimCell: on clear ground", parasite.CanExistOnVictimCell());

		// In the air: two levels or more above the floor.
		victim.Height = 208;
		Check("CanExistOnVictimCell: a victim in the air", !parasite.CanExistOnVictimCell());
		victim.Height = 207;
		Check("CanExistOnVictimCell: just below", parasite.CanExistOnVictimCell());
		victim.Height = 0;

		// A building on the cell.
		FakeBuilding building;
		cell.FirstObject = &building;
		Check("CanExistOnVictimCell: a building on the cell", !parasite.CanExistOnVictimCell());
		cell.FirstObject = nullptr;

		// Terrain objects stop a unit's parasite only.
		FakeTerrain tree;
		cell.FirstObject = &tree;
		Check("CanExistOnVictimCell: a tree, the owner is infantry", parasite.CanExistOnVictimCell());
		drone.Kind = AbstractType::Unit;
		Check("CanExistOnVictimCell: a tree, the owner is a unit", !parasite.CanExistOnVictimCell());
		cell.FirstObject = nullptr;
		Check("CanExistOnVictimCell: no tree, the owner is a unit", parasite.CanExistOnVictimCell());

		// Water, beach and rock: only on a bridge.
		cell.Land = LandType::Water;
		Check("CanExistOnVictimCell: water", !parasite.CanExistOnVictimCell());
		cell.Land = LandType::Beach;
		Check("CanExistOnVictimCell: beach", !parasite.CanExistOnVictimCell());
		cell.Land = LandType::Rock;
		Check("CanExistOnVictimCell: rock", !parasite.CanExistOnVictimCell());
		cell.Land = LandType::Rough;
		Check("CanExistOnVictimCell: rough ground", parasite.CanExistOnVictimCell());
		cell.Land = LandType::Water;
		cell.Flags = 0x100;
		Check("CanExistOnVictimCell: water under a bridge", parasite.CanExistOnVictimCell());
		cell.Flags = 0xFFFFFEFF;
		Check("CanExistOnVictimCell: water, every flag but the bridge's", !parasite.CanExistOnVictimCell());
		cell.Flags = 0;
		// The bridge overlays 74..99 count as the flag; 205..230 pass too.
		cell.OverlayTypeIndex = 73;
		Check("CanExistOnVictimCell: overlay 73", !parasite.CanExistOnVictimCell());
		cell.OverlayTypeIndex = 74;
		Check("CanExistOnVictimCell: overlay 74", parasite.CanExistOnVictimCell());
		cell.OverlayTypeIndex = 99;
		Check("CanExistOnVictimCell: overlay 99", parasite.CanExistOnVictimCell());
		cell.OverlayTypeIndex = 100;
		Check("CanExistOnVictimCell: overlay 100", !parasite.CanExistOnVictimCell());
		cell.OverlayTypeIndex = 204;
		Check("CanExistOnVictimCell: overlay 204", !parasite.CanExistOnVictimCell());
		cell.OverlayTypeIndex = 205;
		Check("CanExistOnVictimCell: overlay 205", parasite.CanExistOnVictimCell());
		cell.OverlayTypeIndex = 230;
		Check("CanExistOnVictimCell: overlay 230", parasite.CanExistOnVictimCell());
		cell.OverlayTypeIndex = 231;
		Check("CanExistOnVictimCell: overlay 231", !parasite.CanExistOnVictimCell());
		cell.OverlayTypeIndex = -1;

		// A naval parasite is not asked about the ground or the trees.
		droneType.Naval = true;
		cell.FirstObject = &tree;
		Check("CanExistOnVictimCell: naval, on water with a tree", parasite.CanExistOnVictimCell());
		tree.NextObject = &building;
		Check("CanExistOnVictimCell: naval, a building behind the tree", !parasite.CanExistOnVictimCell());
		tree.NextObject = nullptr;
		cell.FirstObject = nullptr;
		droneType.Naval = false;

		// Nobody's parasite: the executable reads the missing owner's type
		// (a fault); with the fixes the ground is asked, the trees are not.
		if constexpr (Fixes::Enabled) {
			parasite.Owner = nullptr;
			Check("CanExistOnVictimCell: no owner, water", !parasite.CanExistOnVictimCell());
			cell.Land = LandType::Clear;
			cell.FirstObject = &tree;
			Check("CanExistOnVictimCell: no owner, a tree", parasite.CanExistOnVictimCell());
			cell.FirstObject = nullptr;
		}
		parasite.Victim = nullptr;
	}

	ParasiteClass::Array.Count = savedParasites;
	MapClass::Instance.Cells.Items = savedItems;
	MapClass::Instance.Cells.Capacity = savedCapacity;
	IsometricTileTypeClass::WaterSet = savedWater;
	Game::IsActive = savedActive;
	Unsorted::CurrentFrame = savedFrame;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
