// Library Delta 4 (Phobos 0.4): an animation's particle system (docs/
// LIBRARIES.md "Delta 4", "Attached particle system for animations");
// delta4.h.
//
// artmd.ini [Animation] AttachedSystem= (a ParticleSystem; only one that
// BehavesLike=Smoke): Anim_System, at the end of AnimClass's constructor,
// makes it as VoxelAnimClass makes its own (at the animation, aimed at its
// cell, owned by the animation, which it follows); at a Next= animation
// (AnimClass::Update) the system stays when the next type names the same
// one, else it ends and the next type's starts. Forget_Anim_System (the
// animation's destructor) ends it, as VoxelAnimClass's does.
// Modelled: a system that has already ended on its own is not made again.

#include "library/delta4.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "particle/particlesystemclass.h"
#include "particle/particlesystemtypeclass.h"
#include "platform/stricmp.h"
#include "runtime/gamenew.h"

#include <unordered_map>

namespace Library {
namespace Delta4 {

namespace {

struct AnimSystem
{
	ParticleSystemTypeClass * Type = nullptr;
	ParticleSystemClass * System = nullptr;
};

std::unordered_map<AnimTypeClass const *, ParticleSystemTypeClass *> systemKeys; // AttachedSystem=
std::unordered_map<AnimClass const *, AnimSystem> systems;

// Only a smoke system (BehavesLike=Smoke, 0) follows its owner.
ParticleSystemTypeClass * System_Of(AnimTypeClass const * type)
{
	if (type == nullptr || systemKeys.empty()) {
		return nullptr;
	}
	auto const found = systemKeys.find(type);
	return found != systemKeys.end() && found->second != nullptr && found->second->BehavesLike == 0 ? found->second
		: nullptr;
}

void End(AnimSystem const & entry)
{
	// Only a system still there (it may have ended on its own).
	if (entry.System != nullptr && ParticleSystemClass::Array.FindItemIndex(entry.System) != -1) {
		entry.System->UnInit();
	}
}

} // namespace

void Read_Anim_System(AnimTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "AttachedSystem")) {
		return;
	}
	char value[0x40];
	ini->ReadString(type->ID, "AttachedSystem", "", value, sizeof(value));
	if (value[0] == '\0' || Platform_Stricmp(value, "none") == 0) {
		systemKeys.erase(type);
		return;
	}
	systemKeys[type] = ParticleSystemTypeClass::FindOrAllocate(value);
}

void Anim_System(AnimClass * anim)
{
	if (!In_Series() || anim == nullptr) {
		return;
	}
	ParticleSystemTypeClass * const want = System_Of(anim->Type);
	auto const found = systems.find(anim);
	if (found != systems.end()) {
		if (found->second.Type == want) {
			return;
		}
		End(found->second);
		systems.erase(found);
	}
	if (want == nullptr) {
		return;
	}
	CoordStruct where;
	anim->GetCoords(&where);
	Point2D const leptons{where.X, where.Y};
	ParticleSystemClass * const system = GameNew<ParticleSystemClass>(want, where,
		static_cast<AbstractClass *>(MapClass::Instance.GetTargetCell(leptons)), static_cast<ObjectClass *>(anim),
		CoordStruct{0, 0, 0}, static_cast<HouseClass *>(nullptr));
	if (system != nullptr) {
		systems[anim] = AnimSystem{want, system};
	}
}

ParticleSystemClass * Anim_System_Of(AnimClass const * anim)
{
	if (systems.empty()) {
		return nullptr;
	}
	auto const found = systems.find(anim);
	return found != systems.end() ? found->second.System : nullptr;
}

void Forget_Anim_System(AnimClass const * anim)
{
	if (systems.empty()) {
		return;
	}
	auto const found = systems.find(anim);
	if (found == systems.end()) {
		return;
	}
	AnimSystem const entry = found->second;
	systems.erase(found);
	End(entry);
}

void Reset_Anim_Systems()
{
	systemKeys.clear();
	systems.clear();
}

} // namespace Delta4
} // namespace Library
