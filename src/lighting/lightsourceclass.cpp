#include "lighting/lightsourceclass.h"

#include "runtime/fpu.h"

DynamicVectorClass<LightSourceClass *> LightSourceClass::Array;

// gamemd 0x554760 LightSourceClass::LightSourceClass(int, int, int, int, int, int, int, int)
LightSourceClass::LightSourceClass(int x, int y, int z, int visibility, int intensity, int red, int green, int blue)
{
	LightIntensity = intensity;
	LightTint[0] = red;
	LightTint[1] = green;
	LightTint[2] = blue;
	DetailLevel = 2;
	Location.X = x;
	Location.Y = y;
	Location.Z = z;
	LightVisibility = visibility;
	Activated = false;
	Array.AddItem(this); // inlined in the original
}

// gamemd 0x555080 LightSourceClass::GetClassID(ClassID *) const
long LightSourceClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords 0x6F9C48F0, 0x11D21207, 0x60007481, 0xB55B0508.
	*id = ClassID{0x6F9C48F0, 0x1207, 0x11D2, {0x81, 0x74, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

// gamemd 0x555070 LightSourceClass::ComputeCRC(CRCEngine &) const
void LightSourceClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc);
}

// w7b vector instantiations. The executable holds these members of the
// vector templates as functions of their own next to LightSourceClass; each
// is, instruction for instruction after renaming, the template body
// converted in runtime/vectorclass.h (SetCapacity 0x40B9A0 / 0x477E10,
// Clear 0x477D20 / 0x40B640, FindItemIndex 0x40BB90, the constructor
// 0x477BE0), compared mechanically on the pseudocode.
// gamemd 0x555300 VectorClass<LightSourceClass *>::SetCapacity(int, LightSourceClass * *)
template bool VectorClass<LightSourceClass *>::SetCapacity(int, LightSourceClass * *);
// gamemd 0x5553B0 VectorClass<LightSourceClass *>::Clear()
template void VectorClass<LightSourceClass *>::Clear();
// gamemd 0x555440 DynamicVectorClass<LightSourceClass *>::SetCapacity(int, LightSourceClass * *)
template bool DynamicVectorClass<LightSourceClass *>::SetCapacity(int, LightSourceClass * *);
// gamemd 0x555200 DynamicVectorClass<LightSourceClass *>::Clear()
template void DynamicVectorClass<LightSourceClass *>::Clear();
// gamemd 0x5554F0 DynamicVectorClass<LightSourceClass *>::FindItemIndex(LightSourceClass * const &) const
template int DynamicVectorClass<LightSourceClass *>::FindItemIndex(LightSourceClass * const &) const;
// gamemd 0x555560 VectorClass<LightSourceClass::PendingCellClass *>::SetCapacity(int, LightSourceClass::PendingCellClass * *)
template bool VectorClass<LightSourceClass::PendingCellClass *>::SetCapacity(int, LightSourceClass::PendingCellClass * *);
// gamemd 0x555610 VectorClass<LightSourceClass::PendingCellClass *>::Clear()
template void VectorClass<LightSourceClass::PendingCellClass *>::Clear();
// gamemd 0x5556A0 DynamicVectorClass<LightSourceClass::PendingCellClass *>::SetCapacity(int, LightSourceClass::PendingCellClass * *)
template bool DynamicVectorClass<LightSourceClass::PendingCellClass *>::SetCapacity(int, LightSourceClass::PendingCellClass * *);
// gamemd 0x555260 DynamicVectorClass<LightSourceClass::PendingCellClass *>::Clear()
template void DynamicVectorClass<LightSourceClass::PendingCellClass *>::Clear();
// gamemd 0x555750 DynamicVectorClass<LightSourceClass::PendingCellClass *>::FindItemIndex(LightSourceClass::PendingCellClass * const &) const
template int DynamicVectorClass<LightSourceClass::PendingCellClass *>::FindItemIndex(LightSourceClass::PendingCellClass * const &) const;

// gamemd 0x5558E0 Lighting::NormalizeTint(int *, int *, int *, int *, int *) (?)
void Lighting::NormalizeTint(int * scale, int * intensity, int * red, int * green, int * blue)
{
	// Zero for anything not above zero, then at most 2000.
	*red = *red <= 0 ? 0 : *red;
	*green = *green <= 0 ? 0 : *green;
	*blue = *blue <= 0 ? 0 : *blue;
	*red = *red >= 2000 ? 2000 : *red;
	*green = *green >= 2000 ? 2000 : *green;
	*blue = *blue >= 2000 ? 2000 : *blue;

	*scale = 0x10000;
	int const r = *red;
	int const g = *green;
	if (!(r == 1000 && g == 1000 && *blue == 1000)) {
		bool neutral = false;
		if (g <= r && r >= *blue) {
			// Red leads. component * 65536.0 (0x7ED088) * 0.001 (0x7E3818),
			// each product chopped as the x87 does.
			double const product = FPU::Chop_Multiply(static_cast<double>(r) * 65536.0, 0.001);
			*scale = FPU::Ftol(product);
			if (*scale < 0x42) {
				neutral = true;
			} else {
				*red = 1000;
				// Divided by the product itself, not by the truncated scale.
				*green = FPU::Ftol(FPU::Chop_Divide(static_cast<double>(*green) * 65536.0, product));
				*blue = FPU::Ftol(FPU::Chop_Divide(static_cast<double>(*blue) * 65536.0, product));
			}
		} else if (g > r && g >= *blue) {
			// Green leads.
			*scale = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(g) * 65536.0, 0.001));
			if (*scale < 0x42) {
				neutral = true;
			} else {
				*green = 1000;
				*red = FPU::Ftol(FPU::Chop_Divide(static_cast<double>(*red) * 65536.0, static_cast<double>(*scale)));
				*blue = FPU::Ftol(FPU::Chop_Divide(static_cast<double>(*blue) * 65536.0, static_cast<double>(*scale)));
			}
		} else {
			// Blue leads.
			*scale = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(*blue) * 65536.0, 0.001));
			if (*scale < 0x42) {
				neutral = true;
			} else {
				*blue = 1000;
				*red = FPU::Ftol(FPU::Chop_Divide(static_cast<double>(*red) * 65536.0, static_cast<double>(*scale)));
				*green = FPU::Ftol(FPU::Chop_Divide(static_cast<double>(*green) * 65536.0, static_cast<double>(*scale)));
			}
		}
		if (neutral) {
			*scale = 0x10000;
			*red = 1000;
			*green = 1000;
			*blue = 1000;
			*intensity = 0;
		} else {
			// A signed 32-bit product, shifted down arithmetically.
			*intensity = static_cast<int>(static_cast<unsigned>(*scale) * static_cast<unsigned>(*intensity)) >> 16;
		}
	}
	if (*intensity >= 2000) {
		*intensity = 2000;
	}
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for LightSourceClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x555780 VectorClass<LightSourceClass *>::~VectorClass() (deleting)
// gamemd 0x5557D0 DynamicVectorClass<LightSourceClass *>::~DynamicVectorClass() (deleting)
template VectorClass<LightSourceClass *>::~VectorClass();
// gamemd 0x5552C0 VectorClass<LightSourceClass *>::operator==(VectorClass<LightSourceClass *> const &) const
template bool VectorClass<LightSourceClass *>::operator==(VectorClass<LightSourceClass *> const &) const;
// gamemd 0x5553E0 VectorClass<LightSourceClass *>::FindItemIndex(LightSourceClass * const &) const
template int VectorClass<LightSourceClass *>::FindItemIndex(LightSourceClass * const &) const;
// gamemd 0x555420 VectorClass<LightSourceClass *>::GetItemIndex(LightSourceClass * const *) const
// gamemd 0x555230 VectorClass<LightSourceClass *>::GetItemIndex(LightSourceClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<LightSourceClass *>::GetItemIndex(LightSourceClass * const *) const;
// gamemd 0x555250 VectorClass<LightSourceClass *>::GetItem(int) const
template LightSourceClass * VectorClass<LightSourceClass *>::GetItem(int) const;

// The vector functions the executable holds for
// LightSourceClass::PendingCellClass *: each is a template body of
// runtime/vectorclass.h again (tools/vectors.py compared its normalized
// pseudocode with a converted instantiation, which ledger/vectors.tsv names).
// gamemd 0x555820 VectorClass<LightSourceClass::PendingCellClass *>::~VectorClass() (deleting)
// gamemd 0x555870 DynamicVectorClass<LightSourceClass::PendingCellClass *>::~DynamicVectorClass() (deleting)
template VectorClass<LightSourceClass::PendingCellClass *>::~VectorClass();
// gamemd 0x555520 VectorClass<LightSourceClass::PendingCellClass *>::operator==(VectorClass<LightSourceClass::PendingCellClass *> const &) const
template bool VectorClass<LightSourceClass::PendingCellClass *>::operator==(VectorClass<LightSourceClass::PendingCellClass *> const &) const;
// gamemd 0x555640 VectorClass<LightSourceClass::PendingCellClass *>::FindItemIndex(LightSourceClass::PendingCellClass * const &) const
template int VectorClass<LightSourceClass::PendingCellClass *>::FindItemIndex(LightSourceClass::PendingCellClass * const &) const;
// gamemd 0x555680 VectorClass<LightSourceClass::PendingCellClass *>::GetItemIndex(LightSourceClass::PendingCellClass * const *) const
// gamemd 0x555290 VectorClass<LightSourceClass::PendingCellClass *>::GetItemIndex(LightSourceClass::PendingCellClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<LightSourceClass::PendingCellClass *>::GetItemIndex(LightSourceClass::PendingCellClass * const *) const;
// gamemd 0x5552B0 VectorClass<LightSourceClass::PendingCellClass *>::GetItem(int) const
template LightSourceClass::PendingCellClass * VectorClass<LightSourceClass::PendingCellClass *>::GetItem(int) const;
