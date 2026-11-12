#include "building/buildingclass.h"

#include "anim/animclass.h"
#include "audio/voxclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "lighting/lightsourceclass.h"

// gamemd 0x452410 BuildingClass::EnableStuff()
void BuildingClass::EnableStuff()
{
	StuffEnabled = true; // +0x6EA
	if (LightSource != nullptr) { // +0x614
		LightSource->Activate(false); // 0x554A60
	}
	if (Type->LaserFencePost) { // +0x16BE
		CreateEndPost(false);
	}
	for (int i = 0; i < 21; ++i) {
		if (Type->BuildingAnim[i].Powered && Anims[i] != nullptr) { // +0xF8C + i * 0x44; +0x55C
			Anims[i]->PowerUp();
		}
	}
}

// gamemd 0x452480 BuildingClass::DisableStuff()
void BuildingClass::DisableStuff()
{
	StuffEnabled = false; // +0x6EA
	if (LightSource != nullptr) { // +0x614
		LightSource->Deactivate(false); // 0x554A80
	}
	BuildingTypeClass const * const type = Type;
	if (type->CloakGenerator) { // +0x16C7
		// The cloak it spread is to be taken back: the radius is noted
		// (unless one is on record already).
		HasCloakingData = -1; // +0x6EB
		if (CloakRadius == 0) { // +0x6EC
			CloakRadius = type->CloakRadiusInCells; // +0x1707
		}
		NeedsRedraw = true; // +0x80
	}
	if (type->GapGenerator && GeneratingGap) { // +0xCD1; +0x269
		DestroyGap(); // slot 262
	}
	if (Type->LaserFencePost) { // +0x16BE
		CreateEndPost(false);
	}
	for (int i = 0; i < 21; ++i) {
		if (Type->BuildingAnim[i].Powered && Anims[i] != nullptr) {
			Anims[i]->PowerDown();
		}
	}
}

// gamemd 0x452260 BuildingClass::GoOnline()
void BuildingClass::GoOnline()
{
	if (HasPower || EMPLockRemaining != 0) { // +0x660; +0x504
		return;
	}
	HasPower = true;
	NeedsRedraw = true;             // +0x80
	Owner->RecheckPower = true;     // +0x21C; +0x5778
	Owner->RecheckRadar = true;     // +0x5779
	Owner->RecheckTechTree = true;  // +0x1FC
	// EnableStuff in line.
	StuffEnabled = true;
	if (LightSource != nullptr) {
		LightSource->Activate(false); // 0x554A60
	}
	if (Type->LaserFencePost) {
		CreateEndPost(false);
	}
	for (int i = 0; i < 21; ++i) {
		if (Type->BuildingAnim[i].Powered && Anims[i] != nullptr) {
			Anims[i]->PowerUp();
		}
	}
	if (Type->Factory != AbstractType::None) { // +0xEB8
		Owner->Update_FactoriesQueues(Type->Factory, Type->Naval, 0); // +0xCCE
	}
	if (Owner->IsControlledByCurrentPlayer()) {
		VoxClass::Play("EVA_BuildingOnLine", -1, -1); // 0x8190C8
	}
}

// gamemd 0x452360 BuildingClass::GoOffline()
void BuildingClass::GoOffline()
{
	// Only a building that uses power, or needs it, can be switched off.
	if (!HasPower || (Type->Drain <= 0 && !Type->Powered)) { // +0x660; +0xEE4, +0x1573
		return;
	}
	HasPower = false;
	NeedsRedraw = true;
	Owner->RecheckPower = true;
	Owner->RecheckRadar = true;
	Owner->RecheckTechTree = true;
	DisableStuff();
	if (Owner->IsControlledByCurrentPlayer()) {
		VoxClass::Play("EVA_BuildingOffLine", -1, -1); // 0x819108
	}
	if (Type->Factory != AbstractType::None) {
		Owner->Update_FactoriesQueues(Type->Factory, Type->Naval, 0);
	}
}

// gamemd 0x448070 BuildingClass::MakePrimaryFactory(bool) (?)
// (Ghidra's FUN_00448070. Named by behavior.)
bool BuildingClass::MakePrimaryFactory(bool takeOver)
{
	AbstractType const factory = Type->Factory; // +0xEB8
	if (factory == AbstractType::None) {
		return false;
	}
	bool const was = IsPrimaryFactory; // +0x3D3
	bool yield = false;
	HouseClass * const owner = Owner; // +0x21C
	int const count = owner->Buildings.Count; // +0x78
	for (int i = 0; i < count; ++i) {
		BuildingClass * const other = owner->Buildings.Items[i]; // +0x6C
		if (other->InLimbo || !other->IsPrimaryFactory || other->Type->Factory != factory) { // +0x81
			continue;
		}
		// A shipyard and a war factory do not compete.
		if (Type->Naval != other->Type->Naval) { // +0xCCE
			continue;
		}
		if (!takeOver) {
			yield = true;
		} else {
			other->IsPrimaryFactory = false;
		}
		break;
	}
	if (!yield) {
		IsPrimaryFactory = true;
	}
	if (Type->Factory == AbstractType::BuildingType) {
		Owner->UpdateEdgeFromBase(this); // 0x50DB00; the answer is not used
	}
	return IsPrimaryFactory != was;
}
