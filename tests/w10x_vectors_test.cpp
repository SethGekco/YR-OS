// VERIFIES 0x49B0E0 (VectorClass<ConvertClass *>::~VectorClass(), deleting)
// VERIFIES 0x49B130 (DynamicVectorClass<ConvertClass *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x49AE80 (VectorClass<ConvertClass *>::operator==(VectorClass<ConvertClass *> const &) const)
// VERIFIES 0x49AEC0 (VectorClass<ConvertClass *>::SetCapacity(int, ConvertClass * *))
// VERIFIES 0x49B000 (DynamicVectorClass<ConvertClass *>::SetCapacity(int, ConvertClass * *))
// VERIFIES 0x49AF70 (VectorClass<ConvertClass *>::Clear())
// VERIFIES 0x491390 (DynamicVectorClass<ConvertClass *>::Clear())
// VERIFIES 0x49AFA0 (VectorClass<ConvertClass *>::FindItemIndex(ConvertClass * const &) const)
// VERIFIES 0x49B0B0 (DynamicVectorClass<ConvertClass *>::FindItemIndex(ConvertClass * const &) const)
// VERIFIES 0x49AFE0 (VectorClass<ConvertClass *>::GetItemIndex(ConvertClass * const *) const)
// VERIFIES 0x4913C0 (VectorClass<ConvertClass *>::GetItemIndex(ConvertClass * const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x4913E0 (VectorClass<ConvertClass *>::GetItem(int) const)
// VERIFIES 0x40C4F0 (VectorClass<LightConvertClass *>::~VectorClass(), deleting)
// VERIFIES 0x40C540 (DynamicVectorClass<LightConvertClass *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x40C290 (VectorClass<LightConvertClass *>::operator==(VectorClass<LightConvertClass *> const &) const)
// VERIFIES 0x40C2D0 (VectorClass<LightConvertClass *>::SetCapacity(int, LightConvertClass * *))
// VERIFIES 0x40C410 (DynamicVectorClass<LightConvertClass *>::SetCapacity(int, LightConvertClass * *))
// VERIFIES 0x40C380 (VectorClass<LightConvertClass *>::Clear())
// VERIFIES 0x40C230 (DynamicVectorClass<LightConvertClass *>::Clear())
// VERIFIES 0x40C3B0 (VectorClass<LightConvertClass *>::FindItemIndex(LightConvertClass * const &) const)
// VERIFIES 0x40C4C0 (DynamicVectorClass<LightConvertClass *>::FindItemIndex(LightConvertClass * const &) const)
// VERIFIES 0x40C3F0 (VectorClass<LightConvertClass *>::GetItemIndex(LightConvertClass * const *) const)
// VERIFIES 0x40C260 (VectorClass<LightConvertClass *>::GetItemIndex(LightConvertClass * const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x40C280 (VectorClass<LightConvertClass *>::GetItem(int) const)
// VERIFIES 0x6285F0 (VectorClass<ColorScheme *>::~VectorClass(), deleting)
// VERIFIES 0x628640 (DynamicVectorClass<ColorScheme *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x627E10 (VectorClass<ColorScheme *>::operator==(VectorClass<ColorScheme *> const &) const)
// VERIFIES 0x627E50 (VectorClass<ColorScheme *>::SetCapacity(int, ColorScheme * *))
// VERIFIES 0x627F90 (DynamicVectorClass<ColorScheme *>::SetCapacity(int, ColorScheme * *))
// VERIFIES 0x627F00 (VectorClass<ColorScheme *>::Clear())
// VERIFIES 0x627D20 (DynamicVectorClass<ColorScheme *>::Clear())
// VERIFIES 0x627F30 (VectorClass<ColorScheme *>::FindItemIndex(ColorScheme * const &) const)
// VERIFIES 0x628040 (DynamicVectorClass<ColorScheme *>::FindItemIndex(ColorScheme * const &) const)
// VERIFIES 0x627F70 (VectorClass<ColorScheme *>::GetItemIndex(ColorScheme * const *) const)
// VERIFIES 0x627D50 (VectorClass<ColorScheme *>::GetItemIndex(ColorScheme * const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x627D70 (VectorClass<ColorScheme *>::GetItem(int) const)
// 36 vector functions of the three element types of the palette-conversion
// classes (ConvertClass *, LightConvertClass *, ColorScheme *): each is the
// template body of runtime/vectorclass.h again. ledger/vectors.tsv (written
// by tools/vectors.py at wave 9a) names for each the converted instantiation
// its normalized pseudocode equals; they waited only for the element classes
// to be declared. The checks are the shared ones of w10v_vectors.h (expected
// values by hand from the template bodies); the comment above each call
// lists the addresses it pins.
#include "w10v_vectors.h"

class ColorScheme;
class ConvertClass;
class LightConvertClass;

int main()
{
	using namespace w10v;

	// 0x4913E0, 0x49AE80, 0x49AEC0, 0x49AF70, 0x49AFA0, 0x49AFE0, 0x49B0E0
	TestVector<ConvertClass *>("ConvertClass *");
	// 0x491390, 0x4913C0, 0x49B000, 0x49B0B0, 0x49B130
	TestDynamic<ConvertClass *>("ConvertClass *");
	// 0x40C280, 0x40C290, 0x40C2D0, 0x40C380, 0x40C3B0, 0x40C3F0, 0x40C4F0
	TestVector<LightConvertClass *>("LightConvertClass *");
	// 0x40C230, 0x40C260, 0x40C410, 0x40C4C0, 0x40C540
	TestDynamic<LightConvertClass *>("LightConvertClass *");
	// 0x627D70, 0x627E10, 0x627E50, 0x627F00, 0x627F30, 0x627F70, 0x6285F0
	TestVector<ColorScheme *>("ColorScheme *");
	// 0x627D20, 0x627D50, 0x627F90, 0x628040, 0x628640
	TestDynamic<ColorScheme *>("ColorScheme *");

	return Finish();
}
