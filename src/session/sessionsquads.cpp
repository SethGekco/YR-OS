// SessionClass's clan squads (0x69B170).

#include "session/sessionclass.h"

#include "house/houseclass.h"
#include "runtime/debuglog.h"
#include "scenario/scenarioclass.h"
#include "session/wol.h"
#include "text/stricmp.h"

#include <cstring>
#include <vector>

namespace {

// The human houses whose PlainName (+0x15FF4) is one of the squad's
// comma-separated names (strtok 0x7C9CC2 over ",", 0x817F70; _stricmp
// 0x7C8D20), in the order the names come and then the houses'; a house
// named twice is listed twice. The executable copies the squad into a
// block (operator new of the longer squad's length + 0x20) and adds to a
// local DynamicVectorClass<HouseClass*> (AddItem, growing by 10).
std::vector<HouseClass *> Squad_Houses(char const * squad)
{
	std::vector<HouseClass *> houses;
	std::vector<char> copy(squad, squad + std::strlen(squad) + 1);
	for (char * name = std::strtok(copy.data(), ","); name != nullptr && *name != '\0'; name = std::strtok(nullptr, ",")) {
		for (int i = 0; i < HouseClass::ArrayCount; ++i) { // 0xA80238
			HouseClass * const house = HouseClass::ArrayItems[i]; // 0xA8022C
			if (house->IsHumanPlayer && Game_stricmp(house->PlainName, name) == 0) { // +0x1EC
				houses.push_back(house);
			}
		}
	}
	return houses;
}

// Every house of a squad of two or more made an ally of every other one
// (by ArrayIndex, +0x30; MakeAlly 0x4F9B70, not announced).
void Ally_Squad(std::vector<HouseClass *> const & houses)
{
	if (houses.size() < 2) {
		return;
	}
	for (HouseClass * house : houses) {
		for (HouseClass * other : houses) {
			if (house->ArrayIndex != other->ArrayIndex) {
				house->MakeAlly(other, false);
			}
		}
	}
}

} // namespace

// gamemd 0x69B170 SessionClass::Ally_Tournament_Squads() (?)
void SessionClass::Ally_Tournament_Squads()
{
	field_688 = false; // +0x688
	if (GameMode != 4) {
		return;
	}
	unsigned const fixed = static_cast<unsigned>(ScenarioFlag::FixedAlliance);
	ScenarioClass::Instance->SpecialFlags &= ~fixed; // 0xA8B230; +0x00
	Debug::Log("Squad 1 = %s\n", WOL::Squad1); // 0x83F6B8; 0xB77A04
	Debug::Log("Squad 2 = %s\n", WOL::Squad2); // 0x83F6A8; 0xB76568
	if (WOL::Squad1[0] == '\0' || WOL::Squad2[0] == '\0') {
		return;
	}
	// Both lists are made before either squad is allied.
	std::vector<HouseClass *> const first = Squad_Houses(WOL::Squad1);
	std::vector<HouseClass *> const second = Squad_Houses(WOL::Squad2);
	Ally_Squad(first);
	Ally_Squad(second);
	field_688 = true;
	ScenarioClass::Instance->SpecialFlags |= fixed;
}
