// Library Delta 6 (Phobos 0.5): Berzerk (Psychedelic=) duration stacking;
// delta6.h.
//
// [CombatDamage] Psychedelic.StackingMode= (override) and a warhead's own
// (over it): how a Psychedelic=yes hit's duration meets the berzerk time a
// techno still has (TechnoClass::ReceiveDamage, BerzerkDurationLeft):
// override, the new one (gamemd); setifzero, the new one only if the techno
// is not berzerk; min and max, the shorter and the longer; add and
// subtract, the sum and the difference; multiply, the product; divide, the
// quotient (no change when the new duration is 0).
//
// Modelled: a techno that is not berzerk takes the new duration in every
// mode (there is nothing to stack with); a difference below 0 is 0, which
// ends the berzerk at the techno's next update; an unknown name keeps the
// value read before.
//
// Before Delta 6 none of the keys is read and gamemd's rules hold.

#include "library/delta6.h"

#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "platform/stricmp.h"
#include "types/warheadtypeclass.h"

#include <climits>
#include <cstring>
#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

enum class Stacking { Override, SetIfZero, Min, Max, Add, Subtract, Multiply, Divide };

std::unordered_map<WarheadTypeClass const *, Stacking> warheads; // Psychedelic.StackingMode= when given
Stacking stackingGeneral = Stacking::Override;                   // [CombatDamage] Psychedelic.StackingMode=

bool Read_Mode(INIClass * ini, char const * section, Stacking & mode)
{
	char value[64];
	if (ini->ReadString(section, "Psychedelic.StackingMode", "", value, sizeof value) <= 0) {
		return false;
	}
	char * text = value;
	while (*text == ' ' || *text == '\t') {
		++text;
	}
	std::size_t length = std::strlen(text);
	while (length > 0 && (text[length - 1] == ' ' || text[length - 1] == '\t')) {
		text[--length] = '\0';
	}
	static struct
	{
		char const * Name;
		Stacking Mode;
	} const names[] = {{"override", Stacking::Override}, {"setifzero", Stacking::SetIfZero}, {"min", Stacking::Min},
		{"max", Stacking::Max}, {"add", Stacking::Add}, {"subtract", Stacking::Subtract},
		{"multiply", Stacking::Multiply}, {"divide", Stacking::Divide}};
	for (auto const & entry : names) {
		if (Platform_Stricmp(text, entry.Name) == 0) {
			mode = entry.Mode;
			return true;
		}
	}
	return false;
}

int Clamped(long long value)
{
	if (value < 0) {
		return 0;
	}
	return value > INT_MAX ? INT_MAX : static_cast<int>(value);
}

} // namespace

void Read_Berzerk_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	Read_Mode(ini, "CombatDamage", stackingGeneral);
}

void Read_Berzerk_Warhead(WarheadTypeClass * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	auto const found = warheads.find(warhead);
	Stacking mode = found != warheads.end() ? found->second : stackingGeneral;
	if (Read_Mode(ini, warhead->ID, mode)) {
		warheads[warhead] = mode;
	}
}

int Berzerk_Stack(WarheadTypeClass const * warhead, bool berzerk, int left, int duration)
{
	if (!In_Series() || !berzerk) {
		return duration;
	}
	Stacking mode = stackingGeneral;
	if (!warheads.empty()) {
		auto const found = warheads.find(warhead);
		if (found != warheads.end()) {
			mode = found->second;
		}
	}
	switch (mode) {
	case Stacking::Override:
		return duration;
	case Stacking::SetIfZero:
		return left > 0 ? left : duration;
	case Stacking::Min:
		return left < duration ? left : duration;
	case Stacking::Max:
		return left > duration ? left : duration;
	case Stacking::Add:
		return Clamped(static_cast<long long>(left) + duration);
	case Stacking::Subtract:
		return Clamped(static_cast<long long>(left) - duration);
	case Stacking::Multiply:
		return Clamped(static_cast<long long>(left) * duration);
	case Stacking::Divide:
		return duration == 0 ? left : Clamped(left / duration);
	}
	return duration;
}

void Reset_Berzerk()
{
	warheads.clear();
	stackingGeneral = Stacking::Override;
}

} // namespace Delta6
} // namespace Library
