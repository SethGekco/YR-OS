#include "building/buildingclass.h"

#include "airstrike/airstrikeclass.h"
#include "anim/animclass.h"
#include "audio/voxclass.h"
#include "bomb/bombclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "factory/factoryclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma10.h"
#include "library/gamma2.h"
#include "library/gamma4.h"
#include "library/gamma6.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "power/powerclass.h"
#include "radar/radareventclass.h"
#include "rules/rulesclass.h"
#include "runtime/math.h"
#include "session/sessionclass.h"
#include "target/targetclass.h"

namespace {

// A link handed over with the building, linked again at the end (the RTTI
// name of the executable's vector, VectorClass<Reestablish *>; 8 bytes:
// the techno and whether it was tethered).
struct Reestablish
{
	TechnoClass * Link;
	bool Tethered;
};

// DynamicVectorClass::Remove in line: the first entry equal to `building`
// (slot 4) leaves.
void RemoveFrom(DynamicVectorClass<BuildingClass *> & list, BuildingClass * building)
{
	int const index = list.FindItemIndex(building); // slot 4
	if (index != -1) {
		list.RemoveItem(index);
	}
}

// Whether the type is one of [General] BuildConst (the construction yards).
bool IsConYard(BuildingTypeClass const * type)
{
	DynamicVectorClass<BuildingTypeClass *> const & yards = RulesClass::Instance->BuildConst; // 0x8871E0; +0x8AC
	for (int i = 0; i < yards.Count; ++i) {
		if (yards.Items[i] == type) {
			return true;
		}
	}
	return false;
}

} // namespace

// gamemd 0x448260 BuildingClass::SetOwningHouse(HouseClass *, bool)
// (Ghidra's FUN_00448260; slot 245 of BuildingClass's vtable. From the
// disassembly where the pseudocode loses the stack.)
bool BuildingClass::SetOwningHouse(HouseClass * house, bool announce)
{
	if (house == Owner) { // +0x21C
		return false;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma6 ReturnStructures= (Ares 0.6): the MultiplayPassive
		// house it leaves first is noted.
		Library::Gamma6::Note_Owner(this, Owner);
		// LIBRARY Gamma6 FactoryOwners.HaveAllPlans= (Ares 0.6): the taker
		// gains its first owner's plans.
		Library::Gamma6::Take_Plans(this, house);
	}
	bool keepBomb = false;
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 (Ares 0.2): the bomb stays.
		keepBomb = Library::Gamma2::Keep_Bomb();
	}
	if (AttachedBomb != nullptr && !Type->CanBeOccupied && !keepBomb) { // +0x38; +0x520, +0x157B
		AttachedBomb->Disarm();
	}
	if (Type->CloakGenerator) { // +0x16C7
		house->HasCloakingRanges = 1; // +0x56F8
	}
	// A neutral house's building that produces cash pays its startup money
	// to the new owner and starts its timer over.
	// LIBRARY Gamma7 ProduceCashStartup= (Ares 0.9, 0.B).
	if (Library::Points ? Library::Gamma7::Cash_Captured(this, house)
		: Owner->Type->MultiplayPassive && Type->ProduceCashStartup != 0) { // +0x34, +0x1A6; +0x1558
		house->GiveMoney(Type->ProduceCashStartup);
		CashProductionTimer.StartTime = Unsorted::CurrentFrame; // +0x6D0; 0xA8ED84
		// (The executable stores an uninitialized stack word in the timer's
		// clock word; it is left alone here.)
		CashProductionTimer.TimeLeft = Type->ProduceCashDelay; // +0x1560
	}
	// The new owner no longer sees what is produced here because of a spy:
	// a radar building recounts which houses the old owner's radar
	// buildings show their radar to.
	unsigned const newBit = 1u << (house->Type->ArrayIndex & 0x1F); // +0xB8
	if ((DisplayProductionTo & newBit) != 0) { // +0x210
		DisplayProductionTo -= newBit;
		if (Type->Radar) { // +0x16A4
			Owner->RadarVisibleTo = 0; // +0x54E4
			int const count = Owner->Buildings.Count; // +0x78, read once
			for (int i = 0; i < count; ++i) {
				BuildingClass * const building = Owner->Buildings.Items[i]; // +0x6C
				if (building != nullptr && !building->InLimbo && building->Type->Radar) { // +0x81
					Owner->RadarVisibleTo |= building->DisplayProductionTo;
				}
			}
			if constexpr (Library::Points) {
				// LIBRARY Gamma4 SpyEffect.KeepRadar= (Ares 0.4).
				Owner->RadarVisibleTo |= Library::Gamma4::Kept_Radar(Owner);
			}
			MapClass::Instance.RedrawSidebar(2);
		}
	}
	IsPrimaryFactory = false; // +0x3D3
	if (Type->LaserFencePost) { // +0x16BE
		RemoveLaserFences(0);
	}

	// The speech, when the player at this computer loses or takes it.
	if (Owner->IsControlledByCurrentPlayer() || house->IsControlledByCurrentPlayer()) {
		if (!house->Type->MultiplayPassive && announce) {
			if (!Type->NeedsEngineer) { // +0x1552
				// (The cell is written over the `announce` argument's slot.)
				CellStruct cell;
				// LIBRARY Delta4 (Phobos 0.4): not for a building counted
				// as a vehicle.
				if (RadarEventClass::Create(10, *GetMapCoords(&cell)) // slot 110
					&& !(Library::Points && Library::Delta4::Quiet_Capture(Type))) {
					VoxClass::Play("EVA_BuildingCaptured"); // 0x818FAC
				}
			} else if (Owner != house) {
				if (Owner->IsControlledByCurrentPlayer()) {
					// LIBRARY Gamma7 LostEvaEvent= (Ares 0.9).
					VoxClass::Play(Library::Points ? Library::Gamma7::Lost_Eva(Type, "EVA_TechBuildingLost")
						: "EVA_TechBuildingLost"); // 0x818FC4
				}
				// The new owner is asked twice.
				if (house->IsControlledByCurrentPlayer() && house->IsControlledByCurrentPlayer()
					&& Type->CaptureEvaEvent != -1) { // +0x1554
					VoxClass::PlayIndex(Type->CaptureEvaEvent);
				}
				if constexpr (Library::Points) {
					// LIBRARY Gamma7 Message.Capture=, Message.Lost= (Ares 0.9).
					Library::Gamma7::Tech_Messages(Type, Owner, house);
				}
			}
		}
		PowerClass::Instance.PowerNeedRedraw = true; // 0x880CF4, the map object's +0x150C
		MapClass::Instance.RedrawSidebar(0);
	}
	NeedsRedraw = true; // +0x80
	HasEngineer = true; // +0x6CC
	if (Type->NeedsEngineer) {
		EnableStuff(); // 0x452410 in line
	}
	if (SessionClass::Instance.GameMode == 4 && !GetTechnoType()->DontScore) { // 0xA8B238; slot 33, +0xC9F
		house->CapturedBuildings.IncrementUnitCount(Type->ArrayIndex); // +0x4368; +0xDF8
	}

	// The radio links. A foot that wants to move (QueryMoving answered
	// AnswerPositive) and stands at the dock (within 64 leptons of it, or
	// any distance for a weapons factory) changes hands with the building
	// and is linked again at the end; any other link is told to leave and
	// unlinked. Quirk kept: for a link that is no foot the two calls are
	// made with no target, so they reach the first link instead.
	DynamicVectorClass<Reestablish *> keep; // 0x45AE50, vtable 0x7E4488
	for (int i = 0; i < RadioLinks.Capacity; ++i) { // +0xE8
		TechnoClass * link = GetNthLink(i);
		if (link == nullptr) {
			continue;
		}
		bool handOver = false;
		if ((link->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) == 0) { // +0x14
			link = nullptr;
		} else if (SendCommand(RadioCommand::QueryMoving, link) == RadioCommand::AnswerPositive) { // slot 158
			handOver = true;
			if (!Type->WeaponsFactory) { // +0x16BD
				CoordStruct dock;
				CoordStruct there;
				CoordStruct const & from = *GetDockCoords(&dock, link); // slot 42
				CoordStruct const & to = *link->GetCoords(&there);      // slot 18
				Vector3D<int> const difference(to.X - from.X, to.Y - from.Y, to.Z - from.Z); // 0x41C230
				if (Math::Length(difference) >= 64) { // 0x41C380
					handOver = false;
				}
			}
		}
		// LIBRARY Delta6 BuildingRadioLink.SyncOwner=no (Phobos 0.5): the
		// link keeps its owner and is told to leave.
		if (handOver && Library::Points && !Library::Delta6::Syncs_Links(this)) {
			handOver = false;
		}
		if (handOver) {
			bool const tethered = link->IsTether; // +0x418
			link->SetOwningHouse(house, true); // slot 245
			keep.AddItem(new Reestablish{link, tethered});
		} else {
			SendCommand(RadioCommand::NotifyLeave, link);
			SendCommand(RadioCommand::NotifyUnlink, link);
		}
	}

	if (Factory != nullptr) { // +0x524
		Factory->AbandonProduction();
		if (Factory != nullptr) {
			delete Factory; // slot 8 with 1
		}
		Factory = nullptr;
	}
	Owner->RemoveFactoryCount(this);
	HouseClass * const old = Owner;
	{
		// Made and not used.
		TargetClass const unused(this); // 0x6E6AB0
		(void)unused;
	}
	HasBeenCaptured = true; // +0x6E3

	// The old owner's lists of buildings by trait, as Limbo leaves them.
	if (IsConYard(Type)) {
		RemoveFrom(old->ConYards, this); // +0x50
	}
	if (Type->UnitRepair) { // +0x16A9
		RemoveFrom(old->UnitRepairStations, this); // +0x80
	}
	if (Type->Grinding) { // +0x16AD
		RemoveFrom(old->Grinders, this); // +0x98
	}
	if (Type->UnitAbsorb || Type->InfantryAbsorb) { // +0x16AE, +0x16AF
		RemoveFrom(old->Absorbers, this); // +0xB0
	}
	if (Type->Bunker) { // +0x16AB
		RemoveFrom(old->Bunkers, this); // +0xC8
	}
	if (Type->CanBeOccupied && Type->TechLevel > -1) { // +0x157B; +0x634
		RemoveFrom(old->Occupiables, this); // +0xE0
	}
	if (Type->Cloning) { // +0x16AC
		RemoveFrom(old->CloningVats, this); // +0xF8
	}
	if (Type->SecretLab) { // +0x16B0
		RemoveFrom(old->SecretLabs, this); // +0x110
	}
	if (Type->PsychicDetectionRadius > 0) { // +0x170C
		RemoveFrom(old->PsychicDetectionBuildings, this); // +0x128
	}
	if (Type->FactoryPlant) { // +0x16CD
		RemoveFrom(old->FactoryPlants, this); // +0x140
		old->CalculateCostMultipliers();
	}
	RemoveFrom(old->Buildings, this); // +0x68
	// LIBRARY Delta4 (Phobos 0.4): not during the buildup, here and below.
	if (Type->OrePurifier && !(Library::Points && Library::Delta4::Mid_Buildup(this))) { // +0x16CC
		--old->NumOrePurifiers; // +0x538C
	}
	// The healing a hospital or repair bay gives, only once placed and
	// never below 0.
	if (Type->InfantryGainSelfHeal != 0 && ActuallyPlacedOnMap) { // +0x1564; +0x6E4
		Owner->InfantrySelfHeal -= Type->InfantryGainSelfHeal; // +0x164
		if (Owner->InfantrySelfHeal < 0) {
			Owner->InfantrySelfHeal = 0;
		}
	}
	if (Type->UnitsGainSelfHeal != 0 && ActuallyPlacedOnMap) { // +0x1568
		Owner->UnitsSelfHeal -= Type->UnitsGainSelfHeal; // +0x168
		if (Owner->UnitsSelfHeal < 0) {
			Owner->UnitsSelfHeal = 0;
		}
	}
	if (Type->Helipad && !(Library::Points && Library::Delta4::Mid_Buildup(this))) { // +0x16CB
		old->AirportDocks -= Type->NumberOfDocks; // +0x2D4; +0x1780
	}

	// The cloak and the gap are taken back before the owner changes.
	if (Type->CloakGenerator) {
		HasCloakingData = -1; // +0x6EB
		if (CloakRadius == 0) { // +0x6EC
			CloakRadius = Type->CloakRadiusInCells; // +0x1707
		}
		NeedsRedraw = true;
		// Quirk kept: the radius just noted is overwritten with 1.
		CloakRadius = 1;
		UpdateCloak(true); // slot 260
	}
	if (Type->GapGenerator) { // +0xCD1
		DestroyGap(); // slot 262
	}
	vt_entry_48C(false, false, false, nullptr); // slot 291
	TechnoClass::SetOwningHouse(house, true); // 0x7014A0: always announced
	if (Type->CloakGenerator && IsPowerOnline() && Type->CloakGenerator) { // slot 212; the type asked twice
		HasCloakingData = 1;
		if (CloakRadius == Type->CloakRadiusInCells) {
			CloakRadius = 0;
		}
		NeedsRedraw = true;
	}
	if (Type->GapGenerator && IsPowerOnline()) {
		CreateGap(); // slot 261
	}
	MakePrimaryFactory(false);
	// Quirk kept: the old owner's ToCapture is left pointing at the
	// building (only the new owner's is cleared).
	old->ToCapture = this; // +0x54E0
	old->RecalcCenter();
	Owner->RecalcCenter();
	if (Owner->ToCapture == this) {
		Owner->ToCapture = nullptr;
	}
	if (old->IsControlledByCurrentPlayer() && Type->ConstructionYard) { // +0x16B9
		// The player loses a construction yard: the building being placed
		// is dropped.
		DisplayClass::Instance.CurrentBuilding = nullptr; // 0x88098C
		DisplayClass::Instance.CurrentBuildingType = nullptr; // 0x880990
		DisplayClass::Instance.CurrentBuildingOwnerArrayIndex = -1; // 0x880994
		DisplayClass::Instance.SetActiveFoundation(nullptr); // 0x4A8BF0
	}
	Owner->AddFactoryCount(this);
	IsBeingRepaired = false; // +0x6E8
	if constexpr (Library::Points) {
		// LIBRARY Delta4 (Phobos 0.4): the buildup places it.
		if (!Library::Delta4::Mid_Buildup(this)) {
			Place(true); // slot 311
		}
	} else {
		Place(true); // slot 311
	}
	if (Type->LaserFencePost && Unsorted::ScenarioInit == 0) { // 0xA8E7AC
		bool skip = false;
		if (IsAlive && !InLimbo) { // +0x90, +0x81
			BuildLaserFence(0);
			BuildLaserFence(2);
			BuildLaserFence(4);
			BuildLaserFence(6);
			CreateEndPost(true);
			skip = Unsorted::ScenarioInit != 0;
		}
		if (!skip && Type->LaserFencePost) {
			LaserFenceFrame = 0; // +0x618
		}
	}
	if (Owner->IsControlledByCurrentPlayer()) {
		UpdateSight(false, false, false, nullptr, 0); // slot 290
		MapClass::Instance.RedrawSidebar(1);
	}
	// The new owner's bit, cleared again (it was taken out above already
	// when it was set).
	if ((DisplayProductionTo & newBit) != 0) {
		DisplayProductionTo &= ~newBit;
	}
	// The light and palette for the animations, as Mark(Change) works them
	// out.
	LightConvertClass * const palette = GetRemapColour(); // slot 121
	int light = GetFlashingIntensity(static_cast<short>(GetCell()->Intensity_Normal)); // slots 111, 281; +0x10A
	if (IsIronCurtained() // slot 88
		|| (Airstrike != nullptr
			&& Airstrike->Target == (WhatAmI() == AbstractType::Building ? static_cast<ObjectClass *>(this) : nullptr))) { // +0x294; +0x50
		light = GetEffectTintIntensity(light);
	}
	LightDrawn = static_cast<short>(light); // +0x700
	SetAnimsLight(palette, light & 0xFFFF);
	SetAnimsTranslucency(Translucency); // +0x6ED, sign-extended

	// The new owner's lists.
	if (IsConYard(Type)) {
		house->ConYards.AddItem(this);
	}
	if (Type->UnitRepair) {
		house->UnitRepairStations.AddItem(this);
	}
	if (Type->Grinding) {
		house->Grinders.AddItem(this);
	}
	if (Type->UnitAbsorb || Type->InfantryAbsorb) {
		house->Absorbers.AddItem(this);
	}
	if (Type->Bunker) {
		house->Bunkers.AddItem(this);
	}
	if (Type->CanBeOccupied && Type->TechLevel > -1) {
		house->Occupiables.AddItem(this);
	}
	if (Type->Cloning) {
		house->CloningVats.AddItem(this);
	}
	if (Type->SecretLab) {
		house->SecretLabs.AddItem(this);
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 (Ares 0.1): SecretLab.GenerateOnCapture=.
			Library::Gamma1::Captured_Secret_Lab(this);
		}
	}
	if (Type->PsychicDetectionRadius > 0) {
		house->PsychicDetectionBuildings.AddItem(this);
	}
	if (Type->FactoryPlant) {
		house->FactoryPlants.AddItem(this);
		house->CalculateCostMultipliers();
	}
	house->Buildings.AddItem(this);
	if (Type->OrePurifier && !(Library::Points && Library::Delta4::Mid_Buildup(this))) {
		++Owner->NumOrePurifiers;
	}
	// Quirk kept: the healing is added whether or not the building was
	// placed (it is taken away above only when it was).
	if (Type->InfantryGainSelfHeal != 0 && !(Library::Points && Library::Delta4::Mid_Buildup(this))) {
		Owner->InfantrySelfHeal += Type->InfantryGainSelfHeal;
	}
	if (Type->UnitsGainSelfHeal != 0 && !(Library::Points && Library::Delta4::Mid_Buildup(this))) {
		Owner->UnitsSelfHeal += Type->UnitsGainSelfHeal;
	}
	if (Type->Helipad && !(Library::Points && Library::Delta4::Mid_Buildup(this))) {
		Owner->AirportDocks += Type->NumberOfDocks;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma10 (Ares 0.E): a construction yard taken while its
		// owner builds gives that production up.
		Library::Gamma10::Conyard_Captured(this, old);
	}
	if (Type->Factory != AbstractType::None) { // +0xEB8
		old->Update_FactoriesQueues(Type->Factory, Type->Naval, 0); // +0xCCE
		house->Update_FactoriesQueues(Type->Factory, Type->Naval, 0);
	}

	// The links handed over are linked again (tethered again when they
	// were).
	for (int i = 0; i < keep.Count; ++i) {
		Reestablish const * const entry = keep.Items[i];
		SendCommand(RadioCommand::RequestLink, entry->Link);
		if (entry->Tethered) {
			IsTether = true; // +0x418
			entry->Link->IsTether = true;
		}
	}
	// (The executable never frees the 8-byte entries; they go here.)
	for (int i = 0; i < keep.Count; ++i) {
		delete keep.Items[i];
	}

	// A computer player that took the building from another player in a
	// multiplayer game sells back its upgrades, then sells it. Unchecked
	// as in the original: the first owner (+0x14C) and each upgrade on
	// record.
	if (SessionClass::Instance.GameMode != 0 && !house->IsControlledByHuman() && InitialOwner != house // +0x14C
		&& !InitialOwner->Type->MultiplayPassive) {
		while (static_cast<signed char>(UpgradeLevel) > 0) { // +0x702
			BuildingTypeClass * const upgrade = Upgrades[static_cast<signed char>(UpgradeLevel) - 1]; // +0x5EC
			Owner->GiveMoney(upgrade->GetRefund(Owner, true)); // type slot 46
			RemoveLastUpgrade();
			Owner->RecheckPower = true; // +0x5778
			Owner->RecheckRadar = true; // +0x5779
		}
		Sell(1); // slot 104
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 (Phobos 0.4): the powered animations as the new
		// owner's power has them.
		Library::Delta4::Captured_Power(this);
	}
	old->RecheckTechTree = true; // +0x1FC
	house->RecheckTechTree = true;
	return true;
}
