// The World Domination Tour pieces the online code reads (wol/wdt.h),
// wave 22w.

#include "wol/wdt.h"

#include "graphics/surface.h"
#include "runtime/fixes.h"
#include "shell/msanim.h"

#include <new>


// gamemd 0x7B0110 WOL::CurrentWDTState (the static initializer) (?)
// gamemd 0x7B0130 WOL::CurrentWDTState exit routine (?)
// RefCountPtr's constructor and the vtable 0x7F70EC; its exit routine
// (the vtable stored again, then RefCountPtr's destructor 0x65D460)
// releases it.
rc_ptr<WDTState> WOL::CurrentWDTState; // 0xB77F58
// gamemd 0x7B0150 WOL::PreviousWDTState (the static initializer) (?)
// gamemd 0x7B0170 WOL::PreviousWDTState exit routine (?)
rc_ptr<WDTState> WOL::PreviousWDTState; // 0xB77F70
// gamemd 0x7B0190 WOL::CurrentCampaign (the static initializer) (?)
// gamemd 0x7B01B0 WOL::CurrentCampaign exit routine (?)
// The same with the vtable 0x7F6F24.
rc_ptr<WorldDominationTour::Campaign> WOL::CurrentCampaign; // 0xB77F68
// gamemd 0x7B01D0 WOL::PreviousCampaign (the static initializer) (?)
// gamemd 0x7B01F0 WOL::PreviousCampaign exit routine (?)
rc_ptr<WorldDominationTour::Campaign> WOL::PreviousCampaign; // 0xB77F78
// gamemd 0x7B0090 WOL::WDTBlockA (the static initializer) (?)
// gamemd 0x7B00B0 WOL::WDTBlockA exit routine (?)
// The word zeroed; the exit routine deletes the block.
WOL::OwnedBlock WOL::WDTBlockA; // 0xB77F54
// gamemd 0x7B00D0 WOL::WDTBlockB (the static initializer) (?)
// gamemd 0x7B00F0 WOL::WDTBlockB exit routine (?)
WOL::OwnedBlock WOL::WDTBlockB; // 0xB77F60

// The exit routines 0x7B00B0 and 0x7B00F0: the block deleted (operator
// delete 0x7C8B3D) when there is one, the word zeroed.
WOL::OwnedBlock::~OwnedBlock()
{
	if (Block != nullptr) {
		::operator delete(Block);
		Block = nullptr;
	}
}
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
	// gamemd 0x7AF4F0 WOL::WDT_Region_Code america exit routine (?)
	static Wstring const america("NA"); // 0xB77EC0; 0x84D794
	// gamemd 0x7AF4E0 WOL::WDT_Region_Code europe exit routine (?)
	static Wstring const europe("EU");  // 0xB77EC8; 0x84D790
	// gamemd 0x7AF4D0 WOL::WDT_Region_Code asia exit routine (?)
	static Wstring const asia("AS");    // 0xB77F1C; 0x84D78C
	switch (region) {
	case 1:
		return america;
	case 2:
		return europe;
	case 3:
		return asia;
	default: {
		// gamemd 0x7AF4C0 WOL::WDT_Region_Code other exit routine (?)
		static Wstring const other("XX"); // 0xB77EB0; 0x84D788
		return other;
	}
	}
}

// gamemd 0x7AF2A0 WOL::WDT_Side_Code(int) (?)
Wstring const & WOL::WDT_Side_Code(int side)
{
	// gamemd 0x7AF3C0 WOL::WDT_Side_Code dis exit routine (?)
	static Wstring const dis("DIS"); // 0xB77F20; 0x84D784
	// gamemd 0x7AF3B0 WOL::WDT_Side_Code allied exit routine (?)
	static Wstring const allied("ALL"); // 0xB77F08; 0x816148
	// gamemd 0x7AF3A0 WOL::WDT_Side_Code soviet exit routine (?)
	static Wstring const soviet("SOV"); // 0xB77F30; 0x84D780
	switch (side) {
	case 1:
		return dis;
	case 2:
		return allied;
	case 3:
		return soviet;
	default: {
		// gamemd 0x7AF390 WOL::WDT_Side_Code other exit routine (?)
		static Wstring const other("xx"); // 0xB77EF0; 0x84D77C
		return other;
	}
	}
}

// gamemd 0x76AFC0 WDTState::~WDTState()
// gamemd 0x76B6F0 WDTState::~WDTState() (deleting)
WDTState::~WDTState()
{
	// The vtable store (0x7F7250), then the territory vector's Clear
	// (+0x2C, its slot 3, 0x76B710: Count 0, the item block deleted
	// through its first item's vtable when the vector owns it, Items,
	// IsAllocated and Capacity cleared).
	Territories.Clear(); // slot 3
	if (unknown_0C != nullptr) {
		::operator delete(unknown_0C); // 0x7C8B3D
	}
	if (unknown_08 != nullptr) {
		::operator delete(unknown_08);
	}
	if (unknown_10 != nullptr) {
		::operator delete(unknown_10);
	}
	if (Grid != nullptr) { // +0x44
		for (int row = 0; row < unknown_24; ++row) { // +0x24, read each round
			if (Grid[row] != nullptr) {
				::operator delete(Grid[row]);
			}
		}
		::operator delete(static_cast<void *>(Grid));
	}
	// VectorClass's destructor for the vector (its vtable 0x7F7230; with
	// the block already gone it only clears Items, IsAllocated and
	// Capacity), then RefCounted's (0x65D660).
}

// gamemd 0x76B0A0 WDTState::Build_Grid(unsigned char const *, unsigned) (?)
bool WDTState::Build_Grid(unsigned char const * bits, unsigned length)
{
	unsigned const width = static_cast<unsigned>(unknown_20);  // +0x20
	unsigned const height = static_cast<unsigned>(unknown_24); // +0x24
	if (length * 4u < width * height) { // shl 2; imul; unsigned compare
		return false;
	}
	// The row table: height * 4 bytes in the executable, a pointer per row
	// here. The table already there (if any) is not freed (quirk kept).
	Grid = static_cast<unsigned char **>(::operator new(height * sizeof(unsigned char *), std::nothrow)); // 0x7C8E17, used unchecked
	for (unsigned row = 0; row < static_cast<unsigned>(unknown_24); ++row) { // read each round
		Grid[row] = static_cast<unsigned char *>(::operator new(unknown_20, std::nothrow)); // not zeroed
	}
	unsigned byte = 0;
	unsigned phase = 0; // which two bits of the byte, from the low end
	for (unsigned row = 0; row < static_cast<unsigned>(unknown_24); ++row) {
		for (unsigned cell = 0; cell < static_cast<unsigned>(unknown_20); ++cell) {
			// The check above counts cells, not the skipped part-bytes, so
			// the executable can read past `length` (the packet's following
			// bytes).
			unsigned char source;
			if constexpr (Fixes::Enabled) {
				// FIX WDTGridReadPastLength: the executable's length check
				// counts cells, not the part-bytes skipped at each row's end,
				// so it reads the bytes past `length` (garbage C++ cannot
				// reproduce); this reads those as 0.
				source = byte < length ? bits[byte] : 0;
			} else {
				source = bits[byte];
			}
			Grid[row][cell] = static_cast<unsigned char>((source >> (phase * 2)) & 3);
			if (++phase == 4) {
				phase = 0;
				++byte;
			}
		}
		if (phase != 0) { // the next row on a fresh byte
			phase = 0;
			++byte;
		}
	}
	return true;
}

// gamemd 0x7B0210 WOL::Current_WDT_State() (?)
rc_ptr<WDTState> * WOL::Current_WDT_State()
{
	return &CurrentWDTState; // 0xB77F58
}

// gamemd 0x7B0290 WOL::Previous_WDT_State() (?)
rc_ptr<WDTState> * WOL::Previous_WDT_State()
{
	return &PreviousWDTState; // 0xB77F70
}

// gamemd 0x7B0380 WOL::Previous_Campaign() (?)
rc_ptr<WorldDominationTour::Campaign> * WOL::Previous_Campaign()
{
	return &PreviousCampaign; // 0xB77F78
}

// gamemd 0x7B0310 WOL::WDT_Block_A() (?)
void * WOL::WDT_Block_A()
{
	return WDTBlockA.Block; // 0xB77F54
}

// gamemd 0x7B0320 WOL::Set_WDT_Block_A(void *) (?)
void WOL::Set_WDT_Block_A(void * block)
{
	if (WDTBlockA.Block != nullptr) {
		::operator delete(WDTBlockA.Block); // 0x7C8B3D
	}
	WDTBlockA.Block = block;
}

// gamemd 0x7B0340 WOL::WDT_Block_B() (?)
void * WOL::WDT_Block_B()
{
	return WDTBlockB.Block; // 0xB77F60
}

// gamemd 0x7B0350 WOL::Set_WDT_Block_B(void *) (?)
void WOL::Set_WDT_Block_B(void * block)
{
	if (WDTBlockB.Block != nullptr) {
		::operator delete(WDTBlockB.Block); // 0x7C8B3D
	}
	WDTBlockB.Block = block;
}

// gamemd 0x7B0430 WOL::ReturnTrue() (?)
bool WOL::ReturnTrue()
{
	return true; // mov al, 1; ret
}

// gamemd 0x767300 WorldDominationTour::GameOption::~GameOption()
// gamemd 0x766A60 WorldDominationTour::GameOption::~GameOption() (deleting)
WorldDominationTour::GameOption::~GameOption()
{
	// The vtable store (0x7F7060), then RefCounted's destructor (0x65D660).
}

// gamemd 0x76FD10 WorldDominationTour::Territory::~Territory()
// gamemd 0x770020 WorldDominationTour::Territory::~Territory() (deleting)
WorldDominationTour::Territory::~Territory()
{
	// The vtable store (0x7F7334); unknown_20 (~Wstring 0x7B46F0) and
	// unknown_0C (~WideWstring 0x7B6760) by their own destructors, in that
	// order; then RefCounted's (0x65D660).
}

// gamemd 0x766030 WorldDominationTour::Conflict::~Conflict() (?)
// gamemd 0x7667A0 WorldDominationTour::Conflict::~Conflict() (deleting)
WorldDominationTour::Conflict::~Conflict()
{
	// The vtable store (0x7F6FC4); unknown_08 by its own destructor (the
	// rc_ptr vtable 0x7EBFA4, then RefCountPtr's 0x65D460); then
	// RefCounted's (0x65D660).
}

// gamemd 0x76AB90 WDTTerritory::~WDTTerritory()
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

// gamemd 0x76EA20 WorldDominationTour::Selection::Set_Name(WideWstring const &, int) (?)
void WorldDominationTour::Selection::Set_Name(WideWstring const & text, int unused)
{
	(void)unused; // pushed as 0 by every caller; `ret 8`
	if (NameText != nullptr) { // +0x47C
		Remove(NameText); // 0x5D1D80; it deletes the text
		DSurface::Hidden->CopyFromPart(&Layout()->NameBox, DSurface::Alternate, &Layout()->NameBox, false, true); // 0x88730C slot 2; 0x887310; +0x45C, +0x7C
		AddDirtyRect(&Layout()->NameBox); // 0x5D1FD0
		NameText = nullptr;
	}
	if (text.Length() != 0) { // 0x7B71B0; unsigned above 0
		WideWstring const copy(text); // 0x7B6720, in the argument's own slot
		// operator new (0x34 bytes, 0x7C8E17), then 0x5CD330 when it is
		// not null (the executable keeps null and calls SetKeep on it).
		NameText = new MSBitPrintAnim(copy, Layout()->NameBox, true);
		NameText->SetKeep(true); // 0x5CD3C0
		Add(NameText); // 0x5D1C20
	} // ~WideWstring 0x7B6760
}

// gamemd 0x76EAF0 WorldDominationTour::Selection::Set_Hint(WideWstring const &) (?)
void WorldDominationTour::Selection::Set_Hint(WideWstring const & text)
{
	RectangleStruct box = Layout()->HintBox; // +0x45C, +0x8C, copied first
	if (HintText != nullptr) { // +0x480
		Remove(HintText); // 0x5D1D80
		DSurface::Hidden->CopyFromPart(&box, DSurface::Alternate, &box, false, true); // 0x88730C slot 2
		AddDirtyRect(&box); // 0x5D1FD0
		HintText = nullptr;
	}
	if (text.Length() != 0) { // 0x7B71B0
		WideWstring const copy(text); // 0x7B6720
		HintText = new MSBitPrintAnim(copy, box, false); // 0x7C8E17, 0x5CD330; not centred
		HintText->SetKeep(true); // 0x5CD3C0
		Add(HintText); // 0x5D1C20
	} // 0x7B6760
}

// gamemd 0x766060 WorldDominationTour::Conflict::Key() const (?)
int WorldDominationTour::Conflict::Key() const
{
	if (unknown_08.Pointer == nullptr) { // +0x0C
		return 0;
	}
	return static_cast<ConflictTarget const *>(unknown_08.Pointer)->Key; // the pointee's +0x08
}

// gamemd 0x764F30 WorldDominationTour::Campaign::~Campaign() (?)
// gamemd 0x765600 WorldDominationTour::Campaign::~Campaign() (deleting) (?)
WorldDominationTour::Campaign::~Campaign()
{
	// The vtable store (0x7F6F3C); then, as the members go, Section freed
	// (0x7B46F0), the conflicts' VectorClass destructor (0x7F6F7C stored;
	// the item block deleted through its first item's slot 0 with 3 when
	// owned, Items, IsAllocated and Capacity cleared), Past (0x7F6F74) and
	// Properties (0x7F6F6C) released (0x65D460), RefCounted's (0x65D660).
}

// gamemd 0x765380 WorldDominationTour::Campaign::Find_Conflict(int) (?)
ConflictCursor WorldDominationTour::Campaign::Find_Conflict(int key)
{
	ConflictCursor cursor(&Conflicts, 0); // vtable 0x7F6F9C; the vector at +0x18
	while (cursor.IsValid()) { // slot 1 (0x7F6FA0)
		if constexpr (Fixes::Enabled) {
			// FIX WDTFindConflictNullItem: the executable reads an empty
			// item's key (+0x0C) through null; this takes it as no match.
			if (cursor.Vector->Items[cursor.Index].Pointer == nullptr) {
				cursor.Next();
				continue;
			}
		}
		if (static_cast<Conflict const *>(cursor.Vector->Items[cursor.Index].Pointer)->Key() == key) { // 0x766060
			break;
		}
		cursor.Next(); // slot 2
	}
	return cursor;
}

// gamemd 0x7B0390 WOL::Ladder_Rules(RefCountPtr *, int) (?)
RefCountPtr * WOL::Ladder_Rules(RefCountPtr * result, int key)
{
	RefCounted * target = nullptr;
	auto * const campaign = static_cast<WorldDominationTour::Campaign *>(CurrentCampaign.Pointer); // 0xB77F6C
	bool haveCampaign = true;
	if constexpr (Fixes::Enabled) {
		// FIX WDTLadderRulesNoCampaign: the executable looks the conflict
		// up through a null CurrentCampaign (reading address 0x18); this
		// answers nothing then.
		haveCampaign = campaign != nullptr;
	}
	if (haveCampaign) {
		ConflictCursor const cursor = campaign->Find_Conflict(key); // 0x765380
		if (cursor.IsValid()) { // slot 1
			auto const * const conflict =
				static_cast<WorldDominationTour::Conflict const *>(cursor.Vector->Items[cursor.Index].Pointer);
			target = conflict->unknown_08.Pointer; // +0x0C
		}
		// Otherwise an empty pointer (0x65D430, vtable 0x7EBFA4) is the
		// source, destroyed after (0x65D460).
	}
	result->Assign(target); // 0x65D480
	return result;
}

// gamemd 0x766010 WorldDominationTour::Conflict::operator==(Conflict const &) const (?)
bool WorldDominationTour::Conflict::operator==(Conflict const & other) const
{
	return unknown_08.Pointer == other.unknown_08.Pointer; // +0x0C of both
}

// gamemd 0x766050 WorldDominationTour::Conflict::Has_Target() const (?)
bool WorldDominationTour::Conflict::Has_Target() const
{
	return unknown_08.Pointer != nullptr; // +0x0C
}

// gamemd 0x769D70 VectorCursor<RectangleStruct, VectorClass<RectangleStruct>>::VectorCursor(VectorClass<RectangleStruct> *) (?)
template<>
RectCursor::VectorCursor(VectorClass<RectangleStruct> * vector) : Vector(vector), Index(0) // +0x04 (EDX), +0x08
{
	// The vtable 0x7F71CC stored last; `this` answered.
}

// gamemd 0x769C20 VectorCursor<RectangleStruct, VectorClass<RectangleStruct>>::operator=(VectorCursor const &) (?)
template<>
RectCursor & RectCursor::operator=(RectCursor const & other)
{
	Vector = other.Vector; // +0x04
	Index = other.Index;   // +0x08
	return *this;
}
