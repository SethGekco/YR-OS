// Library Delta 6 (Phobos 0.5): the disk drain per type and the credits it
// takes shown; delta6.h.
//
// - [TechnoType] DrainMoneyFrameDelay=, DrainMoneyAmount= and
//   DrainAnimationType= ([CombatDamage]'s when not given): the drainer's
//   own, asked where gamemd reads [CombatDamage]'s: the drained building's
//   update (TechnoClass::Update: every DrainMoneyFrameDelay frames,
//   DrainMoneyAmount or what the owner has) and the start of the drain
//   (TechnoClass::StartDraining's animation; none or an empty value, no
//   animation). A delay given below 1 is 1 (modelled: the update divides
//   by it).
// - [AudioVisual] DrainMoneyDisplay= (no), DrainMoneyDisplay.Houses=
//   (all), DrainMoneyDisplay.OnTarget= (no),
//   DrainMoneyDisplay.OnTarget.UseDisplayIncome= (yes), and the drainer's
//   type's own ([AudioVisual]'s when not given) with
//   DrainMoneyDisplay.Offset= (0,0; pixels): each time credits are drained
//   they rise as "+" over the drainer for the houses .Houses= names, by
//   their relation to the drainer's owner; with OnTarget=yes also as "-"
//   over the drained building: with UseDisplayIncome=yes by the
//   building's Delta 4 DisplayIncome.Houses= (else [AudioVisual]'s) and
//   DisplayIncome.Offset=, by their relation to the building's owner;
//   with no, by the drainer's .Houses= and .Offset=, by their relation to
//   the drainer's owner (modelled: the page does not say whose relation).
//   Amounts at one place within 15 frames add up, as Delta 4's income
//   does (modelled); none over what the player at this computer cannot see
//   (Delta 4's Text_Hidden); the observer sees every one.

#include "library/delta6.h"

#include "animtype/animtypeclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/gamma7.h"
#include "platform/stricmp.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <cstdio>
#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

struct DrainKeys
{
	bool HasDelay = false;
	int Delay = 0;            // DrainMoneyFrameDelay=
	bool HasAmount = false;
	int Amount = 0;           // DrainMoneyAmount=
	bool HasAnim = false;
	AnimTypeClass * Anim = nullptr; // DrainAnimationType=
	int Display = -1;         // DrainMoneyDisplay= (-1: [AudioVisual]'s)
	int Houses = -1;          // DrainMoneyDisplay.Houses= (-1: [AudioVisual]'s)
	int OffsetX = 0;          // DrainMoneyDisplay.Offset=
	int OffsetY = 0;
	int OnTarget = -1;        // DrainMoneyDisplay.OnTarget= (-1: [AudioVisual]'s)
	int UseIncome = -1;       // DrainMoneyDisplay.OnTarget.UseDisplayIncome= (-1: [AudioVisual]'s)
};

std::unordered_map<TechnoTypeClass const *, DrainKeys> drains;
bool display = false;                    // [AudioVisual] DrainMoneyDisplay=
int displayHouses = Delta3::HousesAll;   // [AudioVisual] DrainMoneyDisplay.Houses=
bool onTarget = false;                   // [AudioVisual] DrainMoneyDisplay.OnTarget=
bool useIncome = true;                   // [AudioVisual] DrainMoneyDisplay.OnTarget.UseDisplayIncome=

int const Merge_Window = 15; // an in-game second, as Delta 4's income

DrainKeys const * Keys_Of(TechnoClass const * drainer)
{
	if (drains.empty() || drainer == nullptr) {
		return nullptr;
	}
	auto const found = drains.find(drainer->GetTechnoType());
	return found != drains.end() ? &found->second : nullptr;
}

int Read_Houses(INIClass * ini, char const * section, char const * key, int fallback)
{
	char value[0x80];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return fallback;
	}
	int const mask = Delta3::House_Mask(value);
	return mask >= 0 ? mask : fallback;
}

// `amount` at `where` for the player at this computer if `houses` take
// in the player by their relation to `owner`.
void Show(TechnoClass * where, HouseClass const * owner, int houses, int amount, int offsetX, int offsetY)
{
	HouseClass const * const player = HouseClass::CurrentPlayer;
	if (amount == 0 || where == nullptr || owner == nullptr || player == nullptr || Delta4::Text_Hidden(where)) {
		return;
	}
	if (player != HouseClass::Observer && !Delta3::House_Affected(houses, owner, player)) {
		return;
	}
	CoordStruct at;
	where->GetCoords(&at);
	Gamma7::Merge_Shown_Text(at.X, at.Y, at.Z, amount, offsetX, offsetY, Merge_Window);
}

} // namespace

void Read_Drain_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	display = ini->ReadBool("AudioVisual", "DrainMoneyDisplay", display);
	displayHouses = Read_Houses(ini, "AudioVisual", "DrainMoneyDisplay.Houses", displayHouses);
	onTarget = ini->ReadBool("AudioVisual", "DrainMoneyDisplay.OnTarget", onTarget);
	useIncome = ini->ReadBool("AudioVisual", "DrainMoneyDisplay.OnTarget.UseDisplayIncome", useIncome);
}

void Read_Drain_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	static char const * const names[] = {"DrainMoneyFrameDelay", "DrainMoneyAmount", "DrainAnimationType",
		"DrainMoneyDisplay", "DrainMoneyDisplay.Houses", "DrainMoneyDisplay.Offset", "DrainMoneyDisplay.OnTarget",
		"DrainMoneyDisplay.OnTarget.UseDisplayIncome"};
	bool any = drains.count(type) != 0;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	DrainKeys & keys = drains[type];
	if (ini->Exists(section, "DrainMoneyFrameDelay")) {
		keys.HasDelay = true;
		keys.Delay = ini->ReadInteger(section, "DrainMoneyFrameDelay", keys.Delay);
	}
	if (ini->Exists(section, "DrainMoneyAmount")) {
		keys.HasAmount = true;
		keys.Amount = ini->ReadInteger(section, "DrainMoneyAmount", keys.Amount);
	}
	if (ini->Exists(section, "DrainAnimationType")) {
		char name[0x40];
		ini->ReadString(section, "DrainAnimationType", "", name, sizeof(name));
		keys.HasAnim = true;
		keys.Anim = name[0] == '\0' || Platform_Stricmp(name, "none") == 0 ? nullptr : AnimTypeClass::FindOrAllocate(name);
	}
	if (ini->Exists(section, "DrainMoneyDisplay")) {
		keys.Display = ini->ReadBool(section, "DrainMoneyDisplay", false) ? 1 : 0;
	}
	keys.Houses = Read_Houses(ini, section, "DrainMoneyDisplay.Houses", keys.Houses);
	char value[0x40];
	if (ini->ReadString(section, "DrainMoneyDisplay.Offset", "", value, sizeof(value)) > 0) {
		int x = 0;
		int y = 0;
		if (std::sscanf(value, "%d,%d", &x, &y) == 2) {
			keys.OffsetX = x;
			keys.OffsetY = y;
		}
	}
	if (ini->Exists(section, "DrainMoneyDisplay.OnTarget")) {
		keys.OnTarget = ini->ReadBool(section, "DrainMoneyDisplay.OnTarget", false) ? 1 : 0;
	}
	if (ini->Exists(section, "DrainMoneyDisplay.OnTarget.UseDisplayIncome")) {
		keys.UseIncome = ini->ReadBool(section, "DrainMoneyDisplay.OnTarget.UseDisplayIncome", true) ? 1 : 0;
	}
}

int Drain_Delay(TechnoClass const * drainer, int stock)
{
	DrainKeys const * const keys = In_Series() ? Keys_Of(drainer) : nullptr;
	if (keys == nullptr || !keys->HasDelay) {
		return stock;
	}
	return keys->Delay < 1 ? 1 : keys->Delay;
}

int Drain_Amount(TechnoClass const * drainer, int stock)
{
	DrainKeys const * const keys = In_Series() ? Keys_Of(drainer) : nullptr;
	return keys != nullptr && keys->HasAmount ? keys->Amount : stock;
}

AnimTypeClass * Drain_Anim(TechnoClass const * drainer, AnimTypeClass * stock)
{
	DrainKeys const * const keys = In_Series() ? Keys_Of(drainer) : nullptr;
	return keys != nullptr && keys->HasAnim ? keys->Anim : stock;
}

void Drained(TechnoClass * drainer, TechnoClass * target, int amount)
{
	if (!In_Series() || drainer == nullptr || amount == 0) {
		return;
	}
	DrainKeys const * const keys = Keys_Of(drainer);
	int const houses = keys != nullptr && keys->Houses != -1 ? keys->Houses : displayHouses;
	int const offsetX = keys != nullptr ? keys->OffsetX : 0;
	int const offsetY = keys != nullptr ? keys->OffsetY : 0;
	if (keys != nullptr && keys->Display != -1 ? keys->Display == 1 : display) {
		Show(drainer, drainer->Owner, houses, amount, offsetX, offsetY);
	}
	if (target == nullptr || !(keys != nullptr && keys->OnTarget != -1 ? keys->OnTarget == 1 : onTarget)) {
		return;
	}
	if (keys != nullptr && keys->UseIncome != -1 ? keys->UseIncome == 1 : useIncome) {
		int incomeX = 0;
		int incomeY = 0;
		int const incomeHouses = Delta4::Income_Place(target, &incomeX, &incomeY);
		Show(target, target->Owner, incomeHouses, -amount, incomeX, incomeY);
	} else {
		Show(target, drainer->Owner, houses, -amount, offsetX, offsetY);
	}
}

void Reset_Drain()
{
	drains.clear();
	display = false;
	displayHouses = Delta3::HousesAll;
	onTarget = false;
	useIncome = true;
}

} // namespace Delta6
} // namespace Library
