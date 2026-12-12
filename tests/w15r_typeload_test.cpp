// The type classes' Load slots and the Saves that go with them (wave 15a,
// rules agent). Expected values by hand from the disassembly of each Load:
// the lists emptied first, the base part (AbstractClass::Internal_Load or
// ObjectTypeClass::Load / TechnoTypeClass::Load) whose failure is the
// answer, the no-init constructor in place (the UI name resolved again from
// its label: StringTable::FatalText while no string table is loaded), the
// lists made again and read back through the stack words the executable
// reuses, then the swizzle requests in the executable's order (their ids
// are the saved 32-bit ids, here small fake addresses).
// VERIFIES 0x75E0C0
// VERIFIES 0x75E2C0
// VERIFIES 0x772CD0
// VERIFIES 0x772EB0
// VERIFIES 0x6CE800
// VERIFIES 0x512290
// VERIFIES 0x7162F0
// VERIFIES 0x711840
// VERIFIES 0x41CE20
// VERIFIES 0x748010
// VERIFIES 0x524960
// VERIFIES 0x67A390
// VERIFIES 0x67A470
// VERIFIES 0x67A4F0
// VERIFIES 0x717AF0
// VERIFIES 0x512960
// VERIFIES 0x717C70
// VERIFIES 0x717CD0
// VERIFIES 0x512DC0
// VERIFIES 0x512F20
// VERIFIES 0x5136C0
#include "aircrafttype/aircrafttypeclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "particle/particletypeclass.h"
#include "platform/com.h"
#include "runtime/gamenew.h"
#include "super/superweapontypeclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "text/stringtable.h"
#include "types/savedlists.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"
#include "w12a_typerules.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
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

// A stream that keeps what is written and reads it back in order; reads
// past the end succeed with nothing read (the words they read into keep
// their values). The read or write numbered `Fail...At` (from 1) and every
// later one fail.
struct Tape : IStream
{
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		if (++Reads >= FailReadAt && FailReadAt != 0) {
			return static_cast<long>(0x80004005u);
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
		if (++Writes >= FailWriteAt && FailWriteAt != 0) {
			return static_cast<long>(0x80004005u);
		}
		unsigned char const * const bytes = static_cast<unsigned char const *>(buffer);
		Bytes.insert(Bytes.end(), bytes, bytes + count);
		if (written != nullptr) {
			*written = count;
		}
		return 0;
	}
	void Rewind()
	{
		Position = 0;
		Reads = 0;
	}
	std::vector<unsigned char> Bytes;
	std::size_t Position = 0;
	int Reads = 0;
	int Writes = 0;
	int FailReadAt = 0;
	int FailWriteAt = 0;
};

long const Failed = static_cast<long>(0x80004005u);

template<class T>
T * Fake(unsigned address)
{
	return reinterpret_cast<T *>(static_cast<std::uintptr_t>(address));
}

// The swizzle requests made since `from`, by saved id.
std::vector<unsigned> Requests(int from)
{
	std::vector<unsigned> ids;
	auto const & old = SwizzleManagerClass::Instance.Swizzles_Old;
	for (int i = from; i < old.Count; ++i) {
		ids.push_back(static_cast<unsigned>(old.Items[i].ID));
	}
	return ids;
}

void ClearSwizzles()
{
	SwizzleManagerClass::Instance.Swizzles_New.Clear();
	SwizzleManagerClass::Instance.Swizzles_Old.Clear();
}

void TestListHelpers()
{
	// The TypeList default constructors, run over a list in place.
	DynamicVectorClass<int> numbers;
	numbers.AddItem(4);
	numbers.CapacityIncrement = 3;
	SavedLists::Reset(numbers);
	Check("reset: empty, no storage, growth 10", numbers.Count == 0 && numbers.Items == nullptr
		&& numbers.Capacity == 0 && numbers.IsInitialized && !numbers.IsAllocated && numbers.CapacityIncrement == 10);

	// The (int, T *) constructors with 0 and null, and AddItem.
	DynamicVectorClass<ParticleSystemTypeClass const *> systems(0, nullptr);
	Check("particle systems: constructed empty", systems.Count == 0 && systems.Items == nullptr && systems.Capacity == 0
		&& systems.CapacityIncrement == 10 && systems.IsInitialized && !systems.IsAllocated);
	ParticleSystemTypeClass const * const system = Fake<ParticleSystemTypeClass const>(0x10);
	Check("particle systems: AddItem grows by 10", systems.AddItem(system) && systems.Count == 1
		&& systems.Capacity == 10 && systems.Items[0] == system);
	DynamicVectorClass<InfantryTypeClass const *> infantry(0, nullptr);
	InfantryTypeClass const * const soldier = Fake<InfantryTypeClass const>(0x20);
	Check("infantry list: constructed empty, AddItem", infantry.Count == 0 && infantry.Capacity == 0
		&& infantry.AddItem(soldier) && infantry.Count == 1 && infantry.Items[0] == soldier);
	DynamicVectorClass<AircraftTypeClass const *> aircraft;
	AircraftTypeClass const * const plane = Fake<AircraftTypeClass const>(0x30);
	Check("aircraft list: AddItem", aircraft.AddItem(plane) && aircraft.Count == 1 && aircraft.Items[0] == plane);
	DynamicVectorClass<AircraftTypeClass const *> fixed(1, nullptr);
	fixed.CapacityIncrement = 0;
	Check("aircraft list: a full list that may not grow", fixed.AddItem(plane) && !fixed.AddItem(plane) && fixed.Count == 1);
}

void TestWarhead()
{
	WarheadTypeClass * const warhead = GameNew<WarheadTypeClass>("W15RLWH");
	std::strcpy(warhead->UINameLabel, "Name:W15RLWH");
	warhead->Verses[3] = 0.25;
	warhead->CellSpread = 1.5f;
	warhead->Rocker = true;
	warhead->Conventional = false;
	warhead->Veinhole = true;
	warhead->Locomotor.Data1 = 0x12345678;
	warhead->MaxDebris = 4;
	warhead->Particle = Fake<ParticleSystemTypeClass>(0x900);
	warhead->AnimList.AddItem(Fake<AnimTypeClass>(0x910));
	warhead->AnimList.AddItem(Fake<AnimTypeClass>(0x914));
	warhead->DebrisTypes.AddItem(Fake<VoxelAnimTypeClass>(0x920));
	warhead->DebrisMaximums.AddItem(6);
	Tape tape;
	Check("warhead save: 0", warhead->Save(&tape, 0) == 0);
	std::size_t const at = 4 + 0x1D0;
	Check("warhead save: the image, then three lists", tape.Bytes.size() == at + 12 + 8 + 8);
	Tape failing;
	failing.FailWriteAt = 1;
	Check("warhead save: the failure", warhead->Save(&failing, 0) == Failed);

	WarheadTypeClass loaded;
	loaded.AnimList.AddItem(Fake<AnimTypeClass>(0x999)); // replaced
	loaded.DebrisMaximums.AddItem(99);                   // emptied first
	int const from = SwizzleManagerClass::Instance.Swizzles_Old.Count;
	Check("warhead load: 0", loaded.Load(&tape) == 0);
	Check("warhead load: fields", loaded.Verses[3] == 0.25 && loaded.CellSpread == 1.5f && loaded.Rocker
		&& !loaded.Conventional && loaded.Veinhole && loaded.Locomotor.Data1 == 0x12345678 && loaded.MaxDebris == 4);
	Check("warhead load: the UI name resolved", loaded.UIName == StringTable::FatalText);
	Check("warhead load: lists", loaded.AnimList.Count == 2 && loaded.AnimList.CapacityIncrement == 10
		&& loaded.DebrisTypes.Count == 1 && loaded.DebrisMaximums.Count == 1 && loaded.DebrisMaximums.Items[0] == 6);
	Check("warhead load: swizzles", Requests(from) == std::vector<unsigned>{0x910, 0x914, 0x920, 0x900}
		&& loaded.Particle == nullptr && loaded.AnimList.Items[0] == nullptr);
	ClearSwizzles();

	Tape broken;
	broken.Bytes = tape.Bytes;
	broken.FailReadAt = 1;
	WarheadTypeClass refused;
	refused.DebrisMaximums.AddItem(1);
	refused.AnimList.AddItem(Fake<AnimTypeClass>(0x5));
	Check("warhead load: the failure, the debris lists emptied first", refused.Load(&broken) == Failed
		&& refused.DebrisMaximums.Count == 0 && refused.AnimList.Count == 1);
	refused.AnimList.Clear();

	// The count and entry words carry over: a stream that ends after the
	// animations runs the debris lists on the last words read.
	Tape cut;
	cut.Bytes.assign(tape.Bytes.begin(), tape.Bytes.begin() + static_cast<std::ptrdiff_t>(at + 12));
	WarheadTypeClass partial;
	Check("warhead load: a short stream, 0", partial.Load(&cut) == 0);
	Check("warhead load: the words carried", partial.AnimList.Count == 2 && partial.DebrisTypes.Count == 2
		&& partial.DebrisMaximums.Count == 2 && partial.DebrisMaximums.Items[1] == 0x914);
	ClearSwizzles();
	warhead->AnimList.Clear();
	warhead->DebrisTypes.Clear();
	warhead->Particle = nullptr;
}

void TestWeapon()
{
	WeaponTypeClass * const weapon = GameNew<WeaponTypeClass>("W15RLWP");
	weapon->Damage = 75;
	weapon->Range = 0x700;
	weapon->LaserOuterColor = ColorStruct{1, 2, 3};
	weapon->LaserDuration = 9;
	weapon->IsMagBeam = true;
	weapon->RadLevel = 33;
	weapon->Warhead = Fake<WarheadTypeClass>(0xA00);
	weapon->Projectile = Fake<BulletTypeClass>(0xA04);
	weapon->OpenToppedAnim = Fake<AnimTypeClass>(0xA08);
	weapon->Anim.AddItem(Fake<AnimTypeClass>(0xA10));
	weapon->Report.AddItem(7);
	weapon->DownReport.AddItem(8);
	weapon->DownReport.AddItem(9);
	Tape tape;
	Check("weapon save: 0", weapon->Save(&tape, 0) == 0);
	std::size_t const at = 4 + 0x160;
	Check("weapon save: the image, then Anim, Report, DownReport", tape.Bytes.size() == at + 8 + 8 + 12);
	if (tape.Bytes.size() == at + 28) {
		Check("weapon save: the image's words", tape.Bytes[4 + 0xA4] == 75 && tape.Bytes[4 + 0x124] == 2
			&& tape.Bytes[4 + 0x14E] == 9 && tape.Bytes[4 + 0x15C] == 1 && tape.Bytes[at] == 1 && tape.Bytes[at + 4] == 0x10);
	}
	WeaponTypeClass loaded;
	loaded.Report.AddItem(1);
	int const from = SwizzleManagerClass::Instance.Swizzles_Old.Count;
	Check("weapon load: 0", loaded.Load(&tape) == 0);
	Check("weapon load: fields", loaded.Damage == 75 && loaded.Range == 0x700 && loaded.LaserOuterColor.G == 2
		&& loaded.LaserDuration == 9 && loaded.IsMagBeam && loaded.RadLevel == 33);
	Check("weapon load: lists", loaded.Anim.Count == 1 && loaded.Report.Count == 1 && loaded.Report.Items[0] == 7
		&& loaded.DownReport.Count == 2 && loaded.DownReport.Items[1] == 9);
	Check("weapon load: swizzles", Requests(from) == std::vector<unsigned>{0xA00, 0xA04, 0xA08, 0xA10});
	ClearSwizzles();
	weapon->Warhead = nullptr;
	weapon->Projectile = nullptr;
	weapon->OpenToppedAnim = nullptr;
	weapon->Anim.Clear();
}

void TestSuperWeapon()
{
	SuperWeaponTypeClass * const type = GameNew<SuperWeaponTypeClass>("W15RLSW");
	type->RechargeTime = 1234;
	type->PreClick = true;
	type->Range = 2.5f;
	type->WeaponType = Fake<WeaponTypeClass>(0xB00);
	type->AuxBuilding = Fake<BuildingTypeClass>(0xB04);
	Tape tape;
	Check("superweapon save: 0", type->Save(&tape, 0) == 0 && tape.Bytes.size() == 4 + 0x100);
	SuperWeaponTypeClass loaded;
	loaded.SidebarImage = Fake<SHPStruct>(0xB08);
	int const from = SwizzleManagerClass::Instance.Swizzles_Old.Count;
	Check("superweapon load: 0", loaded.Load(&tape) == 0);
	Check("superweapon load: fields", loaded.RechargeTime == 1234 && loaded.PreClick && loaded.Range == 2.5f
		&& std::strcmp(loaded.SidebarImageFile, "W15RLSW") == 0 && std::strcmp(loaded.ID, "W15RLSW") == 0);
	Check("superweapon load: WeaponType then AuxBuilding", Requests(from) == std::vector<unsigned>{0xB00, 0xB04});
	// No mix files here: neither W15RLSW.SHP nor XXICON.SHP is found.
	Check("superweapon load: the sidebar image looked up again", loaded.SidebarImage == nullptr);
	ClearSwizzles();
	Tape broken;
	broken.Bytes = tape.Bytes;
	broken.FailReadAt = 1;
	Check("superweapon load: the failure", loaded.Load(&broken) == Failed);
	type->WeaponType = nullptr;
	type->AuxBuilding = nullptr;
}

void TestHouseType()
{
	HouseTypeClass * const country = GameNew<HouseTypeClass>("W15RLHT");
	country->CostMult = 0.75;
	country->IncomeMult = 1.25f;
	country->SpeedAircraftMult = 0.5f;
	std::strcpy(country->ParentCountry, "Parent");
	country->Prefix = 'Z';
	country->SmartAI = true;
	country->VeteranInfantry.AddItem(Fake<InfantryTypeClass>(0xC00));
	country->VeteranInfantry.AddItem(Fake<InfantryTypeClass>(0xC04));
	country->VeteranAircraft.AddItem(Fake<AircraftTypeClass>(0xC10));
	Tape tape;
	Check("house type save: 0", country->Save(&tape, 0) == 0);
	std::size_t const at = 4 + 0x1B0;
	Check("house type save: the image and three lists", tape.Bytes.size() == at + 12 + 4 + 8);
	HouseTypeClass loaded;
	loaded.VeteranUnits.AddItem(Fake<UnitTypeClass>(0x1)); // emptied first
	int const from = SwizzleManagerClass::Instance.Swizzles_Old.Count;
	Check("house type load: 0", loaded.Load(&tape) == 0);
	Check("house type load: fields", loaded.CostMult == 0.75 && loaded.IncomeMult == 1.25f
		&& loaded.SpeedAircraftMult == 0.5f && std::strcmp(loaded.ParentCountry, "Parent") == 0
		&& loaded.Prefix == 'Z' && loaded.SmartAI && loaded.WallOwner);
	Check("house type load: lists", loaded.VeteranInfantry.Count == 2 && loaded.VeteranUnits.Count == 0
		&& loaded.VeteranAircraft.Count == 1 && loaded.VeteranAircraft.CapacityIncrement == 10);
	Check("house type load: swizzles", Requests(from) == std::vector<unsigned>{0xC00, 0xC04, 0xC10});
	ClearSwizzles();

	// The stack words: the infantry count goes into the stream argument's
	// slot, the loop counter into the object's; the units' and aircraft's
	// counts into the object's slot and their entries into the stream's.
	// A stream that ends after the infantry runs both lists twice on the
	// infantry count.
	Tape cut;
	cut.Bytes.assign(tape.Bytes.begin(), tape.Bytes.begin() + static_cast<std::ptrdiff_t>(at + 12));
	HouseTypeClass partial;
	Check("house type load: a short stream, 0", partial.Load(&cut) == 0);
	Check("house type load: the words carried", partial.VeteranUnits.Count == 2 && partial.VeteranAircraft.Count == 2
		&& partial.VeteranUnits.Items[0] == nullptr);
	Check("house type load: the carried entries are the count's id", Requests(0)
		== std::vector<unsigned>{0xC00, 0xC04, 2, 2, 2, 2});
	ClearSwizzles();
	country->VeteranInfantry.Clear();
	country->VeteranAircraft.Clear();
}

void FillLists(TechnoTypeClass & techno)
{
	techno.Dock.AddItem(Fake<BuildingTypeClass>(0x1000));
	techno.DebrisAnims.AddItem(Fake<AnimTypeClass>(0x2000));
	techno.VoiceSelect.AddItem(5);
	techno.VoiceSelect.AddItem(6);
	techno.Explosion.AddItem(Fake<AnimTypeClass>(0x3000));
	techno.Explosion.AddItem(Fake<AnimTypeClass>(0x3004));
	techno.Prerequisite.AddItem(10);
	techno.Prerequisite.AddItem(11);
	techno.DamageParticleSystems.AddItem(Fake<ParticleSystemTypeClass>(0x4000));
}

void EmptyLists(TechnoTypeClass & techno)
{
	techno.Dock.Clear();
	techno.DebrisAnims.Clear();
	techno.Explosion.Clear();
	techno.DamageParticleSystems.Clear();
}

void TestTechnoTypes()
{
	UnitTypeClass * const tank = GameNew<UnitTypeClass>("W15RLTNK");
	EmptyLists(*tank);
	tank->VoiceSelect.Clear();
	tank->Prerequisite.Clear();
	FillLists(*tank);
	std::strcpy(tank->UINameLabel, "Name:W15RLTNK");
	// Since wave 15b the image carries TechnoTypeClass's own fields
	// (TechnoTypeClass::Pack_Image): the pointers Load swizzles travel in
	// it as their ids.
	tank->DeploysInto = Fake<BuildingTypeClass>(0x7000);
	tank->DeployingAnim = Fake<AnimTypeClass>(0x7004);
	tank->Weapon[0].WeaponType = Fake<WeaponTypeClass>(0x7100);
	tank->EliteWeapon[17].WeaponType = Fake<WeaponTypeClass>(0x7104);
	Tape tape;
	Check("unit save: 0", tank->Save(&tape, 0) == 0);
	tank->DeploysInto = nullptr;
	tank->DeployingAnim = nullptr;
	tank->Weapon[0].WeaponType = nullptr;
	tank->EliteWeapon[17].WeaponType = nullptr;

	// TechnoTypeClass's part alone, on a type made for loading.
	UnitTypeClass * const part = GameNew<UnitTypeClass>();
	std::strcpy(part->PaletteFile, "OLD");
	int from = SwizzleManagerClass::Instance.Swizzles_Old.Count;
	Check("techno load: 0", part->TechnoTypeClass::Load(&tape) == 0);
	Check("techno load: the lists", part->Dock.Count == 1 && part->DebrisAnims.Count == 1 && part->VoiceSelect.Count == 2
		&& part->VoiceSelect.Items[1] == 6 && part->Explosion.Count == 2 && part->Prerequisite.Count == 2
		&& part->Prerequisite.Items[0] == 10 && part->DamageParticleSystems.Count == 1 && part->DestroyParticleSystems.Count == 0);
	Check("techno load: swizzles in order", Requests(from) == std::vector<unsigned>{0x7000, 0x7004, 0x1000, 0x3000,
		0x3004, 0x2000, 0x7100, 0x7104, 0x4000});
	Check("techno load: no palette named", part->PaletteFile[0] == '\0' && part->Palette == nullptr);
	ClearSwizzles();

	// The no-init constructor on its own.
	part->TurretAnimData = TurretControl{9, 9, 9, 9, false};
	part->BarrelAnimData.unknown_10 = true;
	part->unknown_3C0 = 5;
	std::strcpy(part->CameoFile, "CAMEO");
	part->DamageParticleSystems.AddItem(Fake<ParticleSystemTypeClass>(0x4004));
	ParticleSystemTypeClass ** const block = part->DamageParticleSystems.Items;
	Check("no-init: not in Array before", TechnoTypeClass::Array.FindItemIndex(part) < 0);
	part->ConstructNoInit();
	Check("no-init: recoil data and flags", part->TurretAnimData.Travel == 2 && part->TurretAnimData.HoldFrames == 1
		&& part->BarrelAnimData.CompressFrames == 1 && !part->BarrelAnimData.unknown_10 && part->unknown_3C0 == 0
		&& part->CameoFile[0] == '\0' && part->CameoFile[1] == 'A');
	Check("no-init: the particle system lists dropped", part->DamageParticleSystems.Count == 0
		&& part->DamageParticleSystems.Items == nullptr && part->DamageParticleSystems.CapacityIncrement == 10);
	Check("no-init: into Array once", TechnoTypeClass::Array.FindItemIndex(part) >= 0);
	int const count = TechnoTypeClass::Array.Count;
	part->ConstructNoInit();
	Check("no-init: not twice", TechnoTypeClass::Array.Count == count);
	::operator delete[](block); // dropped, not freed, by the constructor

	// A whole unit type load: the no-init constructor after TechnoTypeClass's
	// part drops the particle systems just read (kept quirk).
	tape.Rewind();
	UnitTypeClass * const unit = GameNew<UnitTypeClass>();
	from = SwizzleManagerClass::Instance.Swizzles_Old.Count;
	Check("unit load: 0", unit->Load(&tape) == 0);
	Check("unit load: lists kept but the particle systems", unit->Dock.Count == 1 && unit->Explosion.Count == 2
		&& unit->DamageParticleSystems.Count == 0);
	Check("unit load: the UI name resolved", unit->UIName == StringTable::FatalText);
	Check("unit load: in Array", TechnoTypeClass::Array.FindItemIndex(unit) >= 0);
	Check("unit load: nine swizzles", Requests(from).size() == 9);
	ClearSwizzles();
	// The image's AltImage pointer asks for the shape again (none here).
	tank->AltImage = Fake<SHPStruct>(0x10);
	std::strcpy(tank->AltImageFile, "W15RALT");
	Tape alt;
	tank->Save(&alt, 0);
	tank->AltImage = nullptr;
	UnitTypeClass * const altered = GameNew<UnitTypeClass>();
	altered->AltImage = Fake<SHPStruct>(0x10); // the field the image would carry
	Check("unit load: AltImage looked up", altered->Load(&alt) == 0 && altered->AltImage == nullptr);
	ClearSwizzles();
	Tape broken;
	broken.Bytes = tape.Bytes;
	broken.FailReadAt = 1;
	UnitTypeClass * const refused = GameNew<UnitTypeClass>();
	refused->VoiceSelect.AddItem(1);
	refused->DamageParticleSystems.AddItem(Fake<ParticleSystemTypeClass>(0x1));
	Check("unit load: the failure, eighteen lists emptied first", refused->Load(&broken) == Failed
		&& refused->VoiceSelect.Count == 0 && refused->DamageParticleSystems.Count == 1);
	refused->DamageParticleSystems.Clear();

	// Aircraft types: Trailer to the swizzle manager after the part's.
	AircraftTypeClass * const plane = GameNew<AircraftTypeClass>("W15RLAIR");
	EmptyLists(*plane);
	plane->Trailer = Fake<AnimTypeClass>(0x8000); // in the image as its id (wave 32a)
	Tape planeTape;
	plane->Save(&planeTape, 0);
	plane->Trailer = nullptr;
	AircraftTypeClass * const flown = GameNew<AircraftTypeClass>();
	from = SwizzleManagerClass::Instance.Swizzles_Old.Count;
	Check("aircraft load: 0", flown->Load(&planeTape) == 0);
	Check("aircraft load: Trailer last", !Requests(from).empty() && Requests(from).back() == 0x8000
		&& flown->Trailer == nullptr);
	ClearSwizzles();

	// Infantry types: three lists and the sequences after the part.
	InfantryTypeClass * const soldier = GameNew<InfantryTypeClass>("W15RLINF");
	EmptyLists(*soldier);
	soldier->VoiceComment.Clear();
	soldier->VoiceComment.AddItem(3);
	soldier->DeathAnims.Clear();
	soldier->DeathAnims.AddItem(Fake<AnimTypeClass>(0x9000));
	soldier->Sequence->Sequences[2].CountFrames = 15;
	soldier->EliteOccupyWeapon.WeaponType = Fake<WeaponTypeClass>(0x9100); // in the image as its id (wave 32a)
	Tape soldierTape;
	soldier->Save(&soldierTape, 0);
	soldier->EliteOccupyWeapon.WeaponType = nullptr;
	InfantryTypeClass * const trooper = GameNew<InfantryTypeClass>();
	trooper->Sequence = new SequenceStruct{}; // freed by the load
	from = SwizzleManagerClass::Instance.Swizzles_Old.Count;
	Check("infantry load: 0", trooper->Load(&soldierTape) == 0);
	Check("infantry load: lists", trooper->VoiceComment.Count == 1 && trooper->VoiceComment.Items[0] == 3
		&& trooper->DeadBodies.Count == 0 && trooper->DeathAnims.Count == 1);
	Check("infantry load: the sequences read", trooper->Sequence != nullptr
		&& trooper->Sequence->Sequences[2].CountFrames == 15 && trooper->Sequence->Sequences[0].Facing == -1);
	std::vector<unsigned> const requests = Requests(from);
	Check("infantry load: DeathAnims, then the elite occupy weapon", requests.size() >= 2
		&& requests[requests.size() - 2] == 0x9000 && requests.back() == 0x9100);
	ClearSwizzles();
	Tape soldierBroken;
	soldierBroken.Bytes = soldierTape.Bytes;
	soldierBroken.FailReadAt = 1;
	InfantryTypeClass * const deserter = GameNew<InfantryTypeClass>();
	deserter->Sequence = new SequenceStruct{};
	Check("infantry load: the failure, the sequences already freed", deserter->Load(&soldierBroken) == Failed
		&& deserter->Sequence == nullptr);
	soldier->DeathAnims.Clear();

	// The UI name is resolved again by the loaders converted before.
	ParticleTypeClass particle("W15RLPRT");
	std::strcpy(particle.UINameLabel, "Name:W15RLPRT");
	Tape particleTape;
	particle.Save(&particleTape, 0);
	ParticleTypeClass reloaded;
	Check("particle load: the UI name resolved", reloaded.Load(&particleTape) == 0
		&& reloaded.UIName == StringTable::FatalText);
	ClearSwizzles();
	EmptyLists(*tank);
}

} // namespace

int main()
{
	RulesToTheEnd();
	TestListHelpers();
	TestWarhead();
	TestWeapon();
	TestSuperWeapon();
	TestHouseType();
	TestTechnoTypes();
	if (failures == 0) {
		std::printf("w15r_typeload: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
