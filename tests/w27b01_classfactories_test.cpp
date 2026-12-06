// The class objects (TClassFactory<T>, wave 15b/18b) of the classes no
// test pinned yet, run through the script of w15u_classfactory_test and
// w18u_classfactories_test. Expected values by hand from the disassembly
// (re/text.dis), checked with a small Python comparison: every member
// below is the template's body instruction for instruction (the Drive
// locomotor's, 0x6C3F40, with addresses taken relative to the
// constructor; QueryInterface +0x10, AddRef +0x80, Release +0xA0,
// CreateInstance +0xD0, LockServer +0x150) but for the factory's
// vtable, the size handed to operator new (0x7C8E17) and the
// constructor with the zero words pushed before it:
//
//   class                    factory vtable  size    constructor  pushed
//   WaveClass                0x7F3780        0x240   0x75EBE0     -
//   TerrainClass             0x7F37B0        0xE0    0x71BDF0     -     (four)
//   SuperWeaponTypeClass     0x7F37C8        0x100   0x6CE5B0     0 (name)
//   SuperClass               0x7F37E0        0x80    0x6CAEC0     -     (four)
//   TacticalClass            0x7F37F8        0xE18   0x6D1C20     -
//   SideClass                0x7F3858        0xB4    0x6A4550     0 (name)
//   TiberiumClass            0x7F3870        0x128   0x7216C0     0 (name)
//   TemporalClass            0x7F38E8        0x50    0x71A450     -     (four)
//   SlaveManagerClass        0x7F3930        0x64    0x6AF360     -     (four)
//   RadSiteClass             0x7F39A8        0x74    0x65B1E0     -
//   VoxelAnimTypeClass       0x7F39D8        0x308   0x74AD80     0 (name)
//   VoxelAnimClass           0x7F39F0        0x148   0x7498D0     -     (four)
//   TriggerClass             0x7F3A20        0x48    0x725FA0     0 (type)
//   TriggerTypeClass         0x7F3A38        0xB4    0x726C80     0 (name)
//   ScriptClass              0x7F3A50        0x30    0x6913C0     0 (type)
//   ScriptTypeClass          0x7F3A68        0x234   0x6916B0     0 (name)
//   TagClass                 0x7F3A80        0x38    0x6E4DE0     0 (type)
//   TeamClass                0x7F3AB0        0xA0    0x6E8A90     0, 0, 0 (type, owner, word)
//   TeamTypeClass            0x7F3AC8        0xF8    0x6F06E0     0 (name)
//   UnitTypeClass            0x7F3AF8        0xE78   0x7470D0     0 (name)
//   SmudgeTypeClass          0x7F3BA0        0x2A4   0x6B5260     0 (name)
//   UnitClass                0x7F3BB8        0x8E8   0x7353C0     0, 0 (type, owner) (CreateInstance only)
//   WeaponTypeClass          0x7F3DC8        0x160   0x771C70     0 (name)
//   ParticleClass            0x7F3DE0        0x138   0x62BB20     -     (four)
//   ParticleTypeClass        0x7F3DF8        0x318   0x644BE0     0 (name)
//   ParticleSystemClass      0x7F3E10        0x100   0x62DF20     -     (four)
//   ParticleSystemTypeClass  0x7F3E28        0x310   0x6440A0     0 (name)
//
// The 64-bit build cannot see the vtable or the size; the constructor and
// its arguments show in the object CreateInstance hands back: a type
// given a null name is named by its own address ("%08X", 0x410800), a
// null type or owner stays null, and each constructor lists the object
// where it lists it. The made object is deleted again (its own
// destructor, which unlists it); one refused for an interface it lacks is
// deleted by CreateInstance itself. "(four)": the constructor and
// CreateInstance are pinned by w18a_factories_test and
// w18u_classfactories_test, so only QueryInterface, AddRef, Release and
// LockServer are run here, on a class object the test makes itself.
// VERIFIES 0x6BEFC0
// VERIFIES 0x6BEFD0
// VERIFIES 0x6BF040
// VERIFIES 0x6BF060
// VERIFIES 0x6BF090
// VERIFIES 0x6BF110
// VERIFIES 0x6BF2D0
// VERIFIES 0x6BF340
// VERIFIES 0x6BF360
// VERIFIES 0x6BF410
// VERIFIES 0x6BF440
// VERIFIES 0x6BF450
// VERIFIES 0x6BF4C0
// VERIFIES 0x6BF4E0
// VERIFIES 0x6BF510
// VERIFIES 0x6BF590
// VERIFIES 0x6BF5D0
// VERIFIES 0x6BF640
// VERIFIES 0x6BF660
// VERIFIES 0x6BF710
// VERIFIES 0x6BF740
// VERIFIES 0x6BF750
// VERIFIES 0x6BF7C0
// VERIFIES 0x6BF7E0
// VERIFIES 0x6BF810
// VERIFIES 0x6BF890
// VERIFIES 0x6BFD40
// VERIFIES 0x6BFD50
// VERIFIES 0x6BFDC0
// VERIFIES 0x6BFDE0
// VERIFIES 0x6BFE10
// VERIFIES 0x6BFE90
// VERIFIES 0x6BFEC0
// VERIFIES 0x6BFED0
// VERIFIES 0x6BFF40
// VERIFIES 0x6BFF60
// VERIFIES 0x6BFF90
// VERIFIES 0x6C0010
// VERIFIES 0x6C0650
// VERIFIES 0x6C06C0
// VERIFIES 0x6C06E0
// VERIFIES 0x6C0790
// VERIFIES 0x6C0AD0
// VERIFIES 0x6C0B40
// VERIFIES 0x6C0B60
// VERIFIES 0x6C0C10
// VERIFIES 0x6C1240
// VERIFIES 0x6C1250
// VERIFIES 0x6C12C0
// VERIFIES 0x6C12E0
// VERIFIES 0x6C1310
// VERIFIES 0x6C1390
// VERIFIES 0x6C1540
// VERIFIES 0x6C1550
// VERIFIES 0x6C15C0
// VERIFIES 0x6C15E0
// VERIFIES 0x6C1610
// VERIFIES 0x6C1690
// VERIFIES 0x6C16D0
// VERIFIES 0x6C1740
// VERIFIES 0x6C1760
// VERIFIES 0x6C1810
// VERIFIES 0x6C19C0
// VERIFIES 0x6C19D0
// VERIFIES 0x6C1A40
// VERIFIES 0x6C1A60
// VERIFIES 0x6C1A90
// VERIFIES 0x6C1B10
// VERIFIES 0x6C1B40
// VERIFIES 0x6C1B50
// VERIFIES 0x6C1BC0
// VERIFIES 0x6C1BE0
// VERIFIES 0x6C1C10
// VERIFIES 0x6C1C90
// VERIFIES 0x6C1CC0
// VERIFIES 0x6C1CD0
// VERIFIES 0x6C1D40
// VERIFIES 0x6C1D60
// VERIFIES 0x6C1D90
// VERIFIES 0x6C1E10
// VERIFIES 0x6C1E40
// VERIFIES 0x6C1E50
// VERIFIES 0x6C1EC0
// VERIFIES 0x6C1EE0
// VERIFIES 0x6C1F10
// VERIFIES 0x6C1F90
// VERIFIES 0x6C1FC0
// VERIFIES 0x6C1FD0
// VERIFIES 0x6C2040
// VERIFIES 0x6C2060
// VERIFIES 0x6C2090
// VERIFIES 0x6C2110
// VERIFIES 0x6C22C0
// VERIFIES 0x6C22D0
// VERIFIES 0x6C2340
// VERIFIES 0x6C2360
// VERIFIES 0x6C2390
// VERIFIES 0x6C2410
// VERIFIES 0x6C2440
// VERIFIES 0x6C2450
// VERIFIES 0x6C24C0
// VERIFIES 0x6C24E0
// VERIFIES 0x6C2510
// VERIFIES 0x6C2590
// VERIFIES 0x6C2740
// VERIFIES 0x6C2750
// VERIFIES 0x6C27C0
// VERIFIES 0x6C27E0
// VERIFIES 0x6C2810
// VERIFIES 0x6C2890
// VERIFIES 0x6C31C0
// VERIFIES 0x6C31D0
// VERIFIES 0x6C3240
// VERIFIES 0x6C3260
// VERIFIES 0x6C3290
// VERIFIES 0x6C3310
// VERIFIES 0x6C3410
// VERIFIES 0x6C5440
// VERIFIES 0x6C5450
// VERIFIES 0x6C54C0
// VERIFIES 0x6C54E0
// VERIFIES 0x6C5510
// VERIFIES 0x6C5590
// VERIFIES 0x6C55D0
// VERIFIES 0x6C5640
// VERIFIES 0x6C5660
// VERIFIES 0x6C5710
// VERIFIES 0x6C5740
// VERIFIES 0x6C5750
// VERIFIES 0x6C57C0
// VERIFIES 0x6C57E0
// VERIFIES 0x6C5810
// VERIFIES 0x6C5890
// VERIFIES 0x6C58D0
// VERIFIES 0x6C5940
// VERIFIES 0x6C5960
// VERIFIES 0x6C5A10
// VERIFIES 0x6C5A40
// VERIFIES 0x6C5A50
// VERIFIES 0x6C5AC0
// VERIFIES 0x6C5AE0
// VERIFIES 0x6C5B10
// VERIFIES 0x6C5B90
#include "fakes.h"
#include "w12a_typerules.h"
#include "w15a_cellmap.h"

#include "runtime/classfactories.h"

#include "game/globals.h"
#include "object/pointerexpirednotification.h"
#include "particle/particleclass.h"
#include "particle/particlesystemclass.h"
#include "particle/particlesystemtypeclass.h"
#include "particle/particletypeclass.h"
#include "radsite/radsiteclass.h"
#include "side/sideclass.h"
#include "smudge/smudgetypeclass.h"
#include "spawn/slavemanagerclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "tactical/tacticalclass.h"
#include "team/scriptclass.h"
#include "team/scripttypeclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "temporal/temporalclass.h"
#include "terrain/terrainclass.h"
#include "trigger/tagclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"
#include "types/tiberiumclass.h"
#include "types/weapontypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"
#include "voxelanim/voxelanimclass.h"
#include "voxelanim/voxelanimtypeclass.h"
#include "wave/waveclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * name, char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s: %s\n", name, what);
		++failures;
	}
}

constexpr long Ok = 0;
constexpr long Pointer = static_cast<long>(0x80004003u);
constexpr long NoInterface = static_cast<long>(0x80004002u);
constexpr long InvalidArg = static_cast<long>(0x80070057u);
constexpr long NoAggregation = static_cast<long>(0x80040110u);
constexpr long OutOfMemory = static_cast<long>(0x8007000Eu);

// The class object's own part: references, interfaces, locks.
template<class T>
void Own(char const * name, TClassFactory<T> * factory)
{
	using Factory = TClassFactory<T>;
	void * out = &out;
	Check(name, "QI: no buffer", factory->QueryInterface(LocomotionClass::IID_IUnknown, nullptr) == Pointer);
	Check(name, "QI: IUnknown", factory->QueryInterface(LocomotionClass::IID_IUnknown, &out) == Ok && out == factory
		&& factory->RefCount == 1);
	out = &out;
	Check(name, "QI: IClassFactory", factory->QueryInterface(Factory::IID_IClassFactory, &out) == Ok && out == factory
		&& factory->RefCount == 2);
	out = &out;
	Check(name, "QI: anything else", factory->QueryInterface(LocomotionClass::IID_IPersistStream, &out) == NoInterface
		&& out == nullptr && factory->RefCount == 2);
	Check(name, "AddRef", factory->AddRef() == 3 && factory->RefCount == 3);
	Check(name, "Release", factory->Release() == 2 && factory->RefCount == 2);
	Check(name, "LockServer: lock", factory->LockServer(1) == Ok && factory->RefCount == 3);
	Check(name, "LockServer: any non-zero locks", factory->LockServer(-5) == Ok && factory->RefCount == 4);
	Check(name, "LockServer: unlock", factory->LockServer(0) == Ok && factory->RefCount == 3);
	factory->LockServer(0);
}

template<class T>
void Finish(char const * name, TClassFactory<T> * factory)
{
	Check(name, "Release: one left", factory->Release() == 1);
	Check(name, "Release: the last (freed)", factory->Release() == 0);
}

// CreateInstance's refusals, one object made through IUnknown (handed to
// `check`, which deletes it), then one refused for an interface it lacks,
// which CreateInstance deletes itself.
template<class T, class Checker>
void Create(char const * name, TClassFactory<T> * factory, Checker check)
{
	void * out = &out;
	Check(name, "create: no buffer", factory->CreateInstance(nullptr, LocomotionClass::IID_IUnknown, nullptr)
		== InvalidArg);
	int outer = 0;
	out = &out;
	Check(name, "create: no aggregation", factory->CreateInstance(&outer, LocomotionClass::IID_IUnknown, &out)
		== NoAggregation && out == nullptr);
	out = &out;
	long const made = factory->CreateInstance(nullptr, LocomotionClass::IID_IUnknown, &out);
	if constexpr (GameNewWorks<T>) {
		Check(name, "create: made", made == Ok && out != nullptr);
		if (out != nullptr) {
			check(static_cast<T *>(static_cast<AbstractClass *>(out)));
		}
		out = &out;
		Check(name, "create: unknown interface", factory->CreateInstance(nullptr, TClassFactory<T>::IID_IClassFactory,
			&out) == NoInterface && out == nullptr);
	} else {
		Check(name, "create: abstract, out of memory", made == OutOfMemory && out == nullptr);
	}
}

// All six members: the constructor, the class object's part,
// CreateInstance, the last references.
template<class T, class Checker>
void Full(char const * name, Checker check)
{
	TClassFactory<T> * const factory = new TClassFactory<T>();
	Check(name, "ctor: no references", factory->RefCount == 0);
	Own(name, factory);
	Create(name, factory, check);
	Finish(name, factory);
}

// The four members that do not need the constructor CreateInstance calls
// (the class object made by the test's own constructor call).
template<class T>
void Four(char const * name)
{
	TClassFactory<T> * const factory = new TClassFactory<T>();
	Own(name, factory);
	Finish(name, factory);
}

// What a null name gives (AbstractTypeClass, 0x410800): the object's own
// address, "%08X" (the low 32 bits on this host).
bool NamedByAddress(char const * id, void const * object)
{
	char expected[16];
	std::snprintf(expected, sizeof(expected), "%08X", static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(object)));
	return std::strcmp(id, expected) == 0;
}

DynamicVectorClass<AbstractClass *> & TypeListeners()
{
	return PointerExpiredNotification::NotifyInvalidType.Array;
}

DynamicVectorClass<AbstractClass *> & TriggerListeners()
{
	return PointerExpiredNotification::NotifyInvalidTrigger.Array;
}

bool Last(DynamicVectorClass<AbstractClass *> const & list, int before, AbstractClass const * object)
{
	return list.Count == before + 1 && list.Items[before] == object;
}

// A type made with a null name: named by its address, listed in T::Array
// (and, with `listens`, among the invalid-type listeners), gone from both
// when deleted; `more` checks the class's own fields.
template<class T, class More>
void NamedType(char const * name, bool listens, More more)
{
	int const before = T::Array.Count;
	int const listening = TypeListeners().Count;
	Full<T>(name, [&](T * made) {
		Check(name, "a null name: named by its address", NamedByAddress(made->ID, made));
		Check(name, "listed", T::Array.Count == before + 1 && T::Array.Items[before] == made);
		if (listens) {
			Check(name, "an invalid-type listener", Last(TypeListeners(), listening, made));
		} else {
			Check(name, "no invalid-type listener", TypeListeners().Count == listening);
		}
		more(made, before);
		delete made;
		Check(name, "gone again", T::Array.Count == before && TypeListeners().Count == listening);
	});
	Check(name, "the refused one deleted", T::Array.Count == before && TypeListeners().Count == listening);
}

template<class T>
void NamedType(char const * name, bool listens)
{
	NamedType<T>(name, listens, [](T *, int) {});
}

} // namespace

int main()
{
	RulesToTheEnd();
	// A map of no cells: the radiation site and the unit look at theirs
	// when they die.
	W15aMap::NoCells map;
	Unsorted::CurrentFrame = 345;

	// WaveClass(): listed, the tables made, five cells reserved, no ends
	// (not the five-argument constructor 0x75E950).
	{
		int const before = WaveClass::Array.Count;
		WaveClass::TablesMade = false;
		Full<WaveClass>("Wave", [&](WaveClass * made) {
			Check("Wave", "listed", WaveClass::Array.Count == before + 1 && WaveClass::Array.Items[before] == made);
			Check("Wave", "the tables made", WaveClass::TablesMade);
			Check("Wave", "no owner or target, five cells reserved", made->Owner == nullptr
				&& made->Target == nullptr && made->Cells.Capacity == 5 && made->Cells.Count == 0
				&& made->PointData_Pointer == nullptr && made->LaserEC == 0);
			delete made;
			Check("Wave", "gone again", WaveClass::Array.Count == before);
		});
		Check("Wave", "the refused one deleted", WaveClass::Array.Count == before);
	}

	Four<TerrainClass>("Terrain");

	NamedType<SuperWeaponTypeClass>("SuperWeaponType", false, [](SuperWeaponTypeClass * made, int before) {
		Check("SuperWeaponType", "the index before the append, the defaults", made->ArrayIndex == before
			&& made->RechargeTime == 4500 && made->Type == -1 && made->IsPowered);
		Check("SuperWeaponType", "the sidebar image file is the id", std::strcmp(made->SidebarImageFile, made->ID) == 0);
	});

	Four<SuperClass>("Super");

	// TacticalClass(): the view, with nothing else to tell it apart; its
	// destructor clears the view again.
	{
		TacticalClass * const saved = TacticalClass::Instance;
		Full<TacticalClass>("Tactical", [](TacticalClass * made) {
			Check("Tactical", "the view", TacticalClass::Instance == made);
			Check("Tactical", "the defaults", made->LastAIFrame == -1 && made->EndGameGraphicsFrame == -1
				&& made->ZoomInFactor == 1.0 && made->StartTime.TimeLeft == 0 && made->field_D7C);
			delete made;
			Check("Tactical", "no view again", TacticalClass::Instance == nullptr);
		});
		Check("Tactical", "the refused one cleared the view too", TacticalClass::Instance == nullptr);
		TacticalClass::Instance = saved;
	}

	NamedType<SideClass>("Side", false, [](SideClass * made, int) {
		Check("Side", "no house types", made->HouseTypes.Count == 0);
	});

	NamedType<TiberiumClass>("Tiberium", true, [](TiberiumClass * made, int before) {
		Check("Tiberium", "the index before the append, the defaults", made->ArrayIndex == before
			&& made->SpreadPercentage == 0.1 && made->GrowthPercentage == 0.1 && made->Image == nullptr
			&& made->SpreadLogic.Timer.StartTime == 345);
	});

	Four<TemporalClass>("Temporal");
	Four<SlaveManagerClass>("SlaveManager");

	// RadSiteClass(): listed, both timers started now, no light.
	{
		int const before = RadSiteClass::Array.Count;
		Full<RadSiteClass>("RadSite", [&](RadSiteClass * made) {
			Check("RadSite", "listed", RadSiteClass::Array.Count == before + 1
				&& RadSiteClass::Array.Items[before] == made);
			Check("RadSite", "no light, the timers started now", made->LightSource == nullptr
				&& made->RadLevelTimer.StartTime == 345 && made->RadLightTimer.StartTime == 345
				&& made->BaseCell.X == 0 && made->BaseCell.Y == 0 && made->RadLevel == 0);
			delete made;
			Check("RadSite", "gone again", RadSiteClass::Array.Count == before);
		});
		Check("RadSite", "the refused one deleted", RadSiteClass::Array.Count == before);
	}

	NamedType<VoxelAnimTypeClass>("VoxelAnimType", true, [](VoxelAnimTypeClass * made, int) {
		Check("VoxelAnimType", "the defaults", made->Duration == 30 && made->MinZVel == 3.5 && made->IsLogic
			&& made->Immune && !made->AllowCellContent);
	});

	Four<VoxelAnimClass>("VoxelAnim");

	// The trigger, script, tag and team: a null type (the team also a
	// null owner and 0), listed where the constructor lists them.
	{
		int const before = TriggerClass::Array.Count;
		int const types = TypeListeners().Count;
		int const triggers = TriggerListeners().Count;
		Full<TriggerClass>("Trigger", [&](TriggerClass * made) {
			Check("Trigger", "a null type, enabled", made->Type == nullptr && made->Enabled
				&& made->Timer.StartTime == 345 && made->Timer.TimeLeft == 0 && made->House == nullptr);
			Check("Trigger", "listed and listening", TriggerClass::Array.Count == before + 1
				&& TriggerClass::Array.Items[before] == made && Last(TypeListeners(), types, made)
				&& Last(TriggerListeners(), triggers, made));
			delete made;
			Check("Trigger", "gone again", TriggerClass::Array.Count == before && TypeListeners().Count == types
				&& TriggerListeners().Count == triggers);
		});
		Check("Trigger", "the refused one deleted", TriggerClass::Array.Count == before
			&& TypeListeners().Count == types && TriggerListeners().Count == triggers);
	}

	// The trigger type listens for expired actions and events first, then
	// for expired types (0x726CED, 0x726D40).
	{
		DynamicVectorClass<AbstractClass *> & actions = PointerExpiredNotification::NotifyInvalidActionOrEvent.Array;
		int const listening = actions.Count;
		NamedType<TriggerTypeClass>("TriggerType", true, [&](TriggerTypeClass * made, int before) {
			Check("TriggerType", "an action-or-event listener", Last(actions, listening, made));
			Check("TriggerType", "the index before the append", made->ArrayIndex == before);
		});
		Check("TriggerType", "no action-or-event listener left", actions.Count == listening);
	}

	{
		int const before = ScriptClass::Array.Count;
		Full<ScriptClass>("Script", [&](ScriptClass * made) {
			Check("Script", "a null type, no mission", made->Type == nullptr && made->CurrentMission == -1
				&& made->unknown_28 == 0);
			Check("Script", "listed", ScriptClass::Array.Count == before + 1 && ScriptClass::Array.Items[before] == made);
			delete made;
			Check("Script", "gone again", ScriptClass::Array.Count == before);
		});
		Check("Script", "the refused one deleted", ScriptClass::Array.Count == before);
	}

	NamedType<ScriptTypeClass>("ScriptType", false);

	{
		int const before = TagClass::Array.Count;
		int const types = TypeListeners().Count;
		int const triggers = TriggerListeners().Count;
		Full<TagClass>("Tag", [&](TagClass * made) {
			Check("Tag", "a null type, no triggers", made->Type == nullptr && made->FirstTrigger == nullptr
				&& made->InstanceCount == 0);
			Check("Tag", "listed and listening", TagClass::Array.Count == before + 1
				&& TagClass::Array.Items[before] == made && Last(TypeListeners(), types, made)
				&& Last(TriggerListeners(), triggers, made));
			delete made;
			Check("Tag", "gone again", TagClass::Array.Count == before && TypeListeners().Count == types
				&& TriggerListeners().Count == triggers);
		});
		Check("Tag", "the refused one deleted", TagClass::Array.Count == before && TypeListeners().Count == types
			&& TriggerListeners().Count == triggers);
	}

	{
		int const before = TeamClass::Array.Count;
		int const types = TypeListeners().Count;
		Full<TeamClass>("Team", [&](TeamClass * made) {
			Check("Team", "a null type and owner, the third word 0", made->Type == nullptr && made->Owner == nullptr
				&& made->unknown_44 == 0);
			Check("Team", "no script or tag (no type)", made->CurrentScript == nullptr && made->Tag == nullptr
				&& made->CreationFrame == 345);
			Check("Team", "listed and listening", TeamClass::Array.Count == before + 1
				&& TeamClass::Array.Items[before] == made && Last(TypeListeners(), types, made));
			delete made;
			Check("Team", "gone again", TeamClass::Array.Count == before && TypeListeners().Count == types);
		});
		Check("Team", "the refused one deleted", TeamClass::Array.Count == before && TypeListeners().Count == types);
	}

	NamedType<TeamTypeClass>("TeamType", true);
	NamedType<UnitTypeClass>("UnitType", true); // TechnoTypeClass's constructor 0x710AF0 lists it
	NamedType<SmudgeTypeClass>("SmudgeType", false);

	// The unit: CreateInstance only (its class object's other members are
	// w15u_classfactory_test's), a null type and owner.
	{
		auto * const factory = new TClassFactory<UnitClass>();
		Own("Unit", factory);
		int const before = UnitClass::Array.Count;
		Create("Unit", factory, [&](UnitClass * made) {
			Check("Unit", "a null type and owner", made->Type == nullptr && made->Owner == nullptr
				&& made->Locomotor == nullptr && made->FlagHouseIndex == -1);
			Check("Unit", "listed", UnitClass::Array.Count == before + 1 && UnitClass::Array.Items[before] == made);
			delete made;
			Check("Unit", "gone again", UnitClass::Array.Count == before);
		});
		Check("Unit", "the refused one deleted", UnitClass::Array.Count == before);
		Finish("Unit", factory);
	}

	NamedType<WeaponTypeClass>("WeaponType", false);
	Four<ParticleClass>("Particle");
	NamedType<ParticleTypeClass>("ParticleType", true);
	Four<ParticleSystemClass>("ParticleSystem");
	NamedType<ParticleSystemTypeClass>("ParticleSystemType", false);
	Unsorted::CurrentFrame = 0;

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w27b01_classfactories: all passed\n");
	return 0;
}
