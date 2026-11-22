// The World Domination Tour pieces the online code reads (wol/wdt.h),
// wave 22w.

#include "wol/wdt.h"

#include "runtime/pending.h"

rc_ptr<WDTState> WOL::CurrentWDTState; // 0xB77F58
WideChar * WOL::WDTTerritoryName = nullptr; // 0xB75E50

// gamemd 0x76F020 rc_ptr<WorldDominationTour::GameOption>::operator->() const (?)
// `mov eax, [ecx+4]; ret`. The pointee type is a guess: the callers (the
// tour selection screen, 0x76DAD0 and 0x76ED10) pass the answer's +0x14 on
// as a wide text to 0x76EA20, and the code is the same for every T. The
// pointee's RefCounted base is its first part, so its address is the
// object's.
template<>
WorldDominationTour::GameOption * rc_ptr<WorldDominationTour::GameOption>::operator->() const
{
	return static_cast<WorldDominationTour::GameOption *>(Pointer);
}

// gamemd 0x76F070 rc_ptr<WorldDominationTour::Territory>::operator->() const (?)
// `mov eax, [ecx+4]; ret`, called on the items a TerritoryCursor walks
// (0x76C6E0, 0x76D4D0).
template<>
WorldDominationTour::Territory * rc_ptr<WorldDominationTour::Territory>::operator->() const
{
	return static_cast<WorldDominationTour::Territory *>(Pointer);
}

// gamemd 0x76F080 rc_ptr<WorldDominationTour::Map>::operator->() const (?)
// `mov eax, [ecx+4]; ret`, called on the selection screen's +0x458 pointer,
// whose pointee holds the territory vector at +0x2C (0x76D4D0 builds a
// TerritoryCursor on it). Map is opaque here (runtime/uppervectors.h); the
// executable's Map starts with its RefCounted part, so the pointer is the
// same address.
template<>
WorldDominationTour::Map * rc_ptr<WorldDominationTour::Map>::operator->() const
{
	return static_cast<WorldDominationTour::Map *>(static_cast<void *>(Pointer));
}

// gamemd 0x76F090 VectorCursor<MSSfxEntry *, DynamicVectorClass<MSSfxEntry *>>::VectorCursor(DynamicVectorClass<MSSfxEntry *> *, unsigned)
template<>
SfxCursor::VectorCursor(DynamicVectorClass<MSSfxEntry *> * vector, unsigned index) : Vector(vector), Index(index)
{
}

// gamemd 0x76F100 VectorCursor<MSSfxEntry *, DynamicVectorClass<MSSfxEntry *>>::~VectorCursor() (deleting)
template<>
SfxCursor::~VectorCursor()
{
}

// gamemd 0x76F0B0 VectorCursor<MSSfxEntry *, DynamicVectorClass<MSSfxEntry *>>::IsValid() const (?)
template<>
bool SfxCursor::IsValid() const
{
	return Index < static_cast<unsigned>(Vector->Count); // +0x10
}

// gamemd 0x76F160 VectorCursor<MSSfxEntry *, DynamicVectorClass<MSSfxEntry *>>::Next() (?)
template<>
void SfxCursor::Next()
{
	++Index;
}

// gamemd 0x76F170 VectorCursor<MSSfxEntry *, DynamicVectorClass<MSSfxEntry *>>::Previous() (?)
template<>
void SfxCursor::Previous()
{
	--Index;
}

// gamemd 0x76F0C0 VectorCursor<rc_ptr<WorldDominationTour::Territory>, DynamicVectorClass<rc_ptr<WorldDominationTour::Territory>>>::VectorCursor(DynamicVectorClass<rc_ptr<WorldDominationTour::Territory>> *, unsigned)
template<>
TerritoryCursor::VectorCursor(DynamicVectorClass<rc_ptr<WorldDominationTour::Territory>> * vector, unsigned index)
	: Vector(vector), Index(index)
{
}

// gamemd 0x76F120 VectorCursor<rc_ptr<WorldDominationTour::Territory>, DynamicVectorClass<rc_ptr<WorldDominationTour::Territory>>>::~VectorCursor() (deleting)
template<>
TerritoryCursor::~VectorCursor()
{
}

// gamemd 0x76F0E0 VectorCursor<rc_ptr<WorldDominationTour::Territory>, DynamicVectorClass<rc_ptr<WorldDominationTour::Territory>>>::IsValid() const (?)
template<>
bool TerritoryCursor::IsValid() const
{
	return Index < static_cast<unsigned>(Vector->Count); // +0x10
}

// gamemd 0x76F180 VectorCursor<rc_ptr<WorldDominationTour::Territory>, DynamicVectorClass<rc_ptr<WorldDominationTour::Territory>>>::Next() (?)
template<>
void TerritoryCursor::Next()
{
	++Index;
}

// gamemd 0x76F190 VectorCursor<rc_ptr<WorldDominationTour::Territory>, DynamicVectorClass<rc_ptr<WorldDominationTour::Territory>>>::Previous() (?)
template<>
void TerritoryCursor::Previous()
{
	--Index;
}

// gamemd 0x76F140 VectorCursor<MSAnim *, DynamicVectorClass<MSAnim *>>::~VectorCursor() (deleting)
template<>
AnimCursor::~VectorCursor()
{
}

// gamemd 0x76F0F0 VectorCursor<MSAnim *, DynamicVectorClass<MSAnim *>>::IsValid() const (?)
template<>
bool AnimCursor::IsValid() const
{
	return Index < static_cast<unsigned>(Vector->Count); // +0x10
}

// gamemd 0x76F1A0 VectorCursor<MSAnim *, DynamicVectorClass<MSAnim *>>::Next() (?)
template<>
void AnimCursor::Next()
{
	++Index;
}

// gamemd 0x76F1B0 VectorCursor<MSAnim *, DynamicVectorClass<MSAnim *>>::Previous() (?)
template<>
void AnimCursor::Previous()
{
	--Index;
}

// The cursors of the tour's conflicts, game options and rectangles (their
// constructors are inlined in the executable).
// gamemd 0x765770 VectorCursor<rc_ptr<WorldDominationTour::Conflict>, DynamicVectorClass<rc_ptr<WorldDominationTour::Conflict>>>::~VectorCursor() (deleting)
template<>
ConflictCursor::~VectorCursor()
{
}

// gamemd 0x765700 VectorCursor<rc_ptr<WorldDominationTour::Conflict>, DynamicVectorClass<rc_ptr<WorldDominationTour::Conflict>>>::IsValid() const (?)
template<>
bool ConflictCursor::IsValid() const
{
	return Index < static_cast<unsigned>(Vector->Count); // +0x10
}

// gamemd 0x765B40 VectorCursor<rc_ptr<WorldDominationTour::Conflict>, DynamicVectorClass<rc_ptr<WorldDominationTour::Conflict>>>::Next() (?)
template<>
void ConflictCursor::Next()
{
	++Index;
}

// gamemd 0x765B50 VectorCursor<rc_ptr<WorldDominationTour::Conflict>, DynamicVectorClass<rc_ptr<WorldDominationTour::Conflict>>>::Previous() (?)
template<>
void ConflictCursor::Previous()
{
	--Index;
}

// gamemd 0x7669F0 VectorCursor<rc_ptr<WorldDominationTour::GameOption>, DynamicVectorClass<rc_ptr<WorldDominationTour::GameOption>>>::~VectorCursor() (deleting)
template<>
OptionCursor::~VectorCursor()
{
}

// gamemd 0x766920 VectorCursor<rc_ptr<WorldDominationTour::GameOption>, DynamicVectorClass<rc_ptr<WorldDominationTour::GameOption>>>::IsValid() const (?)
template<>
bool OptionCursor::IsValid() const
{
	return Index < static_cast<unsigned>(Vector->Count); // +0x10
}

// gamemd 0x766FA0 VectorCursor<rc_ptr<WorldDominationTour::GameOption>, DynamicVectorClass<rc_ptr<WorldDominationTour::GameOption>>>::Next() (?)
template<>
void OptionCursor::Next()
{
	++Index;
}

// gamemd 0x766FB0 VectorCursor<rc_ptr<WorldDominationTour::GameOption>, DynamicVectorClass<rc_ptr<WorldDominationTour::GameOption>>>::Previous() (?)
template<>
void OptionCursor::Previous()
{
	--Index;
}

// gamemd 0x769DC0 VectorCursor<RectangleStruct, VectorClass<RectangleStruct>>::~VectorCursor() (deleting)
template<>
RectCursor::~VectorCursor()
{
}

// gamemd 0x769D60 VectorCursor<RectangleStruct, VectorClass<RectangleStruct>>::IsValid() const (?)
// A VectorClass has no Count: the index is held against its Capacity.
template<>
bool RectCursor::IsValid() const
{
	return Index < static_cast<unsigned>(Vector->Capacity); // +0x08
}

// gamemd 0x76A5A0 VectorCursor<RectangleStruct, VectorClass<RectangleStruct>>::Next() (?)
template<>
void RectCursor::Next()
{
	++Index;
}

// gamemd 0x76A5B0 VectorCursor<RectangleStruct, VectorClass<RectangleStruct>>::Previous() (?)
template<>
void RectCursor::Previous()
{
	--Index;
}

// gamemd 0x7AF3D0 WOL::WDT_Region_Code(int) (?)
Wstring const & WOL::WDT_Region_Code(int region)
{
	static Wstring const america("NA"); // 0xB77EC0; 0x84D794
	static Wstring const europe("EU");  // 0xB77EC8; 0x84D790
	static Wstring const asia("AS");    // 0xB77F1C; 0x84D78C
	switch (region) {
	case 1:
		return america;
	case 2:
		return europe;
	case 3:
		return asia;
	default: {
		static Wstring const other("XX"); // 0xB77EB0; 0x84D788
		return other;
	}
	}
}

// gamemd 0x7AF2A0 WOL::WDT_Side_Code(int) (?)
Wstring const & WOL::WDT_Side_Code(int side)
{
	static Wstring const dis("DIS"); // 0xB77F20; 0x84D784
	static Wstring const allied("ALL"); // 0xB77F08; 0x816148
	static Wstring const soviet("SOV"); // 0xB77F30; 0x84D780
	switch (side) {
	case 1:
		return dis;
	case 2:
		return allied;
	case 3:
		return soviet;
	default: {
		static Wstring const other("xx"); // 0xB77EF0; 0x84D77C
		return other;
	}
	}
}

// pending 0x76AFC0 WDTState::~WDTState()
WDTState::~WDTState()
{
	Pending::Call<void>(0x76AFC0, this);
}

// gamemd 0x7B0210 WOL::Current_WDT_State() (?)
rc_ptr<WDTState> * WOL::Current_WDT_State()
{
	return &CurrentWDTState; // 0xB77F58
}

// gamemd 0x767300 WorldDominationTour::GameOption::~GameOption()
// gamemd 0x766A60 WorldDominationTour::GameOption::~GameOption() (deleting)
WorldDominationTour::GameOption::~GameOption()
{
	// The vtable store (0x7F7060), then RefCounted's destructor (0x65D660).
}

// gamemd 0x770020 WorldDominationTour::Territory::~Territory() (deleting)
WorldDominationTour::Territory::~Territory()
{
	// The vtable store (0x7F7334); unknown_20 (~Wstring 0x7B46F0) and
	// unknown_0C (~WideWstring 0x7B6760) by their own destructors, in that
	// order; then RefCounted's (0x65D660).
}

// gamemd 0x7667A0 WorldDominationTour::Conflict::~Conflict() (deleting)
WorldDominationTour::Conflict::~Conflict()
{
	// The vtable store (0x7F6FC4); unknown_08 by its own destructor (the
	// rc_ptr vtable 0x7EBFA4, then RefCountPtr's 0x65D460); then
	// RefCounted's (0x65D660).
}

// gamemd 0x76B6C0 WDTTerritory::~WDTTerritory() (deleting)
WDTTerritory::~WDTTerritory()
{
	// The vtable store (0x7F7220), then RefCounted's destructor (0x65D660).
}

// gamemd 0x76B080 WDTState::Has_Grid() const (?)
bool WDTState::Has_Grid() const
{
	return Grid != nullptr; // +0x44; setne al (the rest of EAX the pointer's)
}

// gamemd 0x76B090 WDTState::Is_Previous_Cycle() const (?)
bool WDTState::Is_Previous_Cycle() const
{
	return PreviousCycle; // +0x48
}

#include "runtime/vectorclass.h"

// The tour vectors' GetItemIndex copies: the template body of
// runtime/vectorclass.h again (ledger/vectors.tsv: the reference
// 0x40B6D0; the items are 8 bytes, so `shr 3`).
// gamemd 0x7659D0 VectorClass<rc_ptr<WorldDominationTour::Conflict>>::GetItemIndex(rc_ptr<WorldDominationTour::Conflict> const *) const
// gamemd 0x7656B0 VectorClass<rc_ptr<WorldDominationTour::Conflict>>::GetItemIndex(rc_ptr<WorldDominationTour::Conflict> const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<rc_ptr<WorldDominationTour::Conflict>>::GetItemIndex(rc_ptr<WorldDominationTour::Conflict> const *) const;
// gamemd 0x766DA0 VectorClass<rc_ptr<WorldDominationTour::GameOption>>::GetItemIndex(rc_ptr<WorldDominationTour::GameOption> const *) const
// gamemd 0x766830 VectorClass<rc_ptr<WorldDominationTour::GameOption>>::GetItemIndex(rc_ptr<WorldDominationTour::GameOption> const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<rc_ptr<WorldDominationTour::GameOption>>::GetItemIndex(rc_ptr<WorldDominationTour::GameOption> const *) const;
// gamemd 0x769FC0 VectorClass<rc_ptr<WorldDominationTour::Territory>>::GetItemIndex(rc_ptr<WorldDominationTour::Territory> const *) const
// gamemd 0x769C80 VectorClass<rc_ptr<WorldDominationTour::Territory>>::GetItemIndex(rc_ptr<WorldDominationTour::Territory> const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<rc_ptr<WorldDominationTour::Territory>>::GetItemIndex(rc_ptr<WorldDominationTour::Territory> const *) const;
// gamemd 0x76BA50 VectorClass<rc_ptr<WDTTerritory>>::GetItemIndex(rc_ptr<WDTTerritory> const *) const
// gamemd 0x76B740 VectorClass<rc_ptr<WDTTerritory>>::GetItemIndex(rc_ptr<WDTTerritory> const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<rc_ptr<WDTTerritory>>::GetItemIndex(rc_ptr<WDTTerritory> const *) const;
