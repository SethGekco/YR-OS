// Library Delta 4 (Phobos 0.4): who sees an animation (docs/LIBRARIES.md
// "Delta 4", "Animation visibility customization settings"); delta4.h.
//
// artmd.ini [Animation]:
// - VisibleTo= (all; an Affected House list): only those houses of the
//   animation's owner see it (Anim_Hidden, at the top of AnimClass::DrawIt;
//   purely a picture, its damage and the rest go on for all). The owner is
//   the house of the techno it is attached to, else the animation's own
//   house; with VisibleTo.ConsiderInvokerAsOwner=yes (no) the house of the
//   techno that invoked it (Delta 3's Invoker_House: a warhead's firer, a
//   dead vehicle), falling back the same way.
// - RestrictVisibilityIfCloaked= (no): attached to a cloaked techno the
//   player cannot see (its VisualCharacter 5), or an aircraft's Trailer=
//   while its aircraft is so (Trailer_Made, AircraftClass::Update), it is
//   not drawn.
// - DetachOnCloak= (yes): no keeps it on a techno that cloaks (Stays_On_
//   Cloak, AnimClass::PointerExpired while Gamma 5 notes the techno's
//   Disappear(false) as it cloaks; gamemd took every animation off).
// Modelled: the observer sees every animation; a house list naming no
// house hides it from all; a trailer whose aircraft is gone is drawn.

#include "library/delta4.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "library/delta3.h"
#include "library/gamma5.h"
#include "library/library.h"
#include "techno/technoclass.h"

#include <unordered_map>

namespace Library {
namespace Delta4 {

namespace {

struct VisibilityKeys
{
	int VisibleTo = Delta3::HousesAll; // VisibleTo= (a house mask)
	bool ByInvoker = false;            // VisibleTo.ConsiderInvokerAsOwner=
	bool Restrict = false;             // RestrictVisibilityIfCloaked=
	bool Detach = true;                // DetachOnCloak=
};

std::unordered_map<AnimTypeClass const *, VisibilityKeys> visibility;
std::unordered_map<AnimClass const *, TechnoClass const *> trailers; // a Trailer= and its aircraft

VisibilityKeys const * Keys_Of(AnimTypeClass const * type)
{
	if (visibility.empty() || type == nullptr) {
		return nullptr;
	}
	auto const found = visibility.find(type);
	return found != visibility.end() ? &found->second : nullptr;
}

TechnoClass const * Techno_Of(ObjectClass const * object)
{
	if (object == nullptr || (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
		return nullptr;
	}
	return static_cast<TechnoClass const *>(object);
}

} // namespace

void Read_Anim_Visibility(AnimTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	if (!ini->Exists(section, "VisibleTo") && !ini->Exists(section, "VisibleTo.ConsiderInvokerAsOwner")
		&& !ini->Exists(section, "RestrictVisibilityIfCloaked") && !ini->Exists(section, "DetachOnCloak")) {
		return;
	}
	VisibilityKeys & keys = visibility[type];
	char value[0x100];
	if (ini->ReadString(section, "VisibleTo", "", value, sizeof(value)) > 0) {
		int const mask = Delta3::House_Mask(value);
		if (mask >= 0) {
			keys.VisibleTo = mask;
		}
	}
	keys.ByInvoker = ini->ReadBool(section, "VisibleTo.ConsiderInvokerAsOwner", keys.ByInvoker);
	keys.Restrict = ini->ReadBool(section, "RestrictVisibilityIfCloaked", keys.Restrict);
	keys.Detach = ini->ReadBool(section, "DetachOnCloak", keys.Detach);
}

bool Anim_Hidden(AnimClass const * anim)
{
	if (!In_Series() || anim == nullptr) {
		return false;
	}
	VisibilityKeys const * const keys = Keys_Of(anim->Type);
	if (keys == nullptr || Observer_Watching()) {
		return false;
	}
	TechnoClass const * const attached = Techno_Of(anim->OwnerObject);
	if (keys->VisibleTo != Delta3::HousesAll) {
		HouseClass const * owner = nullptr;
		if (keys->ByInvoker) {
			owner = Delta3::Invoker_House(anim);
		} else {
			owner = attached != nullptr ? attached->Owner : anim->Owner;
		}
		if (!Delta3::House_Affected(keys->VisibleTo, owner, HouseClass::CurrentPlayer)) {
			return true;
		}
	}
	if (keys->Restrict) {
		TechnoClass const * cloaked = attached;
		if (cloaked == nullptr && !trailers.empty()) {
			auto const found = trailers.find(anim);
			cloaked = found != trailers.end() ? found->second : nullptr;
		}
		if (cloaked != nullptr && Text_Hidden(cloaked)) {
			return true;
		}
	}
	return false;
}

bool Stays_On_Cloak(AnimClass const * anim, AbstractClass const * object, bool removed)
{
	if (!In_Series() || anim == nullptr || removed || object == nullptr || !Gamma5::Is_Disappearing(object)) {
		return false;
	}
	VisibilityKeys const * const keys = Keys_Of(anim->Type);
	return keys != nullptr && !keys->Detach;
}

void Trailer_Made(AnimClass const * trailer, TechnoClass const * aircraft)
{
	if (!In_Series() || trailer == nullptr || aircraft == nullptr) {
		return;
	}
	VisibilityKeys const * const keys = Keys_Of(trailer->Type);
	if (keys != nullptr && keys->Restrict) {
		trailers[trailer] = aircraft;
	}
}

void Forget_Anim_Visibility(AnimClass const * anim)
{
	if (!trailers.empty()) {
		trailers.erase(anim);
	}
}

void Forget_Trailers(TechnoClass const * techno)
{
	for (auto entry = trailers.begin(); entry != trailers.end();) {
		if (entry->second == techno) {
			entry = trailers.erase(entry);
		} else {
			++entry;
		}
	}
}

void Reset_Anim_Visibility()
{
	visibility.clear();
	trailers.clear();
}

} // namespace Delta4
} // namespace Library
