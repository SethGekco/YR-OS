#include "abstract/abstractclass.h"

#include "techno/technoclass.h"

// gamemd 0x410170 AbstractClass::AbstractClass()
AbstractClass::AbstractClass()
	: UniqueID(-1)
	, AbstractFlags(0)
	, Unknown18(0)
	, RefCount(0)
	, Dirty(false)
{
	// The original stores the four vtable pointers (twice: a base part at
	// +0x08/+0x0C first, then all four), which the compiler does here, and
	// clears only the low three bits of the flags byte (`&= 0xF8`); the
	// other five bits keep whatever the memory held. A fresh object's byte
	// is taken as zero here.
}

// gamemd 0x4101F0 AbstractClass::AbstractClass(NoInit)
AbstractClass::AbstractClass(NoInit)
{
	// Sets the four vtable pointers and nothing else; the fields keep their
	// memory (a loading constructor). Here the compiler sets the vtable.
}

// gamemd 0x410220 AbstractClass::Fetch_ID() const
int AbstractClass::Fetch_ID() const
{
	// The original reads the dword at +0x0C from the IRTTITypeInfo interface
	// pointer it is called through (the object's +0x04), so the object's +0x10.
	return UniqueID;
}

// gamemd 0x40DD70 AbstractClass::AsTechno(AbstractClass *) (?)
TechnoClass * AbstractClass::AsTechno(AbstractClass * object)
{
	// The original is a member called with a possibly null `this`; it is a
	// static function here so the null test stays well defined. The pointer
	// is returned unchanged: the four kinds are TechnoClass objects, so the
	// cast is the type the game assumes.
	if (object != nullptr) {
		switch (object->WhatAmI()) {
		case AbstractType::Unit:
		case AbstractType::Aircraft:
		case AbstractType::Building:
		case AbstractType::Infantry:
			return static_cast<TechnoClass *>(object);
		default:
			break;
		}
	}
	return nullptr;
}

namespace {

// The table at 0x816EE0: 74 pairs of (name, kind), searched by kind. It is
// in order of the kind number except that Temporal (70) comes before
// RadSite (69); the names are the executable's strings.
struct RTTIName
{
	char const * Name;
	int Type;
};

RTTIName const RTTINames[] = {
	{"<none>", 0}, {"Unit", 1}, {"Aircraft", 2}, {"AircraftType", 3},
	{"Anim", 4}, {"AnimType", 5}, {"Building", 6}, {"BuildingType", 7},
	{"Bullet", 8}, {"BulletType", 9}, {"Campaign", 10}, {"Cell", 11},
	{"Factory", 12}, {"House", 13}, {"HouseType", 14}, {"Infantry", 15},
	{"InfantryType", 16}, {"Isotile", 17}, {"IsotileType", 18}, {"Light", 19},
	{"Overlay", 20}, {"OverlayType", 21}, {"Particle", 22}, {"ParticleType", 23},
	{"ParticleSystem", 24}, {"ParticleSystemType", 25}, {"Script", 26}, {"ScriptType", 27},
	{"Side", 28}, {"Smudge", 29}, {"SmudgeType", 30}, {"Special", 31},
	{"SuperWeaponType", 32}, {"TaskForce", 33}, {"Team", 34}, {"TeamType", 35},
	{"Terrain", 36}, {"TerrainType", 37}, {"Trigger", 38}, {"TriggerType", 39},
	{"UnitType", 40}, {"VoxelAnim", 41}, {"VoxelAnimType", 42}, {"Wave", 43},
	{"Tag", 44}, {"TagType", 45}, {"Tiberium", 46}, {"Action", 47},
	{"Event", 48}, {"WeaponType", 49}, {"WarheadType", 50}, {"Waypoint", 51},
	{"Abstract", 52}, {"Tube", 53}, {"LightSource", 54}, {"EMPulse", 55},
	{"TacticalMap", 56}, {"SuperWeapon", 57}, {"AITrigger", 58}, {"AITriggerType", 59},
	{"Neuron", 60}, {"FoggedObject", 61}, {"AlphaShape", 62}, {"VeinholeMonster", 63},
	{"NavyType", 64}, {"SpawnManager", 65}, {"CaptureManager", 66}, {"Parasite", 67},
	{"Bomb", 68}, {"Temporal", 70}, {"RadSite", 69}, {"Airstrike", 71},
	{"SlaveManager", 72}, {"DiskLaser", 73},
};

} // namespace

// gamemd 0x40DCB0 AbstractClass::GetRTTIName(AbstractType)
char const * AbstractClass::GetRTTIName(AbstractType type)
{
	// A linear search over the 74 entries (the original stops at the
	// table's end address, 0x817134).
	for (RTTIName const & entry : RTTINames) {
		if (entry.Type == static_cast<int>(type)) {
			return entry.Name;
		}
	}
	return "Unknown"; // the string at 0x817130
}

#include "runtime/crc.h"

// gamemd 0x410410 AbstractClass::ComputeCRC(CRCEngine &) const
void AbstractClass::ComputeCRC(CRCEngine & crc) const
{
	crc(UniqueID);
	crc(Dirty);
}

// gamemd 0x4104F0 AbstractClass::GetDestination(CoordStruct *, TechnoClass *) const
CoordStruct * AbstractClass::GetDestination(CoordStruct * result, TechnoClass * docker) const
{
	(void)docker;
	// GetCoords through the vtable (slot 18), copied into the result.
	CoordStruct coords;
	GetCoords(&coords);
	*result = coords;
	return result;
}

// gamemd 0x410540 AbstractClass::GetCenterCoords(CoordStruct *) const
CoordStruct * AbstractClass::GetCenterCoords(CoordStruct * result) const
{
	CoordStruct coords;
	GetCoords(&coords); // slot 18
	*result = coords;
	return result;
}

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"

namespace {

// The footprint allowance DistanceFrom and DistanceFrom3D take off a
// distance to a building: 64 leptons per cell of the foundation's width
// plus height (the bib not counted); the result stops at zero.
int Less_Foundation(int distance, AbstractClass * that)
{
	if (that->WhatAmI() == AbstractType::Building) {
		BuildingTypeClass const * const type = static_cast<BuildingClass const *>(that)->Type;
		int const cells = type->GetFoundationHeight(false) + type->GetFoundationWidth();
		distance += -cells << 6;
		if (distance < 0) {
			distance = 0;
		}
	}
	return distance;
}

} // namespace

// gamemd 0x5F6360 AbstractClass::DistanceFrom3D(AbstractClass *) const
int AbstractClass::DistanceFrom3D(AbstractClass * that) const
{
	if (that == nullptr) {
		return 0;
	}
	CoordStruct theirs;
	that->GetCoords(&theirs); // slot 18
	CoordStruct ours;
	GetCoords(&ours);
	// The differences are exact in double; summed Y, Z, X as the original.
	double const dy = static_cast<double>(ours.Y - theirs.Y);
	double const dz = static_cast<double>(ours.Z - theirs.Z);
	double const dx = static_cast<double>(ours.X - theirs.X);
	int const distance = FPU::Ftol(Math::sqrt(FPU::Chop_Add(FPU::Chop_Add(dy * dy, dz * dz), dx * dx)));
	return Less_Foundation(distance, that);
}

// gamemd 0x5F6440 AbstractClass::DistanceFrom(AbstractClass *) const
int AbstractClass::DistanceFrom(AbstractClass * that) const
{
	if (that == nullptr) {
		return 0;
	}
	CoordStruct theirs;
	that->GetCoords(&theirs); // slot 18
	CoordStruct ours;
	GetCoords(&ours);
	double const dy = static_cast<double>(ours.Y - theirs.Y);
	double const dx = static_cast<double>(ours.X - theirs.X);
	int const distance = FPU::Ftol(Math::sqrt(FPU::Chop_Add(dy * dy, dx * dx)));
	return Less_Foundation(distance, that);
}

// gamemd 0x5F6500 AbstractClass::DistanceFromSquared(AbstractClass *) const (?)
int AbstractClass::DistanceFromSquared(AbstractClass * that) const
{
	if (that == nullptr) {
		return 0;
	}
	CoordStruct ours;
	GetCoords(&ours); // slot 18, this object first
	CoordStruct theirs;
	that->GetCoords(&theirs);
	unsigned const dy = static_cast<unsigned>(ours.Y - theirs.Y);
	unsigned const dx = static_cast<unsigned>(ours.X - theirs.X);
	return static_cast<int>(dy * dy + dx * dx);
}

// gamemd 0x5F6560 AbstractClass::DistanceFromSquared(CoordStruct const &) const (?)
int AbstractClass::DistanceFromSquared(CoordStruct const & coords) const
{
	CoordStruct ours;
	GetCoords(&ours); // slot 18
	unsigned const dx = static_cast<unsigned>(ours.X - coords.X);
	unsigned const dy = static_cast<unsigned>(ours.Y - coords.Y);
	return static_cast<int>(dy * dy + dx * dx);
}

// gamemd 0x5F3DB0 AbstractClass::GetTargetDirection(DirStruct *, AbstractClass *) const
// (from the disassembly; the pseudocode loses the x87 constants)
DirStruct * AbstractClass::GetTargetDirection(DirStruct * result, AbstractClass * target) const
{
	CoordStruct theirs;
	target->GetCoords(&theirs); // slot 18
	CoordStruct ours;
	GetCoords(&ours);
	// atan2(this Y - target Y, target X - this X); the differences are
	// exact in double.
	double const angle = Math::atan2(static_cast<double>(ours.Y) - static_cast<double>(theirs.Y),
		static_cast<double>(theirs.X) - static_cast<double>(ours.X));
	// pi / 2 (0x7E2820) and -65536 / (2 pi) (0x7E2818), the executable's
	// doubles.
	double const quarterTurn = 0x1.921fb54442d18p+0;
	double const unitsPerRadian = -0x1.45f07af68ecefp+13;
	int const raw = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(angle, quarterTurn), unitsPerRadian));
	result->Raw = static_cast<unsigned short>(raw);
	result->Padding = static_cast<unsigned short>(static_cast<unsigned>(theirs.X) >> 16);
	return result;
}
