#include "infantrytype/infantrytypeclass.h"
#include "library/delta3.h"
#include "library/library.h"
#include "saveload/classids.h"

#include "platform/stricmp.h"
#include "runtime/fixes.h"

#include <new>

// gamemd 0x4E7560 InfantryTypeClass::Array initializer (?)
// gamemd 0x4E75A0 InfantryTypeClass::Array exit routine (?)
DynamicVectorClass<InfantryTypeClass *> InfantryTypeClass::Array;

// gamemd 0x5236A0 InfantryTypeClass::InfantryTypeClass(char const *)
InfantryTypeClass::InfantryTypeClass(char const * id)
	: TechnoTypeClass(id, 0) // 0x710AF0, speed type 0
{
	ArrayIndex = -1;           // +0xDF8
	Pip = 1;                   // +0xDFC
	OccupyPip = 7;             // +0xE00
	Sequence = nullptr;        // +0xE3C
	FireUp = 0;                // +0xE40
	FireProne = 0;
	SecondaryFire = 0;
	SecondaryProne = 0;        // +0xE4C
	// DeadBodies, DeathAnims (0x525680) and VoiceComment (0x477BE0): empty
	// TypeLists growing by 10, their member constructors here.
	EnterWaterSound = -1;      // +0xEA4
	LeaveWaterSound = -1;      // +0xEA8
	Cyborg = false;            // +0xEAC
	NotHuman = false;
	Ivan = false;
	DirectionDistance = 0;     // +0xEB0
	Occupier = false;          // +0xEB4
	Assaulter = false;
	HarvestRate = 1;           // +0xEB8
	Fearless = false;          // +0xEBC
	Crawls = true;
	Infiltrate = false;
	Fraidycat = false;
	TiberiumProof = false;     // +0xEC0
	Civilian = false;
	C4 = false;
	Engineer = false;
	Agent = false;             // +0xEC4
	Thief = false;
	VehicleThief = false;
	Doggie = false;
	Deployer = false;          // +0xEC8
	DeployedCrushable = true;
	UseOwnName = false;
	JumpJetTurn = false;       // +0xECB
	Create_ID(); // 0x410230
	Array.AddItem(this); // 0xA8E348, inline AddItem
	// The search is inlined: the first entry that is this type.
	ArrayIndex = -1;
	for (int i = 0; i < Array.Count; ++i) {
		if (Array.Items[i] == this) {
			ArrayIndex = i;
			break;
		}
	}
	OccupyWeapon = WeaponStruct{};      // +0xE04..+0xE1C, word by word
	EliteOccupyWeapon = WeaponStruct{}; // +0xE20..+0xE38
	RotCount = 8;                       // +0x718
	RadarVisible = false;               // +0xC9B
	Crushable = true;                   // +0x22D
	Repairable = false;                 // +0xCCC
	Crewed = false;                     // +0xCCD
	ImmuneToPsionics = false;           // +0xD35
	ImmuneToPsionicWeapons = false;     // +0xD36
	ImmuneToPoison = false;             // +0xD3B
	Parasiteable = true;                // +0xD38
	Organic = true;                     // +0xD97
	ConsideredAircraft = false;         // +0xD96
	Bunkerable = false;                 // +0xD2E
	// operator new (0x7C8E17) of 0x5E8 bytes, written unchecked: a failed
	// allocation is written through null (a fault).
	if constexpr (Fixes::Enabled) {
		// FIX InfantryTypeSequenceNoMemory: the executable writes the new
		// sequence block unchecked, through null when the allocation
		// fails; this throws std::bad_alloc instead.
		Sequence = new SequenceStruct;
	} else {
		Sequence = new (std::nothrow) SequenceStruct;
	}
	for (SubSequenceStruct & sequence : Sequence->Sequences) {
		sequence.StartFrame = 0;
		sequence.CountFrames = 0;
		sequence.FacingMultiplier = 0;
		sequence.Facing = -1;
		sequence.SoundCount = 0;
		// The two sounds (+0x14..+0x20) are left as the allocator gave them
		// in the original; here they are 0 (the member initializers).
	}
}

// gamemd 0x5239D0 InfantryTypeClass::~InfantryTypeClass()
// gamemd 0x524D70 InfantryTypeClass::~InfantryTypeClass() (deleting)
InfantryTypeClass::~InfantryTypeClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	// Array's search (its slot 4) and DynamicVectorClass::RemoveItem
	// inlined (0xA8E348).
	InfantryTypeClass * const self = this;
	int const index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	delete Sequence; // operator delete (0x7C8B3D)
	Sequence = nullptr;
	// VoiceComment, DeathAnims and DeadBodies are destroyed in that order
	// (their member destructors), then TechnoTypeClass::~TechnoTypeClass
	// (0x711AE0); the block is freed when bit 0 of the argument is set.
}

#include "runtime/gamenew.h"

// gamemd 0x524CB0 InfantryTypeClass::FindOrAllocate(char const *)
InfantryTypeClass * InfantryTypeClass::FindOrAllocate(char const * name)
{
	// The two names that mean no type: the strings at 0x817474 and
	// 0x817694.
	if (Platform_Stricmp("<none>", name) == 0 || Platform_Stricmp("none", name) == 0) {
		return nullptr;
	}
	for (int i = 0; i < Array.Count; ++i) { // 0xA8E358
		if (Platform_Stricmp(Array.Items[i]->ID, name) == 0) { // +0x24
			return Array.Items[i];
		}
	}
	return GameNew<InfantryTypeClass>(name); // 0xED0 bytes; 0x5236A0
}

// gamemd 0x523C90 InfantryTypeClass::FindIndex(char const *)
int InfantryTypeClass::FindIndex(char const * name)
{
	if constexpr (Fixes::Enabled) {
		// FIX InfantryTypeFindNullName: the executable compares a null name
		// unchecked (_stricmp reads address 0); this answers -1.
		if (name == nullptr) {
			return -1;
		}
	}
	// The strings at 0x817474 and 0x817694.
	if (Platform_Stricmp(name, "<none>") == 0 || Platform_Stricmp(name, "none") == 0) { // 0x7C8D20
		return -1;
	}
	for (int i = 0; i < Array.Count; ++i) { // 0xA8E358
		if (Platform_Stricmp(Array.Items[i]->ID, name) == 0) { // +0x24
			return i;
		}
	}
	return -1;
}

// gamemd 0x523C20 InfantryTypeClass::GetFoundationData(bool) const
CellStruct * InfantryTypeClass::GetFoundationData(bool includeBib) const
{
	(void)includeBib;
	static CellStruct data[2] = {{0, 0}, {0x7FFF, 0x7FFF}};
	return data;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for InfantryTypeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F09D0 VectorClass<InfantryTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4F0A20 DynamicVectorClass<InfantryTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<InfantryTypeClass *>::~VectorClass();
// gamemd 0x4EE1E0 VectorClass<InfantryTypeClass *>::operator==(VectorClass<InfantryTypeClass *> const &) const
template bool VectorClass<InfantryTypeClass *>::operator==(VectorClass<InfantryTypeClass *> const &) const;
// gamemd 0x4EE220 VectorClass<InfantryTypeClass *>::SetCapacity(int, InfantryTypeClass * *)
template bool VectorClass<InfantryTypeClass *>::SetCapacity(int, InfantryTypeClass * *);
// gamemd 0x4EE360 DynamicVectorClass<InfantryTypeClass *>::SetCapacity(int, InfantryTypeClass * *)
template bool DynamicVectorClass<InfantryTypeClass *>::SetCapacity(int, InfantryTypeClass * *);
// gamemd 0x4EE2D0 VectorClass<InfantryTypeClass *>::Clear()
template void VectorClass<InfantryTypeClass *>::Clear();
// gamemd 0x4E8F00 DynamicVectorClass<InfantryTypeClass *>::Clear()
template void DynamicVectorClass<InfantryTypeClass *>::Clear();
// gamemd 0x4EE300 VectorClass<InfantryTypeClass *>::FindItemIndex(InfantryTypeClass * const &) const
template int VectorClass<InfantryTypeClass *>::FindItemIndex(InfantryTypeClass * const &) const;
// gamemd 0x4EE410 DynamicVectorClass<InfantryTypeClass *>::FindItemIndex(InfantryTypeClass * const &) const
template int DynamicVectorClass<InfantryTypeClass *>::FindItemIndex(InfantryTypeClass * const &) const;
// gamemd 0x4EE340 VectorClass<InfantryTypeClass *>::GetItemIndex(InfantryTypeClass * const *) const
// gamemd 0x4E8F30 VectorClass<InfantryTypeClass *>::GetItemIndex(InfantryTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<InfantryTypeClass *>::GetItemIndex(InfantryTypeClass * const *) const;
// gamemd 0x4E8F50 VectorClass<InfantryTypeClass *>::GetItem(int) const
template InfantryTypeClass * VectorClass<InfantryTypeClass *>::GetItem(int) const;

// The vector functions the executable holds for InfantryTypeClass const *:
// each is a template body of runtime/vectorclass.h again (tools/vectors.py
// compared its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x512AE0 VectorClass<InfantryTypeClass const *>::~VectorClass() (deleting)
// gamemd 0x512E20 DynamicVectorClass<InfantryTypeClass const *>::~DynamicVectorClass() (deleting)
// gamemd 0x5129F0 TypeList<InfantryTypeClass const *>::~TypeList() (deleting)
// gamemd 0x67A030 VectorClass<InfantryTypeClass const *>::~VectorClass() (complete object)
template VectorClass<InfantryTypeClass const *>::~VectorClass();
// gamemd 0x512C40 VectorClass<InfantryTypeClass const *>::operator==(VectorClass<InfantryTypeClass const *> const &) const
template bool VectorClass<InfantryTypeClass const *>::operator==(VectorClass<InfantryTypeClass const *> const &) const;
// gamemd 0x512D60 VectorClass<InfantryTypeClass const *>::FindItemIndex(InfantryTypeClass const * const &) const
template int VectorClass<InfantryTypeClass const *>::FindItemIndex(InfantryTypeClass const * const &) const;
// gamemd 0x512DA0 VectorClass<InfantryTypeClass const *>::GetItemIndex(InfantryTypeClass const * const *) const
// gamemd 0x5128D0 VectorClass<InfantryTypeClass const *>::GetItemIndex(InfantryTypeClass const * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<InfantryTypeClass const *>::GetItemIndex(InfantryTypeClass const * const *) const;
// gamemd 0x5128F0 VectorClass<InfantryTypeClass const *>::GetItem(int) const
template InfantryTypeClass const * VectorClass<InfantryTypeClass const *>::GetItem(int) const;

#include "game/initialvalues.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"

// gamemd 0x524790 InfantryTypeClass::GetRepairStep() const
int InfantryTypeClass::GetRepairStep() const
{
	return RulesClass::Instance->IRepairStep; // 0x8871E0; +0x16D8
}

// gamemd 0x524C70 InfantryTypeClass::GetClassID(ClassID *) const
long OPENYR_SYSTEM_CALL InfantryTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords 0xAE8B33D8, 0x11D2061C, 0x6000A4AC, 0xB55B0508.
	*id = ClassIds::InfantryType;
	return 0;
}

// gamemd 0x5247D0 InfantryTypeClass::vt_entry_6C(CoordStruct *, CoordStruct *) const
CoordStruct * InfantryTypeClass::vt_entry_6C(CoordStruct * dest, CoordStruct * source) const
{
	CoordStruct where = *source;
	if (where.Z < MapClass::Instance.GetZPos(where)) { // 0x87F7E8; 0x578080
		where.Z = MapClass::Instance.GetZPos(where);
	}
	*dest = where;
	return dest;
}

// gamemd 0x524760 InfantryTypeClass::Dimension2(CoordStruct *) const
CoordStruct * InfantryTypeClass::Dimension2(CoordStruct * result) const
{
	*result = CoordStruct{0x55, 0x55, InitialValues::g_a8f2cc * 2}; // 0xA8F2CC
	return result;
}

// gamemd 0x5247B0 InfantryTypeClass::CanUseWaypoint() const
bool InfantryTypeClass::CanUseWaypoint() const
{
	return TechnoTypeClass::CanUseWaypoint(); // a jump to 0x711E80
}

// gamemd 0x5247C0 InfantryTypeClass::CanAttackMove() const
bool InfantryTypeClass::CanAttackMove() const
{
	return TechnoTypeClass::CanAttackMove(); // a jump to 0x711E90
}

#include "cell/cellclass.h"
#include "infantry/infantryclass.h"
#include "runtime/crc.h"
#include "runtime/gamenew.h"

// gamemd 0x523B10 InfantryTypeClass::CreateObject(HouseClass *)
ObjectClass * InfantryTypeClass::CreateObject(HouseClass * owner)
{
	return GameNew<InfantryClass>(this, owner); // operator new(0x6F0), 0x517A50
}

// gamemd 0x523B40 InfantryTypeClass::SpawnAtMapCoords(CellStruct *, HouseClass *)
bool InfantryTypeClass::SpawnAtMapCoords(CellStruct * mapCoords, HouseClass * owner)
{
	InfantryClass * const soldier = GameNew<InfantryClass>(this, owner); // operator new(0x6F0), 0x517A50
	if (soldier == nullptr) {
		return false;
	}
	CoordStruct const centre{mapCoords->X * 0x100 + 0x80, mapCoords->Y * 0x100 + 0x80, 0};
	CoordStruct spot;
	MapClass::Instance.GetTargetCell(Point2D{centre.X, centre.Y}) // 0x565730
		->FindInfantrySubposition(&spot, centre, false, false, false); // 0x481180
	// The "no spot" answer: the CoordStruct at 0xA8F280.
	if (spot.X != InitialValues::g_a8f280 || spot.Y != InitialValues::g_a8f284 || spot.Z != InitialValues::g_a8f288) {
		return soldier->Unlimbo(spot, static_cast<DirType>(0x40)); // slot 54
	}
	delete soldier; // slot 8 with 1
	return false;
}

// gamemd 0x524840 InfantryTypeClass::ComputeCRC(CRCEngine &) const
void InfantryTypeClass::ComputeCRC(CRCEngine & crc) const
{
	TechnoTypeClass::ComputeCRC(crc); // 0x7171A0
	crc(Pip); // +0xDFC
	// The sequences' bytes (0x4A1DE0); the original reads them through
	// the pointer unchecked, a type without art has none to read here.
	if (Sequence != nullptr) { // +0xE3C
		crc(Sequence, static_cast<int>(sizeof(SequenceStruct))); // 0x5E8
	}
	crc(FireUp);             // +0xE40
	crc(FireProne);          // +0xE44
	crc(VoiceComment.Count); // +0xE98
	crc(DeadBodies.Count);   // +0xE60
	crc(DeathAnims.Count);   // +0xE7C
	crc(Fearless);           // +0xEBC
	crc(Crawls);             // +0xEBD
	crc(Infiltrate);         // +0xEBE
	crc(Fraidycat);          // +0xEBF
	crc(TiberiumProof);      // +0xEC0
	crc(Civilian);           // +0xEC1
	crc(C4);                 // +0xEC2
	crc(Engineer);           // +0xEC3
	crc(Agent);              // +0xEC4
	crc(Thief);              // +0xEC5
	crc(VehicleThief);       // +0xEC6
}

// The ones RulesClass::Read_General uses for its infantry lists (wave 15a):
// each body equals the reference named in its line (objdump compared by
// hand, only jump targets and vtables differ). A TypeList is the
// DynamicVectorClass with one more word at +0x18, which is not modelled:
// its copy leaves that word unset, its assignment copies it.
// gamemd 0x512BD0 VectorClass<InfantryTypeClass const *>::operator=(VectorClass<InfantryTypeClass const *> const &) (as 0x478720)
template VectorClass<InfantryTypeClass const *> & VectorClass<InfantryTypeClass const *>::operator=(VectorClass<InfantryTypeClass const *> const &);
// gamemd 0x67A290 TypeList<InfantryTypeClass const *>::operator=(TypeList<InfantryTypeClass const *> const &) (as 0x67A110)
template DynamicVectorClass<InfantryTypeClass const *> & DynamicVectorClass<InfantryTypeClass const *>::operator=(DynamicVectorClass<InfantryTypeClass const *> const &);

#include "types/savedlists.h"

// gamemd 0x524B60 InfantryTypeClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL InfantryTypeClass::Save(IStream * stream, int clearDirty)
{
	long const result = TechnoTypeClass::Save(stream, clearDirty); // 0x716DC0
	if (static_cast<int>(result) < 0) {
		return result;
	}
	SavedLists::Write(stream, VoiceComment); // +0xE88
	SavedLists::Write(stream, DeadBodies);   // +0xE50
	SavedLists::Write(stream, DeathAnims);   // +0xE6C
	// The 42 sequences, 0x24 bytes each, written from Sequence (+0xE3C);
	// the executable hands the stream a null pointer for a type without
	// them (the stream reads 0x5E8 bytes from address 0).
	bool write = true;
	if constexpr (Fixes::Enabled) {
		// FIX InfantryTypeNoSequence: the executable hands the stream a
		// null Sequence here (0x5E8 bytes read from address 0) and
		// ReadSequences (0x523D00) writes the keys it finds through one;
		// this writes and reads nothing for a type without sequences.
		write = Sequence != nullptr;
	}
	if (write) {
		stream->Write(Sequence, 0x5E8, nullptr);
	}
	return result;
}

#include "swizzle/swizzlemanagerclass.h"

// gamemd 0x523980 InfantryTypeClass::InfantryTypeClass(noinit_t)
void InfantryTypeClass::ConstructNoInit()
{
	TechnoTypeClass::ConstructNoInit(); // 0x711840
	// The no-init vtables of DeadBodies, DeathAnims and VoiceComment
	// (+0xE50, +0xE6C, +0xE88: 0x7EB6D4, 0x7EB6D4, 0x7E4DD8) and the type's
	// own four (0x7EB610, 0x7EB5F4, 0x7EB5EC, 0x7EB5E4): the lists keep what
	// Load read into them.
}

// gamemd 0x524960 InfantryTypeClass::Load(IStream *)
long OPENYR_SYSTEM_CALL InfantryTypeClass::Load(IStream * stream)
{
	if (Sequence != nullptr) { // +0xE3C
		delete Sequence; // 0x7C8B3D
		Sequence = nullptr;
	}
	long const result = TechnoTypeClass::Load(stream); // 0x7162F0
	if (static_cast<int>(result) < 0) {
		return result;
	}
	ConstructNoInit(); // 0x523980
	if constexpr (Library::Points) {
		// LIBRARY Delta3 ArtImageSwap= (Phobos 0.3): the art Image='s files.
		Library::Delta3::Swap_Image(this);
		LoadVoxel();
		LoadTheaterImage();
		Library::Delta3::Restore_Image(this);
	} else {
		LoadVoxel();        // 0x5F8110
		LoadTheaterImage(); // 0x5F9070
	}
	SwizzleManagerClass & swizzle = SwizzleManagerClass::Instance; // 0xB0C110; 0x6CF240
	SavedLists::Reader reader(stream);
	SavedLists::Reset(VoiceComment); // 0x477DB0 with 0 and null, TypeList<int>'s vtable
	reader.Read(VoiceComment);       // 0x477EC0
	SavedLists::Reset(DeadBodies);   // 0x525250 with 0 and null, TypeList's vtable
	reader.Read(DeadBodies);         // 0x5253B0
	for (int i = 0; i < DeadBodies.Count; ++i) { // +0xE60
		swizzle.Swizzle(reinterpret_cast<void **>(&DeadBodies.Items[i])); // +0xE54
	}
	SavedLists::Reset(DeathAnims);
	reader.Read(DeathAnims);
	for (int i = 0; i < DeathAnims.Count; ++i) { // +0xE7C
		swizzle.Swizzle(reinterpret_cast<void **>(&DeathAnims.Items[i])); // +0xE70
	}
	// The sequences: a new block of 0x5E8 bytes (operator new 0x7C8E17),
	// read whole; the read's answer is not looked at (a short read leaves
	// the rest zero here, unset in the original).
	Sequence = new SequenceStruct{};
	stream->Read(Sequence, 0x5E8, nullptr);
	swizzle.Swizzle(reinterpret_cast<void **>(&OccupyWeapon.WeaponType));      // +0xE04
	swizzle.Swizzle(reinterpret_cast<void **>(&EliteOccupyWeapon.WeaponType)); // +0xE20
	return result;
}

#include "trigger/triggerimage.h"

#include <cstring>

namespace {

// One occupy weapon, 0x1C bytes: the weapon's id, the FLH, the barrel
// length and thickness, TurretLocked (then three bytes of padding).
void PackOccupyWeapon(unsigned char * image, int at, WeaponStruct const & weapon)
{
	using namespace TriggerImage;
	static_assert(sizeof(CoordStruct) == 12);
	Put32(image, at, IdOf(weapon.WeaponType));
	std::memcpy(image + at + 0x04, &weapon.FLH, sizeof weapon.FLH);
	Put32(image, at + 0x10, static_cast<unsigned>(weapon.BarrelLength));
	Put32(image, at + 0x14, static_cast<unsigned>(weapon.BarrelThickness));
	image[at + 0x18] = weapon.TurretLocked ? 1 : 0;
}

void UnpackOccupyWeapon(unsigned char const * image, int at, WeaponStruct & weapon)
{
	using namespace TriggerImage;
	weapon.WeaponType = FromId<WeaponTypeClass>(Get32(image, at)); // swizzled by Load
	std::memcpy(&weapon.FLH, image + at + 0x04, sizeof weapon.FLH);
	weapon.BarrelLength = static_cast<int>(Get32(image, at + 0x10));
	weapon.BarrelThickness = static_cast<int>(Get32(image, at + 0x14));
	weapon.TurretLocked = image[at + 0x18] != 0;
}

// A list's vector words (its vtable and the TypeList's word after the
// vector, +0x18, stay zero). Load makes the list anew, so they are never
// read back.
template<class T>
void PackListWords(unsigned char * image, int at, DynamicVectorClass<T> const & list)
{
	using namespace TriggerImage;
	Put32(image, at + 0x04, IdOf(list.Items));
	Put32(image, at + 0x08, static_cast<unsigned>(list.Capacity));
	image[at + 0x0C] = list.IsInitialized ? 1 : 0;
	image[at + 0x0D] = list.IsAllocated ? 1 : 0;
	Put32(image, at + 0x10, static_cast<unsigned>(list.Count));
	Put32(image, at + 0x14, static_cast<unsigned>(list.CapacityIncrement));
}

// The 16 flags from +0xEBC (Fearless) to +0xECB (JumpJetTurn).
constexpr bool InfantryTypeClass::* FlagsEBC[16] = {&InfantryTypeClass::Fearless, &InfantryTypeClass::Crawls,
	&InfantryTypeClass::Infiltrate, &InfantryTypeClass::Fraidycat, &InfantryTypeClass::TiberiumProof,
	&InfantryTypeClass::Civilian, &InfantryTypeClass::C4, &InfantryTypeClass::Engineer, &InfantryTypeClass::Agent,
	&InfantryTypeClass::Thief, &InfantryTypeClass::VehicleThief, &InfantryTypeClass::Doggie,
	&InfantryTypeClass::Deployer, &InfantryTypeClass::DeployedCrushable, &InfantryTypeClass::UseOwnName,
	&InfantryTypeClass::JumpJetTurn};

} // namespace

void InfantryTypeClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	TechnoTypeClass::Pack_Image(image);
	Put32(image, 0xDF8, static_cast<unsigned>(ArrayIndex));
	Put32(image, 0xDFC, static_cast<unsigned>(Pip));
	Put32(image, 0xE00, static_cast<unsigned>(OccupyPip));
	PackOccupyWeapon(image, 0xE04, OccupyWeapon);
	PackOccupyWeapon(image, 0xE20, EliteOccupyWeapon);
	Put32(image, 0xE3C, IdOf(Sequence));
	Put32(image, 0xE40, static_cast<unsigned>(FireUp));
	Put32(image, 0xE44, static_cast<unsigned>(FireProne));
	Put32(image, 0xE48, static_cast<unsigned>(SecondaryFire));
	Put32(image, 0xE4C, static_cast<unsigned>(SecondaryProne));
	PackListWords(image, 0xE50, DeadBodies);
	PackListWords(image, 0xE6C, DeathAnims);
	PackListWords(image, 0xE88, VoiceComment);
	Put32(image, 0xEA4, static_cast<unsigned>(EnterWaterSound));
	Put32(image, 0xEA8, static_cast<unsigned>(LeaveWaterSound));
	image[0xEAC] = Cyborg ? 1 : 0;
	image[0xEAD] = NotHuman ? 1 : 0;
	image[0xEAE] = Ivan ? 1 : 0;
	Put32(image, 0xEB0, static_cast<unsigned>(DirectionDistance));
	image[0xEB4] = Occupier ? 1 : 0;
	image[0xEB5] = Assaulter ? 1 : 0;
	Put32(image, 0xEB8, static_cast<unsigned>(HarvestRate));
	for (int i = 0; i < 16; ++i) {
		image[0xEBC + i] = this->*FlagsEBC[i] ? 1 : 0;
	}
}

void InfantryTypeClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	TechnoTypeClass::Unpack_Image(image);
	ArrayIndex = static_cast<int>(Get32(image, 0xDF8));
	Pip = static_cast<int>(Get32(image, 0xDFC));
	OccupyPip = static_cast<int>(Get32(image, 0xE00));
	UnpackOccupyWeapon(image, 0xE04, OccupyWeapon);
	UnpackOccupyWeapon(image, 0xE20, EliteOccupyWeapon);
	// Sequence (+0xE3C): freed before and read anew by Load.
	FireUp = static_cast<int>(Get32(image, 0xE40));
	FireProne = static_cast<int>(Get32(image, 0xE44));
	SecondaryFire = static_cast<int>(Get32(image, 0xE48));
	SecondaryProne = static_cast<int>(Get32(image, 0xE4C));
	// DeadBodies, DeathAnims and VoiceComment (+0xE50 .. +0xEA3): made
	// anew by Load.
	EnterWaterSound = static_cast<int>(Get32(image, 0xEA4));
	LeaveWaterSound = static_cast<int>(Get32(image, 0xEA8));
	Cyborg = image[0xEAC] != 0;
	NotHuman = image[0xEAD] != 0;
	Ivan = image[0xEAE] != 0;
	DirectionDistance = static_cast<int>(Get32(image, 0xEB0));
	Occupier = image[0xEB4] != 0;
	Assaulter = image[0xEB5] != 0;
	HarvestRate = static_cast<int>(Get32(image, 0xEB8));
	for (int i = 0; i < 16; ++i) {
		this->*FlagsEBC[i] = image[0xEBC + i] != 0;
	}
}
