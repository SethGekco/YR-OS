// VERIFIES 0x6F3AD0
// VERIFIES 0x6F9DB0
// VERIFIES 0x710410
// VERIFIES 0x6F32D0
// VERIFIES 0x708B30
// VERIFIES 0x7010D0
// VERIFIES 0x700C40
// VERIFIES 0x6F4A40
// VERIFIES 0x6FC030
// VERIFIES 0x6F9DD0
// VERIFIES 0x70E340
// VERIFIES 0x70E300
// VERIFIES 0x70C5F0
// VERIFIES 0x70BE80
// VERIFIES 0x70ADA0
// VERIFIES 0x41BF00
// VERIFIES 0x41BF10
// VERIFIES 0x41BF20
// VERIFIES 0x70AD50
// VERIFIES 0x708C10
// VERIFIES 0x70D420
// VERIFIES 0x70D460
// VERIFIES 0x709020
// VERIFIES 0x709060
// VERIFIES 0x708EB0
// VERIFIES 0x708DC0
// VERIFIES 0x708FC0
// VERIFIES 0x459E40
// VERIFIES 0x41BF80
// VERIFIES 0x41BFA0
// VERIFIES 0x6FB010
// VERIFIES 0x705CA0
// VERIFIES 0x70ED80
// The TechnoClass slots of wave 6b: GetFLH (0x6F3AD0), the ObjectClass
// slots TechnoClass overrides and its own small slots. Expected values by
// hand from the pseudocode and the disassembly. The muzzle positions use
// turns of 0 and of an eighth of a circle, whose products (1000 * 0.7071 =
// 707.1) are far from an integer boundary, so the truncation is certain
// whatever the last bit of the sine.
#include "fakes.h"
#include "w13a_lastingrules.h"
#include "anim/animclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "graphics/matrix3dmath.h"
#include "house/houseclass.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "session/sessionclass.h"
#include "spawn/spawnmanagerclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <memory>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

class PlainTechnoType : public TechnoTypeClass
{
public:
	PlainTechnoType() = default;
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
	unsigned GetOwners() const override { return OwnersAnswer; }
	int GetRefund(HouseClass * house, bool fullPrice) const override
	{
		LastRefundHouse = house;
		LastRefundFull = fullPrice;
		return 4321;
	}
	unsigned OwnersAnswer = 0;
	mutable HouseClass * LastRefundHouse = nullptr;
	mutable bool LastRefundFull = true;
};

// A techno whose disguise, dock and paralysis answers the test sets.
class Probe : public FakeTechno
{
public:
	bool IsDisguisedAs(HouseClass *) const override { return Disguised; }
	HouseClass * GetDisguiseHouse(bool) const override { return DisguiseHouse; }
	CoordStruct * GetDockCoords(CoordStruct * result, TechnoClass * docker) const override
	{
		LastDocker = docker;
		*result = Dock;
		return result;
	}
	bool IsParalyzed() const override { return Paralyzed; }
	bool Disguised = false;
	HouseClass * DisguiseHouse = nullptr;
	CoordStruct Dock{};
	mutable TechnoClass * LastDocker = nullptr;
	bool Paralyzed = false;
};

// A locomotor whose draw matrix is a plain shift.
class ShiftLocomotor : public FakeLocomotion
{
public:
	Matrix3D OPENYR_SYSTEM_CALL Draw_Matrix(VoxelIndexKey * key) override
	{
		LastKey = key;
		++Asked;
		Matrix3D matrix;
		Matrix3D_MakeIdentity(&matrix);
		Matrix3D_Translate(&matrix, 10.0f, 20.0f, 30.0f);
		return matrix;
	}
	VoxelIndexKey * LastKey = reinterpret_cast<VoxelIndexKey *>(this);
	int Asked = 0;
};

bool Same(CoordStruct const & a, int x, int y, int z)
{
	return a.X == x && a.Y == y && a.Z == z;
}

} // namespace

int main()
{
	// Type destructors tell the rules (w13a_lastingrules.h).
	W13a::UseLastingRules();
	int const savedMode = SessionClass::Instance.GameMode;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	int const savedFrame = Unsorted::CurrentFrame;
	RulesClass * const savedRules = RulesClass::Instance;
	bool const savedFeedback = TechnoClass::MoveFeedback;

	auto rules = std::make_unique<RulesClass>();
	RulesClass::Instance = rules.get();

	static PlainTechnoType type;
	static HouseClass house, enemy;
	house.ArrayIndex = 3;
	enemy.ArrayIndex = 5;
	// Not a campaign game: a house is the player's when it is CurrentPlayer.
	SessionClass::Instance.GameMode = 1;
	HouseClass::CurrentPlayer = &house;
	Unsorted::CurrentFrame = 1000;

	auto probePtr = std::make_unique<Probe>();
	Probe & techno = *probePtr;
	techno.TypePtr = &type;
	techno.Owner = &house;

	// ---- GetFLH (slot 44). The fake hides the body: called by name.
	{
		static WeaponTypeClass weapon;
		type.Weapon[0].WeaponType = &weapon;
		type.Weapon[0].FLH = CoordStruct{100, 20, 50};
		type.Weapon[1].FLH = CoordStruct{1000, 0, 0};
		type.AlternativeFLH[1] = CoordStruct{7, 0, 9};
		type.TurretOffset = 0;
		techno.Location = CoordStruct{1000, 2000, 300};
		// Facing east: direction 8 of 32, no turn.
		techno.PrimaryFacing.DesiredFacing.Raw = 0x4000;
		CoordStruct out{};
		CoordStruct * const returned = techno.TechnoClass::GetFLH(&out, 0, CoordStruct{0, 0, 0});
		Check("GetFLH returns its buffer", returned == &out);
		// Forward is +X, the lateral offset goes against the map's Y.
		Check("GetFLH east", Same(out, 1100, 1980, 350));
		techno.CurrentBurstIndex = 1;
		techno.TechnoClass::GetFLH(&out, 0, CoordStruct{0, 0, 0});
		Check("GetFLH odd burst flips the side", Same(out, 1100, 2020, 350));
		techno.CurrentBurstIndex = 2;
		techno.TechnoClass::GetFLH(&out, 0, CoordStruct{1, 2, 3});
		Check("GetFLH adds the base offset", Same(out, 1101, 1978, 353));
		type.TurretOffset = 30;
		techno.TechnoClass::GetFLH(&out, 0, CoordStruct{0, 0, 0});
		Check("GetFLH adds TurretOffset forward", Same(out, 1130, 1980, 350));
		// A negative index reads AlternativeFLH[-index - 1].
		techno.TechnoClass::GetFLH(&out, -2, CoordStruct{0, 0, 0});
		Check("GetFLH alternative FLH", Same(out, 1037, 2000, 309));
		techno.TechnoClass::GetFLH(&out, -6, CoordStruct{0, 0, 0});
		Check("GetFLH below -5 adds nothing", Same(out, 1030, 2000, 300));
		// South-east (direction 12): an eighth of a turn. The game's table
		// trigonometry (Math::sin/cos, 8192 entries a turn) is asked for
		// the float -0.78539813, which scales to -2047.99996 sixteen-
		// thousandths of a turn and truncates to -2047: halved toward zero
		// and stepped up for the odd value, sine reads entry -1022 and
		// cosine entry 1026 instead of 1024. 1000 forward is so 708.19
		// east and 706.02 south (north-east below scales to +2047 and
		// reads entry 1024 both times: 707.1 each way).
		type.TurretOffset = 0;
		techno.PrimaryFacing.DesiredFacing.Raw = 0x6000;
		techno.TechnoClass::GetFLH(&out, 1, CoordStruct{0, 0, 0});
		Check("GetFLH south-east", Same(out, 1708, 2706, 300));
		// North-east (direction 4).
		techno.PrimaryFacing.DesiredFacing.Raw = 0x2000;
		techno.TechnoClass::GetFLH(&out, 1, CoordStruct{0, 0, 0});
		Check("GetFLH north-east", Same(out, 1707, 1293, 300));

		// A foot with a locomotor starts from the locomotor's draw matrix
		// (asked without a key) and turns only by the turret's lead over
		// the body: none here, whatever the body faces.
		auto footPtr = std::make_unique<FakeFoot>();
		FakeFoot & foot = *footPtr;
		ShiftLocomotor locomotor;
		foot.TypePtr = &type;
		foot.Owner = &house;
		foot.AbstractFlags |= static_cast<unsigned char>(AbstractFlag::Foot);
		foot.Locomotor = &locomotor;
		foot.Location = CoordStruct{1000, 2000, 300};
		foot.PrimaryFacing.DesiredFacing.Raw = 0x6000;
		foot.TechnoClass::GetFLH(&out, 0, CoordStruct{0, 0, 0});
		Check("GetFLH asks the locomotor once, without a key", locomotor.Asked == 1 && locomotor.LastKey == nullptr);
		Check("GetFLH on the locomotor's matrix", Same(out, 1110, 1960, 380));
		foot.Locomotor = nullptr;
		foot.TechnoClass::GetFLH(&out, 1, CoordStruct{0, 0, 0});
		Check("GetFLH foot without a locomotor turns by the facing", Same(out, 1708, 2706, 300));
		Check("GetFLH did not ask the locomotor again", locomotor.Asked == 1);
		type.Weapon[0].WeaponType = nullptr;
		techno.CurrentBurstIndex = 0;
	}

	// ---- slot 14.
	Check("GetOwningHouseIndex", techno.GetOwningHouseIndex() == 3);
	{
		HouseClass * const owner = techno.Owner;
		techno.Owner = nullptr;
		Check("GetOwningHouseIndex without an owner", techno.GetOwningHouseIndex() == -1);
		techno.Owner = owner;
	}

	// ---- slot 24.
	{
		AnimClass * const a = reinterpret_cast<AnimClass *>(&house);
		AnimClass * const b = reinterpret_cast<AnimClass *>(&enemy);
		techno.BehindAnim = a;
		techno.DrainAnim = b;
		techno.MindControlRingAnim = a;
		techno.DeployAnim = b;
		techno.AnimPointerExpired(a);
		Check("AnimPointerExpired clears the matching two",
			techno.BehindAnim == nullptr && techno.MindControlRingAnim == nullptr
			&& techno.DrainAnim == b && techno.DeployAnim == b);
		techno.AnimPointerExpired(b);
		Check("AnimPointerExpired clears the other two", techno.DrainAnim == nullptr && techno.DeployAnim == nullptr);
	}

	// ---- slot 25.
	{
		type.Selectable = true;
		techno.Health = 10;
		techno.InLimbo = false;
		techno.IsInPlayfield = true;
		techno.DiscoveredByCurrentPlayer = true;
		Check("IsSelectable", techno.IsSelectable());
		techno.Health = 0;
		Check("IsSelectable dead", !techno.IsSelectable());
		techno.Health = 10;
		techno.InLimbo = true;
		Check("IsSelectable in limbo", !techno.IsSelectable());
		techno.InLimbo = false;
		techno.IsInPlayfield = false;
		Check("IsSelectable off the playfield", !techno.IsSelectable());
		techno.IsInPlayfield = true;
		techno.Kind = AbstractType::Building;
		Check("IsSelectable building", !techno.IsSelectable());
		techno.Kind = AbstractType::Unit;
		techno.DiscoveredByCurrentPlayer = false;
		Check("IsSelectable undiscovered", !techno.IsSelectable());
		techno.DiscoveredByCurrentPlayer = true;
		type.Selectable = false;
		Check("IsSelectable type not selectable", !techno.IsSelectable());
		type.Selectable = true;
		techno.Owner = &enemy;
		Check("IsSelectable another house's", !techno.IsSelectable());
		techno.Owner = &house;
	}

	// ---- slot 35.
	type.OwnersAnswer = 0x1234;
	Check("GetTypeOwners", techno.GetTypeOwners() == 0x1234);

	// ---- slot 39.
	{
		static WeaponTypeClass weapon;
		type.Weapon[0].WeaponType = &weapon;
		Check("IsActive", techno.IsActive());
		techno.Deactivated = true;
		Check("IsActive deactivated", !techno.IsActive());
		techno.Deactivated = false;
		techno.Owner = &enemy;
		Check("IsActive not the player's", !techno.IsActive());
		techno.Owner = &house;
		techno.EMPLockRemaining = 5;
		Check("IsActive under EMP", !techno.IsActive());
		techno.EMPLockRemaining = 0;
		type.Weapon[0].WeaponType = nullptr;
		Check("IsActive unarmed", !techno.IsActive());
	}

	// ---- slot 40.
	{
		Check("IsControllable", techno.IsControllable());
		techno.Owner = &enemy;
		Check("IsControllable not the player's", !techno.IsControllable());
		techno.Owner = &house;
		techno.EMPLockRemaining = 1;
		Check("IsControllable under EMP", !techno.IsControllable());
		techno.EMPLockRemaining = 0;
		techno.BunkerLinkedItem = &techno;
		Check("IsControllable bunkered", !techno.IsControllable());
		techno.BunkerLinkedItem = nullptr;
		type.Spawned = true;
		Check("IsControllable a spawn", !techno.IsControllable());
		type.Spawned = false;
		techno.Paralyzed = true;
		Check("IsControllable paralyzed", !techno.IsControllable());
		techno.Paralyzed = false;
		techno.BeingWarpedOut = true;
		Check("IsControllable being warped", !techno.IsControllable());
		techno.BeingWarpedOut = false;
		techno.SlaveOwner = &techno;
		Check("IsControllable a slave", !techno.IsControllable());
		techno.SlaveOwner = nullptr;
		techno.Deactivated = true;
		Check("IsControllable deactivated", !techno.IsControllable());
		techno.Deactivated = false;

		// A carrier: no orders while some, but not all, spawns take off.
		SpawnManagerClass manager{};
		LentNodes lentManager(manager.SpawnedNodes);
		SpawnControl nodes[3] = {};
		SpawnControl * items[3] = {&nodes[0], &nodes[1], &nodes[2]};
		manager.SpawnedNodes.Items = items;
		manager.SpawnedNodes.Count = 3;
		techno.SpawnManager = &manager;
		type.SpawnsNumber = 3;
		Check("IsControllable carrier, all docked", techno.IsControllable());
		nodes[0].Status = SpawnControl::TakeOff;
		Check("IsControllable carrier, one of three taking off", !techno.IsControllable());
		nodes[1].Status = SpawnControl::TakeOff;
		nodes[2].Status = SpawnControl::TakeOff;
		Check("IsControllable carrier, all taking off", techno.IsControllable());
		type.SpawnsNumber = 4;
		Check("IsControllable carrier, three of four", !techno.IsControllable());
		techno.SpawnManager = nullptr;
		type.SpawnsNumber = 0;
	}

	// ---- slot 71.
	{
		techno.DiscoveredByCurrentPlayer = true;
		house.IsHumanPlayer = true;
		techno.Undiscover();
		Check("Undiscover keeps a human's object discovered", techno.DiscoveredByCurrentPlayer);
		house.IsHumanPlayer = false;
		techno.Undiscover();
		Check("Undiscover hides a computer's object", !techno.DiscoveredByCurrentPlayer);
		techno.DiscoveredByCurrentPlayer = true;
	}

	// ---- slot 79. With no map every position is MapClass::InvalidCell,
	// which holds no building.
	{
		type.Selectable = true;
		Check("CanBeSelectedNow", techno.CanBeSelectedNow());
		techno.SlaveOwner = &techno;
		Check("CanBeSelectedNow a slave", !techno.CanBeSelectedNow());
		techno.SlaveOwner = nullptr;
		techno.Deactivated = true;
		Check("CanBeSelectedNow deactivated", !techno.CanBeSelectedNow());
		techno.Deactivated = false;
		techno.BunkerLinkedItem = &techno;
		Check("CanBeSelectedNow bunkered", !techno.CanBeSelectedNow());
		techno.BunkerLinkedItem = nullptr;
		techno.IsTether = true;
		Check("CanBeSelectedNow tethered outside a building", techno.CanBeSelectedNow());
		techno.IsTether = false;
		type.Selectable = false;
		Check("CanBeSelectedNow type not selectable", !techno.CanBeSelectedNow());
		type.Selectable = true;
	}

	// ---- slot 82.
	{
		techno.Flashing.DurationRemaining = 0;
		techno.Flash(7);
		Check("Flash", techno.Flashing.DurationRemaining == 7);
		techno.Disguised = true;
		techno.Flash(9);
		Check("Flash disguised with no house to show", techno.Flashing.DurationRemaining == 7);
		techno.DisguiseHouse = &enemy;
		techno.Flash(11);
		Check("Flash disguised as a house", techno.Flashing.DurationRemaining == 11);
		techno.Disguised = false;
		techno.DisguiseHouse = nullptr;
	}

	// ---- slots 86 and 87.
	{
		techno.AirstrikeTintStage = 5;
		techno.StartAirstrikeTimer(40);
		Check("StartAirstrikeTimer",
			techno.AirstrikeTintStage == 0 && techno.AirstrikeTimer.StartTime == 1000
			&& techno.AirstrikeTimer.TimeLeft == 40);
		Unsorted::CurrentFrame = 1010;
		techno.AirstrikeTintStage = 5;
		techno.StopAirstrikeTimer();
		Check("StopAirstrikeTimer",
			techno.AirstrikeTintStage == 5 && techno.AirstrikeTimer.StartTime == 1010
			&& techno.AirstrikeTimer.TimeLeft == 0);
		techno.AirstrikeTintStage = 0;
		Unsorted::CurrentFrame = 1000;
	}

	// ---- slot 120.
	{
		Check("IsNotWarping", techno.IsNotWarping());
		techno.BeingWarpedOut = true;
		Check("IsNotWarping being warped out", !techno.IsNotWarping());
		techno.BeingWarpedOut = false;
		techno.WarpingOut = true;
		Check("IsNotWarping warping", !techno.IsNotWarping());
		techno.WarpingOut = false;
	}

	// ---- slot 165. RepairRate 0.1 minutes is 90 frames (0.1 * 900 chops
	// to 90: the double nearest 0.1 is just above it).
	{
		rules->RepairRate = 0.1;
		type.Strength = 100;
		type.SelfHealing = true;
		techno.Health = 50;
		Unsorted::CurrentFrame = 900;
		Check("ShouldSelfHealOneStep on the frame", techno.ShouldSelfHealOneStep());
		Unsorted::CurrentFrame = 901;
		Check("ShouldSelfHealOneStep off the frame", !techno.ShouldSelfHealOneStep());
		Unsorted::CurrentFrame = 900;
		techno.Health = 100;
		Check("ShouldSelfHealOneStep at full health", !techno.ShouldSelfHealOneStep());
		techno.Health = 0;
		Check("ShouldSelfHealOneStep dead", !techno.ShouldSelfHealOneStep());
		techno.Health = 50;
		type.SelfHealing = false;
		Check("ShouldSelfHealOneStep rookie without SelfHealing", !techno.ShouldSelfHealOneStep());
		techno.Veterancy.SetVeteran(true);
		Check("ShouldSelfHealOneStep veteran without the ability", !techno.ShouldSelfHealOneStep());
		type.VeteranAbilities.Flags[9] = true;
		Check("ShouldSelfHealOneStep veteran with SELF_HEAL", techno.ShouldSelfHealOneStep());
		techno.Veterancy.SetElite(true);
		Check("ShouldSelfHealOneStep elite inherits the veteran ability", techno.ShouldSelfHealOneStep());
		type.VeteranAbilities.Flags[9] = false;
		Check("ShouldSelfHealOneStep elite without the ability", !techno.ShouldSelfHealOneStep());
		type.EliteAbilities.Flags[9] = true;
		Check("ShouldSelfHealOneStep elite with SELF_HEAL", techno.ShouldSelfHealOneStep());
		techno.Veterancy.SetVeteran(true);
		Check("ShouldSelfHealOneStep veteran does not get the elite ability", !techno.ShouldSelfHealOneStep());
		type.EliteAbilities.Flags[9] = false;
		techno.Veterancy.SetVeteran(false);
		type.SelfHealing = true;
		// A rate under one frame: the executable divides by zero; no step.
		rules->RepairRate = 0.001;
		Check("ShouldSelfHealOneStep zero interval", !techno.ShouldSelfHealOneStep());
		type.SelfHealing = false;
		Unsorted::CurrentFrame = 1000;
	}

	// ---- slot 175: the type's slot 46 with the owner, not at full price.
	{
		type.LastRefundHouse = nullptr;
		type.LastRefundFull = true;
		Check("GetRefund", techno.GetRefund() == 4321);
		Check("GetRefund asks for the owner at the refund rate",
			type.LastRefundHouse == &house && !type.LastRefundFull);
	}

	// ---- slots 181 to 183, 224, 225.
	Check("GetAntiAirValue", techno.GetAntiAirValue() == 0);
	Check("GetAntiArmorValue", techno.GetAntiArmorValue() == 0);
	Check("GetAntiInfantryValue", techno.GetAntiInfantryValue() == 0);
	Check("IsParalyzed", !techno.TechnoClass::IsParalyzed());
	Check("CanCheer", !techno.CanCheer());

	// ---- slot 191: the dock position in cells, toward zero.
	{
		techno.Dock = CoordStruct{0x1234, -0x1FF, 77};
		CellStruct cell{9, 9};
		CellStruct * const returned = techno.vt_entry_2FC(&cell, &techno, 0);
		Check("vt_entry_2FC", returned == &cell && cell.X == 0x12 && cell.Y == -1);
		Check("vt_entry_2FC passes the docker", techno.LastDocker == &techno);
		techno.Dock = CoordStruct{-0xFF, 0x100, 0};
		techno.vt_entry_2FC(&cell, nullptr, 0);
		Check("vt_entry_2FC rounds toward zero", cell.X == 0 && cell.Y == 1);
	}

	// ---- slot 193.
	{
		CellStruct cell{9, 9};
		Check("vt_entry_304", techno.vt_entry_304(0, &cell) == 0 && cell.X == 0 && cell.Y == 0);
	}

	// ---- slots 202 and 203. With no map the cell is InvalidCell.
	{
		for (unsigned short & count : MapClass::InvalidCell.SensorsOfHouses) {
			count = 0;
		}
		Check("IsSensorVisibleToPlayer unsensed", !techno.IsSensorVisibleToPlayer());
		Check("IsSensorVisibleToHouse unsensed", !techno.IsSensorVisibleToHouse(&enemy));
		MapClass::InvalidCell.SensorsOfHouses[3] = 1;
		Check("IsSensorVisibleToPlayer sensed", techno.IsSensorVisibleToPlayer());
		Check("IsSensorVisibleToHouse another house", !techno.IsSensorVisibleToHouse(&enemy));
		MapClass::InvalidCell.SensorsOfHouses[5] = 2;
		Check("IsSensorVisibleToHouse sensed", techno.IsSensorVisibleToHouse(&enemy));
		Check("IsSensorVisibleToHouse no house", !techno.IsSensorVisibleToHouse(nullptr));
		HouseClass::CurrentPlayer = nullptr;
		Check("IsSensorVisibleToPlayer no player", !techno.IsSensorVisibleToPlayer());
		HouseClass::CurrentPlayer = &house;
		MapClass::InvalidCell.SensorsOfHouses[3] = 0;
		MapClass::InvalidCell.SensorsOfHouses[5] = 0;
	}

	// ---- slots 214 to 218: the voices, through QueueVoice (slot 213).
	{
		TechnoClass::MoveFeedback = true;
		int moveVoices[1] = {31};
		int selectVoices[1] = {41};
		int enslavedVoices[1] = {42};
		int deactivatedVoices[1] = {43};
		type.VoiceMove.Items = moveVoices;
		type.VoiceMove.Count = 1;
		type.VoiceSelect.Items = selectVoices;
		type.VoiceSelect.Count = 1;
		type.VoiceSelectEnslaved.Items = enslavedVoices;
		type.VoiceSelectEnslaved.Count = 1;
		type.VoiceSelectDeactivated.Items = deactivatedVoices;
		type.VoiceSelectDeactivated.Count = 1;
		type.VoiceEnter = 51;
		type.VoiceHarvest = 52;
		type.VoiceCapture = 53;

		techno.QueuedVoiceIndex = 0;
		techno.VoiceMove();
		Check("VoiceMove", techno.QueuedVoiceIndex == 31);
		techno.VoiceEnter();
		Check("VoiceEnter", techno.QueuedVoiceIndex == 51);
		techno.VoiceHarvest();
		Check("VoiceHarvest", techno.QueuedVoiceIndex == 52);
		techno.VoiceCapture();
		Check("VoiceCapture", techno.QueuedVoiceIndex == 53);
		// Each falls back when the type has no voice of its own.
		type.VoiceHarvest = -1;
		techno.VoiceHarvest();
		Check("VoiceHarvest falls back to VoiceMove", techno.QueuedVoiceIndex == 31);
		type.VoiceCapture = -1;
		techno.VoiceCapture();
		Check("VoiceCapture falls back to VoiceEnter", techno.QueuedVoiceIndex == 51);
		type.VoiceEnter = -1;
		techno.QueuedVoiceIndex = 0;
		techno.VoiceEnter();
		Check("VoiceEnter falls back to VoiceMove", techno.QueuedVoiceIndex == 31);
		techno.QueuedVoiceIndex = 0;
		techno.VoiceCapture();
		Check("VoiceCapture falls back twice", techno.QueuedVoiceIndex == 31);

		techno.VoiceSelect();
		Check("VoiceSelect", techno.QueuedVoiceIndex == 41);
		techno.Deactivated = true;
		techno.VoiceSelect();
		Check("VoiceSelect deactivated", techno.QueuedVoiceIndex == 43);
		techno.SlaveOwner = &techno;
		techno.VoiceSelect();
		Check("VoiceSelect enslaved comes first", techno.QueuedVoiceIndex == 42);
		techno.SlaveOwner = nullptr;
		techno.Deactivated = false;

		// An empty list queues nothing.
		type.VoiceMove.Count = 0;
		type.VoiceSelect.Count = 0;
		techno.QueuedVoiceIndex = 77;
		techno.VoiceMove();
		techno.VoiceSelect();
		Check("VoiceMove and VoiceSelect with no voices", techno.QueuedVoiceIndex == 77);

		type.VoiceMove.Items = nullptr;
		type.VoiceSelect.Items = nullptr;
		type.VoiceSelect.Count = 0;
		type.VoiceSelectEnslaved.Items = nullptr;
		type.VoiceSelectEnslaved.Count = 0;
		type.VoiceSelectDeactivated.Items = nullptr;
		type.VoiceSelectDeactivated.Count = 0;
	}

	// ---- slot 255.
	type.Turret = true;
	Check("HasTurret", techno.HasTurret());
	type.Turret = false;
	Check("HasTurret none", !techno.HasTurret());

	// ---- slot 265.
	{
		type.Ammo = 3;
		type.Reload = 100;
		type.EmptyReload = -1;
		techno.Ammo = 1;
		techno.ReloadTimer.StartTime = -1;
		techno.ReloadTimer.TimeLeft = 0;
		techno.Marks = 0;
		techno.Reload();
		Check("Reload adds one round and redraws",
			techno.Ammo == 2 && techno.Marks == 1 && techno.LastMark == MarkType::Change);
		Check("Reload starts the next reload",
			techno.ReloadTimer.StartTime == 1000 && techno.ReloadTimer.TimeLeft == 100);
		techno.Reload();
		Check("Reload waits for the timer", techno.Ammo == 2 && techno.Marks == 1);
		Unsorted::CurrentFrame = 1100;
		techno.Reload();
		Check("Reload when the timer is out", techno.Ammo == 3 && techno.Marks == 2);
		// Full: the timer was not restarted (StartReloading does nothing).
		Check("Reload full does not restart the timer", techno.ReloadTimer.StartTime == 1000);
		techno.Reload();
		Check("Reload full", techno.Ammo == 3 && techno.Marks == 2);
		type.Ammo = -1;
		techno.Ammo = -5;
		techno.Reload();
		Check("Reload a type without ammo", techno.Ammo == -5 && techno.Marks == 2);
		type.Ammo = 0;
		techno.Ammo = 0;
		Unsorted::CurrentFrame = 1000;
	}

	// ---- slot 267.
	{
		static HouseClass spot;
		FakeObject target(AbstractType::Unit, &spot);
		target.Location = CoordStruct{11, 22, 33};
		techno.Location = CoordStruct{1, 2, 3};
		CoordStruct out{};
		techno.Target = &target;
		techno.CurrentMission = Mission::Guard;
		CoordStruct * const returned = techno.GetAttackCoordinates(&out);
		Check("GetAttackCoordinates not attacking", returned == &out && Same(out, 1, 2, 3));
		techno.CurrentMission = Mission::Attack;
		techno.GetAttackCoordinates(&out);
		Check("GetAttackCoordinates attacking", Same(out, 11, 22, 33));
		techno.Target = nullptr;
		techno.GetAttackCoordinates(&out);
		Check("GetAttackCoordinates attacking nothing", Same(out, 1, 2, 3));
		techno.CurrentMission = Mission::None;
	}

	// ---- slot 271: the blink of a fresh disguise. Table by hand from the
	// compare chain; the phase is (frame - creation + 64) mod 256.
	{
		Unsorted::CurrentFrame = 5000;
		techno.DisguiseBlinkTimer.StartTime = -1;
		techno.DisguiseBlinkTimer.TimeLeft = 0;
		struct Row { int phase; unsigned bits; };
		Row const rows[] = {
			{0x00, 0}, {0x3F, 0}, {0x40, 2}, {0x43, 2}, {0x44, 4}, {0x4B, 4}, {0x4C, 2}, {0x4F, 2},
			{0x50, 0}, {0x6F, 0}, {0x70, 2}, {0x73, 2}, {0x74, 4}, {0x7B, 4}, {0x7C, 2}, {0x7F, 2},
			{0x80, 0}, {0xFF, 0},
		};
		bool ok = true;
		for (Row const & row : rows) {
			techno.DisguiseCreationFrame = 5000 + 0x40 - row.phase;
			if (techno.GetDisguiseFlags(0x100) != (0x100u | row.bits)) {
				std::printf("  phase 0x%02X gives 0x%X\n", row.phase, techno.GetDisguiseFlags(0x100));
				ok = false;
			}
		}
		Check("GetDisguiseFlags phase table", ok);
		// The cycle repeats every 256 frames.
		techno.DisguiseCreationFrame = 5000 + 0x40 - 0x44 - 256;
		Check("GetDisguiseFlags repeats", techno.GetDisguiseFlags(1) == 5);
		// A disguise made more than 64 frames in the future: the signed
		// remainder is negative, below every band.
		techno.DisguiseCreationFrame = 5000 + 0x40 + 0x90;
		Check("GetDisguiseFlags negative phase", techno.GetDisguiseFlags(1) == 1);
		// While the blink timer runs, another house's object does not blink.
		techno.DisguiseCreationFrame = 5000 + 0x40 - 0x44;
		techno.DisguiseBlinkTimer.StartTime = 5000;
		techno.DisguiseBlinkTimer.TimeLeft = 10;
		Check("GetDisguiseFlags timer running, the player's own", techno.GetDisguiseFlags(1) == 5);
		techno.Owner = &enemy;
		Check("GetDisguiseFlags timer running, another house's", techno.GetDisguiseFlags(1) == 1);
		techno.DisguiseBlinkTimer.TimeLeft = 0;
		Check("GetDisguiseFlags timer out, another house's", techno.GetDisguiseFlags(1) == 5);
		techno.Owner = &house;
	}

	TechnoClass::MoveFeedback = savedFeedback;
	RulesClass::Instance = savedRules;
	Unsorted::CurrentFrame = savedFrame;
	HouseClass::CurrentPlayer = savedPlayer;
	SessionClass::Instance.GameMode = savedMode;

	W13a::UseLastingRules();
	if (failures == 0) {
		std::printf("w6u_technoslots_test: all checks passed\n");
	}
	return failures == 0 ? 0 : 1;
}
