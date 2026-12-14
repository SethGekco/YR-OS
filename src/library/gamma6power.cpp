#include "library/gamma6.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "command/commandclass.h"
#include "display/displayclass.h"
#include "game/globals.h"
#include "graphics/shpstruct.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1cursor.h"
#include "library/gamma6cursor.h"
#include "library/library.h"
#include "text/stringtable.h"

#include <new>
#include <unordered_map>
#include <vector>

// Not game functions: library Gamma 6, Ares 0.8's Toggle Power
// (new/togglepower: [General] TogglePowerAllowed=, TogglePowerCursor=,
// TogglePowerNoCursor=, TogglePowerDelay=; [IQ] TogglePower=); gamma6.h.

namespace Library {
namespace Gamma6 {

namespace {

bool Allowed = false; // [General] TogglePowerAllowed=
int Delay = 45;       // [General] TogglePowerDelay= (frames; below 0: no AI)
int IQ = -1;          // [IQ] TogglePower= (below 0: no AI)
DisplayClass::MouseCursor Cursors[2]{};
bool CursorsRead = false;
// Each computer house's next power check (frame).
std::unordered_map<HouseClass const *, int> NextCheck;

// "Toggle Power" in the keyboard options' Interface category, always
// shown; it does something only with TogglePowerAllowed=yes.
class TogglePowerCommand : public CommandClass
{
public:
	TogglePowerCommand() {}
	virtual ~TogglePowerCommand() {}

	virtual char const * GetName() const
	{
		return "TogglePower";
	}
	virtual WideChar const * GetUIName() const
	{
		return u"Toggle Power";
	}
	virtual WideChar const * GetUICategory() const
	{
		return StringTable::LoadString("TXT_INTERFACE", nullptr, "gamma6power.cpp", 0);
	}
	virtual WideChar const * GetUIDescription() const
	{
		return u"Turns buildings off and on.";
	}
	virtual void Execute(unsigned) const
	{
		if (Toggle_Allowed()) {
			DisplayClass::Instance.SetTogglePowerMode(-1);
		}
	}
};

// gamemd's cursor for both toggle actions (the cannot cursor, 60); no
// minimap form.
void Default_Cursors()
{
	for (DisplayClass::MouseCursor & cursor : Cursors) {
		cursor = DisplayClass::Cursors[60];
		cursor.MiniFrame = -1;
		cursor.MiniCount = 0;
	}
}

// A building the AI may turn off (as the player may: TogglePower=yes and
// a drain or Powered=yes), and what it saves.
bool Toggleable(BuildingClass const * building)
{
	BuildingTypeClass const * const type = building != nullptr ? building->Type : nullptr;
	return type != nullptr && building->IsAlive && !building->InLimbo && type->TogglePower
		&& (type->Drain > 0 || type->Powered) && !type->FirestormWall;
}

// 0: a super weapon's building, 1: another consumer, 2: a base defence
// (turned off last, back on first).
int Rank(BuildingClass const * building)
{
	BuildingTypeClass const * const type = building->Type;
	if (type->SuperWeapon != -1 || type->SuperWeapon2 != -1) {
		return 0;
	}
	return type->IsBaseDefense ? 2 : 1;
}

} // namespace

void Read_Power_General(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules || !CursorsRead) {
		Allowed = false;
		Delay = 45;
		IQ = -1;
		Default_Cursors();
		CursorsRead = true;
	}
	Allowed = ini->ReadBool("General", "TogglePowerAllowed", Allowed);
	Delay = ini->ReadInteger("General", "TogglePowerDelay", Delay);
	IQ = ini->ReadInteger("IQ", "TogglePower", IQ);
	Gamma1::Read_Cursor_Keys(ini, "General", "TogglePowerCursor.", Cursors[0]);
	Gamma1::Read_Cursor_Keys(ini, "General", "TogglePowerNoCursor.", Cursors[1]);
	// "The mini cursor on the radar map is not supported."
	for (DisplayClass::MouseCursor & cursor : Cursors) {
		cursor.MiniFrame = -1;
	}
}

void Add_Power_Command()
{
	if (!In_Series()) {
		return;
	}
	CommandClass * const command = new (std::nothrow) TogglePowerCommand;
	if (command != nullptr) {
		CommandClass::Array.AddItem(command);
	}
}

bool Toggle_Allowed()
{
	return In_Series() && Allowed;
}

int Toggle_Cursor(int action)
{
	if (!Toggle_Allowed() || (action != 0x21 && action != 0x22)) {
		return -1;
	}
	return action == 0x21 ? TogglePowerCursorId : TogglePowerNoCursorId;
}

DisplayClass::MouseCursor const * Toggle_Cursor_Data(int cursor)
{
	if (!Toggle_Allowed() || (cursor != TogglePowerCursorId && cursor != TogglePowerNoCursorId)) {
		return nullptr;
	}
	if (!CursorsRead) {
		Default_Cursors();
		CursorsRead = true;
	}
	return &Cursors[cursor == TogglePowerCursorId ? 0 : 1];
}

bool Shows_Power_Off(BuildingClass const * building)
{
	if (!In_Series() || building == nullptr || building->HasPower || building->Type == nullptr) {
		return false;
	}
	if (!(building->Type->Drain > 0 || building->Type->Powered)) {
		return false;
	}
	// Its owner and observers only.
	HouseClass const * const player = HouseClass::CurrentPlayer;
	return player != nullptr && (building->Owner == player || player == HouseClass::Observer);
}

int Marker_Shift(BuildingClass const * building, bool wrench)
{
	if (!Shows_Power_Off(building) || !building->IsBeingRepaired || Wrench_Hidden(building)) {
		return 0;
	}
	// Both shown: the wrench half its width to the left, the power-off
	// image half its width to the right (modelled).
	SHPStruct const * const shape = wrench ? BuildingClass::WrenchShape : BuildingClass::PowerOffShape;
	int const half = shape != nullptr ? shape->Width / 2 : 0;
	return wrench ? -half : half;
}

int Power_Update(HouseClass * house)
{
	if (!Toggle_Allowed() || house == nullptr || IQ < 0 || Delay < 0 || house->IsControlledByHuman()
		|| house->IQLevel2 < IQ) {
		return 0;
	}
	int const now = Unsorted::CurrentFrame;
	auto const found = NextCheck.find(house);
	if (found != NextCheck.end() && now < found->second) {
		return 0;
	}
	NextCheck[house] = now + Delay;
	// Not while drained or blacked out (a spy's, a force shield's).
	if (house->IsBeingDrained || house->PowerBlackoutTimer.GetTimeLeft() > 0) {
		return 0;
	}
	std::vector<BuildingClass *> buildings[3];
	for (int i = 0; i < house->Buildings.Count; ++i) {
		BuildingClass * const building = house->Buildings.Items[i];
		if (Toggleable(building)) {
			buildings[Rank(building)].push_back(building);
		}
	}
	int surplus = house->PowerOutput - house->PowerDrain;
	int changed = 0;
	if (surplus < 0) {
		// Off: super weapons first, base defences last.
		for (int rank = 0; rank < 3 && surplus < 0; ++rank) {
			for (BuildingClass * const building : buildings[rank]) {
				if (surplus >= 0) {
					break;
				}
				if (building->HasPower && building->Type->Drain > 0) {
					building->GoOffline();
					surplus += building->Type->Drain;
					++changed;
				}
			}
		}
	} else {
		// On again while the power lasts: base defences first.
		for (int rank = 2; rank >= 0; --rank) {
			for (BuildingClass * const building : buildings[rank]) {
				if (!building->HasPower && building->Type->Drain <= surplus) {
					building->GoOnline();
					surplus -= building->Type->Drain;
					++changed;
				}
			}
		}
	}
	return changed;
}

void Reset_Power()
{
	Allowed = false;
	Delay = 45;
	IQ = -1;
	CursorsRead = false;
	NextCheck.clear();
}

} // namespace Gamma6
} // namespace Library
