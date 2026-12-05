#pragma once

// The functions of 0x600000..0x7E038D whose bodies were compiled out
// (wave 25b, upper range). Five are reached by nothing (no call, no jump,
// no pointer in the executable; neither YRpp nor a vtable names them), so
// their classes are unknown; three are the empty element functions the
// executable hands its vector iterators, which C++ runs by itself, so
// nothing converted calls them. Each body is converted once; identical
// bodies share one definition (stacked markers). The functions around each
// address are named at the definitions. Named by behavior, like the lower
// range's EmptyStubs (runtime/emptystubs.h).
namespace UpperStubs {

// (?) A lone `ret`: 0x71AD30, 0x75A410, 0x75A420 and 0x7E0000, reached by
// nothing; 0x6F25D0, the element destructor of the distribution objects
// DynamicVectorClass<DiscreteDistributionClass<AITriggerTypeClass>::
// DistributionObject<AITriggerTypeClass *>>::SetCapacity (0x6F24B0)
// hands the vector-destructor iterator (0x40AFD0) for its old items.
void Nothing();

// (?) `ret 4`: one stack word dropped, nothing read (0x6DA370).
void Ignore1(int unused);

// (?) `ret 8`: two stack words dropped, nothing read (0x6D2B50).
void Ignore2(int first, int second);

// (?) `mov eax, ecx` and `ret`: the object in ECX answered. The element
// constructors handed to the vector constructor (Runtime::ConstructArray,
// 0x4068F0): 0x724F90 the tool-tip index's 8-byte nodes
// (ToolTipManager::Add, 0x724580), 0x754900 the 12-byte corners
// (Vector3D<float>) of the voxel drawer's sections and shadows
// (VoxelDraw::Sections and Shadows initializers, 0x753B10 and 0x753B40)
// and of the voxel file's tailers' bounds (VoxLib::ReadFile, 0x755DB0).
void * Self(void * self);

// (?) `xor al, al` and `ret 0xC`: false, three stack words dropped,
// nothing read (0x6BA680, between PCX::BlitToSurface and BlitMasked).
bool False3(int first, int second, int third);

// (?) `mov al, 1` and `ret 0x10`: true, four stack words dropped, nothing
// read (0x6E0030 and 0x6E0040, after the end of TActionClass::Execute's
// jump table; wave 26, not in the ledger).
bool True4(int first, int second, int third, int fourth);

} // namespace UpperStubs
