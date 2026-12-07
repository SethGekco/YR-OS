// The saved image of BuildingTypeClass: not game functions. The executable
// writes the object's memory (Size(), 0x1798 bytes) and reads it back over
// the object; here Pack_Image fills the zeroed block with each field at its
// offset and Unpack_Image takes them back (see AbstractClass::Pack_Image),
// TechnoTypeClass's part (up to +0xDF8) first. Pointers travel as their
// 32-bit ids: the ones Load hands to the swizzle manager come back as ids;
// the ones Load makes again (the foundation lists from Shape, the shapes it
// drops or LoadArt fetches, ToTile) are left as they are. DockingOffsets
// keeps only its words here: Save writes its offsets after the image and
// Load makes the vector again from them.

#include "buildingtype/buildingtypeclass.h"

#include "trigger/triggerimage.h"

#include <cstring>

namespace {

using namespace TriggerImage;

static_assert(sizeof(bool) == 1 && sizeof(short) == 2 && sizeof(int) == 4 && sizeof(float) == 4
	&& sizeof(double) == 8);
static_assert(sizeof(CoordStruct) == 12 && sizeof(Point2D) == 8 && sizeof(RectangleStruct) == 16);

// The 42 flags from +0x16A4 (Radar) to +0x16CD (FactoryPlant), one byte
// each in offset order.
constexpr bool BuildingTypeClass::* Flags16A4[42] = {&BuildingTypeClass::Radar, &BuildingTypeClass::SpySat,
	&BuildingTypeClass::ChargeAnim, &BuildingTypeClass::IsAnimDelayedFire, &BuildingTypeClass::SiloDamage,
	&BuildingTypeClass::UnitRepair, &BuildingTypeClass::UnitReload, &BuildingTypeClass::Bunker,
	&BuildingTypeClass::Cloning, &BuildingTypeClass::Grinding, &BuildingTypeClass::UnitAbsorb,
	&BuildingTypeClass::InfantryAbsorb, &BuildingTypeClass::SecretLab, &BuildingTypeClass::DoubleThick,
	&BuildingTypeClass::Flat, &BuildingTypeClass::DockUnload, &BuildingTypeClass::Recoilless,
	&BuildingTypeClass::HasStupidGuardMode, &BuildingTypeClass::BridgeRepairHut, &BuildingTypeClass::Gate,
	&BuildingTypeClass::SAM, &BuildingTypeClass::ConstructionYard, &BuildingTypeClass::NukeSilo,
	&BuildingTypeClass::Refinery, &BuildingTypeClass::Weeder, &BuildingTypeClass::WeaponsFactory,
	&BuildingTypeClass::LaserFencePost, &BuildingTypeClass::LaserFence, &BuildingTypeClass::FirestormWall,
	&BuildingTypeClass::Hospital, &BuildingTypeClass::Armory, &BuildingTypeClass::EMPulseCannon,
	&BuildingTypeClass::TickTank, &BuildingTypeClass::TurretAnimIsVoxel, &BuildingTypeClass::BarrelAnimIsVoxel,
	&BuildingTypeClass::CloakGenerator, &BuildingTypeClass::SensorArray, &BuildingTypeClass::ICBMLauncher,
	&BuildingTypeClass::Artillary, &BuildingTypeClass::Helipad, &BuildingTypeClass::OrePurifier,
	&BuildingTypeClass::FactoryPlant};

// +0x154A .. +0x1552 (TogglePower .. NeedsEngineer).
constexpr bool BuildingTypeClass::* Flags154A[9] = {&BuildingTypeClass::TogglePower,
	&BuildingTypeClass::HasSpotlight, &BuildingTypeClass::IsTemple, &BuildingTypeClass::IsPlug,
	&BuildingTypeClass::HoverPad, &BuildingTypeClass::BaseNormal, &BuildingTypeClass::EligibileForAllyBuilding,
	&BuildingTypeClass::EligibleForDelayKill, &BuildingTypeClass::NeedsEngineer};

// +0x1570 .. +0x157C (Bib .. CanOccupyFire).
constexpr bool BuildingTypeClass::* Flags1570[13] = {&BuildingTypeClass::Bib, &BuildingTypeClass::Wall,
	&BuildingTypeClass::Capturable, &BuildingTypeClass::Powered, &BuildingTypeClass::PoweredSpecial,
	&BuildingTypeClass::Overpowerable, &BuildingTypeClass::Spyable, &BuildingTypeClass::CanC4,
	&BuildingTypeClass::WantsExtraSpace, &BuildingTypeClass::Unsellable, &BuildingTypeClass::ClickRepairable,
	&BuildingTypeClass::CanBeOccupied, &BuildingTypeClass::CanOccupyFire};

// +0x1700 .. +0x1706 (DamagedDoor .. IsBaseDefense); +0x1707 is the
// CloakRadiusInCells byte.
constexpr bool BuildingTypeClass::* Flags1700[7] = {&BuildingTypeClass::DamagedDoor,
	&BuildingTypeClass::InvisibleInGame, &BuildingTypeClass::TerrainPalette, &BuildingTypeClass::PlaceAnywhere,
	&BuildingTypeClass::ExtraDamageStage, &BuildingTypeClass::AIBuildThis, &BuildingTypeClass::IsBaseDefense};

// +0x1760 .. +0x1769 (DemandLoad .. CrateBeneathIsMoney).
constexpr bool BuildingTypeClass::* Flags1760[10] = {&BuildingTypeClass::DemandLoad,
	&BuildingTypeClass::DemandLoadBuildup, &BuildingTypeClass::FreeBuildup, &BuildingTypeClass::IsThreatRatingNode,
	&BuildingTypeClass::PrimaryFireDualOffset, &BuildingTypeClass::ProtectWithWall, &BuildingTypeClass::CanHideThings,
	&BuildingTypeClass::CrateBeneath, &BuildingTypeClass::LeaveRubble, &BuildingTypeClass::CrateBeneathIsMoney};

template<int N>
void PackFlags(unsigned char * image, int at, BuildingTypeClass const & type, bool BuildingTypeClass::* const (&flags)[N])
{
	for (int i = 0; i < N; ++i) {
		image[at + i] = type.*flags[i] ? 1 : 0;
	}
}

template<int N>
void UnpackFlags(unsigned char const * image, int at, BuildingTypeClass & type, bool BuildingTypeClass::* const (&flags)[N])
{
	for (int i = 0; i < N; ++i) {
		type.*flags[i] = image[at + i] != 0;
	}
}

// One of the 21 animations, 0x44 bytes: the three names, the position,
// ZAdjust, YSort and the four Powered flags.
void PackAnim(unsigned char * image, int at, BuildingTypeClass::BuildingAnimData const & anim)
{
	std::memcpy(image + at, anim.Anim, sizeof anim.Anim);
	std::memcpy(image + at + 0x10, anim.Damaged, sizeof anim.Damaged);
	std::memcpy(image + at + 0x20, anim.Garrisoned, sizeof anim.Garrisoned);
	Put32(image, at + 0x30, static_cast<unsigned>(anim.Position.X));
	Put32(image, at + 0x34, static_cast<unsigned>(anim.Position.Y));
	Put32(image, at + 0x38, static_cast<unsigned>(anim.ZAdjust));
	Put32(image, at + 0x3C, static_cast<unsigned>(anim.YSort));
	image[at + 0x40] = anim.Powered ? 1 : 0;
	image[at + 0x41] = anim.PoweredLight ? 1 : 0;
	image[at + 0x42] = anim.PoweredEffect ? 1 : 0;
	image[at + 0x43] = anim.PoweredSpecial ? 1 : 0;
}

void UnpackAnim(unsigned char const * image, int at, BuildingTypeClass::BuildingAnimData & anim)
{
	std::memcpy(anim.Anim, image + at, sizeof anim.Anim);
	std::memcpy(anim.Damaged, image + at + 0x10, sizeof anim.Damaged);
	std::memcpy(anim.Garrisoned, image + at + 0x20, sizeof anim.Garrisoned);
	anim.Position.X = static_cast<int>(Get32(image, at + 0x30));
	anim.Position.Y = static_cast<int>(Get32(image, at + 0x34));
	anim.ZAdjust = static_cast<int>(Get32(image, at + 0x38));
	anim.YSort = static_cast<int>(Get32(image, at + 0x3C));
	anim.Powered = image[at + 0x40] != 0;
	anim.PoweredLight = image[at + 0x41] != 0;
	anim.PoweredEffect = image[at + 0x42] != 0;
	anim.PoweredSpecial = image[at + 0x43] != 0;
}

} // namespace

void BuildingTypeClass::Pack_Image(unsigned char * image) const
{
	TechnoTypeClass::Pack_Image(image);
	Put32(image, 0xDF8, static_cast<unsigned>(ArrayIndex));
	Put32(image, 0xDFC, IdOf(FoundationData));
	Put32(image, 0xE00, IdOf(Buildup));
	image[0xE04] = BuildupLoaded ? 1 : 0;
	Put32(image, 0xE08, static_cast<unsigned>(BuildCat));
	std::memcpy(image + 0xE0C, &HalfDamageSmokeLocation1, sizeof HalfDamageSmokeLocation1);
	std::memcpy(image + 0xE18, &HalfDamageSmokeLocation2, sizeof HalfDamageSmokeLocation2);
	std::memcpy(image + 0xE28, &GateCloseDelay, sizeof GateCloseDelay);
	Put32(image, 0xE30, static_cast<unsigned>(LightVisibility));
	Put32(image, 0xE34, static_cast<unsigned>(LightIntensity));
	Put32(image, 0xE38, static_cast<unsigned>(LightRedTint));
	Put32(image, 0xE3C, static_cast<unsigned>(LightGreenTint));
	Put32(image, 0xE40, static_cast<unsigned>(LightBlueTint));
	std::memcpy(image + 0xE44, &PrimaryFirePixelOffset, sizeof PrimaryFirePixelOffset);
	std::memcpy(image + 0xE4C, &SecondaryFirePixelOffset, sizeof SecondaryFirePixelOffset);
	Put32(image, 0xE54, IdOf(ToOverlay));
	Put32(image, 0xE58, IdOf(ToTile));
	std::memcpy(image + 0xE5C, BuildupFile, sizeof BuildupFile);
	Put32(image, 0xE6C, static_cast<unsigned>(BuildupSound));
	Put32(image, 0xE70, static_cast<unsigned>(PackupSound));
	Put32(image, 0xE74, static_cast<unsigned>(CreateUnitSound));
	Put32(image, 0xE78, static_cast<unsigned>(UnitEnterSound));
	Put32(image, 0xE7C, static_cast<unsigned>(UnitExitSound));
	Put32(image, 0xE80, static_cast<unsigned>(WorkingSound));
	Put32(image, 0xE84, static_cast<unsigned>(NotWorkingSound));
	std::memcpy(image + 0xE88, PowersUpBuilding, sizeof PowersUpBuilding);
	Put32(image, 0xEA0, IdOf(FreeUnit));
	Put32(image, 0xEA4, IdOf(SecretInfantry));
	Put32(image, 0xEA8, IdOf(SecretUnit));
	Put32(image, 0xEAC, IdOf(SecretBuilding));
	Put32(image, 0xEB0, static_cast<unsigned>(field_EB0));
	Put32(image, 0xEB4, static_cast<unsigned>(Adjacent));
	Put32(image, 0xEB8, static_cast<unsigned>(Factory));
	std::memcpy(image + 0xEBC, &TargetCoordOffset, sizeof TargetCoordOffset);
	std::memcpy(image + 0xEC8, &ExitCoord, sizeof ExitCoord);
	Put32(image, 0xED4, IdOf(FoundationOutside));
	Put32(image, 0xED8, static_cast<unsigned>(field_ED8));
	Put32(image, 0xEDC, static_cast<unsigned>(DeployFacing));
	Put32(image, 0xEE0, static_cast<unsigned>(Power));
	Put32(image, 0xEE4, static_cast<unsigned>(Drain));
	Put32(image, 0xEE8, static_cast<unsigned>(ExtraPowerBonus));
	Put32(image, 0xEEC, static_cast<unsigned>(ExtraPowerDrain));
	Put32(image, 0xEF0, static_cast<unsigned>(Shape));
	Put32(image, 0xEF4, static_cast<unsigned>(Height));
	Put32(image, 0xEF8, static_cast<unsigned>(OccupyHeight));
	Put32(image, 0xEFC, static_cast<unsigned>(MidPoint));
	Put32(image, 0xF00, static_cast<unsigned>(DoorStages));
	for (int i = 0; i < 6; ++i) {
		int const at = 0xF04 + 0xC * i;
		Put32(image, at, static_cast<unsigned>(BuildingAnimFrame[i].Start));
		Put32(image, at + 4, static_cast<unsigned>(BuildingAnimFrame[i].Count));
		Put32(image, at + 8, static_cast<unsigned>(BuildingAnimFrame[i].Duration));
	}
	for (int i = 0; i < 21; ++i) {
		PackAnim(image, 0xF4C + 0x44 * i, BuildingAnim[i]);
	}
	Put32(image, 0x14E0, static_cast<unsigned>(Upgrades));
	Put32(image, 0x14E4, IdOf(DeployingAnim));
	image[0x14E8] = DeployingAnimLoaded ? 1 : 0;
	Put32(image, 0x14EC, IdOf(UnderDoorAnim));
	image[0x14F0] = UnderDoorAnimLoaded ? 1 : 0;
	Put32(image, 0x14F4, IdOf(Rubble));
	image[0x14F8] = RubbleLoaded ? 1 : 0;
	Put32(image, 0x14FC, IdOf(RoofDeployingAnim));
	image[0x1500] = RoofDeployingAnimLoaded ? 1 : 0;
	Put32(image, 0x1504, IdOf(UnderRoofDoorAnim));
	image[0x1508] = UnderRoofDoorAnimLoaded ? 1 : 0;
	Put32(image, 0x150C, IdOf(DoorAnim));
	Put32(image, 0x1510, IdOf(SpecialZOverlay));
	Put32(image, 0x1514, static_cast<unsigned>(SpecialZOverlayZAdjust));
	Put32(image, 0x1518, IdOf(BibShape));
	image[0x151C] = BibShapeLoaded ? 1 : 0;
	Put32(image, 0x1520, static_cast<unsigned>(NormalZAdjust));
	Put32(image, 0x1524, static_cast<unsigned>(AntiAirValue));
	Put32(image, 0x1528, static_cast<unsigned>(AntiArmorValue));
	Put32(image, 0x152C, static_cast<unsigned>(AntiInfantryValue));
	std::memcpy(image + 0x1530, &ZShapePointMove, sizeof ZShapePointMove);
	std::memcpy(image + 0x1538, &ImageBounds, sizeof ImageBounds);
	Put16(image, 0x1548, static_cast<unsigned short>(ExtraLight));
	PackFlags(image, 0x154A, *this, Flags154A);
	Put32(image, 0x1554, static_cast<unsigned>(CaptureEvaEvent));
	Put32(image, 0x1558, static_cast<unsigned>(ProduceCashStartup));
	Put32(image, 0x155C, static_cast<unsigned>(ProduceCashAmount));
	Put32(image, 0x1560, static_cast<unsigned>(ProduceCashDelay));
	Put32(image, 0x1564, static_cast<unsigned>(InfantryGainSelfHeal));
	Put32(image, 0x1568, static_cast<unsigned>(UnitsGainSelfHeal));
	Put32(image, 0x156C, static_cast<unsigned>(RefinerySmokeFrames));
	PackFlags(image, 0x1570, *this, Flags1570);
	Put32(image, 0x1580, static_cast<unsigned>(MaxNumberOccupants));
	image[0x1584] = ShowOccupantPips ? 1 : 0;
	std::memcpy(image + 0x1588, MuzzleFlash, sizeof MuzzleFlash);
	std::memcpy(image + 0x15D8, DamageFireOffset, sizeof DamageFireOffset);
	std::memcpy(image + 0x1618, &QueueingCell, sizeof QueueingCell);
	Put32(image, 0x1620, static_cast<unsigned>(NumberImpassableRows));
	std::memcpy(image + 0x1624, RemoveOccupy, sizeof RemoveOccupy);
	std::memcpy(image + 0x1664, AddOccupy, sizeof AddOccupy);
	PackFlags(image, 0x16A4, *this, Flags16A4);
	std::memcpy(image + 0x16D0, &InfantryCostBonus, sizeof InfantryCostBonus);
	std::memcpy(image + 0x16D4, &UnitsCostBonus, sizeof UnitsCostBonus);
	std::memcpy(image + 0x16D8, &AircraftCostBonus, sizeof AircraftCostBonus);
	std::memcpy(image + 0x16DC, &BuildingsCostBonus, sizeof BuildingsCostBonus);
	std::memcpy(image + 0x16E0, &DefensesCostBonus, sizeof DefensesCostBonus);
	image[0x16E4] = GDIBarracks ? 1 : 0;
	image[0x16E5] = NODBarracks ? 1 : 0;
	image[0x16E6] = YuriBarracks ? 1 : 0;
	std::memcpy(image + 0x16E8, &ChargedAnimTime, sizeof ChargedAnimTime);
	Put32(image, 0x16EC, static_cast<unsigned>(DelayedFireDelay));
	Put32(image, 0x16F0, static_cast<unsigned>(SuperWeapon));
	Put32(image, 0x16F4, static_cast<unsigned>(SuperWeapon2));
	Put32(image, 0x16F8, static_cast<unsigned>(GateStages));
	Put32(image, 0x16FC, static_cast<unsigned>(PowersUpToLevel));
	PackFlags(image, 0x1700, *this, Flags1700);
	image[0x1707] = CloakRadiusInCells;
	image[0x1708] = ConcentricRadialIndicator ? 1 : 0;
	Put32(image, 0x170C, static_cast<unsigned>(PsychicDetectionRadius));
	Put32(image, 0x1710, static_cast<unsigned>(BarrelStartPitch));
	std::memcpy(image + 0x1714, VoxelBarrelFile, sizeof VoxelBarrelFile);
	std::memcpy(image + 0x1728, &VoxelBarrelScale, sizeof VoxelBarrelScale);
	std::memcpy(image + 0x1730, &VoxelBarrelOffsetToPitchPivotPoint, sizeof VoxelBarrelOffsetToPitchPivotPoint);
	std::memcpy(image + 0x173C, &VoxelBarrelOffsetToRotatePivotPoint, sizeof VoxelBarrelOffsetToRotatePivotPoint);
	std::memcpy(image + 0x1748, &VoxelBarrelOffsetToBuildingPivotPoint, sizeof VoxelBarrelOffsetToBuildingPivotPoint);
	std::memcpy(image + 0x1754, &VoxelBarrelOffsetToBarrelEnd, sizeof VoxelBarrelOffsetToBarrelEnd);
	PackFlags(image, 0x1760, *this, Flags1760);
	std::memcpy(image + 0x176A, TheaterSpecificID, sizeof TheaterSpecificID);
	Put32(image, 0x1780, static_cast<unsigned>(NumberOfDocks));
	// The dock vector's words (its vtable at +0x1784 stays zero); Load
	// makes the vector anew, so they are never read back.
	Put32(image, 0x1788, IdOf(DockingOffsets.Items));
	Put32(image, 0x178C, static_cast<unsigned>(DockingOffsets.Capacity));
	image[0x1790] = DockingOffsets.IsInitialized ? 1 : 0;
	image[0x1791] = DockingOffsets.IsAllocated ? 1 : 0;
}

void BuildingTypeClass::Unpack_Image(unsigned char const * image)
{
	TechnoTypeClass::Unpack_Image(image);
	ArrayIndex = static_cast<int>(Get32(image, 0xDF8));
	// FoundationData (+0xDFC) and FoundationOutside (+0xED4): Load points
	// them at the lists of Shape. Buildup (+0xE00): dropped by Load.
	BuildupLoaded = image[0xE04] != 0;
	BuildCat = static_cast<int>(Get32(image, 0xE08));
	std::memcpy(&HalfDamageSmokeLocation1, image + 0xE0C, sizeof HalfDamageSmokeLocation1);
	std::memcpy(&HalfDamageSmokeLocation2, image + 0xE18, sizeof HalfDamageSmokeLocation2);
	std::memcpy(&GateCloseDelay, image + 0xE28, sizeof GateCloseDelay);
	LightVisibility = static_cast<int>(Get32(image, 0xE30));
	LightIntensity = static_cast<int>(Get32(image, 0xE34));
	LightRedTint = static_cast<int>(Get32(image, 0xE38));
	LightGreenTint = static_cast<int>(Get32(image, 0xE3C));
	LightBlueTint = static_cast<int>(Get32(image, 0xE40));
	std::memcpy(&PrimaryFirePixelOffset, image + 0xE44, sizeof PrimaryFirePixelOffset);
	std::memcpy(&SecondaryFirePixelOffset, image + 0xE4C, sizeof SecondaryFirePixelOffset);
	ToOverlay = FromId<OverlayTypeClass>(Get32(image, 0xE54)); // swizzled by Load
	// ToTile (+0xE58): cleared by Load.
	std::memcpy(BuildupFile, image + 0xE5C, sizeof BuildupFile);
	BuildupSound = static_cast<int>(Get32(image, 0xE6C));
	PackupSound = static_cast<int>(Get32(image, 0xE70));
	CreateUnitSound = static_cast<int>(Get32(image, 0xE74));
	UnitEnterSound = static_cast<int>(Get32(image, 0xE78));
	UnitExitSound = static_cast<int>(Get32(image, 0xE7C));
	WorkingSound = static_cast<int>(Get32(image, 0xE80));
	NotWorkingSound = static_cast<int>(Get32(image, 0xE84));
	std::memcpy(PowersUpBuilding, image + 0xE88, sizeof PowersUpBuilding);
	FreeUnit = FromId<UnitTypeClass>(Get32(image, 0xEA0));             // swizzled by Load
	SecretInfantry = FromId<InfantryTypeClass>(Get32(image, 0xEA4));   // swizzled by Load
	SecretUnit = FromId<UnitTypeClass>(Get32(image, 0xEA8));           // swizzled by Load
	SecretBuilding = FromId<BuildingTypeClass>(Get32(image, 0xEAC));   // swizzled by Load
	field_EB0 = static_cast<int>(Get32(image, 0xEB0));
	Adjacent = static_cast<int>(Get32(image, 0xEB4));
	Factory = static_cast<AbstractType>(static_cast<int>(Get32(image, 0xEB8)));
	std::memcpy(&TargetCoordOffset, image + 0xEBC, sizeof TargetCoordOffset);
	std::memcpy(&ExitCoord, image + 0xEC8, sizeof ExitCoord);
	field_ED8 = static_cast<int>(Get32(image, 0xED8));
	DeployFacing = static_cast<int>(Get32(image, 0xEDC));
	Power = static_cast<int>(Get32(image, 0xEE0));
	Drain = static_cast<int>(Get32(image, 0xEE4));
	ExtraPowerBonus = static_cast<int>(Get32(image, 0xEE8));
	ExtraPowerDrain = static_cast<int>(Get32(image, 0xEEC));
	Shape = static_cast<Foundation>(static_cast<int>(Get32(image, 0xEF0)));
	Height = static_cast<int>(Get32(image, 0xEF4));
	OccupyHeight = static_cast<int>(Get32(image, 0xEF8));
	MidPoint = static_cast<int>(Get32(image, 0xEFC));
	DoorStages = static_cast<int>(Get32(image, 0xF00));
	for (int i = 0; i < 6; ++i) {
		int const at = 0xF04 + 0xC * i;
		BuildingAnimFrame[i].Start = static_cast<int>(Get32(image, at));
		BuildingAnimFrame[i].Count = static_cast<int>(Get32(image, at + 4));
		BuildingAnimFrame[i].Duration = static_cast<int>(Get32(image, at + 8));
	}
	for (int i = 0; i < 21; ++i) {
		UnpackAnim(image, 0xF4C + 0x44 * i, BuildingAnim[i]);
	}
	Upgrades = static_cast<int>(Get32(image, 0x14E0));
	// The seven shapes (+0x14E4 .. +0x1518) are Load's: it drops the five
	// owned ones and the bib, and LoadArt fetches what the art names (the
	// door and the Z overlay included). Their flags come back, as
	// ImageAllocated does; Load clears them.
	DeployingAnimLoaded = image[0x14E8] != 0;
	UnderDoorAnimLoaded = image[0x14F0] != 0;
	RubbleLoaded = image[0x14F8] != 0;
	RoofDeployingAnimLoaded = image[0x1500] != 0;
	UnderRoofDoorAnimLoaded = image[0x1508] != 0;
	SpecialZOverlayZAdjust = static_cast<int>(Get32(image, 0x1514));
	BibShapeLoaded = image[0x151C] != 0;
	NormalZAdjust = static_cast<int>(Get32(image, 0x1520));
	AntiAirValue = static_cast<int>(Get32(image, 0x1524));
	AntiArmorValue = static_cast<int>(Get32(image, 0x1528));
	AntiInfantryValue = static_cast<int>(Get32(image, 0x152C));
	std::memcpy(&ZShapePointMove, image + 0x1530, sizeof ZShapePointMove);
	std::memcpy(&ImageBounds, image + 0x1538, sizeof ImageBounds);
	ExtraLight = static_cast<short>(Get16(image, 0x1548));
	UnpackFlags(image, 0x154A, *this, Flags154A);
	CaptureEvaEvent = static_cast<int>(Get32(image, 0x1554));
	ProduceCashStartup = static_cast<int>(Get32(image, 0x1558));
	ProduceCashAmount = static_cast<int>(Get32(image, 0x155C));
	ProduceCashDelay = static_cast<int>(Get32(image, 0x1560));
	InfantryGainSelfHeal = static_cast<int>(Get32(image, 0x1564));
	UnitsGainSelfHeal = static_cast<int>(Get32(image, 0x1568));
	RefinerySmokeFrames = static_cast<int>(Get32(image, 0x156C));
	UnpackFlags(image, 0x1570, *this, Flags1570);
	MaxNumberOccupants = static_cast<int>(Get32(image, 0x1580));
	ShowOccupantPips = image[0x1584] != 0;
	std::memcpy(MuzzleFlash, image + 0x1588, sizeof MuzzleFlash);
	std::memcpy(DamageFireOffset, image + 0x15D8, sizeof DamageFireOffset);
	std::memcpy(&QueueingCell, image + 0x1618, sizeof QueueingCell);
	NumberImpassableRows = static_cast<int>(Get32(image, 0x1620));
	std::memcpy(RemoveOccupy, image + 0x1624, sizeof RemoveOccupy);
	std::memcpy(AddOccupy, image + 0x1664, sizeof AddOccupy);
	UnpackFlags(image, 0x16A4, *this, Flags16A4);
	std::memcpy(&InfantryCostBonus, image + 0x16D0, sizeof InfantryCostBonus);
	std::memcpy(&UnitsCostBonus, image + 0x16D4, sizeof UnitsCostBonus);
	std::memcpy(&AircraftCostBonus, image + 0x16D8, sizeof AircraftCostBonus);
	std::memcpy(&BuildingsCostBonus, image + 0x16DC, sizeof BuildingsCostBonus);
	std::memcpy(&DefensesCostBonus, image + 0x16E0, sizeof DefensesCostBonus);
	GDIBarracks = image[0x16E4] != 0;
	NODBarracks = image[0x16E5] != 0;
	YuriBarracks = image[0x16E6] != 0;
	std::memcpy(&ChargedAnimTime, image + 0x16E8, sizeof ChargedAnimTime);
	DelayedFireDelay = static_cast<int>(Get32(image, 0x16EC));
	SuperWeapon = static_cast<int>(Get32(image, 0x16F0));
	SuperWeapon2 = static_cast<int>(Get32(image, 0x16F4));
	GateStages = static_cast<int>(Get32(image, 0x16F8));
	PowersUpToLevel = static_cast<int>(Get32(image, 0x16FC));
	UnpackFlags(image, 0x1700, *this, Flags1700);
	CloakRadiusInCells = image[0x1707];
	ConcentricRadialIndicator = image[0x1708] != 0;
	PsychicDetectionRadius = static_cast<int>(Get32(image, 0x170C));
	BarrelStartPitch = static_cast<int>(Get32(image, 0x1710));
	std::memcpy(VoxelBarrelFile, image + 0x1714, sizeof VoxelBarrelFile);
	std::memcpy(&VoxelBarrelScale, image + 0x1728, sizeof VoxelBarrelScale);
	std::memcpy(&VoxelBarrelOffsetToPitchPivotPoint, image + 0x1730, sizeof VoxelBarrelOffsetToPitchPivotPoint);
	std::memcpy(&VoxelBarrelOffsetToRotatePivotPoint, image + 0x173C, sizeof VoxelBarrelOffsetToRotatePivotPoint);
	std::memcpy(&VoxelBarrelOffsetToBuildingPivotPoint, image + 0x1748, sizeof VoxelBarrelOffsetToBuildingPivotPoint);
	std::memcpy(&VoxelBarrelOffsetToBarrelEnd, image + 0x1754, sizeof VoxelBarrelOffsetToBarrelEnd);
	UnpackFlags(image, 0x1760, *this, Flags1760);
	std::memcpy(TheaterSpecificID, image + 0x176A, sizeof TheaterSpecificID);
	NumberOfDocks = static_cast<int>(Get32(image, 0x1780));
	// DockingOffsets (+0x1784 .. +0x1793): made anew by Load.
}
