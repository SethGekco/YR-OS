// Library Gamma 7 (Ares 0.A): EMP sparkles; gamma7.h. [TechnoType]
// EMP.Sparkles=, [Warhead] EMP.Sparkles= (restored/emp, "Sparkles
// Animation").

#include "library/gamma7.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "ini/iniclass.h"
#include "rules/rulesclass.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "text/stricmp.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"

#include <unordered_map>

namespace Library {
namespace Gamma7 {

namespace {

std::unordered_map<void const *, AnimTypeClass *> Sparkles; // a type's or warhead's: null for none
std::unordered_map<int, AnimTypeClass *> Playing;            // by UniqueID: the type played

void Read_Sparkles(void const * owner, char const * section, INIClass * ini)
{
	char value[0x40];
	if (ini->ReadString(section, "EMP.Sparkles", "", value, sizeof value) == 0) {
		return;
	}
	Sparkles[owner] = Game_stricmp(value, "none") == 0 ? nullptr : AnimTypeClass::FindOrAllocate(value);
}

} // namespace

void Read_Emp_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (In_Series() && type != nullptr && ini != nullptr) {
		Read_Sparkles(type, type->ID, ini);
	}
}

void Read_Emp_Warhead(WarheadTypeClass const * warhead, INIClass * ini)
{
	if (In_Series() && warhead != nullptr && ini != nullptr) {
		Read_Sparkles(warhead, warhead->ID, ini);
	}
}

AnimTypeClass * Emp_Sparkles_Type(TechnoClass const * techno, WarheadTypeClass const * warhead)
{
	if (!In_Series() || techno == nullptr) {
		return nullptr;
	}
	if (warhead != nullptr) {
		auto const found = Sparkles.find(warhead);
		if (found != Sparkles.end() && found->second != nullptr) {
			return found->second; // the warhead's, when set
		}
	}
	auto const found = Sparkles.find(techno->GetTechnoType());
	if (found != Sparkles.end()) {
		return found->second; // the type's (none allowed)
	}
	return RulesClass::Instance != nullptr ? RulesClass::Instance->EMPulseSparkles : nullptr;
}

void Emp_Sparkle(TechnoClass * techno, WarheadTypeClass const * warhead)
{
	AnimTypeClass * const type = Emp_Sparkles_Type(techno, warhead);
	if (type == nullptr || Playing.count(techno->UniqueID) != 0) {
		return;
	}
	// Gamma 1's start (0 to 25 frames late), looping until the object
	// wakes.
	int const delay = ScenarioClass::Instance->Random.RandomRanged(0, 25);
	CoordStruct coords;
	techno->GetCoords(&coords);
	AnimClass * const sparkles = GameNew<AnimClass>(type, coords, delay, 0xFF, 0x600u, 0, false);
	if (sparkles != nullptr) {
		sparkles->SetOwnerObject(techno);
		Playing[techno->UniqueID] = type;
	}
}

void Emp_Sparkle_End(TechnoClass const * techno)
{
	if (techno == nullptr || Playing.empty()) {
		return;
	}
	auto const found = Playing.find(techno->UniqueID);
	if (found == Playing.end()) {
		return;
	}
	AnimTypeClass * const type = found->second;
	Playing.erase(found);
	for (int i = 0; i < AnimClass::Array.Count; ++i) {
		AnimClass * const anim = AnimClass::Array.Items[i];
		if (anim != nullptr && anim->OwnerObject == techno && anim->Type == type) {
			anim->RemainingIterations = 0; // the loop finishes
		}
	}
}

void Reset_Emp()
{
	Sparkles.clear();
	Playing.clear();
}

} // namespace Gamma7
} // namespace Library
