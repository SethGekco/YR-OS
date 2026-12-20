// Library Delta 6 (Phobos 0.5): "Customize the damage taken when falling
// from a bridge"; delta6.h.
//
// A foot dropped as a bomb (a bridge that collapses under it, walking off
// a broken bridge, a hover pushed under the water) takes its whole health
// as [CombatDamage] C4Warhead damage, ignoring defenses, when it lands
// (ObjectClass::Update). With Delta 6 a techno takes its type's
// FallingDownDamage= ([CombatDamage]'s when not given, 1.0), or
// FallingDownDamage.Water= (FallingDownDamage when not given) when it
// lands on a water cell. "An integer or a percentage" (Phobos's page): a
// value ending in %, or written with a decimal point or an exponent, is a
// share: positive, of the type's Strength (1.0, 100%: the whole of it, so
// the default kills as gamemd's damage does); negative, of the techno's
// current health (-50%: half of what it has left). A whole number is that
// many points (a negative one heals, as negative damage does in the game).
// FallingDownDamage.AllowEMP= ([CombatDamage]'s, yes) no: a techno under
// EMP takes gamemd's damage (modelled; the page does not say). The
// warhead and the rest of the call are gamemd's. A techno that lives
// through its landing is no longer a dropped bomb (modelled: gamemd
// never had one live, and a later death would be counted as a bomb's
// splash).
//
// The page does not say how a whole number and a share are told apart;
// the decimal point is the guess that keeps the documented default (1.0)
// gamemd's.

#include "library/delta6.h"

#include "abstract/abstractclass.h"
#include "cell/cellclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <cctype>
#include <cstring>
#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

// A FallingDownDamage= value.
struct Fall_Value
{
	bool Share = true;
	double Value = 1.0;
};

struct Fall_Keys
{
	bool HasDamage = false;
	Fall_Value Damage; // FallingDownDamage=
	bool HasWater = false;
	Fall_Value Water; // FallingDownDamage.Water=
	bool HasEmp = false;
	bool AllowEmp = true; // FallingDownDamage.AllowEMP=
};

Fall_Value fallGeneral;  // [CombatDamage] FallingDownDamage=
bool allowEmpGeneral = true; // [CombatDamage] FallingDownDamage.AllowEMP=
std::unordered_map<TechnoTypeClass const *, Fall_Keys> fallTypes;

// Reads `key` into `value`; false when not given or not a number.
bool Read_Fall_Value(INIClass * ini, char const * section, char const * key, Fall_Value & value)
{
	char text[64];
	if (ini->ReadString(section, key, "", text, sizeof(text)) <= 0) {
		return false;
	}
	char const * start = text;
	while (*start == ' ' || *start == '\t') {
		++start;
	}
	char * end = nullptr;
	double const number = Delta_Number(start, &end);
	if (end == start) {
		return false;
	}
	char const * rest = end;
	while (*rest == ' ' || *rest == '\t') {
		++rest;
	}
	if (*rest == '%') {
		value = Fall_Value{true, number / 100.0};
		return true;
	}
	bool share = false;
	for (char const * at = start; at < end; ++at) {
		share = share || *at == '.' || *at == 'e' || *at == 'E';
	}
	value = Fall_Value{share, number};
	return true;
}

} // namespace

void Read_Fall_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	Read_Fall_Value(ini, "CombatDamage", "FallingDownDamage", fallGeneral);
	allowEmpGeneral = ini->ReadBool("CombatDamage", "FallingDownDamage.AllowEMP", allowEmpGeneral);
}

void Read_Fall_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	auto const found = fallTypes.find(type);
	Fall_Keys keys = found != fallTypes.end() ? found->second : Fall_Keys{};
	bool given = false;
	if (Read_Fall_Value(ini, section, "FallingDownDamage", keys.Damage)) {
		keys.HasDamage = given = true;
	}
	if (Read_Fall_Value(ini, section, "FallingDownDamage.Water", keys.Water)) {
		keys.HasWater = given = true;
	}
	if (ini->Exists(section, "FallingDownDamage.AllowEMP")) {
		keys.AllowEmp = ini->ReadBool(section, "FallingDownDamage.AllowEMP", keys.HasEmp ? keys.AllowEmp : allowEmpGeneral);
		keys.HasEmp = given = true;
	}
	if (given) {
		fallTypes[type] = keys;
	}
}

int Fall_Damage(ObjectClass * object, int gamemd)
{
	if (!In_Series() || object == nullptr
		|| (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
		return gamemd;
	}
	TechnoClass * const techno = static_cast<TechnoClass *>(object);
	TechnoTypeClass * const type = techno->GetTechnoType();
	if (type == nullptr) {
		return gamemd;
	}
	auto const found = fallTypes.find(type);
	Fall_Keys const * const keys = found != fallTypes.end() ? &found->second : nullptr;
	bool const allowEmp = keys != nullptr && keys->HasEmp ? keys->AllowEmp : allowEmpGeneral;
	if (!allowEmp && techno->IsUnderEMP()) {
		return gamemd;
	}
	Fall_Value value = keys != nullptr && keys->HasDamage ? keys->Damage : fallGeneral;
	CellClass const * const cell = MapClass::Instance.GetTargetCell(Point2D{techno->Location.X, techno->Location.Y});
	if (cell != nullptr && cell->Land == LandType::Water && keys != nullptr && keys->HasWater) {
		value = keys->Water;
	}
	if (!value.Share) {
		return static_cast<int>(value.Value);
	}
	if (value.Value < 0.0) {
		return static_cast<int>(-value.Value * techno->Health);
	}
	return static_cast<int>(value.Value * type->Strength);
}

void Fall_Survived(ObjectClass * object)
{
	if (In_Series() && object != nullptr
		&& (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0
		&& object->IsAlive && object->Health > 0) {
		object->IsABomb = false;
	}
}

void Reset_Fall()
{
	fallGeneral = Fall_Value{};
	allowEmpGeneral = true;
	fallTypes.clear();
}

} // namespace Delta6
} // namespace Library
