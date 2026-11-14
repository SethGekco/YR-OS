// VERIFIES 0x427A80
// VERIFIES 0x428800
// AnimTypeClass's theater art (slot 24) and Load (wave 14b, lower range).
//
// Expected values by hand from the disassembly. The pictures come from
// MixFileClass::Retrieve (converted), which finds a file on disk under the
// name asked for: the test writes "W14LANIM.TEM" (the temperate
// extension) and nothing for the other theaters, so the name asked shows
// in whether a picture came back (Retrieve's cache answers the same
// pointer again). Load2DArt (slot 40) is recorded by an override.
#include "w12n_common.h"

#include "animtype/animtypeclass.h"
#include "game/globals.h"
#include "mix/mixfileclass.h"
#include "scenario/scenarioclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "theater/theater.h"
#include "types/warheadtypeclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

struct Recorded : AnimTypeClass
{
	void Load2DArt(int theater) override
	{
		++Loads;
		LastTheater = theater;
	}
	int Loads = 0;
	int LastTheater = -9;
};

char const * const PictureName = "W14LANIM.TEM";

bool WritePicture()
{
	unsigned char bytes[8 + 0x18] = {0, 0, 4, 0, 4, 0, 1, 0};
	std::FILE * file = std::fopen(PictureName, "wb");
	if (file == nullptr) {
		return false;
	}
	std::fwrite(bytes, 1, sizeof bytes, file);
	std::fclose(file);
	return true;
}

void Name(AnimTypeClass & type, char const * id)
{
	std::strcpy(type.ID, id);
}

void TestTheaterArt()
{
	Check("wrote the picture", WritePicture());
	SHPStruct * const temperate = static_cast<SHPStruct *>(MixFileClass::Retrieve(PictureName, true));
	Check("the picture is found", temperate != nullptr);
	int const savedLast = Theater::LastTheater;
	bool const savedArmageddon = Unsorted::ArmageddonMode;
	Unsorted::ArmageddonMode = false;

	Recorded type;
	Name(type, "W14LANIM");
	type.Theater = true;
	type.NewTheater = true;
	// A picture of its own: freed, and the theater's fetched.
	type.Image = static_cast<SHPStruct *>(::operator new(16));
	type.ImageAllocated = true;
	Theater::LastTheater = -1;
	type.AnimTypeClass::LoadTheaterSpecificArt(0);
	Check("temperate: <ID>.TEM fetched, the own picture let go", type.Image == temperate && !type.ImageAllocated
		&& type.Loads == 0);
	// Snow: "W14LANIM.SNO" does not exist.
	type.AnimTypeClass::LoadTheaterSpecificArt(1);
	Check("snow: no such file, no picture", type.Image == nullptr && type.Loads == 0);
	// A shape that is not its own stays allocated elsewhere: only the
	// pointer goes.
	type.Image = temperate;
	type.ImageAllocated = false;
	type.AnimTypeClass::LoadTheaterSpecificArt(1);
	Check("snow again: the shared picture is not freed, only dropped", type.Image == nullptr && !type.ImageAllocated);

	// The theater already loaded: nothing.
	type.Image = temperate;
	Theater::LastTheater = 1;
	type.AnimTypeClass::LoadTheaterSpecificArt(1);
	Check("loaded already: nothing", type.Image == temperate && type.Loads == 0);
	// Unless in ArmageddonMode.
	Unsorted::ArmageddonMode = true;
	type.AnimTypeClass::LoadTheaterSpecificArt(1);
	Check("ArmageddonMode: loaded again", type.Image == nullptr);
	Unsorted::ArmageddonMode = false;
	Theater::LastTheater = -1;

	// DemandLoad: not the theater's picture; a NewTheater type runs
	// Load2DArt.
	type.Image = temperate;
	type.DemandLoad = true;
	type.AnimTypeClass::LoadTheaterSpecificArt(0);
	Check("DemandLoad: Load2DArt(0), the picture kept", type.Loads == 1 && type.LastTheater == 0
		&& type.Image == temperate);
	type.DemandLoad = false;
	// Not a Theater type: Load2DArt when NewTheater, else nothing.
	type.Theater = false;
	type.AnimTypeClass::LoadTheaterSpecificArt(2);
	Check("NewTheater: Load2DArt(2)", type.Loads == 2 && type.LastTheater == 2 && type.Image == temperate);
	type.NewTheater = false;
	type.AnimTypeClass::LoadTheaterSpecificArt(3);
	Check("neither: nothing", type.Loads == 2 && type.Image == temperate);
	type.Image = nullptr;

	Theater::LastTheater = savedLast;
	Unsorted::ArmageddonMode = savedArmageddon;
}

template<class T>
T * Fake(unsigned id)
{
	return reinterpret_cast<T *>(static_cast<std::uintptr_t>(id));
}

void TestLoad()
{
	SHPStruct * const temperate = static_cast<SHPStruct *>(MixFileClass::Retrieve(PictureName, true));
	ScenarioClass::Instance->Theater = 0;

	Recorded type;
	Name(type, "W14LANIM");
	type.ImageFile[0] = '\0';
	type.Damage = 12.5;
	type.Rate = 3;
	type.End = 17;
	type.LoopCount = 2;
	type.Next = Fake<AnimTypeClass>(0x1100);
	type.Spawns = Fake<AnimTypeClass>(0x1200);
	type.BounceAnim = Fake<AnimTypeClass>(0x1300);
	type.ExpireAnim = Fake<AnimTypeClass>(0x1400);
	type.TrailerAnim = Fake<AnimTypeClass>(0x1500);
	type.Warhead = Fake<WarheadTypeClass>(0x1600);
	type.TiberiumSpawnType = Fake<OverlayTypeClass>(0x1700);
	type.Elasticity = 0.75;
	type.DamageRadius = 99;
	type.MakeInfantry = 4;
	type.IsMeteor = true;
	type.Normalized = true;
	type.Layer = Layer::Air;
	type.Shadow = true;
	type.ShouldFogRemove = true;
	type.Theater = true;
	ByteStream stream;
	long const saved = type.AnimTypeClass::Save(&stream, 1);
	Check("save: 0, the address and the 0x378-byte image", saved == 0 && stream.Bytes.size() == 4 + 0x378);
	if (stream.Bytes.size() == 4 + 0x378) {
		double damage = 0.0;
		std::memcpy(&damage, &stream.Bytes[4 + 0x2A8], sizeof damage);
		Check("save: the animation fields at their offsets", damage == 12.5 && stream.Word(4 + 0x2B0) == 3
			&& stream.Word(4 + 0x2C0) == 17 && stream.Word(4 + 0x2C8) == 0x1100 && stream.Word(4 + 0x330) == 0x1600
			&& stream.Word(4 + 0x334) == 99 && stream.Bytes[4 + 0x356] == 1 && stream.Bytes[4 + 0x362] == 1
			&& stream.Word(4 + 0x364) == static_cast<unsigned>(Layer::Air) && stream.Bytes[4 + 0x372] == 1
			&& stream.Bytes[4 + 0x374] == 1);
	}

	// Back into a Theater type that is not DemandLoad: the theater's
	// picture for the scenario's theater, and no Load2DArt.
	Recorded back;
	long const loaded = back.AnimTypeClass::Load(&stream);
	Check("load: 0", loaded == 0);
	Check("load: the fields back", back.Damage == 12.5 && back.Rate == 3 && back.End == 17 && back.LoopCount == 2
		&& back.Elasticity == 0.75 && back.DamageRadius == 99 && back.MakeInfantry == 4 && back.IsMeteor
		&& back.Normalized && back.Layer == Layer::Air && back.Shadow && back.ShouldFogRemove
		&& std::strcmp(back.ID, "W14LANIM") == 0);
	Check("load: Theater: <ID>.TEM as the picture, no Load2DArt", back.Theater && back.Image == temperate
		&& back.Loads == 0);
	AnimTypeClass next;
	AnimTypeClass spawns;
	AnimTypeClass bounce;
	AnimTypeClass expire;
	AnimTypeClass trailer;
	WarheadTypeClass warhead;
	static char overlayBytes[16];
	SwizzleManagerClass::Instance.Here_I_Am(0x1100, static_cast<AnimTypeClass *>(&next));
	SwizzleManagerClass::Instance.Here_I_Am(0x1200, static_cast<AnimTypeClass *>(&spawns));
	SwizzleManagerClass::Instance.Here_I_Am(0x1300, static_cast<AnimTypeClass *>(&bounce));
	SwizzleManagerClass::Instance.Here_I_Am(0x1400, static_cast<AnimTypeClass *>(&expire));
	SwizzleManagerClass::Instance.Here_I_Am(0x1500, static_cast<AnimTypeClass *>(&trailer));
	SwizzleManagerClass::Instance.Here_I_Am(0x1600, &warhead);
	SwizzleManagerClass::Instance.Here_I_Am(0x1700, overlayBytes);
	SwizzleManagerClass::Instance.Reset();
	Check("load: the seven pointers resolved", back.Next == &next && back.Spawns == &spawns
		&& back.BounceAnim == &bounce && back.ExpireAnim == &expire && back.TrailerAnim == &trailer
		&& back.Warhead == &warhead && back.TiberiumSpawnType == reinterpret_cast<OverlayTypeClass *>(overlayBytes));
	back.Image = nullptr;

	// A NewTheater type that is not a Theater type: Load2DArt for the
	// scenario's theater.
	type.Theater = false;
	type.NewTheater = true;
	ScenarioClass::Instance->Theater = 2;
	ByteStream second;
	type.AnimTypeClass::Save(&second, 1);
	Recorded third;
	CheckIs("load: NewTheater: 0", third.AnimTypeClass::Load(&second), 0);
	Check("load: NewTheater: Load2DArt(2)", third.Loads == 1 && third.LastTheater == 2);
	// DemandLoad: neither.
	type.DemandLoad = true;
	ByteStream demand;
	type.AnimTypeClass::Save(&demand, 1);
	Recorded fourth;
	CheckIs("load: DemandLoad: 0", fourth.AnimTypeClass::Load(&demand), 0);
	Check("load: DemandLoad: no Load2DArt, no picture", fourth.Loads == 0 && fourth.Image == nullptr);
	ClearSwizzles();
	SwizzleManagerClass::Instance.Reset();
	for (AnimTypeClass * t : {static_cast<AnimTypeClass *>(&type), static_cast<AnimTypeClass *>(&back),
			 static_cast<AnimTypeClass *>(&third), static_cast<AnimTypeClass *>(&fourth)}) {
		t->Next = t->Spawns = t->BounceAnim = t->ExpireAnim = t->TrailerAnim = nullptr;
		t->Warhead = nullptr;
		t->TiberiumSpawnType = nullptr;
		t->Image = nullptr;
	}
	ScenarioClass::Instance->Theater = 0;
	std::remove(PictureName);
}

} // namespace

int main()
{
	static World theWorld;
	RulesClass::Instance = &theWorld.Rules;
	TestTheaterArt();
	TestLoad();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
