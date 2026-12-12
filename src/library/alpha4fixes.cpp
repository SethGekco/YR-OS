#include "library/alpha4.h"

#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/alpha1.h"
#include "library/alpha2.h"
#include "library/alpha3.h"
#include "library/alpha5.h"
#include "library/library.h"
#include "rules/nametables.h"
#include "super/superweapontypeclass.h"

#include <cstring>

// Not game functions: library Alpha 4's fixes and random map changes
// (alpha4.h).

namespace Library {
namespace Alpha4 {

namespace {

bool In_Series()
{
	return Alpha_Series() >= 4;
}

// rmgmd.ini [General] PlaceUrbanAreas=, as last read.
bool PlaceUrban = false;

} // namespace

bool Super_Anim_Match(SuperWeaponTypeClass const * type, int superWeapon)
{
	if (type == nullptr || superWeapon == -1 || !In_Series() || type->ArrayIndex != superWeapon) {
		return false;
	}
	// A clone of any series (gamemd's kinds keep gamemd's match).
	return Alpha1::Para_Drop_Clone(type) != nullptr || Alpha2::Is_Dominator_Clone(type) || Alpha2::Is_Nuke_Clone(type)
		|| Alpha3::Is_Clone(type) || Is_Clone(type) || Alpha5::Is_Clone(type);
}

bool Read_Owners(INIClass * ini, char const * section, unsigned * owners)
{
	if (!In_Series()) {
		return false;
	}
	// gamemd's reader (INIClass::ReadHouseTypesList) with room for about
	// 50 names (0x80 bytes there).
	char buffer[0x200];
	if (ini->ReadString(section, "Owner", "", buffer, sizeof(buffer)) == 0) {
		return true;
	}
	unsigned houses = 0;
	for (char * piece = std::strtok(buffer, ","); piece != nullptr; piece = std::strtok(nullptr, ",")) {
		houses |= NameTables::HouseTypeBit(piece);
	}
	*owners = houses;
	return true;
}

bool Archipelago_Offered()
{
	return In_Series();
}

bool Urban_Withdrawn()
{
	return In_Series();
}

void Read_Generator_Rules(CCINIClass * ini)
{
	PlaceUrban = ini->ReadBool("General", "PlaceUrbanAreas", false);
}

bool Place_Urban_Areas(int mapType)
{
	return In_Series() && PlaceUrban && mapType == 3;
}

} // namespace Alpha4
} // namespace Library
