// TemporalClass: what the owner's weapon does when a techno goes away
// (wave 15b, upper range).

#include "temporal/temporalclass.h"

#include "techno/technoclass.h"

// gamemd 0x71AB60 TemporalClass::ForgetTechno(TechnoClass *) (?)
void TemporalClass::ForgetTechno(TechnoClass * techno)
{
	TechnoClass * const owner = Owner; // +0x24
	if (techno == owner) {
		if (Target != nullptr) { // +0x28
			LetGo(); // 0x71ABC0
			Target = nullptr;
		}
		return;
	}
	if (techno == Target) {
		Target = nullptr;
		PrevTemporal = nullptr;       // +0x44
		NextTemporal = nullptr;       // +0x40
		SourceSW = nullptr;           // +0x3C
		unknown_pointer_38 = nullptr; // +0x38
		if (owner != nullptr) {
			owner->EnterIdleMode(false, true); // slot 289
		}
	}
}
