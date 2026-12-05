// The INI constructors, look-ups and destructors of the infantry, building
// and aircraft types (wave 15a, rules agent). Expected values by hand from
// the pseudocode (re/decomp/functions/0x5236a0.c, 0x45dd90.c, ...).
// VERIFIES 0x5236A0
// VERIFIES 0x524CB0
// VERIFIES 0x524D70
// VERIFIES 0x5239D0
// VERIFIES 0x45DD90
// VERIFIES 0x4653C0
// VERIFIES 0x45E580
// VERIFIES 0x465DC0
// VERIFIES 0x41CFE0
// VERIFIES 0x41CA20
#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "w12a_typerules.h"

#include <cstdio>
#include <cstring>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void TestInfantry()
{
	int const before = InfantryTypeClass::Array.Count;
	InfantryTypeClass * const type = new InfantryTypeClass("W15RE1");
	Check("infantry: in Array at its index", InfantryTypeClass::Array.Count == before + 1
		&& InfantryTypeClass::Array.Items[before] == type && type->ArrayIndex == before);
	Check("infantry: ID", std::strcmp(type->ID, "W15RE1") == 0);
	Check("infantry: pips", type->Pip == 1 && type->OccupyPip == 7);
	Check("infantry: sounds -1", type->EnterWaterSound == -1 && type->LeaveWaterSound == -1);
	Check("infantry: set flags", type->Crawls && type->DeployedCrushable && type->HarvestRate == 1);
	Check("infantry: cleared flags", !type->Cyborg && !type->NotHuman && !type->Ivan && !type->Occupier
		&& !type->Fearless && !type->Doggie && !type->Deployer && !type->UseOwnName && !type->JumpJetTurn
		&& type->DirectionDistance == 0 && type->FireUp == 0 && type->SecondaryProne == 0);
	Check("infantry: techno fields", type->RotCount == 8 && !type->RadarVisible && type->Crushable
		&& !type->Repairable && !type->Crewed && type->Parasiteable && type->Organic && !type->ImmuneToPsionics
		&& !type->ImmuneToPoison && !type->ConsideredAircraft && !type->Bunkerable);
	Check("infantry: occupy weapons clear", type->OccupyWeapon.WeaponType == nullptr
		&& type->EliteOccupyWeapon.BarrelLength == 0 && !type->EliteOccupyWeapon.TurretLocked);
	bool sequences = type->Sequence != nullptr;
	for (int i = 0; sequences && i < 42; ++i) {
		SubSequenceStruct const & sequence = type->Sequence->Sequences[i];
		sequences = sequence.StartFrame == 0 && sequence.CountFrames == 0 && sequence.FacingMultiplier == 0
			&& sequence.Facing == -1 && sequence.SoundCount == 0;
	}
	Check("infantry: 42 empty sequences, facing -1", sequences);
	Check("infantry: empty lists growing by 10", type->DeadBodies.Count == 0
		&& type->DeadBodies.CapacityIncrement == 10 && type->VoiceComment.CapacityIncrement == 10);

	// FindOrAllocate: no type for "<none>" or "none"; the type found
	// without case; a new one made and appended.
	Check("infantry find: <none>", InfantryTypeClass::FindOrAllocate("<NONE>") == nullptr);
	Check("infantry find: none", InfantryTypeClass::FindOrAllocate("None") == nullptr
		&& InfantryTypeClass::Array.Count == before + 1);
	Check("infantry find: found", InfantryTypeClass::FindOrAllocate("w15re1") == type);
	InfantryTypeClass * const made = InfantryTypeClass::FindOrAllocate("W15RE2");
	Check("infantry find: made", made != nullptr && std::strcmp(made->ID, "W15RE2") == 0
		&& InfantryTypeClass::Array.Count == before + 2 && made->ArrayIndex == before + 1);

	// The destructor: the type leaves Array (the later ones move down).
	delete type;
	Check("infantry: gone from Array", InfantryTypeClass::Array.Count == before + 1
		&& InfantryTypeClass::Array.Items[before] == made);
	delete made;
	Check("infantry: both gone", InfantryTypeClass::Array.Count == before);
}

void TestBuilding()
{
	int const before = BuildingTypeClass::Array.Count;
	BuildingTypeClass * const type = new BuildingTypeClass("W15RPOWR");
	Check("building: in Array at its index", BuildingTypeClass::Array.Count == before + 1
		&& BuildingTypeClass::Array.Items[before] == type && type->ArrayIndex == before);
	Check("building: light", type->LightVisibility == 5000 && type->LightIntensity == 0
		&& type->LightRedTint == 1000000 && type->LightGreenTint == 1000000 && type->LightBlueTint == 1000000);
	Check("building: fire offsets", type->PrimaryFirePixelOffset.X == 0xFFFF
		&& type->SecondaryFirePixelOffset.Y == 0xFFFF);
	Check("building: sounds -1", type->BuildupSound == -1 && type->PackupSound == -1 && type->CreateUnitSound == -1
		&& type->UnitEnterSound == -1 && type->UnitExitSound == -1 && type->WorkingSound == -1
		&& type->NotWorkingSound == -1);
	Check("building: numbers", type->field_EB0 == -1 && type->Adjacent == 3 && type->DeployFacing == 0x80
		&& type->Height == 2 && type->OccupyHeight == 2 && type->CaptureEvaEvent == -1
		&& type->RefinerySmokeFrames == 0x19 && type->NumberImpassableRows == -1 && type->SuperWeapon == -1
		&& type->SuperWeapon2 == -1 && type->GateStages == 9 && type->PowersUpToLevel == -1
		&& type->CloakRadiusInCells == 0x14 && type->BarrelStartPitch == 0x40 && type->NumberOfDocks == 1);
	Check("building: set flags", type->TogglePower && type->BaseNormal && type->CanC4 && type->ClickRepairable
		&& type->ShowOccupantPips && type->HasStupidGuardMode && type->ExtraDamageStage && type->CanHideThings);
	Check("building: cleared flags", !type->Bib && !type->Wall && !type->Powered && !type->WantsExtraSpace
		&& !type->ICBMLauncher && !type->ProtectWithWall && !type->HoverPad && !type->Trainable);
	Check("building: cost bonuses 1, charge 999", type->InfantryCostBonus == 1.0f
		&& type->DefensesCostBonus == 1.0f && type->ChargedAnimTime == 999.0f);
	Check("building: techno fields", type->ImmuneToPsionics && type->ImmuneToPsionicWeapons && !type->ImmuneToPoison
		&& !type->Parasiteable && !type->Organic && !type->ConsideredAircraft && !type->Bunkerable);
	// States 0, 1, 2, 4 and 5: one frame from 0; state 3 is skipped (0 by
	// the member initializer here).
	Check("building: state frames", type->BuildingAnimFrame[0].Count == 1 && type->BuildingAnimFrame[5].Count == 1
		&& type->BuildingAnimFrame[4].Start == 0 && type->BuildingAnimFrame[3].Count == 0);
	bool anims = true;
	for (int i = 0; i < 21; ++i) {
		anims = anims && type->BuildingAnim[i].Powered && !type->BuildingAnim[i].PoweredLight
			&& type->BuildingAnim[i].Anim[0] == '\0';
	}
	Check("building: 21 animations, powered", anims);
	Check("building: occupy cells 0xFFFF", type->RemoveOccupy[7].X == 0xFFFF && type->AddOccupy[0].Y == 0xFFFF);
	Check("building: one dock offset, zero", type->DockingOffsets.Capacity == 1 && type->DockingOffsets.Items != nullptr
		&& type->DockingOffsets.Items[0].X == 0 && type->DockingOffsets.Items[0].Z == 0);

	Check("building find: <none>", BuildingTypeClass::FindOrAllocate("<none>") == nullptr);
	Check("building find: found", BuildingTypeClass::FindOrAllocate("w15rpowr") == type);
	BuildingTypeClass * const made = BuildingTypeClass::FindOrAllocate("W15RBARR");
	Check("building find: made", made != nullptr && BuildingTypeClass::Array.Count == before + 2
		&& made->ArrayIndex == before + 1);

	// The destructor gives back a shape the type loaded and leaves Array.
	type->Rubble = static_cast<SHPStruct *>(::operator new(16));
	type->RubbleLoaded = true;
	delete type;
	Check("building: gone from Array", BuildingTypeClass::Array.Count == before + 1
		&& BuildingTypeClass::Array.Items[before] == made);
	delete made;
	Check("building: both gone", BuildingTypeClass::Array.Count == before);
}

void TestAircraft()
{
	int const before = AircraftTypeClass::Array.Count;
	AircraftTypeClass * const first = new AircraftTypeClass("W15RORCA");
	AircraftTypeClass * const second = new AircraftTypeClass("W15RHIND");
	Check("aircraft: both listed", AircraftTypeClass::Array.Count == before + 2);
	delete first;
	Check("aircraft: the first gone, the second moved down", AircraftTypeClass::Array.Count == before + 1
		&& AircraftTypeClass::Array.Items[before] == second);
	delete second;
	Check("aircraft: both gone", AircraftTypeClass::Array.Count == before);
}

} // namespace

int main()
{
	RulesToTheEnd(); // the type destructors tell the rules (0x524D70, 0x45E580, 0x41CFE0)
	TestInfantry();
	TestBuilding();
	TestAircraft();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
