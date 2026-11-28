// Wave 24a, fork B, the 0x6B0000 .. 0x6DFFFF pieces: SuperClass's
// destructor, the superweapon kind by name, a command button shape given
// up, rc_ptr<PlayerProfile>'s destructor, the warm palette, the pictures'
// Shrink and SwizzleManagerClass's destructor.
// VERIFIES 0x6CB120
// VERIFIES 0x6CE220
// VERIFIES 0x6CE570
// VERIFIES 0x6CFC80
// VERIFIES 0x6C8840
// VERIFIES 0x6B93E0
// VERIFIES 0x6BAEF0
// VERIFIES 0x6CF1D0
//
// Expected values by hand from the disassembly.
#include "object/pointerexpirednotification.h"
#include "session/playerprofileptr.h"
#include "sidebar/commandbuttonshape.h"
#include "sidebar/sidebarclass.h"
#include "super/superclass.h"
#include "super/superweaponkind.h"
#include "swizzle/swizzlemanagerclass.h"
#include "ui/pcx.h"

#include <cstdio>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

template <typename T>
int Times(DynamicVectorClass<T> const & vector, T item)
{
	int count = 0;
	for (int i = 0; i < vector.Count; ++i) {
		count += vector.Items[i] == item ? 1 : 0;
	}
	return count;
}

void TestSuperDestructor()
{
	auto & anims = PointerExpiredNotification::NotifyInvalidAnim.Array;
	auto & types = PointerExpiredNotification::NotifyInvalidType.Array;
	auto & houses = PointerExpiredNotification::NotifyInvalidHouse.Array;
	SuperClass * const other = new SuperClass();
	SuperClass * const super = new SuperClass();
	AbstractClass * const self = super;
	int const animsBefore = anims.Count;
	int const typesBefore = types.Count;
	int const housesBefore = houses.Count;
	int const timersBefore = SuperClass::ShowTimers.Count;
	int const arrayBefore = SuperClass::Array.Count;
	// Listed once in each list, twice on the animation list (an earlier
	// animation died: AnimationGotInvalid); `other` after it everywhere.
	super->AnimationGotInvalid = true;
	anims.AddItem(self);
	anims.AddItem(self);
	anims.AddItem(other);
	types.AddItem(self);
	types.AddItem(other);
	houses.AddItem(self);
	houses.AddItem(other);
	SuperClass::ShowTimers.AddItem(super);
	SuperClass::ShowTimers.AddItem(other);
	SuperClass::Array.AddItem(super);
	SuperClass::Array.AddItem(other);
	delete super; // the deleting form, 0x6CE220
	Check("super dtor: off the animation list once (no animation: one removal)",
		anims.Count == animsBefore + 2 && Times(anims, self) == 1 && Times<AbstractClass *>(anims, other) == 1);
	Check("super dtor: off the type list", types.Count == typesBefore + 1 && Times(types, self) == 0
		&& types.Items[types.Count - 1] == other);
	Check("super dtor: off the house list", houses.Count == housesBefore + 1 && Times(houses, self) == 0
		&& houses.Items[houses.Count - 1] == other);
	Check("super dtor: off ShowTimers", SuperClass::ShowTimers.Count == timersBefore + 1
		&& SuperClass::ShowTimers.Items[SuperClass::ShowTimers.Count - 1] == other);
	Check("super dtor: off Array", SuperClass::Array.Count == arrayBefore + 1
		&& SuperClass::Array.Items[SuperClass::Array.Count - 1] == other);
	// The leftover entry of the dead weapon goes from the animation list by
	// hand; `other` leaves its lists through its own destructor.
	anims.RemoveItem(anims.FindItemIndex(self));
	other->AnimationGotInvalid = true;
	delete other;
	Check("other dtor: every list as before", anims.Count == animsBefore && types.Count == typesBefore
		&& houses.Count == housesBefore && SuperClass::ShowTimers.Count == timersBefore
		&& SuperClass::Array.Count == arrayBefore);
}

void TestKindFromName()
{
	Check("kind: MultiMissile 0", SuperWeapon_Kind_From_Name("MultiMissile") == 0);
	Check("kind: case ignored", SuperWeapon_Kind_From_Name("lightningSTORM") == 2);
	Check("kind: ChronoWarp 4", SuperWeapon_Kind_From_Name("ChronoWarp") == 4);
	Check("kind: PsychicReveal 11", SuperWeapon_Kind_From_Name("PsychicReveal") == 11);
	Check("kind: unknown -1", SuperWeapon_Kind_From_Name("NukeSpecial") == -1);
	Check("kind: empty -1", SuperWeapon_Kind_From_Name("") == -1);
}

void TestCommandButtonShape()
{
	SHPStruct * const savedShape = TabClass::CommandButtonShapes[3];
	bool const savedOwned = TabClass::CommandButtonShapeOwned[3];
	SHPStruct * const block = static_cast<SHPStruct *>(::operator new(32));
	TabClass::CommandButtonShapes[3] = block;
	TabClass::CommandButtonShapeOwned[3] = true;
	SHPStruct * const neighbour = TabClass::CommandButtonShapes[4];
	Free_Command_Button_Shape(3); // the block freed (a leak check would see it)
	Check("button shape owned: freed, both cleared",
		TabClass::CommandButtonShapes[3] == nullptr && !TabClass::CommandButtonShapeOwned[3]);
	Check("button shape: the next slot untouched", TabClass::CommandButtonShapes[4] == neighbour);
	alignas(8) static unsigned char borrowed[16];
	TabClass::CommandButtonShapes[3] = reinterpret_cast<SHPStruct *>(borrowed);
	Free_Command_Button_Shape(3);
	Check("button shape borrowed: only the pointer cleared",
		TabClass::CommandButtonShapes[3] == nullptr && !TabClass::CommandButtonShapeOwned[3]);
	TabClass::CommandButtonShapes[3] = savedShape;
	TabClass::CommandButtonShapeOwned[3] = savedOwned;
}

int profilesGone = 0;

struct Held : RefCounted
{
	~Held() override { ++profilesGone; }
};

void TestProfilePointer()
{
	Held * const held = new Held;
	held->RefCount = 1; // one reference of its own
	rc_ptr<PlayerProfile> * const pointer = new rc_ptr<PlayerProfile>(held);
	Check("profile pointer: a reference taken", held->RefCount == 2 && pointer->Pointer == held);
	delete pointer; // 0x6C8840 with 1
	Check("profile pointer: its reference released, the profile kept", held->RefCount == 1 && profilesGone == 0);
	rc_ptr<PlayerProfile> * const last = new rc_ptr<PlayerProfile>(held);
	held->RefCount = 1; // the pointer's reference the only one
	delete last;
	Check("profile pointer: the last reference released, the profile deleted", profilesGone == 1);
}

void TestWarmPalette()
{
	BytePalette palette;
	palette.Entries[0] = ColorStruct{10, 20, 30};
	palette.Entries[1] = ColorStruct{200, 170, 255};
	palette.Entries[2] = ColorStruct{0, 171, 3};
	palette.Entries[255] = ColorStruct{255, 7, 4};
	PCX::Warm_Palette(palette);
	// 20 * 15 / 10 = 30; 170 * 15 / 10 = 255 exactly; 171 * 15 / 10 = 256
	// cut to 255; 7 * 15 / 10 = 10 (10.5 rounded down); blue / 4.
	auto same = [](ColorStruct const & c, int r, int g, int b) { return c.R == r && c.G == g && c.B == b; };
	Check("warm: entry 0", same(palette.Entries[0], 30, 10, 7));
	Check("warm: entry 1 at 255", same(palette.Entries[1], 255, 200, 63));
	Check("warm: entry 2 cut to 255", same(palette.Entries[2], 255, 0, 0));
	Check("warm: entry 255", same(palette.Entries[255], 10, 255, 1));
	Check("warm: a black entry stays black", same(palette.Entries[100], 0, 0, 0));
}

void TestShrinkPictures()
{
	PCX * const cache = new PCX; // 128 buckets, MinTableSize 128
	unsigned const bits = cache->Pictures.TableBits;
	cache->Shrink_Pictures();
	Check("shrink: at MinTableSize, kept", cache->Pictures.TableSize == 128 && cache->Pictures.TableBits == bits);
	PCX::Entry entry;
	entry.Surface = reinterpret_cast<BSurface *>(0x1234);
	Wstring const name("menu.pcx");
	cache->Pictures.Insert(name, entry);
	cache->Pictures.MinTableSize = 64;
	cache->Pictures.KeepSize = true;
	cache->Shrink_Pictures();
	Check("shrink: KeepSize, kept", cache->Pictures.TableSize == 128);
	cache->Pictures.KeepSize = false;
	cache->Shrink_Pictures();
	PCX::Entry * const found = cache->Pictures.Find(name);
	Check("shrink: halved, one bit less, the picture still found", cache->Pictures.TableSize == 64
		&& cache->Pictures.TableBits == bits - 1 && found != nullptr && found->Surface == entry.Surface);
	cache->Shrink_Pictures();
	Check("shrink: at the new minimum, kept", cache->Pictures.TableSize == 64);
	cache->Pictures.MinTableSize = 0;
	cache->Shrink_Pictures();
	Check("shrink: unsigned compare, 32", cache->Pictures.TableSize == 32);
}

void TestSwizzleDestructor()
{
	void * slot = reinterpret_cast<void *>(0x5000);
	int object = 0;
	{
		SwizzleManagerClass manager;
		manager.Swizzle(&slot);
		manager.Here_I_Am(0x5000, &object);
	} // 0x6CF1D0: the pointer resolved
	Check("swizzle dtor: the pointer resolved", slot == &object);
}

} // namespace

int main()
{
	TestSuperDestructor();
	TestKindFromName();
	TestCommandButtonShape();
	TestProfilePointer();
	TestWarmPalette();
	TestShrinkPictures();
	TestSwizzleDestructor();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
