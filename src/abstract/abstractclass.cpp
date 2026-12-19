#include "abstract/abstractclass.h"

#include "abstracttype/abstracttypeclass.h"
#include "bomb/bomblistclass.h"
#include "disklaser/disklaserclass.h"
#include "display/displayclass.h"
#include "game/globals.h"
#include "game/typeselecting.h"
#include "kamikaze/kamikaze.h"
#include "layer/logicclass.h"
#include "library/delta4.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "object/objectclass.h"
#include "object/pointerexpirednotification.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "saveload/classids.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"

// gamemd 0x410170 AbstractClass::AbstractClass()
AbstractClass::AbstractClass()
	: UniqueID(-1)
	, AbstractFlags(0)
	, Unknown18(nullptr)
	, RefCount(0)
	, Dirty(false)
{
	// The original stores the four vtable pointers (twice: a base part at
	// +0x08/+0x0C first, then all four), which the compiler does here, and
	// clears only the low three bits of the flags byte (`&= 0xF8`); the
	// other five bits keep whatever the memory held. A fresh object's byte
	// is taken as zero here.
}

// gamemd 0x4101C0 AbstractClass::AbstractClass(NoInit)
AbstractClass::AbstractClass(NoInit)
{
	// Sets the four vtable pointers and nothing else; the fields keep their
	// memory (a loading constructor). Here the compiler sets the vtable.
}

// The destructor only puts the four vtable pointers back; the compiler
// does that here. 0x4101F0 is the body the derived destructors end with
// (the same four stores as the no-init constructor, which an earlier wave
// took it for); 0x4105A0 is slot 8, the same and the memory freed under
// the flag.
// gamemd 0x4101F0 AbstractClass::~AbstractClass()
// gamemd 0x4105A0 AbstractClass::~AbstractClass() (deleting)
AbstractClass::~AbstractClass() = default;

// The second address is the entry of the interface at +0x04 (`this` moved
// back four bytes, then a jump).
// gamemd 0x410260 AbstractClass::QueryInterface(REFIID, void **)
// gamemd 0x4105E0 AbstractClass::QueryInterface(REFIID, void **)
long OPENYR_SYSTEM_CALL AbstractClass::QueryInterface(ClassID const & interfaceId, void ** out)
{
	// The ids at 0x7F7C90, 0x7F7C80, 0x7F7C70 and 0x7E9AE0.
	static ClassID const IUnknownId{0x00000000u, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
	static ClassID const IPersistStreamId{0x00000109u, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
	static ClassID const IPersistId{0x0000010Cu, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};

	if (out == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	*out = nullptr;
	// All four are compared, in this order, each as four dwords; the first
	// three answer the object, the fourth the interface at +0x04.
	if (Platform_SameId(interfaceId, IUnknownId)) {
		*out = this;
	}
	if (Platform_SameId(interfaceId, IPersistStreamId)) {
		*out = this;
	}
	if (Platform_SameId(interfaceId, IPersistId)) {
		*out = this;
	}
	if (Platform_SameId(interfaceId, ClassIds::IRTTITypeInfo)) {
		*out = static_cast<IRTTITypeInfo *>(this);
	}
	if (*out == nullptr) {
		return static_cast<long>(0x80004002u); // E_NOINTERFACE
	}
	AddRef(); // slot 1, through the vtable
	return 0; // S_OK
}

// gamemd 0x410580 AbstractClass::Receive_Notice(int, int)
bool AbstractClass::Receive_Notice(int code, int value)
{
	(void)code;
	(void)value;
	return false;
}

// gamemd 0x410590 AbstractClass::Attach_Sink(INoticeSink *)
void AbstractClass::Attach_Sink(INoticeSink * sink)
{
	(void)sink;
}

// gamemd 0x410220 AbstractClass::Fetch_ID() const
int OPENYR_SYSTEM_CALL AbstractClass::Fetch_ID() const
{
	// The original reads the dword at +0x0C from the IRTTITypeInfo interface
	// pointer it is called through (the object's +0x04), so the object's +0x10.
	return UniqueID;
}

// gamemd 0x410230 AbstractClass::Create_ID()
void OPENYR_SYSTEM_CALL AbstractClass::Create_ID()
{
	// Called through the interface pointer like Fetch_ID: the dword at +0x0C
	// from it is the object's +0x10.
	UniqueID = ScenarioClass::Instance != nullptr ? ScenarioClass::Instance->NextUniqueID() : 0;
}

// The executable has this body twice (0x40DD20 and 0x40DD70: the same
// instructions, each with its own copy of the fifteen-entry kind table and
// the two-entry jump table); one definition stands for both.
// gamemd 0x40DD20 AbstractClass::AsTechno(AbstractClass *) (?)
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

#include "platform/stricmp.h"

// gamemd 0x40DCE0 AbstractClass::GetRTTIType(char const *) (?)
AbstractType AbstractClass::GetRTTIType(char const * name)
{
	// _stricmp(entry name, name) over the 74 entries, up to the table's end
	// (0x817130); the name is not checked for null.
	for (RTTIName const & entry : RTTINames) {
		if (Platform_Stricmp(entry.Name, name) == 0) { // 0x7C8D20
			return static_cast<AbstractType>(entry.Type);
		}
	}
	return AbstractType::None;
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

namespace {

// The loop AnnounceExpiredPointer has inline for each of its lists: every
// entry's slot 10, from the first, the count read again each step.
void Announce(PointerExpiredNotification & list, AbstractClass * object, bool removed)
{
	for (int i = 0; i < list.Array.Count; ++i) {
		list.Array.Items[i]->PointerExpired(object, removed);
	}
}

} // namespace

// gamemd 0x7258D0 AbstractClass::AnnounceExpiredPointer(AbstractClass*, bool)
void AbstractClass::AnnounceExpiredPointer(AbstractClass * object, bool removed)
{
	// The kind is asked first, through the object, before the null test
	// further down: a null `object` is not expected.
	AbstractType const kind = object->WhatAmI(); // slot 11

	DisplayClass & display = DisplayClass::Instance;
	if (static_cast<AbstractClass *>(display.CurrentBuilding) == object) {
		display.CurrentBuilding = nullptr;
	}
	if (static_cast<AbstractClass *>(display.CurrentBuildingType) == object) {
		display.CurrentBuildingType = nullptr;
		display.SetActiveFoundation(nullptr);
	}

	if (kind == AbstractType::ParticleSystem) {
		if (object == Game::ScenarioParticleSystem) {
			Game::ScenarioParticleSystem = nullptr;
		}
	} else if (kind == AbstractType::House) {
		Announce(PointerExpiredNotification::NotifyInvalidHouse, object, removed);
		LogicClass::Instance.PointerGotInvalid(object, removed);
		return;
	} else if (kind == AbstractType::Anim) {
		// Quirk: an anim is an object, but only the anim list hears of it;
		// the object list and the rest below are skipped.
		Announce(PointerExpiredNotification::NotifyInvalidAnim, object, removed);
		return;
	}

	if (object != nullptr && (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Object)) != 0) {
		Announce(PointerExpiredNotification::NotifyInvalidObject, object, removed);
		if constexpr (Library::Points) {
			// LIBRARY Gamma6 (Ares 0.6): an Ivan that cloaks stays its
			// bomb's owner; LIBRARY Delta4 (Phobos 0.4): one that boards
			// too.
			if (!Library::Gamma6::Only_Cloaking(object, removed) && !Library::Delta4::Keeps_Firer(object, removed)) {
				BombListClass::Instance.PointerGotInvalid(object);
			}
		} else {
			BombListClass::Instance.PointerGotInvalid(object);
		}
		Kamikaze::Instance.Remove(object);
		// From the last disk laser down.
		for (int i = DiskLaserClass::Array.Count - 1; i >= 0; --i) {
			DiskLaserClass::Array.Items[i]->PointerGotInvalid(object);
		}
		// For an infantry, unit or aircraft the original calls 0x413490 on
		// the aircraft tracker (0x887888) here: an empty function
		// (ledger/library.tsv), nothing to do.
		Game::RemoveFromCommandSelection(static_cast<ObjectClass *>(object));
		if (TacticalClass::Instance != nullptr) {
			// Slot 10; always told `removed`, whatever this call was given.
			TacticalClass::Instance->PointerExpired(object, true);
		}
		LogicClass::Instance.PointerGotInvalid(object, removed);
		return;
	}

	// __RTDynamicCast from AbstractClass to AbstractTypeClass.
	if (dynamic_cast<AbstractTypeClass *>(object) != nullptr) {
		Announce(PointerExpiredNotification::NotifyInvalidType, object, removed);
		RulesClass::Instance->PointerGotInvalid(object, removed);
		return;
	}

	// The jump table at 0x725C10 (kinds 0x0C..0x3C).
	switch (kind) {
	case AbstractType::Factory:
		Announce(PointerExpiredNotification::NotifyInvalidFactory, object, removed);
		MapClass::Instance.PointerGotInvalid(object, true); // always `removed`
		break;
	case AbstractType::Team:
		Announce(PointerExpiredNotification::NotifyInvalidTeam, object, removed);
		break;
	case AbstractType::Trigger:
		Announce(PointerExpiredNotification::NotifyInvalidTrigger, object, removed);
		break;
	case AbstractType::Tag:
		Announce(PointerExpiredNotification::NotifyInvalidTag, object, removed);
		MapClass::Instance.PointerGotInvalid(object, true); // always `removed`
		LogicClass::Instance.PointerGotInvalid(object, removed);
		break;
	case AbstractType::Action:
	case AbstractType::Event:
		Announce(PointerExpiredNotification::NotifyInvalidActionOrEvent, object, removed);
		break;
	case AbstractType::Waypoint:
		Announce(PointerExpiredNotification::NotifyInvalidWaypoint, object, removed);
		break;
	case AbstractType::Neuron:
		Announce(PointerExpiredNotification::NotifyInvalidNeuron, object, removed);
		break;
	default:
		break;
	}
}

#include "platform/com.h"
#include "swizzle/swizzlemanagerclass.h"

#include <cstdint>
#include <vector>

namespace {

void Put32(unsigned char * image, int offset, unsigned value)
{
	image[offset] = static_cast<unsigned char>(value);
	image[offset + 1] = static_cast<unsigned char>(value >> 8);
	image[offset + 2] = static_cast<unsigned char>(value >> 16);
	image[offset + 3] = static_cast<unsigned char>(value >> 24);
}

unsigned Get32(unsigned char const * image, int offset)
{
	return static_cast<unsigned>(image[offset]) | static_cast<unsigned>(image[offset + 1]) << 8
		| static_cast<unsigned>(image[offset + 2]) << 16 | static_cast<unsigned>(image[offset + 3]) << 24;
}

} // namespace

void AbstractClass::Pack_Image(unsigned char * image) const
{
	Put32(image, 0x10, static_cast<unsigned>(UniqueID));
	image[0x14] = AbstractFlags;
	Put32(image, 0x18, static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(Unknown18))); // the pointer's id
	Put32(image, 0x1C, static_cast<unsigned>(RefCount));
	image[0x20] = Dirty ? 1 : 0;
}

void AbstractClass::Unpack_Image(unsigned char const * image)
{
	UniqueID = static_cast<int>(Get32(image, 0x10));
	AbstractFlags = image[0x14];
	Unknown18 = reinterpret_cast<void *>(static_cast<std::uintptr_t>(Get32(image, 0x18))); // an id until swizzled
	RefCount = static_cast<int>(Get32(image, 0x1C));
	Dirty = image[0x20] != 0;
}

// gamemd 0x410380 AbstractClass::Internal_Load(IStream *) (?)
long OPENYR_SYSTEM_CALL AbstractClass::Internal_Load(IStream * stream)
{
	if (stream == nullptr) {
		return static_cast<long>(static_cast<int>(0x80004003u));
	}
	// The saved address arrives in the stack slot of the stream argument.
	unsigned char id[4] = {};
	long result = stream->Read(id, 4, nullptr);
	if (static_cast<int>(result) >= 0) {
		SwizzleManagerClass::Instance.Here_I_Am(static_cast<long>(Get32(id, 0)), this); // 0xB0C110
		int const references = RefCount; // +0x1C
		// The image: Size() bytes (slot 12). See the header for why it is
		// not laid over the object.
		int const size = Size();
		std::vector<unsigned char> image(size > 0 ? static_cast<std::size_t>(size) : 0u, 0);
		result = stream->Read(image.data(), static_cast<unsigned long>(static_cast<unsigned>(size)), nullptr);
		if (size >= 0x24 && static_cast<int>(result) >= 0) {
			Unpack_Image(image.data());
		}
		RefCount = references;
	}
	return result;
}

// gamemd 0x410320 AbstractClass::Internal_Save(IStream *, int) (?)
long OPENYR_SYSTEM_CALL AbstractClass::Internal_Save(IStream * stream, int clearDirty)
{
	if (stream == nullptr) {
		return static_cast<long>(static_cast<int>(0x80004003u));
	}
	unsigned char id[4];
	Put32(id, 0, static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(this)));
	long result = stream->Write(id, 4, nullptr);
	if (static_cast<int>(result) >= 0) {
		int const size = Size();
		std::vector<unsigned char> image(size > 0 ? static_cast<std::size_t>(size) : 0u, 0);
		if (size >= 0x24) {
			Pack_Image(image.data());
		}
		result = stream->Write(image.data(), static_cast<unsigned long>(static_cast<unsigned>(size)), nullptr);
		if (static_cast<int>(result) >= 0 && clearDirty != 0) {
			Dirty = false; // +0x20
		}
	}
	return result;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for AbstractClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4E02D0 VectorClass<AbstractClass *>::~VectorClass() (deleting)
// gamemd 0x4E0270 DynamicVectorClass<AbstractClass *>::~DynamicVectorClass() (deleting)
template VectorClass<AbstractClass *>::~VectorClass();
// gamemd 0x4E0320 VectorClass<AbstractClass *>::operator==(VectorClass<AbstractClass *> const &) const
template bool VectorClass<AbstractClass *>::operator==(VectorClass<AbstractClass *> const &) const;
// gamemd 0x4E0360 VectorClass<AbstractClass *>::SetCapacity(int, AbstractClass * *)
template bool VectorClass<AbstractClass *>::SetCapacity(int, AbstractClass * *);
// gamemd 0x4E04A0 DynamicVectorClass<AbstractClass *>::SetCapacity(int, AbstractClass * *)
template bool DynamicVectorClass<AbstractClass *>::SetCapacity(int, AbstractClass * *);
// gamemd 0x4E0190 DynamicVectorClass<AbstractClass *>::Clear()
template void DynamicVectorClass<AbstractClass *>::Clear();
// gamemd 0x4E0440 VectorClass<AbstractClass *>::FindItemIndex(AbstractClass * const &) const
template int VectorClass<AbstractClass *>::FindItemIndex(AbstractClass * const &) const;
// gamemd 0x4E0550 DynamicVectorClass<AbstractClass *>::FindItemIndex(AbstractClass * const &) const
template int DynamicVectorClass<AbstractClass *>::FindItemIndex(AbstractClass * const &) const;
// gamemd 0x4E0480 VectorClass<AbstractClass *>::GetItemIndex(AbstractClass * const *) const
// gamemd 0x4E01C0 VectorClass<AbstractClass *>::GetItemIndex(AbstractClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<AbstractClass *>::GetItemIndex(AbstractClass * const *) const;
// gamemd 0x4E01E0 VectorClass<AbstractClass *>::GetItem(int) const
template AbstractClass * VectorClass<AbstractClass *>::GetItem(int) const;
