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

#include "library/delta4.h"

#include "game/globals.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"

#include <unordered_map>

namespace Library {
namespace Delta4 {

namespace {

bool fireSale = true;  // AIFireSale=
int fireSaleDelay = 0; // AIFireSaleDelay= (frames)
bool allToHunt = true; // AIAllToHunt=
bool mcvGather = true; // GatherWhenMCVDeploy=
std::unordered_map<int, int> saleStarts; // a house's index: the frame its last legs began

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
}

void Reset_Skirmish()
{
	fireSale = true;
	fireSaleDelay = 0;
	allToHunt = true;
	mcvGather = true;
	saleStarts.clear();
}

} // namespace Delta4
} // namespace Library
