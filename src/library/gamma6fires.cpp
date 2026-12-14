#include "library/gamma6.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"

// Not game functions: library Gamma 6, Ares 0.8's napalm animations
// (new/scorchflamer: [Animation] Scorch=, Flamer=, restored from Tiberian
// Sun, with [AudioVisual] SmallFire= and LargeFire=; the counts and
// chances as ModEnc's Scorch and Flamer pages give Tiberian Sun's);
// gamma6.h.

namespace Library {
namespace Gamma6 {

namespace {

// No fire on water, beach, ice or rock (the page's Scorch= rule; Flamer=
// follows it, modelled).
bool Burnable(CoordStruct const & at)
{
	CellStruct const position{static_cast<short>(at.X / 256), static_cast<short>(at.Y / 256)};
	CellClass const * const cell = MapClass::Instance.GetCellAt(position);
	if (cell == nullptr) {
		return false;
	}
	LandType const land = cell->Land; // +0xEC
	return land != LandType::Water && land != LandType::Beach && land != LandType::Ice && land != LandType::Rock;
}

} // namespace

int Expiry_Fires(AnimTypeClass const * type, CoordStruct const & here, Randomizer & random, ExpiryFire * fires)
{
	if (!In_Series() || type == nullptr || fires == nullptr || (!type->Scorch && !type->Flamer)) {
		return 0;
	}
	RulesClass const * const rules = RulesClass::Instance;
	int count = 0;
	// Scorch=: a SmallFire on the same object (none set: no fire, where
	// Tiberian Sun crashed). With Flamer= only Flamer's fires.
	if (type->Scorch && !type->Flamer && rules->SmallFire != nullptr && Burnable(here)) { // +0x36B; +0xBDC
		fires[count++] = ExpiryFire{rules->SmallFire, here, true};
	}
	// Flamer=: a SmallFire close by; half the time another farther off;
	// half the time a LargeFire between. The reaches (a quarter, a whole
	// and half a cell, square) are modelled: the pages give none.
	if (type->Flamer) { // +0x36C
		auto const place = [&](AnimTypeClass * fire, int reach) {
			int const dx = random.RandomRanged(-reach, reach);
			int const dy = random.RandomRanged(-reach, reach);
			CoordStruct const at{here.X + dx, here.Y + dy, here.Z};
			if (fire != nullptr && Burnable(at)) {
				fires[count++] = ExpiryFire{fire, at, false};
			}
		};
		place(rules->SmallFire, 64); // +0xBDC
		if (random.RandomRanged(0, 1) == 0) {
			place(rules->SmallFire, 256);
		}
		if (random.RandomRanged(0, 1) == 0) {
			place(rules->LargeFire, 128); // +0xBE0
		}
	}
	return count;
}

void Expired(AnimClass * anim)
{
	if (!In_Series() || anim == nullptr || anim->Type == nullptr) {
		return;
	}
	CoordStruct here;
	anim->GetCoords(&here);
	ExpiryFire fires[3];
	int const count = Expiry_Fires(anim->Type, here, ScenarioClass::Instance->Random, fires);
	for (int i = 0; i < count; ++i) {
		AnimClass * const fire = new AnimClass(fires[i].Type, fires[i].Where, 0, 1, 0x600, 0, false);
		fire->Owner = anim->Owner; // +0x180
		if (fires[i].Attached && anim->OwnerObject != nullptr) { // +0xCC
			fire->SetOwnerObject(anim->OwnerObject);
		}
	}
}

} // namespace Gamma6
} // namespace Library
