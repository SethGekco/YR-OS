#include "particle/particleclass.h"

// gamemd 0x62D930 ParticleClass::GetClassID(CLSID *) const
long ParticleClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords at 0x7E9700: 0E272DCC, 11D19C0F, A00009B7, D1AFDD24.
	*id = ClassID{0x0E272DCCu, 0x9C0F, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	return 0;
}

// gamemd 0x62D6F0 ParticleClass::Mark(MarkType)
bool ParticleClass::Mark(MarkType mark)
{
	return ObjectClass::Mark(mark) != false; // 0x5F5850; test al, al; setne al
}
