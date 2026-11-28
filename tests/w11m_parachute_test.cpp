// A drop by parachute and an overlay type made from its name (wave 11b,
// middle range).
// VERIFIES 0x5F5940 (ObjectClass::SpawnParachuted)
// VERIFIES 0x5FE250 (OverlayTypeClass::OverlayTypeClass)
//
// Expected values by hand from the disassembly. The converted callees
// (IsWithinUsableArea, GetTargetCell, GetMovementZoneType, IsClearToMove,
// the AnimClass constructor and SetOwnerObject, Create_ID) are separately
// verified; the dropped object's Unlimbo is the test double's recorder.
#include "w10a_world.h"

#include "convert/colorscheme.h"
#include "house/houseclass.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "display/displayclass.h"
#include "object/pointerexpirednotification.h"
#include "overlaytype/overlaytypeclass.h"
#include "trigger/destroyedobjects.h"
#include "unittype/unittypeclass.h"

#include <cstring>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

bool At(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

// --- 0x5FE250 ---------------------------------------------------------------

void TestOverlayType()
{
	int const before = OverlayTypeClass::Array.Count;
	OverlayTypeClass * const first = new OverlayTypeClass("GASAND");
	OverlayTypeClass * const second = new OverlayTypeClass("TIB01");
	Check("overlay type: the id", std::strcmp(first->ID, "GASAND") == 0 && std::strcmp(second->ID, "TIB01") == 0);
	Check("overlay type: one damage level, strength 1, NoUseTileLandType, DrawFlat",
		first->DamageLevels == 1 && first->Strength == 1 && first->NoUseTileLandType && first->DrawFlat);
	Check("overlay type: everything else clear", first->Land == LandType::Clear && first->CellAnim == nullptr
		&& !first->Wall && !first->Tiberium && !first->Crate && !first->CrateTrigger && !first->IsVeinholeMonster
		&& !first->IsVeins && !first->ImageLoaded && !first->Explodes && !first->ChainReaction && !first->Overrides
		&& !first->IsRubble && !first->IsARock && first->RadarColor.R == 0 && first->RadarColor.G == 0
		&& first->RadarColor.B == 0);
	Check("overlay type: radar-invisible, not selectable, insignificant, no cell content",
		first->RadarInvisible && !first->Selectable && first->Insignificant && !first->AllowCellContent);
	Check("overlay type: the rest of the object type's defaults", first->Bombable && first->LegalTarget);
	Check("overlay type: unique ids", first->UniqueID != -1 && second->UniqueID != first->UniqueID);
	Check("overlay type: listed at their places", OverlayTypeClass::Array.Count == before + 2
		&& OverlayTypeClass::Array.Items[before] == first && OverlayTypeClass::Array.Items[before + 1] == second
		&& first->ArrayIndex == before && second->ArrayIndex == before + 1);
	// The types stay allocated (their destructor is not converted); the
	// list is shortened again.
	OverlayTypeClass::Array.Count = before;
}

// --- 0x5F5940 ---------------------------------------------------------------

// The animations made after construction are taken off the display and
// deleted at the end of the scope. Declared after the object dropped, so
// that the parachutes go while their owner still lives (a destroyed
// object does not tell them; their destructors call the owner).
struct Cleanup
{
	Cleanup() : Anims(AnimClass::Array.Count), Destroyed(DestroyedObjects.Count) {}
	~Cleanup()
	{
		while (AnimClass::Array.Count > Anims) {
			AnimClass * const anim = AnimClass::Array.Items[AnimClass::Array.Count - 1];
			--AnimClass::Array.Count;
			if (anim->LastLayer != Layer::None) {
				DisplayClass::Instance.Remove(anim);
			}
			delete anim;
		}
		DestroyedObjects.Count = Destroyed;
		Game::IsActive = false;
	}
	AnimClass * Made(int i) const
	{
		return AnimClass::Array.Count > Anims + i ? AnimClass::Array.Items[Anims + i] : nullptr;
	}
	int Count() const { return AnimClass::Array.Count - Anims; }
	int Anims;
	int Destroyed;
};

void Plain(AnimTypeClass & type)
{
	type.End = 10;
	type.LoopEnd = 8;
	type.Rate = 3;
}

void TestSpawnParachuted()
{
	world.Reset();
	static AnimTypeClass chute;
	static AnimTypeClass bombChute;
	Plain(chute);
	Plain(bombChute);
	world.Rules.Parachute = &chute;
	world.Rules.BombParachute = &bombChute;
	// One movement zone table: every cell is in zone 7.
	static unsigned short zones[4] = {7, 7, 7, 7};
	MapClass::Instance.MovementZones[2] = zones;
	static UnitTypeClass type;
	type.MovementZone = 2;
	type.SpeedType = 2; // clear ground can be walked on, water not
	CellClass & cell = world.At(6, 6);
	CoordStruct const where{6 * 256 + 100, 6 * 256 + 140, 600};

	// Outside the usable area: nothing at all.
	{
		FakeTechno unit(AbstractType::Unit);
		Cleanup cleanup;
		unit.TypePtr = &type;
		Check("outside: false", !unit.SpawnParachuted(CoordStruct{40, 40, 600}));
		Check("outside: not falling, not placed", !unit.IsFallingDown && unit.Unlimbos == 0 && cleanup.Count() == 0);
	}
	// A bridge head whose bridge is down (no flag 0x200): on the bridge,
	// falling, but not placed.
	{
		FakeTechno unit(AbstractType::Unit);
		Cleanup cleanup;
		unit.TypePtr = &type;
		cell.Flags = static_cast<unsigned>(CellFlag::BridgeHead);
		Check("bridge down: false", !unit.SpawnParachuted(where));
		Check("bridge down: falling and on the bridge, not placed", unit.IsFallingDown && unit.OnBridge
			&& unit.Unlimbos == 0 && cleanup.Count() == 0);
		cell.Flags = 0;
	}
	// A techno over water: falling, not placed.
	{
		FakeTechno unit(AbstractType::Unit);
		Cleanup cleanup;
		unit.TypePtr = &type;
		cell.Land = LandType::Water;
		Check("water: false for a techno that cannot stand there", !unit.SpawnParachuted(where));
		Check("water: falling, not placed", unit.IsFallingDown && !unit.OnBridge && unit.Unlimbos == 0
			&& cleanup.Count() == 0);
		// The same object as no techno (the flag cleared) skips the test.
		unit.AbstractFlags = static_cast<unsigned char>(unit.AbstractFlags & ~static_cast<unsigned char>(AbstractFlag::Techno));
		// An owner for the palette (GetRemapColour reads it unchecked;
		// see FIX RemapColourNoOwner).
		static HouseClass waterOwner;
		unit.Owner = &waterOwner;
		Game::IsActive = true;
		Check("water: an object that is no techno is dropped", unit.SpawnParachuted(where) && unit.Unlimbos == 1);
		cell.Land = LandType::Clear;
	}
	// A vehicle on clear ground: placed facing south, at `where`, under a
	// parachute 75 leptons higher that follows it.
	{
		FakeTechno unit(AbstractType::Unit);
		Cleanup cleanup;
		unit.TypePtr = &type;
		// An owner of colour 0 (the plain scheme main makes): the
		// palette, TechnoClass::GetRemapColour (0x705D70, wave 12b), reads
		// the owner's colour.
		static HouseClass owner;
		unit.Owner = &owner;
		cell.Intensity_Normal = 0x9000; // read signed: -28672
		Game::IsActive = true;
		Check("vehicle: true", unit.SpawnParachuted(where));
		Check("vehicle: unlimboed once at the place, facing south", unit.Unlimbos == 1
			&& At(unit.LastUnlimboCoords, where) && unit.LastUnlimboFacing == DirType::South);
		Check("vehicle: stands at the place", At(unit.Location, where) && unit.IsFallingDown);
		AnimClass * const anim = cleanup.Made(0);
		Check("vehicle: one parachute, kept", cleanup.Count() == 1 && anim != nullptr && anim->Type == &chute
			&& unit.Parachute == anim);
		Check("vehicle: it follows the vehicle 75 leptons up", anim != nullptr && anim->OwnerObject == &unit
			&& unit.HasParachute && At(anim->Location, CoordStruct{0, 0, 75}));
		Check("vehicle: drawn with the vehicle's palette and the cell's light", anim != nullptr
			&& anim->LightConvert == unit.GetRemapColour() && anim->TintColor == -28672);
		cell.Intensity_Normal = 0;
	}
	// A failed Unlimbo: false, no parachute.
	{
		FakeTechno unit(AbstractType::Unit);
		Cleanup cleanup;
		unit.TypePtr = &type;
		unit.UnlimboResult = false;
		Game::IsActive = true;
		Check("unlimbo fails: false, no parachute", !unit.SpawnParachuted(where) && cleanup.Count() == 0
			&& unit.Parachute == nullptr);
	}
	// A bomb: a BombParachute at the place, not kept, palette and light
	// left as the constructor made them.
	{
		FakeTechno bomb(AbstractType::Bullet);
		Cleanup cleanup;
		bomb.TypePtr = &type;
		Game::IsActive = true;
		Check("bomb: true", bomb.SpawnParachuted(where));
		AnimClass * const anim = cleanup.Made(0);
		Check("bomb: one bomb parachute, not kept", cleanup.Count() == 1 && anim != nullptr
			&& anim->Type == &bombChute && bomb.Parachute == nullptr);
		Check("bomb: it follows the bomb at its place", anim != nullptr && anim->OwnerObject == &bomb
			&& At(anim->Location, CoordStruct{0, 0, 0}));
		Check("bomb: palette and light untouched", anim != nullptr && anim->LightConvert == nullptr
			&& anim->TintColor == 1000);
	}
	MapClass::Instance.MovementZones[2] = nullptr;
	world.Rules.Parachute = nullptr;
	world.Rules.BombParachute = nullptr;
	world.Reset();
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	// ColorScheme::Array[0], a scheme without a light convert: what
	// TechnoClass::GetRemapColour (0x705D70, wave 12b) answers for an owner
	// of colour 0 is null, as before.
	new ColorScheme();
	TestOverlayType();
	TestSpawnParachuted();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
