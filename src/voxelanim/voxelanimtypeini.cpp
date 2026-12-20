// VoxelAnimTypeClass: the INI reader and its type search (wave 23a
// foundation, fork P2).
#include "voxelanim/voxelanimtypeclass.h"

#include "animtype/animtypeclass.h"
#include "audio/vocclass.h"
#include "file/ccfileclass.h"
#include "graphics/voxlib.h"
#include "ini/iniclass.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/library.h"
#include "particle/particlesystemtypeclass.h"
#include "platform/stricmp.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <new>

namespace {

// The text buffer of a name read (0x80 bytes on the stack).
int const NameSize = 0x80;

// Degrees to radians: the double at 0x7F65E8 (0x3F91DF24171EA105, about
// 0.0174527778, 3.1415 / 180).
double const DegreesToRadians = std::bit_cast<double>(std::uint64_t{0x3F91DF24171EA105});

// An angular velocity in degrees (default -1), as radians: fcom with the
// double 0 (0x7E2800) and the C3 flag, so 0 and an unordered value keep
// `current`; any other value is multiplied (x87, chopped) and stored.
double ReadAngularVelocity(INIClass * ini, char const * section, char const * key, double current)
{
	double const degrees = ini->ReadDouble(section, key, -1.0); // 0x5283D0
	if (degrees < 0.0 || degrees > 0.0) {
		return FPU::Chop_Multiply(degrees, DegreesToRadians);
	}
	return current;
}

// A sound by name (ReadString with the empty default 0x889F64, then
// VocClass::FindIndex 0x7514D0): an empty value or a name no sound has
// keeps `current`.
int ReadSoundIndex(INIClass * ini, char const * section, char const * key, int current)
{
	char name[NameSize];
	if (ini->ReadString(section, key, "", name, sizeof name) != 0) { // 0x528A10
		int const index = VocClass::FindIndex(name);
		if (index != -1) {
			return index;
		}
	}
	return current;
}

// A type by name: with a value, `find`'s answer (null for "none");
// without one, `current`.
template<class T>
T * ReadType(INIClass * ini, char const * section, char const * key, T * current, T * (*find)(char const *))
{
	char name[NameSize];
	if (ini->ReadString(section, key, "", name, sizeof name) != 0) {
		return find(name);
	}
	return current;
}

} // namespace

// gamemd 0x74BB20 VoxelAnimTypeClass::FindOrAllocateIn(char const *, DynamicVectorClass<VoxelAnimTypeClass *> const &) (?)
VoxelAnimTypeClass * VoxelAnimTypeClass::FindOrAllocateIn(char const * name,
	DynamicVectorClass<VoxelAnimTypeClass *> const & array)
{
	if (Platform_Stricmp("<none>", name) == 0 || Platform_Stricmp("none", name) == 0) { // 0x817474, 0x817694; 0x7C8D20
		return nullptr;
	}
	for (int i = 0; i < array.Count; ++i) { // +0x10, +0x04, read anew each time
		if (Platform_Stricmp(array.Items[i]->ID, name) == 0) { // +0x24
			return array.Items[i];
		}
	}
	return GameNew<VoxelAnimTypeClass>(name); // 0x308 bytes; 0x74AD80
}

// gamemd 0x74B050 VoxelAnimTypeClass::LoadFromINI(CCINIClass *)
bool VoxelAnimTypeClass::LoadFromINI(INIClass * ini)
{
	ini->Reset(); // 0x526B00
	if (!ObjectTypeClass::LoadFromINI(ini)) { // 0x5F92D0
		return false;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta3 LaserTrail.Types= (Phobos 0.3).
		Library::Delta3::Read_Voxel_Trails(this, ini);
		// LIBRARY Delta4 ExplodeOnWater=, Warhead.Detonate=, WakeAnim=,
		// SplashAnims= (Phobos 0.4).
		Library::Delta4::Read_Impact_Keys(this, ID, ini);
		// LIBRARY Delta6 Trailer.SpawnDelay= (Phobos 0.5).
		Library::Delta6::Read_Voxel_Keys(this, ID, ini);
	}
	char const * const section = ID; // +0x24
	Normalized = ini->ReadBool(section, "Normalized", Normalized);    // +0x294; 0x5295F0
	Translucent = ini->ReadBool(section, "Translucent", Translucent); // +0x295
	IsTiberium = ini->ReadBool(section, "IsTiberium", IsTiberium);    // +0x300
	IsMeteor = ini->ReadBool(section, "IsMeteor", IsMeteor);          // +0x2D0
	Elasticity = ini->ReadDouble(section, "Elasticity", Elasticity);  // +0x2A0
	// Quirk kept: the default is -1, so a type without the key gets -1
	// degree (in radians), not its constructor's value.
	MinAngularVelocity = ReadAngularVelocity(ini, section, "MinAngularVelocity", MinAngularVelocity); // +0x2A8
	MaxAngularVelocity = ReadAngularVelocity(ini, section, "MaxAngularVelocity", MaxAngularVelocity); // +0x2B0
	Duration = ini->ReadInteger(section, "Duration", Duration); // +0x29C; 0x5276D0
	MinZVel = ini->ReadDouble(section, "MinZVel", MinZVel);     // +0x2B8
	MaxZVel = ini->ReadDouble(section, "MaxZVel", MaxZVel);     // +0x2C0
	MaxXYVel = ini->ReadDouble(section, "MaxXYVel", MaxXYVel);  // +0x2C8
	{
		char name[NameSize];
		if (ini->ReadString(section, "Spawns", "", name, sizeof name) != 0) {
			Spawns = FindOrAllocateIn(name, Array); // +0x2D4; 0xA8EB28
		}
	}
	SpawnCount = ini->ReadInteger(section, "SpawnCount", SpawnCount); // +0x2D8
	bool const shareBody = ini->ReadBool(section, "ShareBodyData", false);
	bool const shareTurret = ini->ReadBool(section, "ShareTurretData", false);
	bool const shareBarrel = ini->ReadBool(section, "ShareBarrelData", false);
	VoxelIndex = ini->ReadInteger(section, "VoxelIndex", VoxelIndex); // +0x298
	StartSound = ReadSoundIndex(ini, section, "StartSound", StartSound); // +0x2DC
	StopSound = ReadSoundIndex(ini, section, "StopSound", StopSound);    // +0x2E0
	BounceAnim = ReadType(ini, section, "BounceAnim", BounceAnim, &AnimTypeClass::FindOrAllocate);    // +0x2E4; 0x428B80
	ExpireAnim = ReadType(ini, section, "ExpireAnim", ExpireAnim, &AnimTypeClass::FindOrAllocate);    // +0x2E8
	TrailerAnim = ReadType(ini, section, "TrailerAnim", TrailerAnim, &AnimTypeClass::FindOrAllocate); // +0x2EC
	Damage = ini->ReadInteger(section, "Damage", Damage);                   // +0x2F0
	DamageRadius = ini->ReadInteger(section, "DamageRadius", DamageRadius); // +0x2F4
	Warhead = ReadType(ini, section, "Warhead", Warhead, &WarheadTypeClass::FindOrAllocate); // +0x2F8; 0x75E3B0
	AttachedSystem = ReadType(ini, section, "AttachedSystem", AttachedSystem,
		&ParticleSystemTypeClass::FindOrAllocate); // +0x2FC; 0x644890

	SourceShared = shareBody || shareBarrel || shareTurret; // +0x296
	if (!SourceShared) {
		// "<ImageFile>.VXL" (_makepath 0x7C9FF0, 0x8194AC) read into a new
		// body whether or not the file exists; the old body deleted
		// (0x755D10, 0x7C8B3D). The motion (+0xB4) is not touched.
		char fileName[0x104];
		std::snprintf(fileName, sizeof fileName, "%s%s", ImageFile, ".VXL"); // +0x1F8
		CCFileClass body(fileName); // 0x4739F0
		delete MainVoxel.VXL; // +0xB0
		MainVoxel.VXL = new (std::nothrow) VoxLib(&body, false); // 0x1C bytes; 0x755CD0
		return true;
	}
	// The pair is copied from the type ShareSource names (no pointer
	// MainVoxel had is freed).
	TechnoTypeClass * const source = ini->GetTechnoType(section, "ShareSource"); // 0x476EB0
	if (source == nullptr) {
		MainVoxel.VXL = nullptr; // +0xB0
		MainVoxel.HVA = nullptr; // +0xB4
		return true;
	}
	if (shareBody) {
		MainVoxel = source->MainVoxel; // +0xB0
	} else if (shareTurret) {
		MainVoxel = source->TurretVoxel; // +0xB8
	} else if (shareBarrel) {
		MainVoxel = source->BarrelVoxel; // +0xC0
	}
	return true;
}
