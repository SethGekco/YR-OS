#include "particle/particlesystemtypeclass.h"

// gamemd 0x6447A0 ParticleSystemTypeClass::GetClassID(CLSID *) const
long ParticleSystemTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords at 0x7E96D0: 703E044A, 11D20FB1, 60007281, B55B0508.
	*id = ClassID{0x703E044Au, 0x0FB1, 0x11D2, {0x81, 0x72, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}
