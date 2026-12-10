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
// Expected values by hand from the disassembly. ObjectTypeClass's Load
// (0x5F9720), loading constructor (0x5F7320), LoadVoxel (0x5F8110) and Save
// (0x5F9950) are converted (wave 14b) and real. The theater image is taken from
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
#include <vector>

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

// An in-memory stream; `Fail` answers every call with STG_E_READFAULT.
struct ByteStream : IStream
{
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		if (Fail) {
			return static_cast<long>(static_cast<int>(0x8003001Eu));
		}
		std::size_t const left = Bytes.size() - Position;
		std::size_t const take = count < left ? count : left;
		if (take != 0) {
			std::memcpy(buffer, Bytes.data() + Position, take);
		}
		Position += take;
		if (read != nullptr) {
			*read = static_cast<unsigned long>(take);
		}
		return 0;
	}
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * written) override
	{
		if (Fail) {
			return static_cast<long>(static_cast<int>(0x8003001Eu));
		}
		unsigned char const * const bytes = static_cast<unsigned char const *>(buffer);
		Bytes.insert(Bytes.end(), bytes, bytes + count);
		if (written != nullptr) {
			*written = count;
		}
		return 0;
	}
	std::vector<unsigned char> Bytes;
	std::size_t Position = 0;
	bool Fail = false;
};

// ObjectTypeClass's Load (0x5F9720), loading constructor (0x5F7320) and
// LoadVoxel (0x5F8110) are converted (wave 14b, middle range) and checked
// by their effect: the image read back, the image pointer cleared, no
// voxel body for a file that is not there.
void TestLoad()
{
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
	type.Strength = 77;
	// The three pointers travel in the image as their ids (wave 32a).
	type.Trailer = Fake<AnimTypeClass>(0x1000);
	type.AirburstWeapon = Fake<WeaponTypeClass>(0x2000);
	type.ShrapnelWeapon = Fake<WeaponTypeClass>(0x3000);
	ByteStream stream;
	CheckIs("load: saved first", type.Save(&stream, 1), 0);
	type.Strength = 5;
	std::strcpy(type.ImageFile, "w14vother");
	SwizzleManagerClass & swizzle = SwizzleManagerClass::Instance;
	swizzle.Swizzles_Old.Clear();
	swizzle.Swizzles_New.Clear();

	// A failing base Load is answered; nothing else is done.
	ByteStream failing;
	failing.Fail = true;
	Check("load: a failure answered", static_cast<unsigned>(type.Load(&failing)) == 0x8003001Eu);
	Check("load: then nothing", type.Image == nullptr && swizzle.Swizzles_Old.Count == 0 && type.Strength == 5
		&& type.Trailer == Fake<AnimTypeClass>(0x1000));

	// Success: the image read (ObjectTypeClass's part), the constructor
	// (the image pointer cleared), the voxel (no file: no body), the
	// theater image under the loaded name, the three pointers; 0.
	CheckIs("load: 0", type.Load(&stream), 0);
	Check("load: the image read back", type.Strength == 77 && std::strcmp(type.ImageFile, "w14vshell") == 0);
	Check("load: here I am, under the saved address", swizzle.Swizzles_New.Count == 1
		&& swizzle.Swizzles_New.Items[0].Pointer == &type);
	Check("load: no voxel body", type.MainVoxel.VXL == nullptr && type.MainVoxel.HVA == nullptr);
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
	swizzle.Swizzles_New.Clear();

	// Null pointers ask for nothing: the type saved again with them.
	ByteStream nulls;
	CheckIs("load: saved with null pointers", type.Save(&nulls, 1), 0);
	CheckIs("load: none to swizzle, 0", type.Load(&nulls), 0);
	CheckIs("load: no requests", swizzle.Swizzles_Old.Count, 0);
	swizzle.Swizzles_New.Clear();
	MixFileClass::CacheRoot = savedRoot;
}

// ObjectTypeClass::Save (0x5F9950) is converted (wave 14b, middle range):
// the address and the image written, the dirty flag cleared on request.
void TestSave()
{
	BulletTypeClass & type = *new BulletTypeClass("w14vSaved");
	type.Strength = 31;
	type.Dirty = true;
	ByteStream out;
	CheckIs("save: success is 0", type.Save(&out, 1), 0);
	Check("save: the address and the image", out.Bytes.size() == 4u + static_cast<unsigned>(type.Size())
		&& out.Bytes[4 + 0xA0] == 31);
	Check("save: the dirty flag cleared", !type.Dirty);
	type.Dirty = true;
	ByteStream failing;
	failing.Fail = true;
	Check("save: a failure answered", static_cast<unsigned>(type.Save(&failing, 0)) == 0x8003001Eu);
	Check("save: kept dirty without the flag", type.Dirty);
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
	unsigned long OPENYR_SYSTEM_CALL Release() override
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
