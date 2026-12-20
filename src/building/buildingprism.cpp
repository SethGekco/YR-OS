// BuildingClass helpers of wave 16b (lower range): selling the upgrades,
// undeploying, the prism tower's delayed fire, overpowering, the power
// animations, the psychic detection range and the garrison's animations
// and owner.
// Each read in the disassembly of its address.
#include "building/buildingclass.h"

#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "bullet/bulletclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "library/beta4.h"
#include "library/delta4.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "radar/radareventclass.h"
#include "rules/rulesclass.h"
#include "runtime/math.h"
#include "session/sessionclass.h"
#include "side/sideclass.h"

namespace {

// fcomp of the health percentage against [AudioVisual] ConditionYellow
// with C0 | C3: damaged means "not above" (an unordered compare
// included).
bool Damaged(BuildingClass const * building)
{
	return !(building->GetHealthPercentage() > RulesClass::Instance->ConditionYellow); // 0x5F5C60; +0x1700
}

// A slot's animation, the damaged picture when `damaged`, as the
// original picks it (Anim or Damaged of BuildingAnim[slot]).
char const * SlotAnim(BuildingClass const * building, BuildingAnimSlot slot, bool damaged)
{
	BuildingTypeClass::BuildingAnimData const & data = building->Type->BuildingAnim[static_cast<int>(slot)]; // +0xF4C
	return damaged ? data.Damaged : data.Anim;
}

} // namespace

// gamemd 0x4575B0 BuildingClass::SellUpgradesAndSelf() (?)
void BuildingClass::SellUpgradesAndSelf()
{
	// UpgradeLevel (+0x702) is read as a signed byte.
	while (static_cast<signed char>(UpgradeLevel) > 0) {
		BuildingTypeClass * const upgrade = Upgrades[static_cast<signed char>(UpgradeLevel) - 1]; // +0x5EC
		Owner->GiveMoney(upgrade->GetRefund(Owner, true)); // slot 46; 0x4F9950
		RemoveLastUpgrade(); // 0x451690
		Owner->RecheckPower = true; // +0x5778
		Owner->RecheckRadar = true; // +0x5779
	}
	Sell(1); // slot 104
}

// gamemd 0x449BC0 BuildingClass::CanUndeploy() const (?)
bool BuildingClass::CanUndeploy() const
{
	if constexpr (Library::Points) {
		// LIBRARY Delta4 UndeploysInto.Sellable=, [Basic] MCVRedeploys=
		// (Phobos 0.4).
		int const answer = Library::Delta4::Undeploy_Answer(this);
		if (answer != -1) {
			return answer != 0;
		}
	}
	if (Type->UndeploysInto == nullptr) { // +0x408
		return false;
	}
	if (!Type->ConstructionYard) { // +0x16B9
		return true;
	}
	// GameMode is asked twice in the original.
	return SessionClass::Instance.GameMode != 0 && ArchiveTarget != nullptr // 0xA8B238; +0x218
		&& Owner->IsControlledByHuman() && SessionClass::Instance.Config.MCVRedeploy // 0x50B730; 0xA8B320
		&& MindControlledBy == nullptr; // +0x2C0
}

// gamemd 0x4504F0 BuildingClass::StartDelayedFire(int, CoordStruct const &) (?)
void BuildingClass::StartDelayedFire(int stage, CoordStruct const & coords)
{
	PrismStage = stage;                             // +0x704
	DelayBeforeFiring = Type->DelayedFireDelay;     // +0x714; +0x16EC
	PrismTargetCoords = coords;                     // +0x708
	DestroyNthAnim(BuildingAnimSlot::Active);       // 0x451E40
	bool const damaged = Damaged(this);
	char const * const name = SlotAnim(this, BuildingAnimSlot::Special, damaged); // +0x11F4 / +0x1204
	if (name[0] != '\0') {
		PlayAnim(name, BuildingAnimSlot::Special, damaged, false, 0); // 0x451890
	}
}

// gamemd 0x4503F0 BuildingClass::UpdateDelayedFire() (?)
void BuildingClass::UpdateDelayedFire()
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 Prism forwarding (Ares 0.2): a network's tower
		// starts its charge when its turn comes.
		if (Library::Gamma2::Prism_Update(this)) {
			return;
		}
	}
	if (PrismStage == 0) { // +0x704
		return;
	}
	if (--DelayBeforeFiring > 0) { // +0x714
		return;
	}
	DelayBeforeFiring = 0;
	if (PrismStage == 2) {
		FireLaser(PrismTargetCoords); // 0x44ABD0; +0x708
		PrismStage = 0;
		return;
	}
	if (PrismStage == 1 && Target != nullptr) { // +0x2B4
		int const weaponIndex = PrismTargetCoords.X; // the stage-1 shot keeps its weapon here
		if (GetFireError(Target, weaponIndex, true) == 0) { // slot 240
			BulletClass * const bullet = Fire(Target, weaponIndex); // slot 243
			if (bullet != nullptr && SupportingPrisms != 0) { // +0x664
				// LIBRARY Beta6 PrismSupportModifier= per building (NPSE 2.0).
				unsigned const scaled = static_cast<unsigned>(
					(Library::Points ? Library::Beta4::Prism_Modifier(this) : RulesClass::Instance->PrismSupportModifier)
						* SupportingPrisms + 100) << 8; // +0x49C
				bullet->DamageMultiplier = static_cast<int>(scaled / 100); // +0x150
				SupportingPrisms = 0;
			}
			if constexpr (Library::Points) {
				// LIBRARY Gamma2 Prism forwarding (Ares 0.2): the network's
				// support.
				Library::Gamma2::Prism_Fired(this, bullet);
			}
		}
	}
	if constexpr (Library::Points) {
		// No shot: the network is gone.
		Library::Gamma2::Prism_Fired(this, nullptr);
	}
	PrismStage = 0;
}

// gamemd 0x450590 BuildingClass::UpdateOverpowered() (?)
void BuildingClass::UpdateOverpowered()
{
	// From the last; an overpowerer aiming elsewhere leaves the list
	// (RemoveItem by index, in line).
	for (int i = Overpowerers.Count - 1; i >= 0; --i) { // +0x66C
		if (Overpowerers.Items[i]->Target != this && i < Overpowerers.Count) { // +0x2B4
			--Overpowerers.Count;
			for (int j = i; j < Overpowerers.Count; ++j) {
				Overpowerers.Items[j] = Overpowerers.Items[j + 1];
			}
		}
	}
	int const count = Overpowerers.Count;
	if (count >= 3) {
		IsOverpowered = true; // +0x661
		return;
	}
	// fcomp against 1.0 (0x7E1718) testing C3: equal, or unordered.
	double const power = Owner->GetPowerPercentage(); // 0x4FCE30
	bool const full = power == 1.0 || power != power;
	IsOverpowered = full && HasPower && count >= 1; // +0x660
}

// gamemd 0x454930 BuildingClass::ShowPowerOffAnims() (?)
void BuildingClass::ShowPowerOffAnims()
{
	bool const damaged = Damaged(this);
	char const * const name = SlotAnim(this, BuildingAnimSlot::LowPower, damaged); // +0x1458 / +0x1468
	if (name[0] != '\0') {
		PlayAnim(name, BuildingAnimSlot::LowPower, damaged, false, 0);
	}
	for (int slot = 0; slot < 21; ++slot) {
		if (Type->BuildingAnim[slot].PoweredSpecial) { // +0xF8F + slot * 0x44
			DestroyNthAnim(static_cast<BuildingAnimSlot>(slot));
		}
	}
}

// gamemd 0x454730 BuildingClass::ShowPowerOnAnims() (?)
void BuildingClass::ShowPowerOnAnims()
{
	DestroyNthAnim(BuildingAnimSlot::LowPower);
	for (int slot = 0; slot < 21; ++slot) {
		if (!Type->BuildingAnim[slot].PoweredSpecial) {
			continue;
		}
		// The health is asked again for each slot.
		bool const damaged = Damaged(this);
		char const * const name = SlotAnim(this, static_cast<BuildingAnimSlot>(slot), damaged);
		if (name[0] != '\0') {
			PlayAnim(name, static_cast<BuildingAnimSlot>(slot), damaged, false, 0);
		}
	}
}

// gamemd 0x4528A0 BuildingClass::IsInPsychicDetectionRange(AbstractClass const *) const (?)
bool BuildingClass::IsInPsychicDetectionRange(AbstractClass const * object) const
{
	CoordStruct here;
	GetCoords(&here); // slot 18
	CoordStruct there;
	object->GetCoords(&there);
	int const dx = here.X - there.X;
	int const dy = here.Y - there.Y;
	int const dz = here.Z - there.Z;
	// fild each difference; dx*dx + dz*dz, then + dy*dy, stored as a
	// double; Math::sqrt (0x4CAC40) and _ftol (0x7C5F00, truncation).
	double const sum = (static_cast<double>(dx) * dx + static_cast<double>(dz) * dz) + static_cast<double>(dy) * dy;
	int const distance = static_cast<int>(Math::sqrt(sum));
	return distance <= Type->PsychicDetectionRadius * 256; // +0x170C
}

// gamemd 0x458330 BuildingClass::UpdateGarrisonAnims() (?)
void BuildingClass::UpdateGarrisonAnims()
{
	// Idle (+0x5A4), then Active to ActiveFour (+0x568 .. +0x574); the
	// health and the occupants are asked again for each.
	static BuildingAnimSlot const slots[] = {BuildingAnimSlot::Idle, BuildingAnimSlot::Active,
		BuildingAnimSlot::ActiveTwo, BuildingAnimSlot::ActiveThree, BuildingAnimSlot::ActiveFour};
	for (BuildingAnimSlot const slot : slots) {
		if (Anims[static_cast<int>(slot)] == nullptr) { // +0x55C
			continue;
		}
		bool const damaged = Damaged(this);
		bool const garrisoned = GetOccupantCount() > 0; // slot 258
		BuildingTypeClass::BuildingAnimData const & data = Type->BuildingAnim[static_cast<int>(slot)]; // +0xF4C
		char const * const name = damaged ? data.Damaged : garrisoned ? data.Garrisoned : data.Anim;
		if (name[0] != '\0') {
			PlayAnim(name, slot, damaged, garrisoned, 0); // 0x451890
		}
	}
}

// gamemd 0x458200 BuildingClass::UpdateGarrisonOwner() (?)
void BuildingClass::UpdateGarrisonOwner()
{
	if (Type->TechLevel != -1) { // +0x634
		return;
	}
	if (IsRedHP()) { // 0x5F5CD0
		EjectOccupants(false, false); // 0x457DE0
	}
	// The first house of the Civilian side; the count is read before the
	// side is looked up (0x6A46D0, the string at 0x818164).
	int const count = HouseClass::ArrayCount; // 0xA80238
	int const side = SideClass::FindIndex("Civilian");
	HouseClass * civilian = nullptr;
	for (int i = 0; i < count; ++i) {
		if (HouseClass::ArrayItems[i]->Type->SideIndex == side) { // 0xA8022C; +0x34, +0xBC
			civilian = HouseClass::ArrayItems[i];
			break;
		}
	}
	if (GetOccupantCount() == 0 && Owner != civilian) { // slot 258; +0x21C
		if (Owner->IsControlledByCurrentPlayer()) { // 0x50B6F0
			VocClass::PlayGlobal(RulesClass::Instance->BuildingAbandonedSound, 0x2000, 1.0f, nullptr); // +0x1C0; 0x750920
			CellStruct cell;
			if (RadarEventClass::Create(15, *GetMapCoords(&cell))) { // slot 110; 0x65FA70
				VoxClass::Play("EVA_StructureAbandoned", -1, -1); // 0x81926C; 0x752700
			}
		}
		UpdateGarrisonAnims(); // 0x458330
		SetOwningHouse(civilian, false); // slot 245
	}
	if (GetOccupantCount() > 0 && Owner == civilian) {
		UpdateGarrisonAnims();
		SetOwningHouse(Occupants.Items[0]->Owner, false); // +0x688; +0x21C
	}
}
