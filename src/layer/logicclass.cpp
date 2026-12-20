#include "layer/logicclass.h"

#include "alphashape/alphashapeclass.h"
#include "anim/animclass.h"
#include "bomb/bomblistclass.h"
#include "disklaser/disklaserclass.h"
#include "display/displayclass.h"
#include "empulse/empulseclass.h"
#include "factory/factoryclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "game/mainloop.h"
#include "house/houseclass.h"
#include "ionblast/ionblastclass.h"
#include "kamikaze/kamikaze.h"
#include "laserdraw/laserdrawclass.h"
#include "library/alpha2.h"
#include "library/alpha5.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/library.h"
#include "lighting/lightsourceclass.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "radsite/radsiteclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "spotlight/spotlightclass.h"
#include "super/chronoscreeneffect.h"
#include "super/lightningstorm.h"
#include "super/nukeflash.h"
#include "super/psydom.h"
#include "tactical/tacticalclass.h"
#include "team/teamclass.h"
#include "trigger/tagclass.h"
#include "types/tiberiumclass.h"

// gamemd 0x40CB80 LogicClass::Instance initializer (?)
// gamemd 0x40CBC0 LogicClass::Instance exit routine (?)
LogicClass LogicClass::Instance;

DynamicVectorClass<TagClass *> & LogicClass::LogicTags = InitialValues::g_8b40c8;
int LogicClass::LogicTagIndex = 0;

// gamemd 0x55BAE0 LogicClass::RemoveObject(ObjectClass*)
void LogicClass::RemoveObject(ObjectClass * object)
{
	if (!object->IsInLogic) { // +0x98
		return;
	}
	// DynamicVectorClass::RemoveItem inlined: the index through the
	// FindItemIndex slot, then the tail moved down by one.
	int const index = FindItemIndex(object);
	if (index != -1 && index < Count) {
		--Count;
		for (int i = index; i < Count; ++i) {
			Items[i] = Items[i + 1];
		}
	}
	object->IsInLogic = false;
}

// gamemd 0x55BAA0 LogicClass::AddObject(ObjectClass*, bool)
bool LogicClass::AddObject(ObjectClass * object, bool sorted)
{
	if (object->IsInLogic) { // +0x98
		return true;
	}
	if (LayerClass::AddObject(object, sorted)) {
		object->IsInLogic = true;
		return true;
	}
	return false;
}

// gamemd 0x55B880 LogicClass::PointerGotInvalid(AbstractClass*, bool)
void LogicClass::PointerGotInvalid(AbstractClass * object, bool /*removed*/)
{
	if (object == nullptr || object->WhatAmI() != AbstractType::Tag) {
		return;
	}
	// Every entry is compared (not FindItemIndex): after a removal the same
	// index is looked at again, so a tag listed twice leaves twice.
	for (int index = 0; index < LogicTags.Count; ++index) {
		if (LogicTags.Items[index] == object) {
			if (index < LogicTags.Count) {
				--LogicTags.Count;
				for (int i = index; i < LogicTags.Count; ++i) {
					LogicTags.Items[i] = LogicTags.Items[i + 1];
				}
			}
			--index;
		}
	}
}

// gamemd 0x40CC20 LogicClass::~LogicClass() (deleting)
LogicClass::~LogicClass()
{
	// The executable puts back the vector's vtable (0x7E192C), frees Items
	// when IsAllocated, clears IsAllocated and Capacity, and frees the
	// object for the deleting call: VectorClass's destructor here.
}

namespace {

// The time a timer has left, as the executable computes it in line:
// TimeLeft for a stopped timer, else what the frames since StartTime leave
// of it (0 once used up).
int Time_Left(CDTimerClass const & timer)
{
	int const remain = timer.TimeLeft;
	if (timer.StartTime != -1) {
		int const passed = Unsorted::CurrentFrame - timer.StartTime; // 0xA8ED84
		if (passed < remain) {
			return remain - passed;
		} else {
			return 0;
		}
	}
	return remain;
}

// A rate the executable tests with fcomp against 0.0 and C3 (equal or
// unordered): it counts only when it compares less or greater.
bool Is_Nonzero(double rate)
{
	return rate < 0.0 || rate > 0.0;
}

// A timer started anew `duration` frames from now; the clock word (+0x04)
// is left as it is (the executable stores an uninitialized stack word).
void Restart(CDTimerClass & timer, int duration)
{
	timer.StartTime = Unsorted::CurrentFrame; // 0xA8ED84
	timer.TimeLeft = duration;
}

} // namespace

// gamemd 0x55AFB0 LogicClass::Update()
void LogicClass::Update()
{
	++Game::FramesThisSecond; // 0xABCD40

	// The zero cell at 0xABCCD8 (static initializer 0x55AEF0).
	CellStruct const noCell{InitialValues::g_abccd8, InitialValues::g_abccda};
	for (LogicTagIndex = 0; LogicTagIndex < LogicTags.Count; ++LogicTagIndex) { // 0xA83CDC, 0x8B40D8
		TagClass * const tag = LogicTags.Items[LogicTagIndex];
		if (ScenarioClass::Instance->PickedUpAnyCrate // +0x34BE
			&& tag->RaiseEvent(0x32, nullptr, noCell, false, nullptr)) {
			continue;
		}
		if (ScenarioClass::Instance->VariablesChanged // +0x34AA
			&& (tag->RaiseEvent(0x1B, nullptr, noCell, false, nullptr)
				|| tag->RaiseEvent(0x1C, nullptr, noCell, false, nullptr)
				|| tag->RaiseEvent(0x24, nullptr, noCell, false, nullptr)
				|| tag->RaiseEvent(0x25, nullptr, noCell, false, nullptr))) {
			continue;
		}
		if (ScenarioClass::Instance->AmbientChanged // +0x34AB
			&& (tag->RaiseEvent(0x2D, nullptr, noCell, false, nullptr)
				|| tag->RaiseEvent(0x2E, nullptr, noCell, false, nullptr))) {
			continue;
		}
		if (tag->RaiseEvent(0xD, nullptr, noCell, false, nullptr)
			|| tag->RaiseEvent(0x33, nullptr, noCell, false, nullptr)) {
			continue;
		}
		CDTimerClass const & missionTimer = ScenarioClass::Instance->MissionTimer; // +0x11E8
		if (missionTimer.StartTime != -1 && Time_Left(missionTimer) == 0) {
			tag->RaiseEvent(0xE, nullptr, noCell, false, nullptr);
		}
	}

	ScenarioClass * scenario = ScenarioClass::Instance;
	CDTimerClass & missionTimer = scenario->MissionTimer;
	if (missionTimer.StartTime != -1 && Time_Left(missionTimer) == 0) {
		// The timer stopped (in line): the time left kept, StartTime -1.
		if (missionTimer.StartTime != -1) {
			missionTimer.TimeLeft = Time_Left(missionTimer);
			missionTimer.StartTime = -1;
		}
		MapClass::Instance.RedrawSidebar(2); // 0x4F42F0
		scenario = ScenarioClass::Instance;
	}
	scenario->VariablesChanged = false; // +0x34AA
	ScenarioClass::Instance->BridgeDestroyed = false;  // +0x34A9
	ScenarioClass::Instance->AmbientChanged = false;   // +0x34AB
	ScenarioClass::Instance->PickedUpAnyCrate = false; // +0x34BE

	RulesClass const * rules = RulesClass::Instance; // 0x8871E0
	if (rules->ShroudGrow && Is_Nonzero(rules->ShroudRate)) { // +0x17F0, +0x1640
		CDTimerClass & timer = ScenarioClass::Instance->ShroudRegrowTimer; // +0x1218
		if (Time_Left(timer) == 0) {
			// fld, fmul QWORD 900.0 (0x7E27F8), _ftol (0x7C5F00).
			Restart(timer, FPU::Ftol(FPU::Chop_Multiply(rules->ShroudRate, 900.0)));
			DisplayClass::Instance.GrowShroud(); // 0x4ACAC0
		}
	}
	if (Unsorted::CurrentFrame % 120 == 0) {
		MapClass::Instance.ApplyReshroud(); // 0x578100
	}
	rules = RulesClass::Instance;
	if ((ScenarioClass::Instance->SpecialFlags & 0x1000) != 0 && Is_Nonzero(rules->FogRate)) { // FogOfWar; +0x1648
		CDTimerClass & timer = ScenarioClass::Instance->FogTimer; // +0x1224
		if (Time_Left(timer) == 0) {
			Restart(timer, FPU::Ftol(FPU::Chop_Multiply(rules->FogRate, 900.0)));
			DisplayClass::Instance.GrowFog(); // 0x4ACBC0
		}
	}

	scenario = ScenarioClass::Instance;
	if (scenario->AmbientTarget != scenario->AmbientCurrent // +0x3530, +0x352C
		&& Is_Nonzero(RulesClass::Instance->AmbientChangeRate) // +0x1668
		&& Time_Left(scenario->AmbientTimer) == 0) { // +0x1248
		if (NukeFlash::IsFadingIn() || NukeFlash::IsFadingOut() || ChronoScreenEffect::Active()) { // 0x53A110, 0x53A120, 0x53BAD0
			Restart(scenario->AmbientTimer, scenario->NukeAmbientChangeRate); // +0x3578
		} else if (PsyDom::Active()) { // 0x53B400
			Restart(scenario->AmbientTimer, scenario->DominatorAmbientChangeRate); // +0x3594
			if constexpr (Library::Points) {
				// LIBRARY Alpha2 NewDominator (1.05): a clone's own rate.
				Restart(scenario->AmbientTimer,
					Library::Alpha2::Dominator_Change_Rate(scenario->DominatorAmbientChangeRate));
			}
		} else {
			Restart(scenario->AmbientTimer,
				FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->AmbientChangeRate, 900.0)));
		}
		// The target is kept at 0 or above (setle / dec / and).
		if (scenario->AmbientTarget <= 0) {
			scenario->AmbientTarget = 0;
		}
		// fld AmbientChangeStep (+0x1670), fmul QWORD 100.0 (0x7E2AC0), _ftol.
		int const step = FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->AmbientChangeStep, 100.0));
		int current = scenario->AmbientCurrent;
		int const target = scenario->AmbientTarget;
		if (target < current) {
			current -= step;
			scenario->AmbientCurrent = current;
			if (current <= target) {
				current = target;
			}
		} else {
			current += step;
			scenario->AmbientCurrent = current;
			if (current >= target) {
				current = target;
			}
		}
		scenario->AmbientCurrent = current;
		scenario->AmbientChanged = true; // +0x34AB
		ScenarioClass::UpdateCellLighting(); // 0x4AE4C0
		MapClass::Instance.RedrawSidebar(1);
	}

	TiberiumClass::Growth_All(); // 0x722C40
	TiberiumClass::Spread_All(); // 0x7221B0
	BombListClass::Instance.Update(); // 0x438BF0 on 0x87F5D8
	Kamikaze::Instance.Update();      // 0x54E4D0 on 0xABC5F8

	// The teams run from a copy of the list (the stack vector built by
	// 0x55BB40 with no storage, then given DynamicVectorClass<TeamClass*>'s
	// vtable 0x7E9F64, no items and an increment of 10; AddItem in line,
	// growing through slot 2), so a team that goes away meanwhile does not
	// upset the walk. The copy's storage is freed at the end (0x7C8B3D).
	DynamicVectorClass<TeamClass *> teams;
	for (int index = 0; index < TeamClass::Array.Count; ++index) { // 0x8B40F8
		teams.AddItem(TeamClass::Array.Items[index]);
	}
	for (int index = 0; index < teams.Count; ++index) {
		teams.Items[index]->Update(); // slot 23 (+0x5C)
	}
	for (int index = DiskLaserClass::Array.Count - 1; index >= 0; --index) { // 0x8A0218
		DiskLaserClass::Array.Items[index]->Update();
	}
	SpotlightClass::UpdateAll();  // 0x5FF390
	LaserDrawClass::UpdateAll();  // 0x550150
	if constexpr (Library::Points) {
		// LIBRARY Alpha5 NewLightningStorm (1.08): a clone's values in the
		// rules' place while its storm steps.
		Library::Alpha5::Swap_Storm_Rules(true);
	}
	LightningStorm::Update();     // 0x53A6C0
	if constexpr (Library::Points) {
		Library::Alpha5::Swap_Storm_Rules(false);
	}
	for (int index = RadSiteClass::Array.Count - 1; index >= 0; --index) { // 0xB04BE0
		RadSiteClass::Array.Items[index]->Update();
	}
	LightSourceClass::UpdateLightConverts(6, false); // 0x554D50 (ECX 6, DL 0)
	EMPulseClass::UpdateAll(); // 0x4C54A0
	if constexpr (Library::Points) {
		// LIBRARY Delta4 (Phobos 0.4): the veinhole monsters step.
		Library::Delta4::Update_Veinholes();
	}
	for (int index = 0; index < Count; ++index) { // +0x10
		ObjectClass * const object = Items[index]; // +0x04
		object->Update();
		if constexpr (Library::Points) {
			// LIBRARY Delta6 (Phobos 0.5's fix): an object Update took out
			// of the logic (itself or one before it) leaves the next one at
			// this index or under; it is updated, not skipped.
			if (Library::Delta6::In_Series() && (index >= Count || Items[index] != object)) {
				--index;
			}
		}
	}
	int const mode = SessionClass::Instance.GameMode; // 0xA8B238
	if (mode != 0 && mode != 5) {
		DynamicVectorClass<AnimClass *> & anims = InitialValues::g_a83e00; // 0xA83E00
		for (int index = 0; index < anims.Count; ++index) {
			anims.Items[index]->Update();
		}
	}
	IonBlastClass::UpdateAll();        // 0x53D310
	AlphaShapeClass::DeleteOrphans();  // 0x420E90
	MapClass::Instance.UpdateCrates(); // 0x56BBE0
	TacticalClass::Instance->Update(); // 0x887324, slot 23
	for (int index = 0; index < FactoryClass::Array.Count; ++index) { // 0xA83E40
		FactoryClass::Array.Items[index]->Update();
	}
	for (int index = 0; index < HouseClass::ArrayCount; ++index) { // 0xA80238
		HouseClass * const house = HouseClass::ArrayItems[index];
		if (house != nullptr) {
			house->Update();
		}
	}

	if (DisplayClass::Instance.GetObjectToFollow() != nullptr) { // 0x4AEB10
		CoordStruct where = DisplayClass::Instance.GetObjectToFollow()->Location; // +0x9C
		TacticalClass::Instance->SetTacticalPosition(&where); // 0x6D6070
	}
}

// The (capacity, items) constructor of the team list LogicClass::Update
// makes on its stack (vtable 0x7E9F84): the template's body of
// runtime/vectorclass.h again.
// gamemd 0x55BB40 VectorClass<TeamClass *>::VectorClass(int, TeamClass * *)
template VectorClass<TeamClass *>::VectorClass(int, TeamClass * *);

#include "aircraft/aircraftclass.h"
#include "building/buildingclass.h"
#include "buildinglight/buildinglightclass.h"
#include "bullet/bulletclass.h"
#include "foot/footclass.h"
#include "infantry/infantryclass.h"
#include "locomotion/locomotionclass.h"
#include "particle/particlesystemclass.h"
#include "terrain/terrainclass.h"
#include "unit/unitclass.h"
#include "voxelanim/voxelanimclass.h"
#include "wave/waveclass.h"

// gamemd 0x55B720 LogicClass::UpdateRegrowthAndLocomotors() (?)
void LogicClass::UpdateRegrowthAndLocomotors()
{
	RulesClass const * rules = RulesClass::Instance; // 0x8871E0
	if (rules->ShroudGrow && Is_Nonzero(rules->ShroudRate)) { // +0x17F0, +0x1640
		CDTimerClass & timer = ScenarioClass::Instance->ShroudRegrowTimer; // +0x1218
		if (Time_Left(timer) == 0) {
			// fld, fmul QWORD 900.0 (0x7E27F8), _ftol (0x7C5F00).
			Restart(timer, FPU::Ftol(FPU::Chop_Multiply(rules->ShroudRate, 900.0)));
			DisplayClass::Instance.GrowShroud(); // 0x4ACAC0
		}
	}
	rules = RulesClass::Instance;
	if ((ScenarioClass::Instance->SpecialFlags & 0x1000) != 0 && Is_Nonzero(rules->FogRate)) { // FogOfWar; +0x1648
		CDTimerClass & timer = ScenarioClass::Instance->FogTimer; // +0x1224
		if (Time_Left(timer) == 0) {
			Restart(timer, FPU::Ftol(FPU::Chop_Multiply(rules->FogRate, 900.0)));
			DisplayClass::Instance.GrowFog(); // 0x4ACBC0
		}
	}
	for (int index = 0; index < Count; ++index) { // +0x10, read each time round
		ObjectClass * const object = Items[index]; // +0x04
		if (object == nullptr || (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) == 0) { // +0x14
			continue;
		}
		FootClass * const foot = static_cast<FootClass *>(object);
		if (foot->Locomotor != nullptr && !foot->IsSinking) { // +0x674, +0x3CD
			// The _com_ptr_t's own null test (E_POINTER, 0x7DC720) cannot
			// fire after the test above.
			foot->Locomotor->Process(); // ILocomotion slot 16
		}
	}
}

namespace {

// One list of UpdateTypeLists: from the last item, Update (slot 23) for
// each one in the logic (+0x98). The count is read once.
template <typename T>
void UpdateInLogic(DynamicVectorClass<T *> & list)
{
	for (int index = list.Count - 1; index >= 0; --index) {
		T * const object = list.Items[index];
		if (object->IsInLogic) {
			object->Update();
		}
	}
}

} // namespace

// gamemd 0x55B8F0 LogicClass::UpdateTypeLists() (?)
void LogicClass::UpdateTypeLists()
{
	UpdateInLogic(AnimClass::Array);           // 0xA8E9A8
	UpdateInLogic(BuildingLightClass::Array);  // 0x8B4190
	UpdateInLogic(BulletClass::Array);         // 0xA8ED40
	UpdateInLogic(BuildingClass::Array);       // 0xA8EB40
	UpdateInLogic(AircraftClass::Array);       // 0xA8E390
	UpdateInLogic(InfantryClass::Array);       // 0xA83DE8
	UpdateInLogic(UnitClass::Array);           // 0x8B4108
	UpdateInLogic(ParticleSystemClass::Array); // 0xA80208
	UpdateInLogic(TerrainClass::Array);        // 0xA8E988
	UpdateInLogic(VoxelAnimClass::Array);      // 0x887388
	UpdateInLogic(WaveClass::Array);           // 0xA8EC38
}
