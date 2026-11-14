// VERIFIES 0x46C440
// VERIFIES 0x46C560
// VERIFIES 0x46C6A0
// VERIFIES 0x46C730
// VERIFIES 0x46B960
// VERIFIES 0x4AF5E0
// VERIFIES 0x69ECF0
// VERIFIES 0x4662E0
// VERIFIES 0x4E6860
// Projectile types and the leftovers of the vehicle range (wave 14a):
// BulletTypeClass's FindOrAllocateIndex (?), ComputeCRC, Load and Save; the
// vector sum the projectile's flight uses (0x46B960); the plain destructors
// of the drive and ship locomotors (the locomotor underneath released); and
// the two static projectile lists as the static constructors leave them.
//
// Expected values by hand from the disassembly. The pending calls the test
// answers: ObjectTypeClass's Load (0x5F9720), loading constructor (0x5F7320),
// LoadVoxel (0x5F8110) and Save (0x5F9950). The theater image is taken from
// the mix cache, where the test puts a picture under the CRC of the file
// name (the CRCEngine over the upper-cased name, as MixFileClass::Retrieve
// asks for it).
#include "fakes.h"

#include "bullet/bulletclass.h"
#include "bullet/bulletmath.h"
#include "bullettype/bullettypeclass.h"
#include "graphics/shpstruct.h"
#include "locomotion/drivelocomotionclass.h"
#include "locomotion/shiplocomotionclass.h"
#include "mix/mixfileclass.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "runtime/crc.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "swizzle/swizzlemanagerclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

template<class T>
T * Fake(std::uintptr_t id)
{
	return reinterpret_cast<T *>(id);
}

// The static constructors run before main: empty, unallocated, initialized,
// growing by 10.
void TestStaticLists()
{
	auto const empty = [](DynamicVectorClass<BulletClass *> const & list) {
		return list.Items == nullptr && list.Capacity == 0 && list.IsInitialized && !list.IsAllocated
			&& list.Count == 0 && list.CapacityIncrement == 10;
	};
	Check("static: BulletClass::Array empty", empty(BulletClass::Array));
	Check("static: BulletClass::ScalableBullets empty", empty(BulletClass::ScalableBullets));
}

void TestFindOrAllocateIndex()
{
	BulletTypeClass * const shell = new BulletTypeClass("w14vShell");
	int const count = BulletTypeClass::Array.Count;
	int const shellAt = BulletTypeClass::Array.FindItemIndex(shell);
	Check("index: the shell is listed", shellAt >= 0);
	CheckIs("index: <none>", BulletTypeClass::FindOrAllocateIndex("<none>"), -1);
	CheckIs("index: <NONE>", BulletTypeClass::FindOrAllocateIndex("<NONE>"), -1);
	CheckIs("index: nothing made for <none>", BulletTypeClass::Array.Count, count);
	CheckIs("index: by id, any case", BulletTypeClass::FindOrAllocateIndex("W14VSHELL"), shellAt);
	CheckIs("index: nothing made for a known one", BulletTypeClass::Array.Count, count);
	CheckIs("index: a new one, at the end", BulletTypeClass::FindOrAllocateIndex("w14vFlak"), count);
	Check("index: made under its name", BulletTypeClass::Array.Count == count + 1
		&& std::strcmp(BulletTypeClass::Array.Items[count]->ID, "w14vFlak") == 0
		&& BulletTypeClass::Array.Items[count]->Cluster == 1);
	CheckIs("index: then found", BulletTypeClass::FindOrAllocateIndex("w14vflak"), count);
	// "none" means no type to FindOrAllocate, but is a name here.
	CheckIs("index: none is a name", BulletTypeClass::FindOrAllocateIndex("none"), count + 1);
	Check("index: none made", BulletTypeClass::Array.Count == count + 2
		&& std::strcmp(BulletTypeClass::Array.Items[count + 1]->ID, "none") == 0);
}

unsigned Crc(BulletTypeClass const & type)
{
	CRCEngine crc;
	type.ComputeCRC(crc);
	return crc();
}

void TestComputeCRC()
{
	BulletTypeClass & type = *new BulletTypeClass("w14vCrc");
	type.Airburst = true;
	type.Shadow = false;
	type.Arcing = true;
	type.Dropping = false;
	type.Level = true;
	type.Inviso = true;
	type.Proximity = false;
	type.Ranged = true;
	type.NoRotate = false;
	type.Inaccurate = true;
	type.FlakScatter = true;
	type.AA = false;
	type.AG = true;
	type.Degenerates = true;
	type.Bouncy = false;
	type.Elasticity = 0.375;
	type.Acceleration = 9;
	type.ROT = 12;
	type.Arm = 3;
	type.Flat = true;

	// The order by hand: AbstractTypeClass's part, the fifteen flags, the
	// double, three ints, the last flag.
	CRCEngine expected;
	type.AbstractTypeClass::ComputeCRC(expected);
	for (bool const flag : {true, false, true, false, true, true, false, true, false, true, true, false, true, true,
			 false}) {
		expected(flag);
	}
	expected(0.375);
	expected(9);
	expected(12);
	expected(3);
	expected(true);
	CheckIs("crc: the keys in order", Crc(type), expected());

	// Not summed: Floater, SubjectToCliffs, SubjectToElevation,
	// SubjectToWalls, VeryHigh and the other keys.
	unsigned const before = Crc(type);
	type.Floater = true;
	type.SubjectToCliffs = true;
	type.SubjectToElevation = true;
	type.SubjectToWalls = true;
	type.VeryHigh = true;
	type.Cluster = 7;
	type.ShrapnelCount = 4;
	type.SpawnDelay = 11;
	type.CourseLockDuration = 5;
	type.Vertical = true;
	CheckIs("crc: the other keys not summed", Crc(type), before);
	type.Arm = 4;
	Check("crc: Arm summed", Crc(type) != before);
	type.Arm = 3;
	type.Flat = false;
	Check("crc: Flat summed", Crc(type) != before);
	type.Flat = true;
	type.Elasticity = 0.5;
	Check("crc: Elasticity summed", Crc(type) != before);
}

void TestLoad()
{
	std::string calls;
	long answer = 0;
	BulletTypeClass * loadedSelf = nullptr;
	IStream * loadedStream = nullptr;
	Pending::Handler load(0x5F9720, [&](ObjectTypeClass * self, IStream * stream) -> long {
		calls += "load ";
		loadedSelf = static_cast<BulletTypeClass *>(self);
		loadedStream = stream;
		return answer;
	});
	Pending::Handler noinit(0x5F7320, [&](ObjectTypeClass * self) {
		calls += self == loadedSelf ? "noinit " : "noinit(other) ";
	});
	Pending::Handler voxel(0x5F8110, [&](ObjectTypeClass * self) {
		calls += self == loadedSelf ? "voxel " : "voxel(other) ";
	});

	// The picture the theater image finds: "w14vshell.SHP", 20 by 12.
	static SHPStruct picture{};
	picture.Width = 20;
	picture.Height = 12;
	CRCEngine nameCrc;
	char const upper[] = "W14VSHELL.SHP";
	MixFileClass::CacheNode node{nullptr, nullptr,
		static_cast<int>(nameCrc(upper, static_cast<int>(std::strlen(upper)))), &picture};
	MixFileClass::CacheNode * const savedRoot = MixFileClass::CacheRoot;
	MixFileClass::CacheRoot = &node;

	BulletTypeClass & type = *new BulletTypeClass("w14vLoaded");
	std::strcpy(type.ImageFile, "w14vshell");
	type.Trailer = Fake<AnimTypeClass>(0x1000);
	type.AirburstWeapon = Fake<WeaponTypeClass>(0x2000);
	type.ShrapnelWeapon = Fake<WeaponTypeClass>(0x3000);
	SwizzleManagerClass & swizzle = SwizzleManagerClass::Instance;
	swizzle.Swizzles_Old.Clear();
	int stream = 0;
	IStream * const fakeStream = reinterpret_cast<IStream *>(&stream);

	// A failing base Load is answered; nothing else is done.
	answer = static_cast<long>(0x80004005u);
	Check("load: a failure answered", static_cast<unsigned>(type.Load(fakeStream)) == 0x80004005u);
	Check("load: the base asked with the stream", calls == "load " && loadedSelf == &type
		&& loadedStream == fakeStream);
	Check("load: then nothing", type.Image == nullptr && swizzle.Swizzles_Old.Count == 0
		&& type.Trailer == Fake<AnimTypeClass>(0x1000));

	// Success (S_FALSE too): the constructor, the voxel, the image, the
	// three pointers; 0.
	calls.clear();
	answer = 1;
	CheckIs("load: 0", type.Load(fakeStream), 0);
	Check("load: base, constructor, voxel", calls == "load noinit voxel ");
	Check("load: the theater image", type.Image == &picture && !type.ImageAllocated && type.MaxDimension == 20);
	CheckIs("load: three swizzle requests", swizzle.Swizzles_Old.Count, 3);
	if (swizzle.Swizzles_Old.Count == 3) {
		SwizzlePointerClass const * const r = swizzle.Swizzles_Old.Items;
		Check("load: Trailer, AirburstWeapon, ShrapnelWeapon",
			r[0].ID == 0x1000 && r[0].Pointer == reinterpret_cast<void **>(&type.Trailer) && r[1].ID == 0x2000
				&& r[1].Pointer == reinterpret_cast<void **>(&type.AirburstWeapon) && r[2].ID == 0x3000
				&& r[2].Pointer == reinterpret_cast<void **>(&type.ShrapnelWeapon));
	}
	Check("load: the pointers wait for their objects", type.Trailer == nullptr && type.AirburstWeapon == nullptr
		&& type.ShrapnelWeapon == nullptr);
	swizzle.Swizzles_Old.Clear();

	// Null pointers ask for nothing.
	calls.clear();
	answer = 0;
	CheckIs("load: none to swizzle, 0", type.Load(fakeStream), 0);
	CheckIs("load: no requests", swizzle.Swizzles_Old.Count, 0);
	MixFileClass::CacheRoot = savedRoot;
}

void TestSave()
{
	long answer = 0;
	int clearDirty = -1;
	ObjectTypeClass * savedSelf = nullptr;
	Pending::Handler save(0x5F9950, [&](ObjectTypeClass * self, IStream *, int clear) -> long {
		savedSelf = self;
		clearDirty = clear;
		return answer;
	});
	BulletTypeClass & type = *new BulletTypeClass("w14vSaved");
	answer = 1;
	CheckIs("save: success is 0", type.Save(nullptr, 1), 0);
	Check("save: the base asked with the flag", savedSelf == &type && clearDirty == 1);
	answer = static_cast<long>(0x80030103u);
	Check("save: a failure answered", static_cast<unsigned>(type.Save(nullptr, 0)) == 0x80030103u && clearDirty == 0);
}

// Each sum chopped: 1e16 + 1.5 lies between 1e16 and the next double up
// (1e16 + 2), nearer the latter; chopping keeps 1e16 (and -1e16 for the
// negative sum).
void TestVectorAdd()
{
	Vector3D<double> sum{1e16, -1e16, 0.25};
	Vector3D<double> const step{1.5, -1.5, 0.5};
	Vector3D<double> & answer = BulletMath::Add(sum, step);
	Check("add: the sum answered", &answer == &sum);
	Check("add: chopped toward zero", sum.X == 1e16 && sum.Y == -1e16 && sum.Z == 0.75);
	// 1e16 - 3 lies between 1e16 - 4 and 1e16 - 2: chopped to the former;
	// the other two sums are exact.
	BulletMath::Add(sum, Vector3D<double>{-3.0, 2.0, -1.0});
	Check("add: again", sum.X == 1e16 - 4.0 && sum.Y == -1e16 + 2.0 && sum.Z == -0.25);
}

// A locomotor underneath whose releases are counted.
struct Underneath : FakeLocomotion
{
	unsigned long Release() override
	{
		++Releases;
		return 0;
	}
	int Releases = 0;
};

template<class Base>
void TestDestructor(char const * name)
{
	Underneath under;
	{
		FakeTracked<Base> loco;
		loco.Piggybackee = &under;
	}
	if (under.Releases != 1) {
		std::printf("FAIL %s destructor: the locomotor underneath released %d times\n", name, under.Releases);
		++failures;
	}
	{
		FakeTracked<Base> loco;
	}
	CheckIs("destructor: none underneath, nothing released", under.Releases, 1);
}

} // namespace

int main()
{
	TestStaticLists();
	static ScenarioClass scenario;
	static RulesClass rules;
	ScenarioClass::Instance = &scenario;
	RulesClass::Instance = &rules;
	TestFindOrAllocateIndex();
	TestComputeCRC();
	TestLoad();
	TestSave();
	TestVectorAdd();
	TestDestructor<DriveLocomotionClass>("Drive");
	TestDestructor<ShipLocomotionClass>("Ship");
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
