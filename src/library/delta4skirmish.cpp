// Library Delta 4 (Phobos 0.4): the skirmish AI's hardcoded behaviour
// made keys (docs/LIBRARIES.md "Delta 4"); delta4.h.
//
// [General] AIFireSale= (yes) and AIAllToHunt= (yes): whether a skirmish
// AI with no factory building left (gamemd's last legs, HouseClass::
// AI_Think) sells its buildings and sends everything hunting.
// AIFireSaleDelay= (0 frames): the first time the AI is on its last legs
// a timer starts; the sale waits until it runs out (the hunting does not).
// GatherWhenMCVDeploy= (yes): whether a skirmish AI calls its units to a
// construction yard it deploys (UnitClass's deploy, SendUnitsToBase).
// Modelled: the timer is the house's (by its index), started once and
// kept for the game.
//
// [General] AISuperWeaponDelay= (frames; not given: gamemd's): a computer
// house's superweapons are looked at (HouseClass::AI_TryFireSW) every that
// many frames on a timer of their own (HouseClass::Update), not at the end
// of AI_Think (every 106 to 112 frames); 0 or less: every frame. The
// conditions stay gamemd's (in a campaign the house's IQ reaching
// [IQ] SuperWeapons=). Modelled: the timer by the house's index, not
// saved (after a load the first look is at once).
//
// [AI] EnablePowerSurplus= (no): computer houses keep [AI] PowerSurplus=
// (50) power spare when planning their base (HouseClass's base plan and
// Become_Computer's plants; gamemd: the house's own PowerSurplus, never set
// from the rules, 0).

#include "library/delta4.h"

#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "rules/rulesclass.h"
#include "session/sessionclass.h"

#include <unordered_map>

namespace Library {
namespace Delta4 {

namespace {

bool fireSale = true;  // AIFireSale=
int fireSaleDelay = 0; // AIFireSaleDelay= (frames)
bool allToHunt = true; // AIAllToHunt=
bool mcvGather = true; // GatherWhenMCVDeploy=
std::unordered_map<int, int> saleStarts; // a house's index: the frame its last legs began
bool superDelaySet = false;               // AISuperWeaponDelay= given
int superDelay = 0;                       // AISuperWeaponDelay= (frames)
std::unordered_map<int, int> superChecks; // a house's index: the frame of its next look
bool powerSurplus = false;                // [AI] EnablePowerSurplus=

} // namespace

bool Last_Legs(HouseClass * house)
{
	if (!In_Series() || house == nullptr) {
		return false;
	}
	if (fireSale) {
		bool due = fireSaleDelay <= 0;
		if (!due) {
			auto const started = saleStarts.emplace(house->ArrayIndex, Unsorted::CurrentFrame).first;
			due = Unsorted::CurrentFrame - started->second >= fireSaleDelay;
		}
		if (due) {
			house->Fire_Sale();
		}
	}
	if (allToHunt) {
		house->All_To_Hunt();
	}
	return true;
}

bool No_MCV_Gather()
{
	return In_Series() && !mcvGather;
}

void Read_Skirmish_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	fireSale = ini->ReadBool("General", "AIFireSale", fireSale);
	fireSaleDelay = ini->ReadInteger("General", "AIFireSaleDelay", fireSaleDelay);
	allToHunt = ini->ReadBool("General", "AIAllToHunt", allToHunt);
	mcvGather = ini->ReadBool("General", "GatherWhenMCVDeploy", mcvGather);
	if (ini->Exists("General", "AISuperWeaponDelay")) {
		superDelaySet = true;
		superDelay = ini->ReadInteger("General", "AISuperWeaponDelay", superDelay);
	}
	powerSurplus = ini->ReadBool("AI", "EnablePowerSurplus", powerSurplus);
}

bool AI_Super_Delay_Set()
{
	return In_Series() && superDelaySet;
}

bool AI_Super_Weapons(HouseClass * house)
{
	if (!AI_Super_Delay_Set() || house == nullptr || house->IsControlledByHuman() || house->Type == nullptr
		|| house->Type->MultiplayPassive) {
		return false;
	}
	if (SessionClass::Instance.GameMode == 0 && house->IQLevel2 < RulesClass::Instance->IQSuperWeapons) {
		return false;
	}
	int const now = Unsorted::CurrentFrame;
	if (superDelay > 0) {
		auto const found = superChecks.find(house->ArrayIndex);
		// A look still ahead (not one left from an earlier game's later
		// frames) waits.
		if (found != superChecks.end() && found->second > now && found->second - now <= superDelay) {
			return false;
		}
		superChecks[house->ArrayIndex] = now + superDelay;
	}
	house->AI_TryFireSW();
	return true;
}

int Power_Surplus(HouseClass const * house)
{
	if (In_Series() && powerSurplus && RulesClass::Instance != nullptr) {
		return RulesClass::Instance->PowerSurplus;
	}
	return house->PowerSurplus;
}

void Reset_Skirmish()
{
	fireSale = true;
	fireSaleDelay = 0;
	allToHunt = true;
	mcvGather = true;
	saleStarts.clear();
	superDelaySet = false;
	superDelay = 0;
	superChecks.clear();
	powerSurplus = false;
}

} // namespace Delta4
} // namespace Library
