// More of the overlay types and the spotlights (wave 11b, middle range).
// VERIFIES 0x5FE570 (OverlayTypeClass::CreateObject)
// VERIFIES 0x5FE470 (OverlayTypeClass::FindIndex)
// VERIFIES 0x5FF390 (SpotlightClass::UpdateAll)
// VERIFIES 0x5FF800 (SpotlightClass::FreeCache)
//
// Expected values by hand from the disassembly. The overlay is made by
// OverlayClass's converted constructor (0x5FC380), which leaves an
// overlay at the zero cell off the map; FindIndex's compare is the
// executable's case-insensitive one (separately verified). The types
// stay allocated (their destructor is not converted); the list is
// shortened again.
#include "graphics/surface.h"
#include "overlay/overlayclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "runtime/fixes.h"
#include "spotlight/spotlightclass.h"

#include <cstdio>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

void TestCreateObject()
{
	int const before = OverlayTypeClass::Array.Count;
	int const overlays = OverlayClass::Array.Count;
	OverlayTypeClass * const type = new OverlayTypeClass("W11MOV");
	ObjectClass * const made = type->CreateObject(nullptr);
	Check("create: an overlay", made != nullptr && made->WhatAmI() == AbstractType::Overlay);
	OverlayClass * const overlay = static_cast<OverlayClass *>(made);
	Check("create: of this type", overlay->Type == type);
	Check("create: listed, not placed", OverlayClass::Array.Count == overlays + 1
		&& OverlayClass::Array.Items[overlays] == overlay && overlay->InLimbo);
	Check("create: no house placing", OverlayClass::PlacingOwnerIndex == -1);
	// The overlay is taken off the list and left allocated (OverlayClass
	// has no converted destructor).
	OverlayClass::Array.Count = overlays;
	OverlayTypeClass::Array.Count = before;
}

void TestFindIndex()
{
	int const before = OverlayTypeClass::Array.Count;
	OverlayTypeClass * const gems = new OverlayTypeClass("GEM01");
	OverlayTypeClass * const wall = new OverlayTypeClass("GAWALL");
	OverlayTypeClass * const gems2 = new OverlayTypeClass("gem01");
	Check("find: by ID", OverlayTypeClass::FindIndex("GAWALL") == before + 1);
	Check("find: any case, the first", OverlayTypeClass::FindIndex("Gem01") == before);
	Check("find: missing", OverlayTypeClass::FindIndex("GEM02") == -1);
	Check("find: null", OverlayTypeClass::FindIndex(nullptr) == -1);
	// The list is searched as it is: with the first taken off, the other
	// spelling is found.
	OverlayTypeClass::Array.RemoveItem(before);
	Check("find: now the second", OverlayTypeClass::FindIndex("GEM01") == before + 1
		&& OverlayTypeClass::Array.Items[before] == wall && OverlayTypeClass::Array.Items[before + 1] == gems2);
	(void)gems;
	OverlayTypeClass::Array.Count = before;
}

void TestUpdateAll()
{
	int const before = SpotlightClass::Array.Count;
	SpotlightClass * const a = new SpotlightClass(CoordStruct{1, 2, 3}, 50);
	SpotlightClass * const b = new SpotlightClass(CoordStruct{4, 5, 6}, 60);
	SpotlightClass * const c = new SpotlightClass(CoordStruct{7, 8, 9}, 70);
	a->MovementRadius = 64; // 72 after one round, 80 after two
	b->MovementRadius = 72; // 80 after one round: gone
	c->MovementRadius = 0;
	SpotlightClass::UpdateAll();
	Check("update: b gone after one round", SpotlightClass::Array.Count == before + 2
		&& SpotlightClass::Array.Items[before] == a && SpotlightClass::Array.Items[before + 1] == c);
	Check("update: the others widened by 8", a->MovementRadius == 72 && c->MovementRadius == 8);
	// A null entry: the executable writes its radius through null; with
	// the fix (SpotlightUpdateAllNullEntry) it is passed over.
	if constexpr (Fixes::Enabled) {
		SpotlightClass::Array.AddItem(nullptr);
	}
	SpotlightClass::UpdateAll();
	Check("update: a gone after two rounds", SpotlightClass::Array.Count == before + (Fixes::Enabled ? 2 : 1)
		&& SpotlightClass::Array.Items[before] == c
		&& (!Fixes::Enabled || SpotlightClass::Array.Items[before + 1] == nullptr));
	Check("update: c at 16", c->MovementRadius == 16);
	if constexpr (Fixes::Enabled) {
		SpotlightClass::Array.RemoveItem(before + 1);
	}
	// Eight more rounds take c to 80.
	for (int i = 0; i < 7; ++i) {
		SpotlightClass::UpdateAll();
	}
	Check("update: c at 72 still listed", SpotlightClass::Array.Count == before + 1 && c->MovementRadius == 72);
	SpotlightClass::UpdateAll();
	Check("update: all gone", SpotlightClass::Array.Count == before);
	SpotlightClass::UpdateAll();
	Check("update: nothing to do", SpotlightClass::Array.Count == before);
}

int surfacesDeleted = 0;

class CountedSurface : public BSurface
{
public:
	CountedSurface() : BSurface(4, 2) {}
	~CountedSurface() override { ++surfacesDeleted; }
};

void TestFreeCache()
{
	SpotlightClass::DrawBuffer = ::operator new(64);
	SpotlightClass::SurfaceCache[0] = new CountedSurface;
	SpotlightClass::SurfaceCache[40] = new CountedSurface;
	SpotlightClass::SurfaceCache[73] = new CountedSurface;
	SpotlightClass::CacheBuilt = true;
	SpotlightClass::FreeCache();
	Check("free: three pictures deleted", surfacesDeleted == 3);
	bool allNull = true;
	for (Surface * surface : SpotlightClass::SurfaceCache) {
		allNull = allNull && surface == nullptr;
	}
	Check("free: all null", allNull && SpotlightClass::DrawBuffer == nullptr);
	Check("free: CacheBuilt kept", SpotlightClass::CacheBuilt);
	// Again: nothing to free.
	SpotlightClass::FreeCache();
	Check("free: again, nothing", surfacesDeleted == 3 && SpotlightClass::DrawBuffer == nullptr);
	SpotlightClass::CacheBuilt = false;
}

} // namespace

int main()
{
	TestCreateObject();
	TestFindIndex();
	TestUpdateAll();
	TestFreeCache();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
