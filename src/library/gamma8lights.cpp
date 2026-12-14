// Library Gamma 8 (Ares 0.C): the lights' changes. Moving alpha lights
// (bugfixes/type2/movingalphalights) are off while the object is cloaked,
// disguised as a terrain object or below the surface; a spotlight
// (restored/spotlights) is kept while its object is cloaked, invisible
// while it is cloaked, deactivated, being warped out or burrowed; the
// spotlight's start height and AttachedTo= changes are Gamma 1's reader
// (gamma1type3.cpp); gamma8.h.

#include "library/gamma8.h"

#include "abstract/abstractclass.h"
#include "alphashape/alphashapeclass.h"
#include "object/objectclass.h"
#include "types/objecttypeclass.h"
#include "techno/technoclass.h"

namespace Library {
namespace Gamma8 {

namespace {

TechnoClass const * Techno_Of(ObjectClass const * object)
{
	if (object == nullptr || (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
		return nullptr;
	}
	return static_cast<TechnoClass const *>(object);
}

// Cloaked: the cloak finished (CloakState 2), not while it fades in or
// out.
bool Cloaked(TechnoClass const * techno)
{
	return techno->CloakState == 2;
}

} // namespace

bool Alpha_Light_Hidden(AlphaShapeClass const * shape)
{
	if (!In_Series() || shape == nullptr || shape->IsObjectGone) {
		return false;
	}
	TechnoClass const * const techno = Techno_Of(shape->AttachedTo);
	if (techno == nullptr) {
		return false;
	}
	if (Cloaked(techno)) {
		return true;
	}
	if (techno->IsDisguised() && techno->Disguise != nullptr
		&& techno->Disguise->WhatAmI() == AbstractType::TerrainType) {
		return true;
	}
	return techno->GetHeight() < 0;
}

bool Spotlight_Hidden(ObjectClass const * owner)
{
	if (!In_Series()) {
		return false;
	}
	TechnoClass const * const techno = Techno_Of(owner);
	if (techno == nullptr) {
		return false;
	}
	return Cloaked(techno) || techno->IsDeactivated() || techno->IsBeingWarpedOut() || techno->GetHeight() < 0;
}

bool Light_Outlasts_Cloak(ObjectClass const * owner, bool removed)
{
	if (!In_Series() || removed) {
		return false;
	}
	TechnoClass const * const techno = Techno_Of(owner);
	return techno != nullptr && techno->IsAlive && Cloaked(techno);
}

} // namespace Gamma8
} // namespace Library
