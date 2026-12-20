// BuildingClass: the player's clicks with a building selected (slots 80,
// 81) and its deploy voice (slot 219). Wave 15a.

#include "building/buildingclass.h"

#include "bomb/bombclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "event/eventclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "library/delta2.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma10.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "session/sessionclass.h"
#include "runtime/fixes.h"
#include "target/targetclass.h"
#include "unittype/unittypeclass.h"

// Actions (the int YRpp calls Action) these two read.
namespace {

int const ActionMove = 1;
int const ActionSelf = 4;
int const ActionAttack = 5;
int const ActionHarvest = 6;
int const ActionDetonate = 0x37;

} // namespace

// gamemd 0x4436F0 BuildingClass::CellClickedAction(Action, CellStruct *, CellStruct *, bool)
// (Ghidra's FUN_004436F0; the name is the slot's in YRpp's ObjectClass.h)
bool BuildingClass::CellClickedAction(int action, CellStruct * cell, CellStruct *, bool)
{
	if (action == ActionAttack) {
		ClickedMission(Mission::Attack, MapClass::Instance.GetCellAt(*cell), nullptr, nullptr); // 0x5657A0; slot 222
		return true;
	}
	if (action != ActionHarvest && action != ActionMove) {
		return true;
	}
	bool held = false;
	// LIBRARY Delta4 [Basic] MCVRedeploys= (Phobos 0.4): in a campaign.
	if (!Type->ConstructionYard // +0x520, +0x16B9
		|| (Owner->IsControlledByHuman() // +0x21C; 0x50B730
			&& ((SessionClass::Instance.GameMode != 0 && Unsorted::MCVRedeploy) // 0xA8B238; 0xA8B320
				|| (Library::Points && Library::Delta4::Campaign_Redeploys()))
			&& MindControlledBy == nullptr)) { // +0x2C0
		if (Type->UndeploysInto != nullptr || IsUnitFactory()) { // +0x408; slot 161
			// LIBRARY Delta2 (Phobos 0.2): no rally point sound to undeploy.
			SetRallypoint(cell, Library::Points ? Library::Delta2::Rally_Sound(this) : true); // 0x443860
		}
	} else {
		held = true;
	}
	if (Type->UndeploysInto != nullptr && !held) {
		TargetClass const self(this); // 0x6E6AB0
		EventClass const event(GetOwningHouseIndex(), EventType::Sell, self.m_ID, self.m_RTTI); // slot 14; 0x4C65E0
		EventClass::OutList.Add(event); // inlined: 0xA802C8, 0xA802D0, 0xA802D4, 0xA83A54
	}
	return true;
}

// gamemd 0x443410 BuildingClass::ObjectClickedAction(Action, ObjectClass *, bool)
// (Ghidra's FUN_00443410; the name is the slot's in YRpp's ObjectClass.h)
bool BuildingClass::ObjectClickedAction(int action, ObjectClass * target, bool)
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 IsTrench= (Ares 0.1): the occupants move over (the
		// Enter mega mission; EventClass::Execute).
		if (action == 3 && Library::Gamma1::Trench_Neighbour(this, target)) {
			ClickedMission(Mission::Enter, target, nullptr, nullptr); // slot 222
			return true;
		}
	}
	if (action == ActionAttack) {
		if (target != nullptr) {
			ClickedMission(Mission::Attack, target, nullptr, nullptr); // slot 222
		}
		return true;
	}
	if (action == ActionSelf) {
		if (Type->Factory != AbstractType::None) { // +0xEB8
			TargetClass const self(this);
			EventClass const event(GetOwningHouseIndex(), EventType::Primary, self.m_ID, self.m_RTTI); // 0x4C65E0
			EventClass::OutList.Add(event); // inlined
			// LIBRARY Delta6 (Phobos 0.5's fix): a factory made primary is
			// given no Unload too. Modelled: the page names no cause; the
			// self click is the one place gamemd orders both.
			if (Library::Points && Library::Delta6::In_Series()) {
				return true;
			}
		}
		if (Type->GapGenerator) { // +0xCD1
			ClickedMission(Mission::Unload, target, nullptr, nullptr);
		}
		// LIBRARY Gamma10 (Ares 0.E): a tunnel entrance as an absorber.
		if (Library::Points ? (Type->UnitAbsorb || Type->InfantryAbsorb || Library::Gamma10::Is_Tunnel(this))
			: (Type->UnitAbsorb || Type->InfantryAbsorb)) { // +0x16AE, +0x16AF
			ClickedMission(Mission::Unload, target, nullptr, nullptr);
		}
		if (GetOccupantCount() > 0) { // slot 258
			ClickedMission(Mission::Unload, target, nullptr, nullptr);
		}
		return true;
	}
	if (action == ActionDetonate) {
		TargetClass const self(this);
		EventClass const event(AttachedBomb->OwnerHouse->ArrayIndex, EventType::Detonate, self.m_ID, self.m_RTTI); // +0x38, +0x28, +0x30
		EventClass::OutList.Add(event); // inlined
		return true;
	}
	if (action != ActionMove) {
		return true;
	}
	AbstractType const factory = Type->Factory;
	if (factory == AbstractType::InfantryType || factory == AbstractType::UnitType
		|| factory == AbstractType::AircraftType) {
		// The object is asked its position unchecked.
		if constexpr (Fixes::Enabled) {
			// FIX RallypointNullObject: the executable calls through a null
			// object (slot 18, a fault); this does nothing for one.
			if (target == nullptr) {
				return true;
			}
		}
		CoordStruct buffer;
		CoordStruct const * const coords = target->GetCoords(&buffer); // slot 18
		CellStruct cell{static_cast<short>(coords->X / 256), static_cast<short>(coords->Y / 256)}; // toward zero
		SetRallypoint(&cell, true); // 0x443860
		return true;
	}
	EventClass const event(GetOwningHouseIndex(), EventType::Archive, TargetClass(this), TargetClass(target)); // 0x4C6780
	EventClass::OutList.Add(event); // inlined
	return true;
}

// gamemd 0x459C20 BuildingClass::VoiceDeploy()
// (Ghidra's FUN_00459C20; the name is the slot's in YRpp's TechnoClass.h)
void BuildingClass::VoiceDeploy()
{
	if (ArchiveTarget != nullptr && ArchiveTarget->WhatAmI() == AbstractType::Cell) { // +0x218
		// The executable asks the kind once more for the cast.
		CellClass const * const cell = static_cast<CellClass const *>(ArchiveTarget);
		if (cell->Land == LandType::Tiberium && Type->ResourceDestination && Type->ResourceGatherer // +0xEC; +0x5ED, +0x5EC
			&& Type->VoiceHarvest != -1) { // +0x57C
			QueueVoice(Type->VoiceHarvest); // slot 213
			return;
		}
	}
	TechnoClass::VoiceDeploy(); // 0x708E00
}
