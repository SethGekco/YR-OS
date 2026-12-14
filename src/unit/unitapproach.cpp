// UnitClass::ApproachTarget (wave 21a, foundation), read in the pseudocode
// and the disassembly of 0x7414E0.
#include "unit/unitclass.h"

#include "bullettype/bullettypeclass.h"
#include "house/houseclass.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

// gamemd 0x7414E0 UnitClass::ApproachTarget(bool)
AbstractClass * UnitClass::ApproachTarget(bool unknown)
{
	bool charge = false;
	// A computer's crusher runs a crushable techno over.
	if (!Owner->IsControlledByHuman() && Target != nullptr && Destination == nullptr) { // +0x21C; 0x50B730; +0x2B4; +0x5A4
		// The AsTechno thunk inline.
		TechnoClass * const victim = (Target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0 // +0x14
			? static_cast<TechnoClass *>(Target)
			: nullptr;
		if ((Type->Crusher || HasAbility(0x11)) // +0x6C4; +0xD28; 0x70D0D0 (ability 17)
			&& DistanceFrom3D(Target) < RulesClass::Instance->Crush // 0x5F6360; 0x8871E0; +0x1728
			&& victim != nullptr && victim->IsCrushable(this) // 0x5F6CD0
			&& (Type->AutoCrush || !Owner->IsControlledByHuman())) { // +0xD2D
			charge = true;
		}
	}
	if (!charge) {
		// A balloon whose weapon fires a Vertical projectile heads for the
		// target itself. The slot is read unchecked (SelectWeapon's index
		// always has one).
		if (Type->BalloonHover) { // +0xD6A
			WeaponTypeClass const * const weapon = GetWeapon(SelectWeapon(Target))->WeaponType; // slots 185, 254
			if (weapon != nullptr && weapon->Projectile != nullptr && weapon->Projectile->Vertical) { // +0xA0; +0x2C0
				if (!unknown) {
					SetDestination(Target, true); // slot 288
				}
				return Target;
			}
		}
		// An OmniCrusher drives over a crushable object, except a human's
		// vehicle that is to lose its target (the low byte of +0x50C).
		// LIBRARY Gamma7 OmniCrusher.Aggressive= (Ares 0.A).
		if (!(Library::Points ? Library::Gamma7::Omni_Aggressive(this) : Type->OmniCrusher) || Target == nullptr // +0xD29
			|| (Owner->IsHumanPlayer && static_cast<unsigned char>(ShouldLoseTargetNow) != 0) // +0x1EC; +0x50C
			|| (Target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Object)) == 0
			|| !static_cast<ObjectClass *>(Target)->IsCrushable(this)) {
			return FootClass::ApproachTarget(false); // 0x4D5690; `unknown` is not passed on
		}
	}
	if (!unknown) {
		SetDestination(Target, true);
	}
	return Target;
}
