#include "particle/particlesystemclass.h"

// gamemd 0x6301A0 ParticleSystemClass::GetClassID(ClassID *) const
long ParticleSystemClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x0E272DC8, 0x11D19C0F, 0xA00009B7, 0xD1AFDD24.
	*id = ClassID{0x0E272DC8, 0x9C0F, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	return 0;
}

// gamemd 0x62FE60 ParticleSystemClass::IsDead() const
bool ParticleSystemClass::IsDead() const
{
	return TimeToDie && Particles.Count == 0;
}

// gamemd 0x6301E0 ParticleSystemClass::UnInit()
void ParticleSystemClass::UnInit()
{
	TimeToDie = true;
}
