#include "library/gamma6.h"

#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "text/stricmp.h"
#include "types/weapontypeclass.h"

#include <cmath>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

// Not game functions: library Gamma 6, Ares 0.8's EMPulse super weapon
// (new/superweapons/types/empulse: Type=EMPulse, EMPulse.Cannons=,
// EMPulse.TargetSelf=, EMPulse.Linked=, EMPulse.PulseBall=,
// EMPulse.PulseDelay=, and SW.RangeMinimum=, SW.RangeMaximum=,
// SW.MaxCount= with its defaults); gamma6.h.

namespace Library {
namespace Gamma6 {

namespace {

// A Type=EMPulse weapon's keys (the page's defaults).
struct PulseKeys
{
	std::vector<std::string> Cannons; // empty: every EMPulseCannon=yes type
	bool TargetSelf = false;
	bool Linked = false;
	std::string Ball = "PULSBALL"; // empty: none
	int Delay = 32;
	int MaxCount = 1;      // below 0: unlimited
	double Minimum = 0.0;  // cells; 0: off; below 0: the Primary's MinimumRange
	double Maximum = -1.0; // cells; below 0: the Primary's Range
};
std::unordered_map<SuperWeaponTypeClass const *, PulseKeys> Pulses;

// The weapon each pulse cannon was last fired for.
std::unordered_map<TechnoClass const *, SuperWeaponTypeClass const *> Fired;

PulseKeys const & Keys_Of(SuperWeaponTypeClass const * type)
{
	static PulseKeys const defaults;
	auto const found = type != nullptr ? Pulses.find(type) : Pulses.end();
	return found != Pulses.end() ? found->second : defaults;
}

bool Live(ObjectClass const * object)
{
	return object != nullptr && object->IsAlive && !object->InLimbo && object->Health > 0;
}

WeaponTypeClass * Primary(BuildingClass * building)
{
	WeaponStruct * const slot = building->GetWeapon(0);
	return slot != nullptr ? slot->WeaponType : nullptr;
}

// The cells from the building's centre cell to `cell`.
double Cells_To(BuildingClass const * building, CellStruct const & cell)
{
	CoordStruct where;
	building->GetCoords(&where);
	double const dx = cell.X - where.X / 256;
	double const dy = cell.Y - where.Y / 256;
	return std::sqrt(dx * dx + dy * dy);
}

} // namespace

void Read_Pulse_Super(SuperWeaponTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		Pulses.erase(type);
	}
	char const * const section = type->ID;
	static char const * const keys[8] = {"EMPulse.Cannons", "EMPulse.TargetSelf", "EMPulse.Linked",
		"EMPulse.PulseBall", "EMPulse.PulseDelay", "SW.MaxCount", "SW.RangeMinimum", "SW.RangeMaximum"};
	bool any = false;
	for (char const * key : keys) {
		any = any || ini->Exists(section, key);
	}
	if (!any) {
		return;
	}
	PulseKeys & pulse = Pulses[type];
	char value[0x400];
	if (ini->Exists(section, "EMPulse.Cannons")) {
		ini->ReadString(section, "EMPulse.Cannons", "", value, sizeof(value));
		pulse.Cannons.clear();
		for (char * piece = std::strtok(value, ","); piece != nullptr; piece = std::strtok(nullptr, ",")) {
			while (*piece == ' ' || *piece == '\t') {
				++piece;
			}
			std::size_t length = std::strlen(piece);
			while (length > 0 && (piece[length - 1] == ' ' || piece[length - 1] == '\t')) {
				piece[--length] = '\0';
			}
			if (length != 0 && Game_stricmp(piece, "none") != 0) {
				pulse.Cannons.emplace_back(piece);
			}
		}
	}
	pulse.TargetSelf = ini->ReadBool(section, "EMPulse.TargetSelf", pulse.TargetSelf);
	pulse.Linked = ini->ReadBool(section, "EMPulse.Linked", pulse.Linked);
	if (ini->Exists(section, "EMPulse.PulseBall")) {
		ini->ReadString(section, "EMPulse.PulseBall", "", value, sizeof(value));
		pulse.Ball = Game_stricmp(value, "none") == 0 ? std::string() : std::string(value);
	}
	pulse.Delay = ini->ReadInteger(section, "EMPulse.PulseDelay", pulse.Delay);
	pulse.MaxCount = ini->ReadInteger(section, "SW.MaxCount", pulse.MaxCount);
	pulse.Minimum = ini->ReadDouble(section, "SW.RangeMinimum", pulse.Minimum);
	pulse.Maximum = ini->ReadDouble(section, "SW.RangeMaximum", pulse.Maximum);
}

bool Is_Pulse(SuperWeaponTypeClass const * type)
{
	return In_Series() && type != nullptr && Gamma1::New_Kind(type) == 6;
}

bool Pulse_Cannon(SuperWeaponTypeClass const * type, BuildingClass * building, HouseClass const * firer)
{
	if (!Is_Pulse(type) || !Live(building) || building->Owner != firer || building->Type == nullptr
		|| Primary(building) == nullptr) {
		return false;
	}
	PulseKeys const & keys = Keys_Of(type);
	if (keys.Cannons.empty()) {
		return building->Type->EMPulseCannon;
	}
	for (std::string const & name : keys.Cannons) {
		if (Game_stricmp(name.c_str(), building->Type->ID) == 0) {
			return true;
		}
	}
	return false;
}

bool Pulse_In_Range(SuperWeaponTypeClass const * type, BuildingClass * building, CellStruct const & cell)
{
	WeaponTypeClass const * const weapon = Primary(building);
	if (weapon == nullptr) {
		return false;
	}
	PulseKeys const & keys = Keys_Of(type);
	double const minimum = keys.Minimum < 0.0 ? weapon->MinimumRange / 256.0 : keys.Minimum;
	double const maximum = keys.Maximum < 0.0 ? weapon->Range / 256.0 : keys.Maximum;
	double const distance = Cells_To(building, cell);
	if (minimum > 0.0 && distance < minimum) {
		return false;
	}
	// A Range=-2 weapon (-512 leptons) reaches everything.
	return (keys.Maximum < 0.0 && weapon->Range == -512) || distance <= maximum;
}

std::vector<BuildingClass *> Pulse_Cannons(SuperWeaponTypeClass const * type, HouseClass * firer, CellStruct const & cell)
{
	std::vector<BuildingClass *> cannons;
	if (!Is_Pulse(type) || firer == nullptr) {
		return cannons;
	}
	PulseKeys const & keys = Keys_Of(type);
	std::vector<BuildingClass *> eligible;
	bool linked = false;
	for (int i = 0; i < firer->Buildings.Count; ++i) {
		BuildingClass * const building = firer->Buildings.Items[i];
		if (!Pulse_Cannon(type, building, firer)) {
			continue;
		}
		eligible.push_back(building);
		bool const reaches = keys.TargetSelf || Pulse_In_Range(type, building, cell);
		linked = linked || (keys.Linked && reaches);
		if (reaches) {
			cannons.push_back(building);
		}
	}
	if (linked) {
		cannons = eligible;
	}
	if (keys.MaxCount >= 0 && cannons.size() > static_cast<std::size_t>(keys.MaxCount)) {
		cannons.resize(static_cast<std::size_t>(keys.MaxCount));
	}
	return cannons;
}

bool Pulse_Out_Of_Range(SuperWeaponTypeClass const * type, HouseClass const * firer, CellStruct const & cell)
{
	if (!Is_Pulse(type) || Keys_Of(type).TargetSelf) {
		return false;
	}
	return Pulse_Cannons(type, const_cast<HouseClass *>(firer), cell).empty();
}

int Launch_Pulse(SuperClass * super, CellStruct const & cell)
{
	if (super == nullptr || super->Owner == nullptr || !Is_Pulse(super->Type)) {
		return 0;
	}
	PulseKeys const & keys = Keys_Of(super->Type);
	std::vector<BuildingClass *> const cannons = Pulse_Cannons(super->Type, super->Owner, cell);
	int fired = 0;
	for (BuildingClass * const cannon : cannons) {
		WeaponTypeClass * const weapon = Primary(cannon);
		if (keys.TargetSelf) {
			// One bullet of the Primary detonated on the cannon at once, as
			// a death weapon goes off (TechnoClass::FireDeathWeapon); it
			// harms the cannon only with DamageSelf=yes.
			if (weapon->Projectile == nullptr) {
				continue;
			}
			BulletClass * const bullet = weapon->Projectile->CreateBullet(cannon, cannon, weapon->Damage, weapon->Warhead,
				0, weapon->Bright);
			if (bullet != nullptr) {
				bullet->SetWeaponType(weapon);
				bullet->Limbo();
				CoordStruct where;
				bullet->Detonate(*cannon->GetCoords(&where));
				bullet->Release();
			}
		} else if (cannon->Type->EMPulseCannon) {
			// gamemd's pulse cannon (BuildingClass::Mission_Missile at the
			// house's EMPTarget), with this weapon's ball and delay.
			super->Owner->EMPTarget = cell;
			Fired[cannon] = super->Type;
			cannon->QueueMission(Mission::Missile, false);
			cannon->NextMission();
		} else {
			// Any other building fires its Primary, uncharged.
			cannon->Fire(MapClass::Instance.GetCellAt(cell), 0);
		}
		++fired;
	}
	return fired;
}

AnimTypeClass * Pulse_Ball(BuildingClass const * cannon)
{
	auto const found = cannon != nullptr ? Fired.find(cannon) : Fired.end();
	std::string const name = found != Fired.end() ? Keys_Of(found->second).Ball : std::string("PULSBALL");
	if (name.empty()) {
		return nullptr;
	}
	int const index = AnimTypeClass::FindIndexUnlessNone(name.c_str());
	return index >= 0 ? AnimTypeClass::ArrayItems[index] : nullptr;
}

int Pulse_Delay(BuildingClass const * cannon)
{
	auto const found = cannon != nullptr ? Fired.find(cannon) : Fired.end();
	return found != Fired.end() ? Keys_Of(found->second).Delay : 32;
}

void Forget_Pulse(TechnoClass const * techno)
{
	if (!Fired.empty()) {
		Fired.erase(techno);
	}
}

void Reset_Pulse()
{
	Pulses.clear();
	Fired.clear();
}

} // namespace Gamma6
} // namespace Library
