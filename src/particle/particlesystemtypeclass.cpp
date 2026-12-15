#include "library/library.h"
#include "particle/particlesystemtypeclass.h"
#include "saveload/classids.h"

// gamemd 0x6447A0 ParticleSystemTypeClass::GetClassID(CLSID *) const
long OPENYR_SYSTEM_CALL ParticleSystemTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords at 0x7E96D0: 703E044A, 11D20FB1, 60007281, B55B0508.
	*id = ClassIds::ParticleSystemType;
	return 0;
}

#include "trigger/triggerimage.h"

#include <cstring>

// gamemd 0x6447E0 ParticleSystemTypeClass::Load(IStream *)
long OPENYR_SYSTEM_CALL ParticleSystemTypeClass::Load(IStream * stream)
{
	long const result = ObjectTypeClass::Load(stream); // 0x5F9720
	if (static_cast<int>(result) >= 0) {
		// The no-init constructor in place (0x5F7320, then the four
		// vtable words, which the object has).
		ObjectTypeClass::ConstructNoInit();
	}
	// Quirk kept: a failed load jumps to the same xor eax, eax and is
	// answered 0 as well.
	return 0;
}

// gamemd 0x644830 ParticleSystemTypeClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL ParticleSystemTypeClass::Save(IStream * stream, int clearDirty)
{
	// Quirk kept: ObjectTypeClass's answer is not looked at; always 0.
	ObjectTypeClass::Save(stream, clearDirty); // 0x5F9950
	return 0;
}

void ParticleSystemTypeClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	ObjectTypeClass::Pack_Image(image);
	if (Size() < 0x310) {
		return;
	}
	Put32(image, 0x294, static_cast<unsigned>(HoldsWhat));
	image[0x298] = Spawns ? 1 : 0;
	Put32(image, 0x29C, static_cast<unsigned>(SpawnFrames));
	std::memcpy(image + 0x2A0, &Slowdown, 4);
	Put32(image, 0x2A4, static_cast<unsigned>(ParticleCap));
	Put32(image, 0x2A8, static_cast<unsigned>(SpawnRadius));
	std::memcpy(image + 0x2AC, &SpawnCutoff, 4);
	std::memcpy(image + 0x2B0, &SpawnTranslucencyCutoff, 4);
	Put32(image, 0x2B4, static_cast<unsigned>(BehavesLike));
	Put32(image, 0x2B8, static_cast<unsigned>(Lifetime));
	std::memcpy(image + 0x2BC, SpawnDirection, 12);
	std::memcpy(image + 0x2C8, &ParticlesPerCoord, 8);
	std::memcpy(image + 0x2D0, &SpiralDeltaPerCoord, 8);
	std::memcpy(image + 0x2D8, &SpiralRadius, 8);
	std::memcpy(image + 0x2E0, &PositionPerturbationCoefficient, 8);
	std::memcpy(image + 0x2E8, &MovementPerturbationCoefficient, 8);
	std::memcpy(image + 0x2F0, &VelocityPerturbationCoefficient, 8);
	std::memcpy(image + 0x2F8, &SpawnSparkPercentage, 8);
	Put32(image, 0x300, static_cast<unsigned>(SparkSpawnFrames));
	Put32(image, 0x304, static_cast<unsigned>(LightSize));
	image[0x308] = LaserColor.R;
	image[0x309] = LaserColor.G;
	image[0x30A] = LaserColor.B;
	image[0x30B] = Laser ? 1 : 0;
	image[0x30C] = OneFrameLight ? 1 : 0;
}

void ParticleSystemTypeClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	ObjectTypeClass::Unpack_Image(image);
	if (Size() < 0x310) {
		return;
	}
	HoldsWhat = static_cast<int>(Get32(image, 0x294));
	Spawns = image[0x298] != 0;
	SpawnFrames = static_cast<int>(Get32(image, 0x29C));
	std::memcpy(&Slowdown, image + 0x2A0, 4);
	ParticleCap = static_cast<int>(Get32(image, 0x2A4));
	SpawnRadius = static_cast<int>(Get32(image, 0x2A8));
	std::memcpy(&SpawnCutoff, image + 0x2AC, 4);
	std::memcpy(&SpawnTranslucencyCutoff, image + 0x2B0, 4);
	BehavesLike = static_cast<int>(Get32(image, 0x2B4));
	Lifetime = static_cast<int>(Get32(image, 0x2B8));
	std::memcpy(SpawnDirection, image + 0x2BC, 12);
	std::memcpy(&ParticlesPerCoord, image + 0x2C8, 8);
	std::memcpy(&SpiralDeltaPerCoord, image + 0x2D0, 8);
	std::memcpy(&SpiralRadius, image + 0x2D8, 8);
	std::memcpy(&PositionPerturbationCoefficient, image + 0x2E0, 8);
	std::memcpy(&MovementPerturbationCoefficient, image + 0x2E8, 8);
	std::memcpy(&VelocityPerturbationCoefficient, image + 0x2F0, 8);
	std::memcpy(&SpawnSparkPercentage, image + 0x2F8, 8);
	SparkSpawnFrames = static_cast<int>(Get32(image, 0x300));
	LightSize = static_cast<int>(Get32(image, 0x304));
	LaserColor = ColorStruct{image[0x308], image[0x309], image[0x30A]};
	Laser = image[0x30B] != 0;
	OneFrameLight = image[0x30C] != 0;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for ParticleSystemTypeClass *:
// each is a template body of runtime/vectorclass.h again (tools/vectors.py
// compared its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F0CF0 VectorClass<ParticleSystemTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4F0D40 DynamicVectorClass<ParticleSystemTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<ParticleSystemTypeClass *>::~VectorClass();
// gamemd 0x4EEDC0 VectorClass<ParticleSystemTypeClass *>::operator==(VectorClass<ParticleSystemTypeClass *> const &) const
template bool VectorClass<ParticleSystemTypeClass *>::operator==(VectorClass<ParticleSystemTypeClass *> const &) const;
// gamemd 0x4EEE00 VectorClass<ParticleSystemTypeClass *>::SetCapacity(int, ParticleSystemTypeClass * *)
template bool VectorClass<ParticleSystemTypeClass *>::SetCapacity(int, ParticleSystemTypeClass * *);
// gamemd 0x4EEF40 DynamicVectorClass<ParticleSystemTypeClass *>::SetCapacity(int, ParticleSystemTypeClass * *)
template bool DynamicVectorClass<ParticleSystemTypeClass *>::SetCapacity(int, ParticleSystemTypeClass * *);
// gamemd 0x4EEEB0 VectorClass<ParticleSystemTypeClass *>::Clear()
template void VectorClass<ParticleSystemTypeClass *>::Clear();
// gamemd 0x4E90E0 DynamicVectorClass<ParticleSystemTypeClass *>::Clear()
template void DynamicVectorClass<ParticleSystemTypeClass *>::Clear();
// gamemd 0x4EEEE0 VectorClass<ParticleSystemTypeClass *>::FindItemIndex(ParticleSystemTypeClass * const &) const
template int VectorClass<ParticleSystemTypeClass *>::FindItemIndex(ParticleSystemTypeClass * const &) const;
// gamemd 0x4EEFF0 DynamicVectorClass<ParticleSystemTypeClass *>::FindItemIndex(ParticleSystemTypeClass * const &) const
template int DynamicVectorClass<ParticleSystemTypeClass *>::FindItemIndex(ParticleSystemTypeClass * const &) const;
// gamemd 0x4EEF20 VectorClass<ParticleSystemTypeClass *>::GetItemIndex(ParticleSystemTypeClass * const *) const
// gamemd 0x4E9110 VectorClass<ParticleSystemTypeClass *>::GetItemIndex(ParticleSystemTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<ParticleSystemTypeClass *>::GetItemIndex(ParticleSystemTypeClass * const *) const;
// gamemd 0x4E9130 VectorClass<ParticleSystemTypeClass *>::GetItem(int) const
template ParticleSystemTypeClass * VectorClass<ParticleSystemTypeClass *>::GetItem(int) const;

// The vector functions the executable holds for ParticleSystemTypeClass const
// *: each is a template body of runtime/vectorclass.h again (tools/vectors.py
// compared its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x45A9C0 VectorClass<ParticleSystemTypeClass const *>::~VectorClass() (deleting)
// gamemd 0x45AA10 DynamicVectorClass<ParticleSystemTypeClass const *>::~DynamicVectorClass() (deleting)
// gamemd 0x717B70 TypeList<ParticleSystemTypeClass const *>::~TypeList() (deleting)
template VectorClass<ParticleSystemTypeClass const *>::~VectorClass();
// gamemd 0x45A180 VectorClass<ParticleSystemTypeClass const *>::operator==(VectorClass<ParticleSystemTypeClass const *> const &) const
template bool VectorClass<ParticleSystemTypeClass const *>::operator==(VectorClass<ParticleSystemTypeClass const *> const &) const;
// gamemd 0x45A1C0 VectorClass<ParticleSystemTypeClass const *>::SetCapacity(int, ParticleSystemTypeClass const * *)
template bool VectorClass<ParticleSystemTypeClass const *>::SetCapacity(int, ParticleSystemTypeClass const * *);
// gamemd 0x45A300 DynamicVectorClass<ParticleSystemTypeClass const *>::SetCapacity(int, ParticleSystemTypeClass const * *)
template bool DynamicVectorClass<ParticleSystemTypeClass const *>::SetCapacity(int, ParticleSystemTypeClass const * *);
// gamemd 0x459F90 DynamicVectorClass<ParticleSystemTypeClass const *>::Clear()
template void DynamicVectorClass<ParticleSystemTypeClass const *>::Clear();
// The two TechnoTypeClass's loader and its no-init constructor call (wave
// 15a; objdump compared by hand, only jump targets and vtables differ).
// gamemd 0x717C70 DynamicVectorClass<ParticleSystemTypeClass const *>::DynamicVectorClass(int, ParticleSystemTypeClass const * *) (as 0x477DB0)
template DynamicVectorClass<ParticleSystemTypeClass const *>::DynamicVectorClass(int, ParticleSystemTypeClass const * *);
// gamemd 0x717CD0 DynamicVectorClass<ParticleSystemTypeClass const *>::AddItem(ParticleSystemTypeClass const * const &) (as 0x477EC0)
template bool DynamicVectorClass<ParticleSystemTypeClass const *>::AddItem(ParticleSystemTypeClass const * const &);
// The loader's copy of a read list and its assignment back (wave 18a;
// the pseudocode is 0x4779E0's and 0x478720's again: the copy calls this
// type's Clear 0x45A270 directly and ends with TypeList's vtable 0x7F4F9C).
// gamemd 0x717D20 TypeList<ParticleSystemTypeClass const *>::TypeList(TypeList<ParticleSystemTypeClass const *> const &) (as 0x4779E0)
template DynamicVectorClass<ParticleSystemTypeClass const *>::DynamicVectorClass(DynamicVectorClass<ParticleSystemTypeClass const *> const &);
// gamemd 0x717C00 VectorClass<ParticleSystemTypeClass const *>::operator=(VectorClass<ParticleSystemTypeClass const *> const &) (as 0x478720)
template VectorClass<ParticleSystemTypeClass const *> & VectorClass<ParticleSystemTypeClass const *>::operator=(VectorClass<ParticleSystemTypeClass const *> const &);
// gamemd 0x45A2A0 VectorClass<ParticleSystemTypeClass const *>::FindItemIndex(ParticleSystemTypeClass const * const &) const
template int VectorClass<ParticleSystemTypeClass const *>::FindItemIndex(ParticleSystemTypeClass const * const &) const;
// gamemd 0x45A3B0 DynamicVectorClass<ParticleSystemTypeClass const *>::FindItemIndex(ParticleSystemTypeClass const * const &) const
template int DynamicVectorClass<ParticleSystemTypeClass const *>::FindItemIndex(ParticleSystemTypeClass const * const &) const;
// gamemd 0x45A2E0 VectorClass<ParticleSystemTypeClass const *>::GetItemIndex(ParticleSystemTypeClass const * const *) const
// gamemd 0x459FC0 VectorClass<ParticleSystemTypeClass const *>::GetItemIndex(ParticleSystemTypeClass const * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<ParticleSystemTypeClass const *>::GetItemIndex(ParticleSystemTypeClass const * const *) const;
// gamemd 0x459FE0 VectorClass<ParticleSystemTypeClass const *>::GetItem(int) const
template ParticleSystemTypeClass const * VectorClass<ParticleSystemTypeClass const *>::GetItem(int) const;

#include "game/initialvalues.h"
#include "platform/stricmp.h"
#include "runtime/crc.h"

DynamicVectorClass<ParticleSystemTypeClass *> & ParticleSystemTypeClass::Array = InitialValues::g_a83d68;

// gamemd 0x6440A0 ParticleSystemTypeClass::ParticleSystemTypeClass(char const *)
ParticleSystemTypeClass::ParticleSystemTypeClass(char const * id)
	: ObjectTypeClass(id)
{
	HoldsWhat = -1;
	BehavesLike = -1;
	Lifetime = -1;
	Spawns = false;
	SpawnFrames = 1;
	Slowdown = 0.0f;
	ParticleCap = 50;
	SpawnRadius = 0;
	SpawnCutoff = 0.0f;
	SpawnTranslucencyCutoff = 0.0f;
	SpawnDirection[0] = 0.0f;
	SpawnDirection[1] = 0.0f;
	SpawnDirection[2] = 0.0f;
	ParticlesPerCoord = 0.1;        // 0x3FB999999999999A
	SpiralDeltaPerCoord = 0.025;    // 0x3F9999999999999A
	SpiralRadius = 25.0;            // 0x4039000000000000
	PositionPerturbationCoefficient = 0.0;
	MovementPerturbationCoefficient = 0.0;
	VelocityPerturbationCoefficient = 0.0;
	SpawnSparkPercentage = 0.0;
	SparkSpawnFrames = 0;
	LightSize = 0;
	LaserColor = ColorStruct{0, 0, 0};
	Laser = false;
	OneFrameLight = false;
	Create_ID();
	Array.AddItem(this);
	IsLogic = true; // +0x234
}

// gamemd 0x644250 ParticleSystemTypeClass::~ParticleSystemTypeClass()
// gamemd 0x644960 ParticleSystemTypeClass::~ParticleSystemTypeClass() (deleting)
ParticleSystemTypeClass::~ParticleSystemTypeClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true);
	// DynamicVectorClass::RemoveItem inlined after the search (slot 4).
	ParticleSystemTypeClass * const self = this;
	int const index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// ObjectTypeClass::~ObjectTypeClass (0x5F7400) follows.
}

// gamemd 0x644700 ParticleSystemTypeClass::ComputeCRC(CRCEngine &) const
void ParticleSystemTypeClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractTypeClass::ComputeCRC(crc); // 0x410BE0
	crc(HoldsWhat);               // +0x294
	crc(Spawns);                  // +0x298
	crc(SpawnFrames);             // +0x29C
	crc(Slowdown);                // +0x2A0  the float overload
	crc(ParticleCap);             // +0x2A4
	crc(SpawnRadius);             // +0x2A8
	crc(SpawnCutoff);             // +0x2AC
	crc(SpawnTranslucencyCutoff); // +0x2B0
	crc(BehavesLike);             // +0x2B4
	crc(Lifetime);                // +0x2B8
}

// gamemd 0x644850 ParticleSystemTypeClass::FindBehavesLike(char const *) (?)
int ParticleSystemTypeClass::FindBehavesLike(char const * name)
{
	// The five names at 0x836EE0, in this order.
	static char const * const Names[5] = {"Smoke", "Gas", "Fire", "Spark", "Railgun"};
	for (int i = 0; i < 5; ++i) {
		if (Platform_Stricmp(name, Names[i]) == 0) {
			return i;
		}
	}
	return -1;
}

#include "runtime/gamenew.h"

// gamemd 0x644890 ParticleSystemTypeClass::FindOrAllocate(char const *)
ParticleSystemTypeClass * ParticleSystemTypeClass::FindOrAllocate(char const * name)
{
	// The two names that mean no type: the strings at 0x817474 and
	// 0x817694.
	if (Platform_Stricmp("<none>", name) == 0 || Platform_Stricmp("none", name) == 0) {
		return nullptr;
	}
	for (int i = 0; i < Array.Count; ++i) { // 0xA83D78, read again each step
		if (Platform_Stricmp(Array.Items[i]->ID, name) == 0) { // +0x24
			return Array.Items[i];
		}
	}
	return GameNew<ParticleSystemTypeClass>(name); // 0x310 bytes; 0x6440A0
}

// gamemd 0x644630 ParticleSystemTypeClass::FindIndexOrAllocate(char const *) (?)
int ParticleSystemTypeClass::FindIndexOrAllocate(char const * name)
{
	if (Platform_Stricmp(name, "<none>") == 0) { // 0x817474
		return -1;
	}
	if (name[0] == '\0') { // the length (repnz scasb)
		return -1;
	}
	for (int i = 0; i < Array.Count; ++i) { // 0xA83D78, read again each step
		if (Platform_Stricmp(name, Array.Items[i]->ID) == 0) { // 0xA83D6C; +0x24
			return i;
		}
	}
	ParticleSystemTypeClass * const made = GameNew<ParticleSystemTypeClass>(name); // 0x310 bytes; 0x6440A0
	// FindItemIndex inlined: a type that did not make it into Array is not
	// found. (Without memory the search is for null.)
	for (int i = 0; i < Array.Count; ++i) {
		if (Array.Items[i] == made) {
			return i;
		}
	}
	return -1;
}

#include "ini/cciniclass.h"
#include "particle/particletypeclass.h"
#include "runtime/fpu.h"

// gamemd 0x6442D0 ParticleSystemTypeClass::LoadFromINI(CCINIClass *)
bool ParticleSystemTypeClass::LoadFromINI(INIClass * ini)
{
	ini->Reset(); // 0x526B00
	if (!ObjectTypeClass::LoadFromINI(ini)) { // 0x5F92D0
		return false;
	}
	char const * const section = ID; // +0x24
	char name[0x40];
	// HoldsWhat: the value looked up whatever it is (an empty one too:
	// ParticleTypeClass::FindOrAllocate, 0x645430, makes a type of that
	// name).
	ini->ReadString(section, "HoldsWhat", "", name, sizeof(name)); // 0x889F64
	HoldsWhat = ParticleTypeClass::FindOrAllocate(name);          // +0x294
	Spawns = ini->ReadBool(section, "Spawns", Spawns);                // +0x298
	SpawnFrames = ini->ReadInteger(section, "SpawnFrames", SpawnFrames); // +0x29C
	ParticleCap = ini->ReadInteger(section, "ParticleCap", ParticleCap); // +0x2A4
	SpawnRadius = ini->ReadInteger(section, "SpawnRadius", SpawnRadius); // +0x2A8
	// Floats: ReadDouble, stored with fstp DWORD under the game's chopping.
	Slowdown = FPU::Chop_To_Float(ini->ReadDouble(section, "Slowdown", Slowdown));          // +0x2A0
	SpawnCutoff = FPU::Chop_To_Float(ini->ReadDouble(section, "SpawnCutoff", SpawnCutoff)); // +0x2AC
	SpawnTranslucencyCutoff = FPU::Chop_To_Float(
		ini->ReadDouble(section, "SpawnTranslucencyCutoff", SpawnTranslucencyCutoff));      // +0x2B0
	Lifetime = ini->ReadInteger(section, "Lifetime", Lifetime); // +0x2B8
	// BehavesLike: the name table searched in line (FindBehavesLike's
	// body); the answer of ReadString is not looked at, so a missing value
	// (the empty default) is -1.
	ini->ReadString(section, "BehavesLike", "", name, sizeof(name));
	BehavesLike = FindBehavesLike(name); // +0x2B4
	float direction[3];
	ini->Read3Floats(direction, section, "SpawnDirection", SpawnDirection); // 0x476340
	SpawnDirection[0] = direction[0]; // +0x2BC
	SpawnDirection[1] = direction[1];
	SpawnDirection[2] = direction[2];
	ParticlesPerCoord = ini->ReadDouble(section, "ParticlesPerCoord", ParticlesPerCoord);       // +0x2C8
	SpiralDeltaPerCoord = ini->ReadDouble(section, "SpiralDeltaPerCoord", SpiralDeltaPerCoord); // +0x2D0
	SpiralRadius = ini->ReadDouble(section, "SpiralRadius", SpiralRadius);                      // +0x2D8
	PositionPerturbationCoefficient = ini->ReadDouble(section, "PositionPerturbationCoefficient",
		PositionPerturbationCoefficient); // +0x2E0
	MovementPerturbationCoefficient = ini->ReadDouble(section, "MovementPerturbationCoefficient",
		MovementPerturbationCoefficient); // +0x2E8
	VelocityPerturbationCoefficient = ini->ReadDouble(section, "VelocityPerturbationCoefficient",
		VelocityPerturbationCoefficient); // +0x2F0
	Laser = ini->ReadBool(section, "Laser", Laser); // +0x30B
	// CCINIClass::Read3Bytes (0x474B50) on the INI, a CCINIClass for every
	// caller of the slot.
	unsigned char color[3];
	unsigned char const current[3] = {LaserColor.R, LaserColor.G, LaserColor.B};
	static_cast<CCINIClass *>(ini)->Read3Bytes(color, section, "LaserColor", current);
	LaserColor.R = color[0]; // +0x308
	LaserColor.G = color[1];
	LaserColor.B = color[2];
	SparkSpawnFrames = ini->ReadInteger(section, "SparkSpawnFrames", SparkSpawnFrames); // +0x300
	LightSize = ini->ReadInteger(section, "LightSize", LightSize);                      // +0x304
	OneFrameLight = ini->ReadBool(section, "OneFrameLight", OneFrameLight);             // +0x30C
	SpawnSparkPercentage = ini->ReadDouble(section, "SpawnSparkPercentage", SpawnSparkPercentage); // +0x2F8
	if constexpr (Library::Points) {
		// LIBRARY Delta4 AdjustTargetCoordsOnRotation= (Phobos 0.4).
		Library::Read_Particle_System_Type(this, ini);
	}
	return true;
}

// gamemd 0x644220 ParticleSystemTypeClass::ParticleSystemTypeClass(noinit_t) (?)
void ParticleSystemTypeClass::ConstructNoInit()
{
	ObjectTypeClass::ConstructNoInit(); // 0x5F7320
}

// gamemd 0x6446E0 ParticleSystemTypeClass::IDOf(int) (?)
char const * ParticleSystemTypeClass::IDOf(int index)
{
	if (static_cast<unsigned>(index) < static_cast<unsigned>(Array.Count)) { // 0xA83D78
		return Array.Items[index]->ID; // 0xA83D6C; +0x24
	}
	return "<none>"; // 0x817474
}
