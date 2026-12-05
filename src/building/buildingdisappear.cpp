// BuildingClass slot 55: a building leaving the map. Converted from the
// disassembly.
#include "building/buildingclass.h"

#include "buildingtype/buildingtypeclass.h"
#include "factory/factoryclass.h"
#include "house/houseclass.h"
#include "types/technotypeclass.h"

// gamemd 0x44EBF0 BuildingClass::Disappear(bool)
void BuildingClass::Disappear(bool permanently)
{
	if (!permanently) {
		// Every linked techno that is not an ally of the owner is told the
		// link is gone (the whole of RadioLinks' capacity is walked).
		for (int i = 0; i < RadioLinks.Capacity; ++i) { // +0xE8
			TechnoClass * const link = GetNthLink(i); // 0x65AD30
			if (link != nullptr && !Owner->IsAlliedWith(link)) { // +0x21C; 0x4F9A90
				SendCommand(RadioCommand::NotifyUnlink, link); // slot 158
			}
		}
		ObjectClass::Disappear(permanently); // 0x5F5280
		return;
	}

	// What the building was producing is given up and its factory deleted.
	if (Factory != nullptr) { // +0x524
		Factory->AbandonProduction(); // 0x4C9FF0
		if (Factory != nullptr) {
			delete Factory; // slot 8 with 1
		}
		Factory = nullptr;
	}

	if (Owner != nullptr) {
		// A primary factory of the owner whose object no other building of
		// the owner could produce gives that production up. While the
		// factories are asked, this building counts as off the map (InLimbo
		// set, then put back).
		auto const abandon = [this](FactoryClass * factory) {
			TechnoClass * const object = factory->GetObject(); // 0x4CA160
			bool const wasInLimbo = InLimbo; // +0x81
			InLimbo = true;
			if (object != nullptr
				&& object->GetTechnoType()->FindFactory(true, false, false, Owner) == nullptr) { // slot 33; type slot 37
				Owner->AbandonProduction(Type->Factory, object->GetTechnoType()->GetArrayIndex(), false,
					false); // 0x4FAA10; +0xEB8; type slot 16
			}
			InLimbo = wasInLimbo;
		};
		if (Type->Factory == AbstractType::BuildingType) { // +0x520; +0xEB8
			// A construction yard: the five building factories, each read
			// when its turn comes.
			if (Owner->Primary_ForBuildings != nullptr) { // +0x53BC
				abandon(Owner->Primary_ForBuildings);
			}
			if (Owner->Primary_Unused1 != nullptr) { // +0x53C0
				abandon(Owner->Primary_Unused1);
			}
			if (Owner->Primary_Unused2 != nullptr) { // +0x53C4
				abandon(Owner->Primary_Unused2);
			}
			if (Owner->Primary_Unused3 != nullptr) { // +0x53C8
				abandon(Owner->Primary_Unused3);
			}
			if (Owner->Primary_ForDefenses != nullptr) { // +0x53CC
				abandon(Owner->Primary_ForDefenses);
			}
		} else {
			FactoryClass * const factory = Owner->GetPrimaryFactory(Type->Factory, Type->Naval, 0); // 0x500510; +0xCCE
			if (factory != nullptr) {
				abandon(factory);
			}
		}
	}
	SendToEachLink(RadioCommand::NotifyUnlink); // slot 160
	ObjectClass::Disappear(permanently);
}

// gamemd 0x44EB60 BuildingClass::AbandonFactoryProduction(FactoryClass *) (?)
void BuildingClass::AbandonFactoryProduction(FactoryClass * factory)
{
	if (factory == nullptr) {
		return;
	}
	TechnoClass * const object = factory->GetObject(); // 0x4CA160
	bool const wasInLimbo = InLimbo; // +0x81
	InLimbo = true;
	if (object != nullptr
		&& object->GetTechnoType()->FindFactory(true, false, false, Owner) == nullptr) { // slot 33; type slot 37; +0x21C
		Owner->AbandonProduction(Type->Factory, object->GetTechnoType()->GetArrayIndex(), false,
			false); // 0x4FAA10; +0x520, +0xEB8; type slot 16
	}
	InLimbo = wasInLimbo;
}
