// VERIFIES 0x5D2CA0 (VectorClass<MSAnim *>::~VectorClass(), deleting)
// VERIFIES 0x5D2CF0 (DynamicVectorClass<MSAnim *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x5D27E0 (VectorClass<MSAnim *>::operator==(VectorClass<MSAnim *> const &) const)
// VERIFIES 0x5D2820 (VectorClass<MSAnim *>::SetCapacity(int, MSAnim * *))
// VERIFIES 0x5D2960 (DynamicVectorClass<MSAnim *>::SetCapacity(int, MSAnim * *))
// VERIFIES 0x5D28D0 (VectorClass<MSAnim *>::Clear())
// VERIFIES 0x5D2720 (DynamicVectorClass<MSAnim *>::Clear())
// VERIFIES 0x5D2900 (VectorClass<MSAnim *>::FindItemIndex(MSAnim * const &) const)
// VERIFIES 0x5D2940 (VectorClass<MSAnim *>::GetItemIndex(MSAnim * const *) const)
// VERIFIES 0x5D2750 (VectorClass<MSAnim *>::GetItemIndex(MSAnim * const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x5D2770 (VectorClass<MSAnim *>::GetItem(int) const)
// The vector functions the executable holds for MSAnim * (wave 13a, surface
// pass; explicit instantiations in src/shell/msanim.cpp): each is the
// template body of runtime/vectorclass.h again. The checks are the shared
// ones of w9v_vectors.h (expected values by hand there);
// DynamicVectorClass<MSAnim *>::FindItemIndex 0x5D2A10 is also pinned by
// w13s_msanim_test.
#include "w9v_vectors.h"

class MSAnim;

int main()
{
	using namespace w9v;

	// 0x5D2770, 0x5D27E0, 0x5D2820, 0x5D28D0, 0x5D2900, 0x5D2940, 0x5D2CA0
	TestVector<MSAnim *>("MSAnim *");
	// 0x5D2720, 0x5D2750, 0x5D2960, 0x5D2A10, 0x5D2CF0
	TestDynamic<MSAnim *>("MSAnim *");

	return Finish();
}
