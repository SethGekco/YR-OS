// VERIFIES 0x5FDF10 (OverlayClass::GetClassID)
// VERIFIES 0x5FDF00 (OverlayClass::Size)
// VERIFIES 0x5FDDE0 (OverlayClass::GetType)
// VERIFIES 0x5FDF60 (OverlayClass::DrawIt)
// VERIFIES 0x5FEC30 (OverlayTypeClass::GetClassID)
// VERIFIES 0x5FEF10 (OverlayTypeClass::Size)
// VERIFIES 0x5FEF20 (OverlayTypeClass::GetArrayIndex)
// VERIFIES 0x512640 (HouseTypeClass::GetClassID)
// VERIFIES 0x512570 (HouseTypeClass::GetSizeMax)
// VERIFIES 0x512720 (HouseTypeClass::Size)
// VERIFIES 0x512730 (HouseTypeClass::GetArrayIndex)
// VERIFIES 0x512710 (HouseTypeClass::WhatAmI)
// VERIFIES 0x512280 (HouseTypeClass::IsDirty)
// VERIFIES 0x512740 (HouseTypeClass::AddRef)
// VERIFIES 0x512750 (HouseTypeClass::Release)
// Expected values by hand: the constants of the disassembly; each class
// id from the four dwords its function stores.
#include "fakes.h"

#include "housetype/housetypeclass.h"
#include "overlay/overlayclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "types/technotypeclass.h"
#include "w12a_typerules.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool SameID(ClassID const & id, unsigned d0, unsigned d1, unsigned d2, unsigned d3)
{
	unsigned const expected[4] = {d0, d1, d2, d3};
	return sizeof(id) == sizeof(expected) && std::memcmp(&id, expected, sizeof(id)) == 0;
}

} // namespace

int main()
{
	RulesToTheEnd(); // the overlay types' destructors tell the rules (w12a_typerules.h)
	long const pointerError = static_cast<long>(0x80004003u);
	{
		OverlayTypeClass type;
		type.ArrayIndex = 23;
		Concrete<OverlayClass> overlay;
		overlay.Type = &type;
		ObjectClass const * object = &overlay;
		ClassID id{};
		Check("overlay: GetClassID S_OK", object->GetClassID(&id) == 0);
		Check("overlay: the class id", SameID(id, 0x0E272DC7u, 0x11D19C0Fu, 0xA00009B7u, 0xD1AFDD24u));
		Check("overlay: null is E_POINTER", object->GetClassID(nullptr) == pointerError);
		Check("overlay: 0xB0 bytes", object->Size() == 0xB0);
		Check("overlay: the type slot answers Type", object->GetType() == &type);
		overlay.Type = nullptr;
		Check("overlay: or null", object->GetType() == nullptr);
		Point2D const where{3, 4};
		RectangleStruct const bounds{0, 0, 10, 10};
		bool const redrawBefore = overlay.NeedsRedraw;
		object->DrawIt(&where, &bounds);
		object->DrawIt(nullptr, nullptr);
		Check("overlay: DrawIt does nothing", overlay.NeedsRedraw == redrawBefore);

		AbstractClass const * base = &type;
		Check("overlay type: GetClassID S_OK", base->GetClassID(&id) == 0);
		Check("overlay type: the class id", SameID(id, 0x5AF2CE79u, 0x11D20634u, 0x6000A4ACu, 0xB55B0508u));
		Check("overlay type: null is E_POINTER", base->GetClassID(nullptr) == pointerError);
		Check("overlay type: 700 bytes", base->Size() == 700);
		Check("overlay type: GetArrayIndex is ArrayIndex", base->GetArrayIndex() == 23);
	}
	{
		HouseTypeClass country;
		country.TypeIndex = 4;
		country.ArrayIndex = 11;
		AbstractClass * base = &country;
		ClassID id{};
		Check("country: GetClassID S_OK", base->GetClassID(&id) == 0);
		Check("country: the class id", SameID(id, 0x1DD43928u, 0x11D2046Bu, 0x6000A4ACu, 0xB55B0508u));
		Check("country: null is E_POINTER", base->GetClassID(nullptr) == pointerError);
		unsigned long long size = ~0ull;
		Check("country: GetSizeMax S_OK", base->GetSizeMax(&size) == 0);
		Check("country: 0x1B4 with a zero high half", size == 0x1B4ull);
		Check("country: GetSizeMax null is E_POINTER", base->GetSizeMax(nullptr) == pointerError);
		Check("country: 0x1B0 bytes", base->Size() == 0x1B0);
		Check("country: slot 16 answers the index at +0xB4", base->GetArrayIndex() == 4);
		Check("country: HouseType (14)", static_cast<int>(base->WhatAmI()) == 0xE);
		country.Dirty = false;
		Check("country: IsDirty is S_OK even when clean", base->IsDirty() == 0);
		country.Dirty = true;
		Check("country: and when dirty", base->IsDirty() == 0);
		Check("country: AddRef and Release answer 1", base->AddRef() == 1 && base->Release() == 1 && base->AddRef() == 1);
	}
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
