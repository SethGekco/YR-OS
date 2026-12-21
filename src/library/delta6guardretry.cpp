// Library Delta 6 (Phobos 0.5): an armed building's guard retry delay;
// delta6.h.
//
// [General] BuildingGuardRetryDelay= and [BuildingType] GuardRetryDelay=
// (frames: one number, or "low,high" for a number in that range from the
// scenario's numbers; the type's over [General]'s): an armed building on
// guard (BuildingClass::Mission_Guard) waits that long before it looks
// again, instead of gamemd's [Guard] AARate= minutes as frames plus 0 to 2.
// Not given: gamemd's.

#include "library/delta6.h"

#include "buildingtype/buildingtypeclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "scenario/scenarioclass.h"

#include <cstdlib>
#include <cstring>
#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

struct Range
{
	bool Given = false;
	int Low = 0;
	int High = 0;
};

Range general; // [General] BuildingGuardRetryDelay=
std::unordered_map<TechnoTypeClass const *, Range> types; // GuardRetryDelay= (a BuildingType's)

void Read_Range(INIClass * ini, char const * section, char const * key, Range & range)
{
	char value[0x40];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return;
	}
	range.Given = true;
	range.Low = static_cast<int>(std::strtol(value, nullptr, 10));
	char const * const comma = std::strchr(value, ',');
	range.High = comma != nullptr ? static_cast<int>(std::strtol(comma + 1, nullptr, 10)) : range.Low;
	if (range.High < range.Low) {
		int const low = range.High;
		range.High = range.Low;
		range.Low = low;
	}
}

} // namespace

void Read_Guard_Retry_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	Read_Range(ini, "General", "BuildingGuardRetryDelay", general);
}

void Read_Guard_Retry_Techno(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "GuardRetryDelay")) {
		return;
	}
	Read_Range(ini, type->ID, "GuardRetryDelay", types[type]);
}

bool Guard_Retry_Delay(BuildingTypeClass const * type, int * delay)
{
	if (!In_Series()) {
		return false;
	}
	auto const found = types.find(static_cast<TechnoTypeClass const *>(type));
	Range const & range = found != types.end() && found->second.Given ? found->second : general;
	if (!range.Given) {
		return false;
	}
	*delay = range.High > range.Low && ScenarioClass::Instance != nullptr
		? ScenarioClass::Instance->Random.RandomRanged(range.Low, range.High) : range.Low;
	return true;
}

void Reset_Guard_Retry()
{
	general = Range{};
	types.clear();
}

} // namespace Delta6
} // namespace Library
