#include "building/buildingclass.h"

#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "library/delta6.h"
#include "library/library.h"
#include "object/pointerexpirednotification.h"
#include "target/targetindex.h"

// gamemd 0x43B740 BuildingClass::BuildingClass(BuildingTypeClass *, HouseClass *)
BuildingClass::BuildingClass(BuildingTypeClass * type, HouseClass * owner)
	: TechnoClass(owner) // 0x6F2B40
{
	int const now = Unsorted::CurrentFrame; // 0xA8ED84
	Type = type;                        // +0x520
	Factory = nullptr;                  // +0x524
	// The four countdowns start on the current frame with nothing left
	// (their clock words are not written).
	C4Timer.StartTime = now;            // +0x528
	C4Timer.TimeLeft = 0;
	BState = -1;                        // +0x534
	QueueBState = -1;                   // +0x538
	OwnerCountryIndex = 0;              // +0x53C
	C4AppliedBy = nullptr;              // +0x540
	unknown_544 = 0;                    // +0x544
	FirestormAnim = nullptr;            // +0x548
	PsiWarnAnim = nullptr;              // +0x54C
	FactoryRetryTimer.StartTime = now;  // +0x550
	FactoryRetryTimer.TimeLeft = 0;
	RequiresDamageFires = false;        // +0x5E8
	FiringSWType = -1;                  // +0x5F8
	WallTowerTurret = -1;               // +0x5FC
	Spotlight = nullptr;                // +0x600
	GateTimer.StartTime = now;          // +0x604
	GateTimer.TimeLeft = 0;
	GateTimerRate = 0;                  // +0x610
	LightSource = nullptr;              // +0x614
	LaserFenceFrame = 0;                // +0x618
	FirestormWallFrame = 0;             // +0x61C
	RepairProgress.Value = 0;           // +0x620
	RepairProgress.HasChanged = false;
	RepairProgress.Timer.StartTime = now;
	RepairProgress.Timer.TimeLeft = 0;
	RepairProgress.Rate = 0;
	RepairProgress.Step = 1;
	RenderDimensionsDrawn = RectangleStruct{0, 0, 0, 0}; // +0x63C  the rectangle at 0x89C808
	RenderCoordsDrawn = CoordStruct{0, 0, 0};            // +0x64C  the coordinate at 0x89C848
	TacticalPosDrawn = Point2D{0, 0};                    // +0x658
	HasPower = true;                    // +0x660
	IsOverpowered = false;              // +0x661
	RegisteredAsPoweredUnitSource = false; // +0x662
	SupportingPrisms = 0;               // +0x664
	HasExtraPowerBonus = false;         // +0x668
	HasExtraPowerDrain = false;         // +0x669
	// Overpowerers (+0x66C) and Occupants (+0x684): empty vectors growing
	// by ten.
	Overpowerers.CapacityIncrement = 10;
	Occupants.CapacityIncrement = 10;
	FiringOccupantIndex = 0;            // +0x69C
	WasOnline = false;                  // +0x6C8
	ShowRealName = false;               // +0x6C9
	BeingProduced = false;              // +0x6CA
	ShouldRebuild = false;              // +0x6CB
	HasEngineer = false;                // +0x6CC
	CashProductionTimer.StartTime = now; // +0x6D0
	CashProductionTimer.TimeLeft = 0;
	AI_Sellable = true;                 // +0x6DC
	IsReadyToCommence = false;          // +0x6DD
	NeedsRepairs = false;               // +0x6DE
	C4Applied = false;                  // +0x6DF
	NoCrew = false;                     // +0x6E0
	unknown_bool_6E1 = false;
	unknown_bool_6E2 = false;
	HasBeenCaptured = false;            // +0x6E3
	ActuallyPlacedOnMap = false;        // +0x6E4
	unknown_bool_6E5 = false;
	IsDamaged = false;                  // +0x6E6
	IsFogged = false;                   // +0x6E7
	IsBeingRepaired = false;            // +0x6E8
	HasBuildUp = false;                 // +0x6E9
	StuffEnabled = true;                // +0x6EA
	HasCloakingData = 0;                // +0x6EB
	CloakRadius = 0;                    // +0x6EC
	Translucency = 0;                   // +0x6ED
	StorageFilledSlots = 0;             // +0x6F0
	SecretProduction = nullptr;         // +0x6F4
	ColorAdd = ColorStruct{0, 0, 0};    // +0x6F8
	unknown_int_6FC = 0;                // +0x6FC
	LightDrawn = 1000;                  // +0x700
	UpgradeLevel = 0;                   // +0x702
	GateStage = -1;                     // +0x703
	PrismStage = 0;                     // +0x704
	DelayBeforeFiring = 0;              // +0x714
	TankBunkerState = 0;                // +0x718
	Create_ID();                        // 0x410230
	Upgrades[0] = nullptr;              // +0x5EC
	Upgrades[1] = nullptr;
	Upgrades[2] = nullptr;
	PrismTargetCoords = CoordStruct{0, 0, 0}; // +0x708
	// The barrel starts at the type's BarrelStartPitch (its low byte as
	// the high byte of the facing) ...
	if (Type != nullptr) {
		BarrelFacing.SetDesired(DirStruct{static_cast<unsigned short>((static_cast<unsigned>(Type->BarrelStartPitch) & 0xFF) << 8), 0}); // +0x370; type +0x1710
	}
	for (AnimClass *& anim : Anims) { // +0x55C
		anim = nullptr;
	}
	for (AnimClass *& anim : DamageFireAnims) { // +0x5C8
		anim = nullptr;
	}
	for (bool & state : AnimStates) { // +0x5B0
		state = false;
	}
	// (Audio7 and Audio8, +0x6A0 and +0x6B4: AudioController's constructor,
	// the members' own.)
	// ... and is then turned east whatever the type says (kept: the second
	// SetDesired follows unconditionally).
	BarrelFacing.SetDesired(DirStruct{0x4000, 0});
	RepairProgress.Value = 0;
	Array.AddItem(this); // 0xA8EB40, inlined
	BuildingClass::Init(); // 0x442C40, called directly
	PointerExpiredNotification::NotifyInvalidFactory.Array.AddItem(this); // 0xB0F640, inlined
	PointerExpiredNotification::NotifyInvalidAnim.Array.AddItem(this);    // 0xB0F5B8, inlined
	// IndexClass::Add_Index inlined on the table at 0xB0E840; a table that
	// cannot grow leaves the building out.
	TargetIndex.Add_Index(Fetch_ID(), this); // 0x410220
	// One radio link per dock, at least one.
	int links = 1;
	if (Type != nullptr) {
		links = Type->NumberOfDocks; // +0x1780
		if (links < 1) {
			links = 1;
		}
	}
	SetLinkCount(links); // 0x65AE60
	if constexpr (Library::Points) {
		// LIBRARY Delta6 DistributeTargetingFrame= (Phobos 0.5): the first
		// look for a target 0 to 15 frames on.
		Library::Delta6::Distribute_Targeting(this);
	}
}
