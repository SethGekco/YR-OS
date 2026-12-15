// BuildingClass::Infiltrate: what a spy does to a building it walks into
// (wave 18, lower range).

#include "building/buildingclass.h"

#include "audio/voxclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "library/alpha8.h"
#include "library/delta4.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/gamma4.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "radar/radareventclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "super/superclass.h"
#include "ui/cctooltip.h"

namespace {

// VoxClass::Play (0x752700) with the name in ECX and -1, -1.
void Say(char const * name)
{
	VoxClass::Play(name, -1, -1);
}

} // namespace

// gamemd 0x4571E0 BuildingClass::Infiltrate(HouseClass *) (?)
void BuildingClass::Infiltrate(HouseClass * spyHouse)
{
	bool evented = false;
	if (Owner == spyHouse) { // +0x21C
		return;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma4 spying on allied buildings (Ares 0.4): no effect.
		if (Library::Gamma4::Infiltration_Refused(this, spyHouse)) {
			return;
		}
		// LIBRARY Gamma7 EnemyUIName= (Ares 0.B): the infiltrator sees the
		// real name.
		Library::Gamma7::Note_Infiltrated(this, spyHouse);
	}
	if (Owner->IsControlledByCurrentPlayer() || spyHouse->IsControlledByCurrentPlayer()) { // 0x50B6F0
		CellStruct cell;
		if (RadarEventClass::Create(9, *GetMapCoords(&cell))) { // slot 110; 0x65FA70, the kind in ECX
			evented = true;
		}
	}
	BuildingTypeClass * const type = Type; // +0x520
	RulesClass const * const rules = RulesClass::Instance; // 0x8871E0

	if constexpr (Library::Points) {
		// LIBRARY Delta4 SpyEffect.VictimSuperWeapon=,
		// .InfiltratorSuperWeapon= (Phobos 0.4).
		Library::Delta4::Spy_Supers(this, spyHouse);
		// LIBRARY Alpha8 IsStolenTech= (1.10): before every other effect,
		// told as a tech building's theft is.
		if (Library::Alpha8::Steal_Tech(type, spyHouse)) {
			spyHouse->RecheckTechTree = true;
			if (Owner->IsControlledByCurrentPlayer() && evented) {
				Say("EVA_TechnologyStolen");
			}
			if (spyHouse->IsControlledByCurrentPlayer() && evented) {
				Say("EVA_BuildingInfiltrated");
				Say("EVA_NewTechnologyAcquired");
			}
			Mark(MarkType::Change);
			return;
		}
		// LIBRARY Gamma2 SpyEffect.UndoReverseEngineer (Ares 0.2), with
		// gamemd's effects or the custom ones.
		Library::Gamma2::Undo_Reverse_Engineer(this, spyHouse, evented);
		// LIBRARY Gamma1 (Ares 0.1): SpyEffect.Custom=, the type's
		// effects in place of gamemd's one.
		if (Library::Gamma1::Spy_Effects(this, spyHouse, evented)) {
			Mark(MarkType::Change);
			return;
		}
	}
	if (type->Radar) { // +0x16A4
		Owner->ReshroudMap(); // 0x50BD10
		if (Owner->IsControlledByCurrentPlayer() && !Owner->SpySatActive && evented) { // +0x577A
			Say("EVA_RadarSabotaged");
		}
		if (spyHouse->IsControlledByCurrentPlayer() && !Owner->SpySatActive && evented) {
			Say("EVA_BuildingInfRadarSabotaged");
		}
	} else if (type->Power > 0) { // +0xEE0
		Owner->CreatePowerOutage(rules->SpyPowerBlackout); // +0xD64; 0x50BC90
		if (Owner->IsControlledByCurrentPlayer() && evented) {
			Say("EVA_PowerSabotaged");
		} else if (spyHouse->IsControlledByCurrentPlayer() && evented) {
			Say("EVA_BuildingInfiltrated");
			Say("EVA_EnemyBasePoweredDown");
		}
	} else {
		bool tech = false;
		for (int i = 0; i < rules->BuildTech.Count; ++i) { // +0x92C, +0x920
			if (rules->BuildTech.Items[i] == type) {
				tech = true;
				break;
			}
		}
		if (tech) {
			int const side = type->AIBasePlanningSide; // +0x6D0
			if (side == 0) {
				spyHouse->Side0TechInfiltrated = true; // +0x2BE
			} else if (side == 1) {
				spyHouse->Side1TechInfiltrated = true; // +0x2BD
			} else {
				spyHouse->Side2TechInfiltrated = true; // +0x2BC
			}
			spyHouse->RecheckTechTree = true; // +0x1FC
			if (Owner->IsControlledByCurrentPlayer() && evented) {
				Say("EVA_TechnologyStolen");
			}
			if (spyHouse->IsControlledByCurrentPlayer() && evented) {
				Say("EVA_BuildingInfiltrated");
				Say("EVA_NewTechnologyAcquired");
			}
		} else if (type->SuperWeapon != -1) { // +0x16F0
			Owner->Supers.Items[type->SuperWeapon]->Reset(); // +0x258; 0x6CE0B0
			// The owner hears it whether or not the event was made.
			if (Owner->IsControlledByCurrentPlayer() || (spyHouse->IsControlledByCurrentPlayer() && evented)) {
				Say("EVA_BuildingInfiltrated");
			}
		} else if (type->Storage > 0) { // +0x800
			// IHouse slot 6; fild, fmuls SpyMoneyStealPercent (+0xD68) at 53
			// bits, chopped; truncated (0x7C5F00).
			long const money = Owner->Available_Money();
			int const amount = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(static_cast<int>(money)),
				static_cast<double>(rules->SpyMoneyStealPercent)));
			Owner->TakeMoney(amount); // 0x4F9790
			spyHouse->GiveMoney(amount); // 0x4F9950
			if constexpr (Library::Points) {
				// LIBRARY Delta4 DisplayIncome= (Phobos 0.4): the credits stolen.
				Library::Delta4::Spy_Income(this, spyHouse, amount);
			}
			if (Owner->IsControlledByCurrentPlayer() && evented) {
				Say("EVA_CashStolen");
			}
			if (spyHouse->IsControlledByCurrentPlayer() && evented) {
				Say("EVA_BuildingInfCashStolen");
			}
		} else if (type->Factory == AbstractType::UnitType || type->Factory == AbstractType::InfantryType) { // +0xEB8
			if (type->Factory == AbstractType::UnitType) {
				spyHouse->WarFactoryInfiltrated = true; // +0x2C0
			} else {
				spyHouse->BarracksInfiltrated = true; // +0x2BF
			}
			spyHouse->RecheckTechTree = true;
			if (spyHouse->IsControlledByCurrentPlayer()) {
				CCToolTip::SidebarDirty = true; // 0x884B8E
			}
			if (Owner->IsControlledByCurrentPlayer() && evented) {
				Say("EVA_TechnologyStolen");
			}
			if (spyHouse->IsControlledByCurrentPlayer() && evented) {
				Say("EVA_BuildingInfiltrated");
				Say("EVA_NewTechnologyAcquired");
			}
		}
	}
	Mark(MarkType::Change); // slot 73
}
