// TechnoClass: the orders the player gives with a click (slot 222) and the
// voices that answer them (slots 219, 220). Wave 15a.

#include "techno/technoclass.h"

#include "library/beta4.h"
#include "library/alpha2.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "cell/cellclass.h"
#include "event/eventclass.h"
#include "game/typeselecting.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "planning/planningtokenclass.h"
#include "rules/rulesclass.h"
#include "runtime/randomizer.h"
#include "target/targetclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

namespace {

// One of a voice list at random (Randomizer::Global, 0x886B88); the
// executable divides the number unsigned.
int Random_Voice_Of(DynamicVectorClass<int> const & voices)
{
	unsigned const number = static_cast<unsigned>(Randomizer::Global.Random()); // 0x65C780
	return voices.Items[number % static_cast<unsigned>(voices.Count)];
}

} // namespace

// gamemd 0x708E00 TechnoClass::VoiceDeploy()
// (Ghidra's FUN_00708E00; the name is the slot's in YRpp's TechnoClass.h)
void TechnoClass::VoiceDeploy()
{
	if (!unknown_bool_4F8) { // +0x4F8
		// The executable also tests `this` against null here (always
		// set) and asks WhatAmI a second time for the cast.
		if (WhatAmI() == AbstractType::Infantry
			&& static_cast<InfantryClass const *>(this)->IsInDeploySequence()) { // 0x522510
			int const undeploy = GetTechnoType()->VoiceUndeploy; // slot 33; +0x594
			if (undeploy != -1) {
				QueueVoice(undeploy); // slot 213
			}
			unknown_bool_4F8 = false;
			return;
		}
		int const deploy = GetTechnoType()->VoiceDeploy; // +0x590
		if (deploy != -1) {
			QueueVoice(deploy);
		}
	}
	unknown_bool_4F8 = false;
}

// gamemd 0x7090A0 TechnoClass::VoiceAttack(ObjectClass *)
// (Ghidra's FUN_007090A0; the name is the slot's in YRpp's TechnoClass.h)
void TechnoClass::VoiceAttack(AbstractClass * target)
{
	int const weaponIndex = SelectWeapon(target); // slot 185
	WeaponStruct const * const weapon = GetWeapon(weaponIndex); // slot 254
	// The weapon slot is read unchecked.
	WeaponTypeClass const * weaponType = nullptr;
	if constexpr (Fixes::Enabled) {
		// FIX VoiceAttackNullWeapon: the executable reads the weapon slot's
		// type unchecked (through null for no slot); this counts it as no
		// weapon.
		weaponType = weapon != nullptr ? weapon->WeaponType : nullptr;
	} else {
		weaponType = weapon->WeaponType;
	}
	int voice;
	bool ifv = IsTypeNamed("FV"); // 0x5F3E50, the string at 0x84314C
	int repair = RulesClass::Instance->VoiceIFVRepair; // 0x8871E0, +0x230
	if constexpr (Library::Points) {
		// LIBRARY Alpha2 IsIFV, VoiceIFVRepair (1.05): an IsIFV type is the
		// IFV, with its own repair voice.
		ifv = ifv || Library::Alpha2::Is_IFV(GetType());
		repair = Library::Alpha2::IFV_Repair_Voice(GetType(), repair);
	}
	bool ifvRepair = false;
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 VoiceIFVRepair= (Ares 0.2): any IFV's own.
		ifvRepair = Library::Gamma2::Repair_Voice(this, weaponType, &voice);
	}
	if (ifvRepair) {
		// The voice is the library's.
	} else if (weaponType != nullptr && weaponType->Damage < 0 && ifv) { // +0xA4
		voice = repair;
	} else if (Library::Points && Library::Delta6::Weapon_Attack_Voice(this, weaponIndex, Veterancy.IsElite(), &voice)) {
		// LIBRARY Delta6 VoiceWeaponNAttack= (Phobos 0.5): the weapon's own.
	} else if (Veterancy.IsElite()) { // +0x150; 0x750010
		voice = weaponIndex == 0 ? GetTechnoType()->VoicePrimaryEliteWeaponAttack     // +0x584
		                         : GetTechnoType()->VoiceSecondaryEliteWeaponAttack;  // +0x58C
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 (Ares 0.2): without an elite voice for the
			// slot, the rookie's.
			voice = Library::Gamma2::Elite_Attack_Voice(voice, weaponIndex == 0
				? GetTechnoType()->VoicePrimaryWeaponAttack : GetTechnoType()->VoiceSecondaryWeaponAttack);
			// LIBRARY Beta4 (NPatch Extended's fix 40): the secondary's
			// rookie voice; no primary voices.
			voice = Library::Beta4::Attack_Voice(GetTechnoType(), weaponIndex, true, voice);
		}
	} else {
		voice = weaponIndex == 0 ? GetTechnoType()->VoicePrimaryWeaponAttack     // +0x580
		                         : GetTechnoType()->VoiceSecondaryWeaponAttack;  // +0x588
		if constexpr (Library::Points) {
			voice = Library::Beta4::Attack_Voice(GetTechnoType(), weaponIndex, false, voice);
		}
	}
	TechnoTypeClass const * const type = GetTechnoType();
	if (voice != -1) {
		QueueVoice(voice); // slot 213
	} else if (type->VoiceAttack.Count != 0) { // +0x494
		QueueVoice(Random_Voice_Of(GetTechnoType()->VoiceAttack)); // +0x488
	}
}

// gamemd 0x6FFE00 TechnoClass::ClickedEvent(EventType)
bool TechnoClass::ClickedEvent(EventType type)
{
	TargetClass const whom(this); // 0x6E6AB0
	EventClass const event(HouseClass::CurrentPlayer->ArrayIndex, type, whom.m_ID, whom.m_RTTI); // 0xA83D4C, +0x30; 0x4C65E0
	if (Planning::IsActive()) { // 0x637AA0
		Planning::WarnEventKind(&event); // 0x639FD0
		return false;
	}
	EventClass::OutList.Add(event); // QueueClass::Add inlined; its answer not looked at
	return true;
}

// gamemd 0x6FFBE0 TechnoClass::ClickedMission(Mission, ObjectClass *, CellClass *, CellClass *)
// (Ghidra's FUN_006FFBE0; the name is the slot's in YRpp's TechnoClass.h)
bool TechnoClass::ClickedMission(Mission mission, AbstractClass * target, AbstractClass * targetCell, AbstractClass * nearestCell)
{
	bool const attackMove = Game::AttackMoveRequested() && CanAttackOnTheMove(); // 0x731BF0; slot 304
	if ((mission == Mission::Move || mission == Mission::Attack) && attackMove) {
		mission = Mission::AttackMove; // 0x1D
	}

	if (Planning::IsActive()) { // 0x637AA0
		EventClass const event(HouseClass::CurrentPlayer->ArrayIndex, TargetClass(this), // 0xA83D4C, +0x30
			static_cast<unsigned char>(mission), TargetClass(target), TargetClass(targetCell),
			TargetClass(nearestCell)); // 0x4C6860; 0x6E6AB0
		Planning::QueuePlannedEvent(event); // 0x637DD0
		return false;
	}

	if (MoveFeedback) { // 0x822CF2
		switch (mission) {
		case Mission::Harvest:
			VoiceHarvest(); // slot 215
			break;
		case Mission::Attack:
			VoiceAttack(target); // slot 220
			break;
		case Mission::Move:
		case Mission::AttackMove:
			// LIBRARY Delta4 VoicePickup= (Phobos 0.4).
			if (!(Library::Points && Library::Delta4::Voice_Pickup(this, static_cast<int>(mission), targetCell))) {
				VoiceMove(); // slot 218
			}
			break;
		case Mission::Enter:
			VoiceEnter(); // slot 214
			break;
		case Mission::Capture:
			VoiceCapture(); // slot 217
			break;
		case Mission::Unload:
			VoiceDeploy(); // slot 219
			break;
		default:
			if (GetTechnoType()->VoiceSpecialAttack.Count > 0) { // slot 33; +0x4B0
				QueueVoice(Random_Voice_Of(GetTechnoType()->VoiceSpecialAttack)); // +0x4A4; slot 213
			}
			break;
		}
	}

	// `nearestCell` is not used outside planning mode.
	EventClass::QueueMegaMission(mission, TargetClass(target), TargetClass(this), TargetClass(targetCell)); // 0x646E90
	return true;
}
