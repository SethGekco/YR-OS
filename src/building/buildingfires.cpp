// BuildingClass: the fires of a damaged building (wave 17b, lower range).

#include "building/buildingclass.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/initialvalues.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"

// gamemd 0x43C0D0 BuildingClass::CreateDamageFireAnims() (?)
void BuildingClass::CreateDamageFireAnims()
{
	auto const & types = RulesClass::Instance->DamageFireTypes; // 0x8871E0; +0x2A0 (Items +0x2A4, Count +0x2B0)
	int const count = types.Count;
	if (count == 0) {
		return;
	}
	Randomizer & random = ScenarioClass::Instance->Random; // 0xA8B230; +0x218
	int pick = random.RandomRanged(0, count - 1); // 0x65C7E0
	for (int i = 0; i < 8; ++i) {
		Point2D const & offset = Type->DamageFireOffset[i]; // +0x520; +0x15D8
		// The CoordStruct at 0x89C848's first two words: (0, 0).
		if (offset.X == InitialValues::g_89c848 && offset.Y == InitialValues::g_89c84c) {
			return;
		}
		if (DamageFireAnims[i] != nullptr) { // +0x5C8
			return;
		}
		Point2D pixel;
		TacticalClass::Instance->ApplyMatrix_Pixel(&pixel, &offset); // 0x887324; 0x6D2070
		CoordStruct render;
		GetRenderCoords(&render); // slot 43
		CoordStruct const where{pixel.X + render.X, pixel.Y + render.Y, render.Z};
		// operator new (0x1C8 bytes) and the constructor (0x421EA0); a
		// failed allocation goes on to the next slot.
		AnimClass * const anim = new AnimClass(types.Items[pick], where, 0, 1, 0x600, 0, false);
		if (anim == nullptr) {
			continue;
		}
		DamageFireAnims[i] = anim;
		int const cells = Type->GetFoundationHeight(false) + Type->GetFoundationWidth(); // 0x45ECA0, 0x45EC90
		int const z = ((offset.Y - cells * 15) * 3 >> 1) - 10; // sar: rounded down
		anim->ZAdjust = z > 0 ? 0 : z; // +0x100
		if (anim->Type->End > 0) { // +0xC8; +0x2C0
			anim->Animation.Value = random.RandomRanged(0, anim->Type->End - 1); // +0xAC
		}
		if (++pick >= count) {
			pick = 0;
		}
	}
}

// gamemd 0x43C2A0 BuildingClass::RemoveDamageFireAnims() (?)
void BuildingClass::RemoveDamageFireAnims()
{
	for (AnimClass *& fire : DamageFireAnims) { // +0x5C8
		if (fire != nullptr) {
			fire->UnInit(); // slot 62
			fire = nullptr;
		}
	}
}
