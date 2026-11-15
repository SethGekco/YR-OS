// The class objects of the other ranges' classes whose TClassFactory<T>
// instantiations lie in the upper range (wave 18b), run through the
// script of w15u_classfactory_test. Expected values by hand from the
// disassembly: the bodies are the template's but for the size, the
// vtable and the constructor CreateInstance calls (a null name for the
// types; a null type and owner for the building and the infantry; a null
// owner for the building light; the zero cell 0xB0BC68 and 0 for the
// tube; five zeros for the tile type; no arguments for the others). A
// made object is listed where its constructor lists it and is deleted
// again; a class still abstract here answers out of memory. The house and
// the light source, whose constructors are not converted, have only the
// four members that do not need them. The five upper-range classes whose
// class objects had only those four (the super weapon, the temporal
// weapon, the slave manager, the parasite and the voxel animation) are
// made through their loading constructors (0x6CAEC0, 0x71A450, 0x6AF360,
// 0x629210, 0x7498D0), whose fields are checked against the disassembly.
// VERIFIES 0x6BF140
// VERIFIES 0x6BF150
// VERIFIES 0x6BF1C0
// VERIFIES 0x6BF1E0
// VERIFIES 0x6BF210
// VERIFIES 0x6BF290
// VERIFIES 0x6BF8C0
// VERIFIES 0x6BF8D0
// VERIFIES 0x6BF940
// VERIFIES 0x6BF960
// VERIFIES 0x6BF990
// VERIFIES 0x6BFA10
// VERIFIES 0x6BFA40
// VERIFIES 0x6BFA50
// VERIFIES 0x6BFAC0
// VERIFIES 0x6BFAE0
// VERIFIES 0x6BFB10
// VERIFIES 0x6BFB90
// VERIFIES 0x6C0040
// VERIFIES 0x6C0050
// VERIFIES 0x6C00C0
// VERIFIES 0x6C00E0
// VERIFIES 0x6C0110
// VERIFIES 0x6C0190
// VERIFIES 0x6C01C0
// VERIFIES 0x6C01D0
// VERIFIES 0x6C0240
// VERIFIES 0x6C0260
// VERIFIES 0x6C0290
// VERIFIES 0x6C0310
// VERIFIES 0x6C0340
// VERIFIES 0x6C0350
// VERIFIES 0x6C03C0
// VERIFIES 0x6C03E0
// VERIFIES 0x6C0410
// VERIFIES 0x6C0490
// VERIFIES 0x6C04C0
// VERIFIES 0x6C04D0
// VERIFIES 0x6C0540
// VERIFIES 0x6C0560
// VERIFIES 0x6C0590
// VERIFIES 0x6C0610
// VERIFIES 0x6C07C0
// VERIFIES 0x6C07D0
// VERIFIES 0x6C0840
// VERIFIES 0x6C0860
// VERIFIES 0x6C0890
// VERIFIES 0x6C0910
// VERIFIES 0x6C0C40
// VERIFIES 0x6C0C50
// VERIFIES 0x6C0CC0
// VERIFIES 0x6C0CE0
// VERIFIES 0x6C0D10
// VERIFIES 0x6C0D90
// VERIFIES 0x6C10C0
// VERIFIES 0x6C10D0
// VERIFIES 0x6C1140
// VERIFIES 0x6C1160
// VERIFIES 0x6C1190
// VERIFIES 0x6C1210
// VERIFIES 0x6C28C0
// VERIFIES 0x6C28D0
// VERIFIES 0x6C2940
// VERIFIES 0x6C2960
// VERIFIES 0x6C2990
// VERIFIES 0x6C2A10
// VERIFIES 0x6C2BC0
// VERIFIES 0x6C2BD0
// VERIFIES 0x6C2C40
// VERIFIES 0x6C2C60
// VERIFIES 0x6C2C90
// VERIFIES 0x6C2D10
// VERIFIES 0x6C2D40
// VERIFIES 0x6C2D50
// VERIFIES 0x6C2DC0
// VERIFIES 0x6C2DE0
// VERIFIES 0x6C2E10
// VERIFIES 0x6C2E90
// VERIFIES 0x6C2EC0
// VERIFIES 0x6C2ED0
// VERIFIES 0x6C2F40
// VERIFIES 0x6C2F60
// VERIFIES 0x6C2F90
// VERIFIES 0x6C3010
// VERIFIES 0x6C3040
// VERIFIES 0x6C3050
// VERIFIES 0x6C30C0
// VERIFIES 0x6C30E0
// VERIFIES 0x6C3110
// VERIFIES 0x6C3190
// VERIFIES 0x6C34C0
// VERIFIES 0x6C34D0
// VERIFIES 0x6C3540
// VERIFIES 0x6C3560
// VERIFIES 0x6C3590
// VERIFIES 0x6C3610
// VERIFIES 0x6C37C0
// VERIFIES 0x6C37D0
// VERIFIES 0x6C3840
// VERIFIES 0x6C3860
// VERIFIES 0x6C3890
// VERIFIES 0x6C3910
// VERIFIES 0x6C3AC0
// VERIFIES 0x6C3AD0
// VERIFIES 0x6C3B40
// VERIFIES 0x6C3B60
// VERIFIES 0x6C3B90
// VERIFIES 0x6C3C10
// VERIFIES 0x6C3C40
// VERIFIES 0x6C3C50
// VERIFIES 0x6C3CC0
// VERIFIES 0x6C3CE0
// VERIFIES 0x6C3D10
// VERIFIES 0x6C3D90
// VERIFIES 0x6C4FC0
// VERIFIES 0x6C4FD0
// VERIFIES 0x6C5040
// VERIFIES 0x6C5060
// VERIFIES 0x6C5090
// VERIFIES 0x6C5110
// VERIFIES 0x6C5140
// VERIFIES 0x6C5150
// VERIFIES 0x6C51C0
// VERIFIES 0x6C51E0
// VERIFIES 0x6C5210
// VERIFIES 0x6C5290
// VERIFIES 0x6C5BC0
// VERIFIES 0x6C5BD0
// VERIFIES 0x6C5C40
// VERIFIES 0x6C5C60
// VERIFIES 0x6C5C90
// VERIFIES 0x6C5D10
// VERIFIES 0x6C5D40
// VERIFIES 0x6C5D50
// VERIFIES 0x6C5DC0
// VERIFIES 0x6C5DE0
// VERIFIES 0x6C5E10
// VERIFIES 0x6C5E90
// VERIFIES 0x6C5EC0
// VERIFIES 0x6C5ED0
// VERIFIES 0x6C5F40
// VERIFIES 0x6C5F60
// VERIFIES 0x6C5F90
// VERIFIES 0x6C6010
// VERIFIES 0x6C6040
// VERIFIES 0x6C6050
// VERIFIES 0x6C60C0
// VERIFIES 0x6C60E0
// VERIFIES 0x6C6110
// VERIFIES 0x6C6190
// VERIFIES 0x6BFBD0
// VERIFIES 0x6BFC40
// VERIFIES 0x6BFC60
// VERIFIES 0x6BFD10
// VERIFIES 0x6C3DD0
// VERIFIES 0x6C3E40
// VERIFIES 0x6C3E60
// VERIFIES 0x6C3F10
// VERIFIES 0x6BF5C0
// VERIFIES 0x6BF690
// VERIFIES 0x6CAEC0
// VERIFIES 0x6C0640
// VERIFIES 0x6C0710
// VERIFIES 0x71A450
// VERIFIES 0x6C0AC0
// VERIFIES 0x6C0B90
// VERIFIES 0x6AF360
// VERIFIES 0x6C0F40
// VERIFIES 0x6C1010
// VERIFIES 0x629210
// VERIFIES 0x6C16C0
// VERIFIES 0x6C1790
// VERIFIES 0x7498D0
#include "fakes.h"
#include "w12a_typerules.h"
#include "w15a_cellmap.h"

#include "runtime/classfactories.h"

#include "airstrike/airstrikeclass.h"
#include "aitrigger/aitriggertypeclass.h"
#include "alphashape/alphashapeclass.h"
#include "animtype/animtypeclass.h"
#include "bomb/bombclass.h"
#include "building/buildingclass.h"
#include "buildinglight/buildinglightclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "campaign/campaignclass.h"
#include "capture/capturemanagerclass.h"
#include "cell/cellclass.h"
#include "empulse/empulseclass.h"
#include "factory/factoryclass.h"
#include "foggedobject/foggedobjectclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "lighting/lightsourceclass.h"
#include "map/waypointpathclass.h"
#include "neuron/neuronclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "object/pointerexpirednotification.h"
#include "parasite/parasiteclass.h"
#include "scenario/scenarioclass.h"
#include "spawn/slavemanagerclass.h"
#include "super/superclass.h"
#include "temporal/temporalclass.h"
#include "terraintype/terraintypeclass.h"
#include "tube/tubeclass.h"
#include "voxelanim/voxelanimclass.h"

#include <cstdio>
#include <cstring>

// The test's own: LightSourceClass's argument-free constructor (0x554830,
// the one its CreateInstance calls) is not converted, so the class object
// the test makes to run the four converted members has a CreateInstance
// that makes nothing. It is not called. (No other translation unit uses
// TClassFactory_Make<LightSourceClass>.)
template<>
struct TClassFactory_Make<LightSourceClass>
{
	static LightSourceClass * Make() { return nullptr; }
};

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

// The constructor, the class object's part, the refusals of
// CreateInstance and one object made through IUnknown (handed to `check`,
// which deletes it), then (with `refuse`) one refused for an interface it
// lacks, which CreateInstance deletes itself.
template<class T, class Checker>
void Full(char const * name, Checker check, bool refuse = true)
{
	TClassFactory<T> * const factory = new TClassFactory<T>();
	Check(name, "ctor: no references", factory->RefCount == 0);
	Own(name, factory);
	void * out = &out;
	Check(name, "create: no buffer", factory->CreateInstance(nullptr, LocomotionClass::IID_IUnknown, nullptr)
		== InvalidArg);
	int outer = 0;
	Check(name, "create: no aggregation", factory->CreateInstance(&outer, LocomotionClass::IID_IUnknown, &out)
		== NoAggregation && out == nullptr);
	out = &out;
	long const made = factory->CreateInstance(nullptr, LocomotionClass::IID_IUnknown, &out);
	if constexpr (GameNewWorks<T>) {
		Check(name, "create: made", made == Ok && out != nullptr);
		if (out != nullptr) {
			check(static_cast<T *>(static_cast<AbstractClass *>(out)));
		}
		if (refuse) {
			out = &out;
			Check(name, "create: unknown interface", factory->CreateInstance(nullptr,
				TClassFactory<T>::IID_IClassFactory, &out) == NoInterface && out == nullptr);
		}
	} else {
		Check(name, "create: abstract, out of memory", made == OutOfMemory && out == nullptr);
	}
	Finish(name, factory);
}

// A class whose constructor lists the object in T::Array: listed there,
// gone again when deleted, and the refused one gone too. (`listed` false:
// a constructor that does not list it.)
template<class T>
void Listed(char const * name, bool listed = true)
{
	if constexpr (requires { T::Array.Count; }) {
		int const before = T::Array.Count;
		Full<T>(name, [&](T * made) {
			if (listed) {
				Check(name, "listed", T::Array.Count == before + 1 && T::Array.Items[before] == made);
			} else {
				Check(name, "not listed", T::Array.Count == before);
			}
			delete made;
			Check(name, "gone again", T::Array.Count == before);
		});
		Check(name, "the refused one deleted", T::Array.Count == before);
	} else {
		Full<T>(name, [](T * made) { delete made; });
	}
}

} // namespace

int main()
{
	RulesToTheEnd();
	// A map of no cells: the tube, the building and others look at theirs
	// when they die.
	W15aMap::NoCells map;

	Listed<TerrainTypeClass>("TerrainType");
	Listed<CellClass>("Cell");
	Listed<EMPulseClass>("EMPulse", false); // 0x4C5370 lists nothing (Pulse does)
	Listed<TubeClass>("Tube");
	Listed<CampaignClass>("Campaign");
	Listed<BuildingLightClass>("BuildingLight");
	Listed<WaypointPathClass>("WaypointPath");
	Listed<AirstrikeClass>("Airstrike");
	Listed<CaptureManagerClass>("CaptureManager");
	Listed<BombClass>("Bomb");
	Listed<BuildingTypeClass>("BuildingType");
	Listed<InfantryTypeClass>("InfantryType");
	Listed<BulletTypeClass>("BulletType");
	Listed<OverlayTypeClass>("OverlayType");
	Listed<BuildingClass>("Building");
	Listed<InfantryClass>("Infantry");
	Listed<AnimTypeClass>("AnimType");
	Listed<HouseTypeClass>("HouseType");
	Listed<FactoryClass>("Factory");
	Listed<AITriggerTypeClass>("AITriggerType");
	Listed<NeuronClass>("Neuron");
	Listed<FoggedObjectClass>("FoggedObject");
	Listed<AlphaShapeClass>("AlphaShape");

	// The bullet: its destructor reads its type (the announcement reaches
	// its PointerExpired), so the made one gets the fakes' type before it
	// is deleted and none is refused (CreateInstance would delete it
	// typeless).
	{
		int const before = BulletClass::Array.Count;
		Full<BulletClass>("Bullet", [&](BulletClass * made) {
			Check("Bullet", "listed, no type", BulletClass::Array.Count == before + 1
				&& BulletClass::Array.Items[before] == made && made->Type == nullptr);
			made->Type = FakeBulletType();
			delete made;
			Check("Bullet", "gone again", BulletClass::Array.Count == before);
		}, false);
	}

	// The tile type: its destructor is not converted (AbstractClass's
	// leaves a deleted type in Array and in the invalid-type notification
	// list), so the test takes the made one out itself and does not have
	// one refused.
	{
		auto * const factory = new TClassFactory<IsometricTileTypeClass>();
		Check("IsometricTileType", "ctor: no references", factory->RefCount == 0);
		Own("IsometricTileType", factory);
		void * out = &out;
		Check("IsometricTileType", "create: no buffer",
			factory->CreateInstance(nullptr, LocomotionClass::IID_IUnknown, nullptr) == InvalidArg);
		int outer = 0;
		Check("IsometricTileType", "create: no aggregation",
			factory->CreateInstance(&outer, LocomotionClass::IID_IUnknown, &out) == NoAggregation && out == nullptr);
		int const before = IsometricTileTypeClass::Array.Count;
		DynamicVectorClass<AbstractClass *> & listeners = PointerExpiredNotification::NotifyInvalidType.Array;
		int const listening = listeners.Count;
		out = &out;
		long const made = factory->CreateInstance(nullptr, LocomotionClass::IID_IUnknown, &out);
		if constexpr (GameNewWorks<IsometricTileTypeClass>) {
			Check("IsometricTileType", "create: made", made == Ok && out != nullptr);
			auto * const tile = static_cast<IsometricTileTypeClass *>(static_cast<AbstractClass *>(out));
			if (tile != nullptr) {
				Check("IsometricTileType", "listed (the fifth argument false), no name",
					IsometricTileTypeClass::Array.Count == before + 1 && IsometricTileTypeClass::Array.Items[before] == tile
					&& tile->Name[0] == 0);
				Check("IsometricTileType", "a listener of invalid types", listeners.Count == listening + 1
					&& listeners.Items[listening] == tile);
				IsometricTileTypeClass::Array.RemoveItem(before);
				listeners.RemoveItem(listening);
				delete tile;
			}
		} else {
			Check("IsometricTileType", "create: abstract, out of memory", made == OutOfMemory && out == nullptr);
		}
		Finish("IsometricTileType", factory);
	}

	// The five loading constructors.
	Unsorted::CurrentFrame = 345;
	Full<TemporalClass>("Temporal", [](TemporalClass * made) {
		Check("Temporal", "the life timer started now, nothing left", made->LifeTimer.StartTime == 345
			&& made->LifeTimer.TimeLeft == 0 && made->Owner == nullptr && made->Target == nullptr);
		Check("Temporal", "no id", made->UniqueID == -1);
		Check("Temporal", "listed", TemporalClass::Array.Count > 0
			&& TemporalClass::Array.Items[TemporalClass::Array.Count - 1] == made);
		delete made;
	});
	Check("Temporal", "all gone again", TemporalClass::Array.Count == 0);

	Full<ParasiteClass>("Parasite", [](ParasiteClass * made) {
		Check("Parasite", "both timers started now, nothing left", made->SuppressionTimer.StartTime == 345
			&& made->SuppressionTimer.TimeLeft == 0 && made->DamageDeliveryTimer.StartTime == 345
			&& made->DamageDeliveryTimer.TimeLeft == 0);
		Check("Parasite", "no owner, victim or grapple", made->Owner == nullptr && made->Victim == nullptr
			&& made->GrappleAnim == nullptr && made->GrappleState == 0 && !made->GrappleAnimGotInvalid);
		Check("Parasite", "listed", ParasiteClass::Array.Count == 1 && ParasiteClass::Array.Items[0] == made);
		delete made;
	});
	Check("Parasite", "all gone again", ParasiteClass::Array.Count == 0);

	Full<SlaveManagerClass>("SlaveManager", [](SlaveManagerClass * made) {
		Check("SlaveManager", "the respawn timer started now, nothing left", made->RespawnTimer.StartTime == 345
			&& made->RespawnTimer.TimeLeft == 0);
		Check("SlaveManager", "no owner, type or counts", made->Owner == nullptr && made->SlaveType == nullptr
			&& made->SlaveCount == 0 && made->RegenRate == 0 && made->ReloadRate == 0 && made->State == 0
			&& made->LastScanFrame == 0);
		Check("SlaveManager", "an empty node vector, a step of 10", made->SlaveNodes.Count == 0
			&& made->SlaveNodes.Items == nullptr && made->SlaveNodes.CapacityIncrement == 10
			&& made->SlaveNodes.IsInitialized && !made->SlaveNodes.IsAllocated);
		Check("SlaveManager", "listed", SlaveManagerClass::Array.Count > 0
			&& SlaveManagerClass::Array.Items[SlaveManagerClass::Array.Count - 1] == made);
		delete made;
	});
	Check("SlaveManager", "all gone again", SlaveManagerClass::Array.Count == 0);

	{
		int const before = VoxelAnimClass::Array.Count;
		Full<VoxelAnimClass>("VoxelAnim", [&](VoxelAnimClass * made) {
			Check("VoxelAnim", "no type, owner or system; +0x100 at -1", made->Type == nullptr
				&& made->OwnerHouse == nullptr && made->AttachedSystem == nullptr && made->unknown_int_100 == -1);
			Check("VoxelAnim", "the bounce zeroed, its angles the identity", made->Bounce.Elasticity == 0.0
				&& made->Bounce.Gravity == 0.0 && made->Bounce.MaxVelocity == 0.0 && made->Bounce.CurrentAngle.W == 1.0f
				&& made->Bounce.CurrentAngle.X == 0.0f && made->Bounce.AngularVelocity.W == 1.0f);
			Check("VoxelAnim", "not dying, visible, no duration", !made->TimeToDie && !made->Invisible
				&& made->Duration == 0);
			Check("VoxelAnim", "an id (no scenario: 0)", made->UniqueID == 0);
			Check("VoxelAnim", "listed", VoxelAnimClass::Array.Count == before + 1
				&& VoxelAnimClass::Array.Items[before] == made);
			delete made;
			Check("VoxelAnim", "gone again", VoxelAnimClass::Array.Count == before);
		});
		Check("VoxelAnim", "the refused one deleted", VoxelAnimClass::Array.Count == before);
	}

	// The super weapon: its destructor (0x6CE220) is not converted, so
	// AbstractClass's leaves a deleted weapon in Array; the test takes the
	// made one out itself and does not have one refused.
	{
		auto * const factory = new TClassFactory<SuperClass>();
		Check("Super", "ctor: no references", factory->RefCount == 0);
		Own("Super", factory);
		void * out = &out;
		Check("Super", "create: no buffer", factory->CreateInstance(nullptr, LocomotionClass::IID_IUnknown, nullptr)
			== InvalidArg);
		int outer = 0;
		Check("Super", "create: no aggregation", factory->CreateInstance(&outer, LocomotionClass::IID_IUnknown, &out)
			== NoAggregation && out == nullptr);
		int const before = SuperClass::Array.Count;
		out = &out;
		long const made = factory->CreateInstance(nullptr, LocomotionClass::IID_IUnknown, &out);
		if constexpr (GameNewWorks<SuperClass>) {
			Check("Super", "create: made", made == Ok && out != nullptr);
			auto * const weapon = static_cast<SuperClass *>(static_cast<AbstractClass *>(out));
			if (weapon != nullptr) {
				Check("Super", "no custom charge time, type or owner", weapon->CustomChargeTime == -1
					&& weapon->Type == nullptr && weapon->Owner == nullptr);
				Check("Super", "the recharge timer started now, nothing left", weapon->RechargeTimer.StartTime == 345
					&& weapon->RechargeTimer.TimeLeft == 0);
				Check("Super", "no blink, no special sound (-1), can hold", !weapon->BlinkState
					&& weapon->BlinkTimer == 0 && weapon->SpecialSoundDuration == -1 && weapon->CanHold);
				Check("Super", "the zero cell, no animation, no flags", weapon->ChronoMapCoords.X == 0
					&& weapon->ChronoMapCoords.Y == 0 && weapon->Animation == nullptr && !weapon->AnimationGotInvalid
					&& !weapon->IsPresent && !weapon->IsOneTime && !weapon->IsReady && !weapon->IsSuspended);
				Check("Super", "no charge drain state (-1); ReadyFrame and the cameo state not written",
					weapon->ChargeDrainState == -1 && weapon->ReadyFrame == 0 && weapon->CameoChargeState == 0);
				Check("Super", "the empty name", weapon->UIName != nullptr && weapon->UIName[0] == 0);
				Check("Super", "no id", weapon->UniqueID == -1);
				Check("Super", "listed", SuperClass::Array.Count == before + 1
					&& SuperClass::Array.Items[before] == weapon);
				SuperClass::Array.RemoveItem(SuperClass::Array.FindItemIndex(weapon));
				delete weapon;
			}
		} else {
			Check("Super", "create: abstract, out of memory", made == OutOfMemory && out == nullptr);
		}
		Finish("Super", factory);
	}
	Unsorted::CurrentFrame = 0;

	// The constructors not converted: the four members.
	{
		auto * const factory = new TClassFactory<HouseClass>(); // the test's own constructor call
		Own("House", factory);
		Finish("House", factory);
	}
	{
		auto * const factory = new TClassFactory<LightSourceClass>(); // the test's own constructor call
		Own("LightSource", factory);
		Finish("LightSource", factory);
	}

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18u_classfactories: all passed\n");
	return 0;
}
