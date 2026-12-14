#include "library/gamma7.h"

#include "library/library.h"

// Not game functions: library Gamma 7, Ares 0.9 to 0.B; gamma7.h.

namespace Library {
namespace Gamma7 {

bool In_Series()
{
	return Gamma_Series() >= 7;
}

void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini)
{
	Read_Manual_Keys(type, ini);
	Read_Tag_Keys(type, ini);
	Read_Unit_Keys(type, ini);
	Read_Reload_Keys(type, ini);
	Read_Crush_Keys(type, ini);
	Read_Missile_Keys(type, ini);
	Read_Emp_Keys(type, ini);
	Read_Passive_Keys(type, ini);
	Read_Assault_Keys(type, ini);
	Read_Reload_Rate(type, ini);
	Read_Payload_Keys(type, ini);
	Read_Saboteur_Keys(type, ini);
	Read_Name_Keys(type, ini);
	Read_Cash_Keys(type, ini);
	Read_Spy_Keys(type, ini);
	Read_Super_Buildings(type, ini);
	Read_Solid_Keys(type, ini);
	Read_Firestorm_Keys(type, ini);
	Read_Degrade_Keys(type, ini);
}

void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini)
{
	Read_Tag_Warhead(warhead, ini);
	Read_Unit_Warhead(warhead, ini);
	Read_Air_Warhead(warhead, ini);
	Read_Emp_Warhead(warhead, ini);
}

void Read_Weapon_Type(WeaponTypeClass const * weapon, INIClass * ini)
{
	Read_Ammo_Weapon(weapon, ini);
}

void Read_General(CCINIClass * ini)
{
	Read_Tag_General(ini);
	Read_Air_General(ini);
	Read_Disk_General(ini);
	Read_Cash_General(ini);
	Read_Alternates(ini);
	Read_Solid_General(ini);
	Read_Firestorm_General(ini);
	Read_Degrade_General(ini);
}

void Reset()
{
	Reset_Manual();
	Reset_Tags();
	Reset_Units();
	Reset_Ammo();
	Reset_Air();
	Reset_Crush();
	Reset_Missiles();
	Reset_Emp();
	Reset_Side_Themes();
	Reset_Disk();
	Reset_Passive();
	Reset_Assault();
	Reset_Fixes();
	Reset_Reload();
	Reset_Payload();
	Reset_Saboteurs();
	Reset_Names();
	Reset_Cash();
	Reset_Spy();
	Reset_Alternates();
	Reset_Supers();
	Reset_AI();
	Reset_Kinds();
	Reset_Facings();
	Reset_Solid();
	Reset_Firestorm();
	Reset_Degrade();
	Reset_List();
}

} // namespace Gamma7
} // namespace Library
