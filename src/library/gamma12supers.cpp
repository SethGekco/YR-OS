// Library Gamma 12 (Ares 3.0): the super weapons' availability and charging
// keys (new/superweapons/availability, general; gamma12.h).

#include "library/gamma12.h"

#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"

#include <unordered_map>

namespace Library {
namespace Gamma12 {

namespace {

struct SuperKeys
{
	bool AllowPlayer = true;    // SW.AllowPlayer=
	bool AllowAI = true;        // SW.AllowAI=
	int Shots = -1;             // SW.Shots= (-1: unlimited)
	bool AlwaysGranted = false; // SW.AlwaysGranted=
	bool InitialReady = false;  // SW.InitialReady=
	bool VirtualCharge = false; // SW.VirtualCharge=
};
std::unordered_map<SuperWeaponTypeClass const *, SuperKeys> Supers;

// What one house's weapon of a type went through.
struct SuperState
{
	int Fired = 0;            // shots counted against SW.Shots=
	bool InitialDone = false; // SW.InitialReady= used
	bool WasPresent = true;   // before the grant now under way
	bool Charging = false;    // a background charge running (SW.VirtualCharge=)
	int Left = 0;             // its frames left when it was lost
	int Since = 0;            // the frame it was lost
};
std::unordered_map<SuperClass const *, SuperState> States;

SuperKeys const * Keys_Of(SuperWeaponTypeClass const * type)
{
	if (Supers.empty() || type == nullptr) {
		return nullptr;
	}
	auto const found = Supers.find(type);
	return found != Supers.end() ? &found->second : nullptr;
}

SuperWeaponTypeClass const * Type_At(int index)
{
	return index >= 0 && index < SuperWeaponTypeClass::ArrayCount ? SuperWeaponTypeClass::ArrayItems[index] : nullptr;
}

SuperClass const * House_Super(HouseClass const * house, int index)
{
	return house != nullptr && index >= 0 && index < house->Supers.Count ? house->Supers.Items[index] : nullptr;
}

bool Used_Up(SuperKeys const & keys, SuperWeaponTypeClass const * type, SuperClass const * super)
{
	if (keys.Shots < 0 || type->UseChargeDrain || super == nullptr) {
		return false;
	}
	auto const found = States.find(super);
	int const fired = found != States.end() ? found->second.Fired : 0;
	return fired >= keys.Shots;
}

} // namespace

void Read_Super_Keys(SuperWeaponTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	static char const * const names[] = {"SW.AllowPlayer", "SW.AllowAI", "SW.Shots", "SW.AlwaysGranted", "SW.InitialReady",
		"SW.VirtualCharge"};
	bool any = false;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	SuperKeys & keys = Supers[type];
	keys.AllowPlayer = ini->ReadBool(section, "SW.AllowPlayer", keys.AllowPlayer);
	keys.AllowAI = ini->ReadBool(section, "SW.AllowAI", keys.AllowAI);
	keys.Shots = ini->ReadInteger(section, "SW.Shots", keys.Shots);
	keys.AlwaysGranted = ini->ReadBool(section, "SW.AlwaysGranted", keys.AlwaysGranted);
	keys.InitialReady = ini->ReadBool(section, "SW.InitialReady", keys.InitialReady);
	keys.VirtualCharge = ini->ReadBool(section, "SW.VirtualCharge", keys.VirtualCharge);
}

bool Shots_Of(HouseClass const * house, int index, int * left, int * total)
{
	if (!In_Series()) {
		return false;
	}
	SuperWeaponTypeClass const * const type = Type_At(index);
	SuperKeys const * const keys = Keys_Of(type);
	if (keys == nullptr || keys->Shots < 0 || type->UseChargeDrain) {
		return false;
	}
	int fired = 0;
	if (SuperClass const * const super = House_Super(house, index)) {
		auto const found = States.find(super);
		fired = found != States.end() ? found->second.Fired : 0;
	}
	*left = keys->Shots > fired ? keys->Shots - fired : 0;
	*total = keys->Shots;
	return true;
}

bool Super_Permitted(HouseClass const * house, int index)
{
	if (!In_Series() || house == nullptr) {
		return true;
	}
	SuperWeaponTypeClass const * const type = Type_At(index);
	SuperKeys const * const keys = Keys_Of(type);
	if (keys == nullptr) {
		return true;
	}
	if (!(house->IsControlledByHuman() ? keys->AllowPlayer : keys->AllowAI)) {
		return false;
	}
	return !Used_Up(*keys, type, House_Super(house, index));
}

bool Always_Granted(HouseClass const * house, int index)
{
	if (!In_Series() || house == nullptr || house->Defeated || house->Type == nullptr || house->Type->MultiplayPassive) {
		return false;
	}
	SuperKeys const * const keys = Keys_Of(Type_At(index));
	return keys != nullptr && keys->AlwaysGranted;
}

bool Anim_Unrestricted()
{
	return In_Series();
}

void Shot(SuperClass * super)
{
	if (!In_Series() || super == nullptr) {
		return;
	}
	SuperKeys const * const keys = Keys_Of(super->Type);
	if (keys == nullptr || keys->Shots < 0 || super->Type->UseChargeDrain) {
		return;
	}
	SuperState & state = States[super];
	++state.Fired;
	if (state.Fired >= keys->Shots && super->Owner != nullptr) {
		// Taken away at the house's next check.
		super->Owner->RecheckTechTree = true;
	}
}

void Before_Grant(SuperClass const * super)
{
	if (!In_Series() || super == nullptr || Keys_Of(super->Type) == nullptr) {
		return;
	}
	States[super].WasPresent = super->IsPresent;
}

void Granted(SuperClass * super, bool announce)
{
	if (!In_Series() || super == nullptr) {
		return;
	}
	SuperKeys const * const keys = Keys_Of(super->Type);
	if (keys == nullptr) {
		return;
	}
	SuperState & state = States[super];
	bool const fresh = !state.WasPresent && super->IsPresent && !super->IsOneTime;
	state.WasPresent = true;
	if (!fresh) {
		return;
	}
	if (keys->InitialReady && !state.InitialDone) {
		state.InitialDone = true;
		state.Charging = false;
		super->SetCharged(announce);
		return;
	}
	if (!keys->VirtualCharge || super->Type->UseChargeDrain || !state.Charging) {
		return;
	}
	// The charge went on while the weapon was away.
	state.Charging = false;
	int const passed = Unsorted::CurrentFrame - state.Since;
	int const left = state.Left > passed ? state.Left - passed : 0;
	if (left == 0) {
		super->SetCharged(announce);
		return;
	}
	if (super->RechargeTimer.StartTime == -1) {
		super->RechargeTimer.TimeLeft = left; // on hold: kept stopped
	} else {
		super->RechargeTimer.StartTime = Unsorted::CurrentFrame;
		super->RechargeTimer.TimeLeft = left;
	}
}

void Losing(SuperClass const * super)
{
	if (!In_Series() || super == nullptr || !super->IsPresent || super->IsOneTime) {
		return;
	}
	SuperKeys const * const keys = Keys_Of(super->Type);
	if (keys == nullptr || !keys->VirtualCharge || super->Type->UseChargeDrain) {
		return;
	}
	SuperState & state = States[super];
	state.Charging = true;
	state.Left = super->IsReady ? 0 : super->RechargeTimer.GetTimeLeft();
	state.Since = Unsorted::CurrentFrame;
}

void Reset_Supers()
{
	Supers.clear();
	States.clear();
}

} // namespace Gamma12
} // namespace Library
