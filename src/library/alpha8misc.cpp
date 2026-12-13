#include "library/alpha8.h"

#include "ini/iniclass.h"
#include "laserdraw/laserdrawclass.h"
#include "library/library.h"
#include "runtime/vectorclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <cstring>

// Not game functions: library Alpha 8's planes, laser width and Iron
// Curtain warheads (RockPatch_Docs_Adding_a_non_helicopter_plane.htm,
// RockPatch_Docs_Laser_Improvements.htm, RockPatch_Docs_WarheadTags.htm;
// alpha8.h).

namespace Library {
namespace Alpha8 {

namespace {

// A section's keys, by its ID; each kind of section in its own list (a
// weapon and a warhead may share a name).
struct Keys
{
	char ID[0x18 + 1];
	bool NormalPlane;
	int DescendProximity;
	int AscentSpeed;
	int LaserSize;
	bool IronCurtain;
};
DynamicVectorClass<Keys *> Planes;
DynamicVectorClass<Keys *> Weapons;
DynamicVectorClass<Keys *> Warheads;

Keys * Keys_Of(DynamicVectorClass<Keys *> const & list, char const * id)
{
	for (int index = 0; index < list.Count; ++index) {
		if (std::strcmp(list.Items[index]->ID, id) == 0) {
			return list.Items[index];
		}
	}
	return nullptr;
}

Keys * Keys_Made(DynamicVectorClass<Keys *> & list, char const * id)
{
	Keys * keys = Keys_Of(list, id);
	if (keys == nullptr) {
		keys = new Keys;
		std::memset(keys->ID, 0, sizeof(keys->ID));
		std::strncpy(keys->ID, id, sizeof(keys->ID) - 1);
		keys->NormalPlane = false;
		keys->DescendProximity = 0;
		keys->AscentSpeed = 0;
		keys->LaserSize = 0;
		keys->IronCurtain = false;
		list.AddItem(keys);
	}
	return keys;
}

Keys const * Series_Keys(DynamicVectorClass<Keys *> const & list, char const * id)
{
	if (list.Count == 0 || !In_Series()) {
		return nullptr;
	}
	return Keys_Of(list, id);
}

bool Has(INIClass * ini, char const * section, char const * key)
{
	char value[0x20];
	return ini->ReadString(section, key, "", value, sizeof(value)) != 0;
}

void Forget(DynamicVectorClass<Keys *> & list)
{
	for (int index = 0; index < list.Count; ++index) {
		delete list.Items[index];
	}
	list.Clear();
}

} // namespace

void Read_Plane_Type(TechnoTypeClass const * type, INIClass * ini)
{
	char const * const section = type->ID;
	if (Has(ini, section, "IsNormalPlane")) {
		Keys * const keys = Keys_Made(Planes, section);
		keys->NormalPlane = ini->ReadBool(section, "IsNormalPlane", keys->NormalPlane);
	}
	if (Has(ini, section, "DescendProximity")) {
		Keys * const keys = Keys_Made(Planes, section);
		keys->DescendProximity = ini->ReadInteger(section, "DescendProximity", keys->DescendProximity);
	}
	if (Has(ini, section, "AscentSpeed")) {
		Keys * const keys = Keys_Made(Planes, section);
		keys->AscentSpeed = ini->ReadInteger(section, "AscentSpeed", keys->AscentSpeed);
	}
}

bool Is_Normal_Plane(TechnoTypeClass const * type)
{
	Keys const * const keys = type != nullptr ? Series_Keys(Planes, type->ID) : nullptr;
	return keys != nullptr && keys->NormalPlane;
}

int Plane_Climb(TechnoTypeClass const * type, int wanted, int climb)
{
	Keys const * const keys = type != nullptr ? Series_Keys(Planes, type->ID) : nullptr;
	if (keys == nullptr || !keys->NormalPlane || keys->AscentSpeed <= 0) {
		return climb;
	}
	return wanted < keys->AscentSpeed ? wanted : keys->AscentSpeed;
}

int Plane_Flight_Level(TechnoTypeClass const * type, int level, int distance, bool gliding)
{
	Keys const * const keys = type != nullptr ? Series_Keys(Planes, type->ID) : nullptr;
	if (keys == nullptr || !keys->NormalPlane || level == 0) {
		return level;
	}
	int const full = type->GetFlightLevel();
	int const proximity = keys->DescendProximity;
	if (gliding && proximity > 0 && distance >= 0 && distance < proximity) {
		long long const lowered = static_cast<long long>(full) * distance / proximity;
		return lowered < 1 ? 1 : static_cast<int>(lowered);
	}
	return level < full ? full : level;
}

void Read_Weapon_Type(WeaponTypeClass const * weapon, INIClass * ini)
{
	char const * const section = weapon->ID;
	if (Has(ini, section, "LaserSize")) {
		Keys * const keys = Keys_Made(Weapons, section);
		keys->LaserSize = ini->ReadInteger(section, "LaserSize", keys->LaserSize);
	}
}

void Laser_Size(LaserDrawClass * laser, WeaponTypeClass const * weapon)
{
	if (laser == nullptr || weapon == nullptr || !weapon->IsHouseColor || !In_Series()) {
		return;
	}
	if (weapon->IsBigLaser) {
		// The prism tower's look with supporting prisms.
		laser->IsSupported = true;
		laser->Thickness = 5;
	}
	Keys const * const keys = Series_Keys(Weapons, weapon->ID);
	if (keys != nullptr && keys->LaserSize > 0) {
		laser->Thickness = keys->LaserSize;
	}
}

void Read_Warhead_Iron_Curtain(WarheadTypeClass const * warhead, INIClass * ini)
{
	char const * const section = warhead->ID;
	if (Has(ini, section, "IronCurtain")) {
		Keys * const keys = Keys_Made(Warheads, section);
		keys->IronCurtain = ini->ReadBool(section, "IronCurtain", keys->IronCurtain);
	}
}

bool Iron_Curtain_Warhead(WarheadTypeClass const * warhead)
{
	Keys const * const keys = warhead != nullptr ? Series_Keys(Warheads, warhead->ID) : nullptr;
	return keys != nullptr && keys->IronCurtain;
}

void Reset_Misc()
{
	Forget(Planes);
	Forget(Weapons);
	Forget(Warheads);
}

} // namespace Alpha8
} // namespace Library
