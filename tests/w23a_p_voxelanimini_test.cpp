// VERIFIES 0x74B050
// VERIFIES 0x74BB20
//
// Wave 23a (foundation, fork P2): VoxelAnimTypeClass::LoadFromINI and
// the type search it reads Spawns with. Expected values by hand from the
// disassembly of 0x74B050 and 0x74BB20: the keys and their defaults (the
// angular velocities default to -1 degree, a 0 keeps the field), the
// Share keys (turret before barrel, body before both) copying a techno
// type's voxel pair, no ShareSource nulling the pair, the unshared body
// replaced from "<ImageFile>.VXL" whether or not it loads, the motion
// kept. The radians are the degrees times the double 0x3F91DF24171EA105
// (x87, chopped; 90 times it is about 1.570750).
#include "voxelanim/voxelanimtypeclass.h"

#include "animtype/animtypeclass.h"
#include "graphics/voxlib.h"
#include "ini/cciniclass.h"
#include "particle/particlesystemtypeclass.h"
#include "runtime/fpu.h"
#include "scenario/scenarioclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"
#include "w12a_typerules.h"

#include <bit>
#include <cmath>
#include <cstdint>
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

void Name(VoxelAnimTypeClass & type, char const * id)
{
	std::strcpy(type.ID, id);
	std::strcpy(type.ImageFile, id);
}

template<class T>
T * Fake(int & cell)
{
	return reinterpret_cast<T *>(&cell);
}

} // namespace

int main()
{
	RulesToTheEnd();
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	scenario.Theater = 0;
	ScenarioClass::Instance = &scenario;

	double const k = std::bit_cast<double>(std::uint64_t{0x3F91DF24171EA105});
	CCINIClass ini;

	// FindOrAllocateIn: the two no-type names, a hit in the given list
	// (without case), a miss made with the INI constructor (into Array).
	{
		VoxelAnimTypeClass listed;
		Name(listed, "W23PLISTED");
		DynamicVectorClass<VoxelAnimTypeClass *> list;
		list.AddItem(&listed);
		Check("in: <none>", VoxelAnimTypeClass::FindOrAllocateIn("<NONE>", list) == nullptr);
		Check("in: none", VoxelAnimTypeClass::FindOrAllocateIn("None", list) == nullptr);
		Check("in: found in the list", VoxelAnimTypeClass::FindOrAllocateIn("w23plisted", list) == &listed);
		int const before = VoxelAnimTypeClass::Array.Count;
		VoxelAnimTypeClass * const made = VoxelAnimTypeClass::FindOrAllocateIn("W23PMADE", list);
		Check("in: made, into Array", made != nullptr && std::strcmp(made->ID, "W23PMADE") == 0
			&& VoxelAnimTypeClass::Array.Count == before + 1 && VoxelAnimTypeClass::Array.Items[before] == made
			&& made->Duration == 30);
		delete made;
	}

	// V1: the keys.
	char const * const v1Keys[][2] = {
		{"Normalized", "yes"}, {"Translucent", "yes"}, {"IsTiberium", "yes"}, {"IsMeteor", "yes"},
		{"Elasticity", "0.5"}, {"MinAngularVelocity", "90"}, {"MaxAngularVelocity", "0"}, {"Duration", "12"},
		{"MinZVel", "1.5"}, {"MaxZVel", "2.5"}, {"MaxXYVel", "3.5"}, {"Spawns", "W23PV2"}, {"SpawnCount", "4"},
		{"VoxelIndex", "6"}, {"StartSound", "W23PNOSUCHSOUND"}, {"BounceAnim", "W23PANIM"}, {"ExpireAnim", "none"},
		{"Damage", "20"}, {"DamageRadius", "3"}, {"Warhead", "W23PWH"}, {"AttachedSystem", "W23PSYS"},
	};
	for (auto const & key : v1Keys) {
		ini.WriteString("W23PV1", key[0], key[1]);
	}
	VoxelAnimTypeClass * spawned = nullptr;
	{
		static int expire = 0, trailer = 0, motion = 0;
		VoxelAnimTypeClass v1;
		Name(v1, "W23PV1");
		v1.MaxAngularVelocity = 7.0;
		v1.StartSound = 5;
		v1.StopSound = 8;
		v1.ExpireAnim = Fake<AnimTypeClass>(expire);
		v1.TrailerAnim = Fake<AnimTypeClass>(trailer);
		v1.MainVoxel.VXL = new VoxLib;
		v1.MainVoxel.HVA = Fake<MotLib>(motion);
		Check("V1: true", v1.LoadFromINI(&ini));
		Check("V1: flags", v1.Normalized && v1.Translucent && v1.IsTiberium && v1.IsMeteor);
		Check("V1: doubles", v1.Elasticity == 0.5 && v1.MinZVel == 1.5 && v1.MaxZVel == 2.5 && v1.MaxXYVel == 3.5);
		Check("V1: 90 degrees", v1.MinAngularVelocity == FPU::Chop_Multiply(90.0, k)
			&& std::fabs(v1.MinAngularVelocity - 1.57075) < 1e-9);
		Check("V1: 0 keeps", v1.MaxAngularVelocity == 7.0);
		Check("V1: integers", v1.Duration == 12 && v1.SpawnCount == 4 && v1.VoxelIndex == 6 && v1.Damage == 20
			&& v1.DamageRadius == 3);
		spawned = v1.Spawns;
		Check("V1: spawns made into Array", spawned != nullptr && std::strcmp(spawned->ID, "W23PV2") == 0
			&& VoxelAnimTypeClass::Array.FindItemIndex(spawned) != -1);
		Check("V1: sounds kept", v1.StartSound == 5 && v1.StopSound == 8);
		Check("V1: bounce made", v1.BounceAnim != nullptr && std::strcmp(v1.BounceAnim->ID, "W23PANIM") == 0);
		Check("V1: \"none\" clears, absent keeps", v1.ExpireAnim == nullptr
			&& v1.TrailerAnim == Fake<AnimTypeClass>(trailer));
		Check("V1: warhead and system", v1.Warhead != nullptr && std::strcmp(v1.Warhead->ID, "W23PWH") == 0
			&& v1.AttachedSystem != nullptr && std::strcmp(v1.AttachedSystem->ID, "W23PSYS") == 0);
		Check("V1: not shared, a new body (no file: failed), the motion kept", !v1.SourceShared
			&& v1.MainVoxel.VXL != nullptr && !v1.MainVoxel.VXL->IsLoaded()
			&& v1.MainVoxel.HVA == Fake<MotLib>(motion));
		v1.MainVoxel.HVA = nullptr;
		v1.ExpireAnim = nullptr;
		v1.TrailerAnim = nullptr;
	}

	// V3: only Duration and Spawns; the angular defaults of -1 degree, the
	// spawn found in Array.
	ini.WriteString("W23PV3", "Duration", "1");
	ini.WriteString("W23PV3", "Spawns", "w23pv2");
	{
		VoxelAnimTypeClass v3;
		Name(v3, "W23PV3");
		v3.MinAngularVelocity = 3.0;
		v3.MaxAngularVelocity = 4.0;
		v3.Elasticity = 0.25;
		v3.SourceShared = true;
		Check("V3: true", v3.LoadFromINI(&ini));
		Check("V3: -1 degree each", v3.MinAngularVelocity == -k && v3.MaxAngularVelocity == -k);
		Check("V3: the rest kept", v3.Elasticity == 0.25 && v3.Duration == 1);
		Check("V3: the same spawn", v3.Spawns == spawned);
		Check("V3: not shared now, a body", !v3.SourceShared && v3.MainVoxel.VXL != nullptr);
	}

	// Sharing: a vehicle type with three voxel pairs.
	static int a = 0, b = 0, c = 0, d = 0, e = 0, f = 0;
	UnitTypeClass tank;
	std::strcpy(tank.ID, "W23PTANK");
	UnitTypeClass::Array.AddItem(&tank);
	tank.MainVoxel = VoxelStruct{Fake<VoxLib>(a), Fake<MotLib>(b)};
	tank.TurretVoxel = VoxelStruct{Fake<VoxLib>(c), Fake<MotLib>(d)};
	tank.BarrelVoxel = VoxelStruct{Fake<VoxLib>(e), Fake<MotLib>(f)};
	ini.WriteString("W23PV4", "ShareBarrelData", "yes");
	ini.WriteString("W23PV4", "ShareTurretData", "yes");
	ini.WriteString("W23PV4", "ShareSource", "W23PTANK");
	ini.WriteString("W23PV5", "ShareBarrelData", "yes");
	ini.WriteString("W23PV5", "ShareSource", "w23ptank");
	ini.WriteString("W23PV6", "ShareBodyData", "yes");
	ini.WriteString("W23PV7", "ShareBodyData", "yes");
	ini.WriteString("W23PV7", "ShareTurretData", "yes");
	ini.WriteString("W23PV7", "ShareSource", "W23PTANK");
	{
		static int stale = 0;
		VoxelAnimTypeClass v4, v5, v6, v7;
		Name(v4, "W23PV4");
		Name(v5, "W23PV5");
		Name(v6, "W23PV6");
		Name(v7, "W23PV7");
		v6.MainVoxel = VoxelStruct{Fake<VoxLib>(stale), Fake<MotLib>(stale)};
		Check("share: true", v4.LoadFromINI(&ini) && v5.LoadFromINI(&ini) && v6.LoadFromINI(&ini)
			&& v7.LoadFromINI(&ini));
		Check("share: turret before barrel", v4.SourceShared && v4.MainVoxel.VXL == Fake<VoxLib>(c)
			&& v4.MainVoxel.HVA == Fake<MotLib>(d));
		Check("share: barrel", v5.SourceShared && v5.MainVoxel.VXL == Fake<VoxLib>(e)
			&& v5.MainVoxel.HVA == Fake<MotLib>(f));
		Check("share: no source, null", v6.SourceShared && v6.MainVoxel.VXL == nullptr && v6.MainVoxel.HVA == nullptr);
		Check("share: body first", v7.SourceShared && v7.MainVoxel.VXL == Fake<VoxLib>(a)
			&& v7.MainVoxel.HVA == Fake<MotLib>(b));
	}
	tank.MainVoxel = VoxelStruct{};
	tank.TurretVoxel = VoxelStruct{};
	tank.BarrelVoxel = VoxelStruct{};

	// No section: ObjectTypeClass's false; nothing read.
	{
		VoxelAnimTypeClass none;
		Name(none, "W23PNONE");
		none.MinAngularVelocity = 3.0;
		Check("none: false", !none.LoadFromINI(&ini));
		Check("none: untouched", none.MinAngularVelocity == 3.0 && none.MainVoxel.VXL == nullptr);
	}

	delete spawned;
	ScenarioClass::Instance = savedScenario;
	if (failures == 0) {
		std::printf("w23a_p_voxelanimini: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
