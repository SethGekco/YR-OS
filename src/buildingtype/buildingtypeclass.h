#pragma once

#include "runtime/vectorclass.h"
#include "types/technotypeclass.h"

class InfantryTypeClass;
class IsometricTileTypeClass;
class OverlayTypeClass;

// Building footprints (YRpp GeneralDefinitions.h). The value indexes the
// width and height tables in buildingtypeclass.cpp.
enum class Foundation : int
{
	_1x1 = 0,
	_2x1 = 1,
	_1x2 = 2,
	_2x2 = 3,
	_2x3 = 4,
	_3x2 = 5,
	_3x3 = 6,
	_3x5 = 7,
	_4x2 = 8,
	_3x3Refinery = 9,
	_1x3 = 10,
	_3x1 = 11,
	_4x3 = 12,
	_1x4 = 13,
	_1x5 = 14,
	_2x6 = 15,
	_2x5 = 16,
	_5x3 = 17,
	_4x4 = 18,
	_3x4 = 19,
	_6x4 = 20,
	_0x0 = 21,
};

// A building type: a TechnoTypeClass (0xDF8 bytes) followed by the building
// keys. Only the fields the converted functions touch are declared, with
// their original offsets. The default constructor is the loading path (see
// AbstractTypeClass()).
class BuildingTypeClass : public TechnoTypeClass
{
public:
	BuildingTypeClass() = default;

	// The INI constructor: TechnoTypeClass's with speed type 0, the
	// building fields set (the values the field comments name), one dock
	// offset (0, 0, 0), a new id (Create_ID), the type appended to Array and
	// ArrayIndex its place there; then the state frames, the 21 animations
	// (cleared, Powered set), the names and loaded flags cleared, the
	// muzzle and fire offsets zero, the occupy cells 0xFFFF; of
	// TechnoTypeClass's fields ImmuneToPsionics and ImmuneToPsionicWeapons
	// set, ImmuneToPoison, Parasiteable, Organic, ConsideredAircraft,
	// Bunkerable and Trainable cleared.
	explicit BuildingTypeClass(char const * id);

	// The destructor (slot 8, the deleting variant 0x465DC0 around it):
	// each shape the type loaded itself (Buildup, BibShape, DeployingAnim,
	// UnderDoorAnim, Rubble, RoofDeployingAnim, UnderRoofDoorAnim, when its
	// Loaded flag is set) goes back to operator delete; the expired pointer
	// is announced (AbstractClass::AnnounceExpiredPointer, removed), the
	// type leaves Array, DockingOffsets frees its block, then
	// TechnoTypeClass's part goes. A test that lets a building type die
	// installs rules first (tests/w12a_typerules.h).
	~BuildingTypeClass() override;

	// The type named `name` (case-insensitive) from Array, made with the
	// INI constructor when there is none; null for "<none>" or "none"
	// (either case) and a failed allocation. YRpp's FindOrAllocate. The
	// name is not checked for null (the original hands it to _stricmp).
	static BuildingTypeClass * FindOrAllocate(char const * name);

	// (?) The same search over `array` instead of Array (the name in ECX,
	// the list in EDX: a second copy of the template the INI reader calls
	// with Array). A type it does not hold is still made with the INI
	// constructor, which adds it to Array. Named by behavior.
	static BuildingTypeClass * FindOrAllocateIn(char const * name, DynamicVectorClass<BuildingTypeClass *> const & array);

	// Slots 40 and 41 (+0xA0, +0xA4): a building is neither sent along
	// waypoints nor on attack moves.
	// gamemd 0x465910 BuildingTypeClass::CanUseWaypoint() const
	bool CanUseWaypoint() const override { return false; }
	// gamemd 0x465920 BuildingTypeClass::CanAttackMove() const
	bool CanAttackMove() const override { return false; }

	// gamemd 0x465D90 BuildingTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::BuildingType; }

	// Slot 12 (+0x30): the object's size in the executable, which the save
	// code writes that many bytes of (0x1798).
	// gamemd 0x465DA0 BuildingTypeClass::Size() const
	int Size() const override { return 0x1798; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind by.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 6 (+0x18): TechnoTypeClass's part, then DockingOffsets as its
	// capacity (not a count: the plain vector has none) and 12 bytes per
	// offset; the first failure is the answer, otherwise 0.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 5 (+0x14): the shapes the type loaded itself are freed first
	// (each whose Loaded flag is set: Buildup only when FreeBuildup); then
	// TechnoTypeClass's part, whose failure is the answer; the no-init
	// constructor in place; DockingOffsets made again (its block dropped,
	// not freed) at the saved capacity and its offsets read, 12 bytes each
	// (a failed read is the answer); the turret and barrel voxels and the
	// shape (LoadTheaterImage); ToTile cleared, FoundationData and
	// FoundationOutside pointed at the shape's lists of FoundationCells and
	// FoundationOutsideCells; ToOverlay, FreeUnit and the three secret
	// productions to the swizzle manager; the voxels again; the seven
	// shapes and their flags cleared without freeing; the art for the
	// scenario's theater (LoadArt). Otherwise 0.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Not game functions: TechnoTypeClass's image and the building's own
	// fields at their offsets (see AbstractClass::Pack_Image). Unpack_Image
	// takes the values back and the pointers Load swizzles as ids
	// (ToOverlay, FreeUnit, the three secret productions); the foundation
	// lists, ToTile and the shapes, which Load points, clears, drops or
	// fetches again, are left as they are, and of DockingOffsets only the
	// words are written (its offsets travel after the image).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// The no-init constructor's body (YRpp's noinit_t), run in place by
	// Load: TechnoTypeClass's (0x711840), Buildup cleared, DockingOffsets
	// made again empty (its block dropped, not freed), then the four
	// vtable words.
	void ConstructNoInit();

	// (?) The voxel turret and barrel of a building, when the type has
	// TurretAnimIsVoxel or BarrelAnimIsVoxel. The turret animation's name
	// (BuildingAnim[Turret].Anim) is the turret's file when "TUR" is found
	// in it from its fifth character on (quirk: the first four are skipped;
	// the name with ".VXL" upper-cased in place): if that file exists the
	// turret's body is made again from it and its motion from the ".HVA"
	// of the name, which is scaled by the body's first section. Then the
	// barrel's name: the turret's with "BARL" written over "TUR" (from the
	// fifth character again, upper-cased; the rest of the name after it is
	// lost); without "TUR" VoxelBarrelFile when BarrelAnimIsVoxel, else the
	// turret animation's name itself (quirk: the barrel then loads the
	// turret's file). The barrel's body and motion are made the same way
	// when its ".VXL" exists. Named by behavior.
	void LoadTurretBarrelVoxels();

	// Slot 25 (+0x64): the INI reader. The INI is reset and
	// TechnoTypeClass's reader (0x712170) runs first; its failure is the
	// answer. Then the rules' keys of the type's section (the field of
	// each, its present value the default; types and sounds by name,
	// kept when the key has none), the art's in the ImageFile section (a
	// few elsewhere, as the original: CanHideThings and the second
	// Foundation in the art's section of the type's ID, the turret's
	// animation in the rules), FoundationData and FoundationOutside
	// pointed at the shape's lists, the art loaded for the scenario's
	// theater (LoadArt; ScenarioClass::Instance not checked), the state
	// frames, the 21 animations, the voxel barrel, the upgrades' pictures
	// and the docks (the offsets' vector grown when it is too small).
	// WaterBound makes the speed type 5 or -1; Power and ExtraPower are
	// split into a bonus and a drain; InvisibleInGame sets Invisible and
	// clears RadarVisible; RotCount is 32 with a turret, else 1. True.
	bool LoadFromINI(INIClass * ini) override;

	// (?) The type's art for `theater` (-1 for none): the build-up shape
	// unless DemandLoadBuildup (BuildupFile, ".SHP", the theater's letter,
	// else the generic one; its frames as LoadBuildup counts them); the
	// art INI's DeployingAnim, RoofDeployingAnim, DoorAnim, UnderDoorAnim,
	// Rubble, UnderRoofDoorAnim, SpecialZOverlay and BibShape under
	// ImageFile, each tried with the theater's letter, then the generic one
	// (the owned ones freed first); then the Image key (else ImageFile) with
	// the theater's extension when the type is Theater, else ".SHP", the
	// theater's letter, as TheaterSpecificID, and the shape fetched unless
	// DemandLoad; last the voxels (LoadTurretBarrelVoxels). Named by
	// behavior.
	void LoadArt(int theater);

	// The footprints (the cells covered, from the top-left cell) and the
	// cells around them, one list of 30 per Foundation, each ended by
	// (0x7FFF, 0x7FFF): what FoundationData and FoundationOutside point
	// into. Built by the start-up list (foundations.cpp). Named by behavior.
	static CellStruct FoundationCells[22][30];        // 0x89C900 (?)
	static CellStruct FoundationOutsideCells[22][30]; // 0x89D368 (?)

	// Slot 13 (+0x34): TechnoTypeClass's sum (0x7171A0), then the
	// building's own fields in the original's order (the light, the
	// build-up and upgrade names, the power, the animation tables as their
	// bytes, the flags, the barrel's file, scale and offsets, the docks).
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 16 (+0x40).
	// gamemd 0x465DB0 BuildingTypeClass::GetArrayIndex() const
	int GetArrayIndex() const override { return ArrayIndex; }

	// The frames of one building state animation (YRpp
	// BuildingAnimFrameStruct): the first frame, how many, and the frame
	// delay. BuildingClass::GetShapeNumber reads them per BState.
	struct BuildingAnimFrame
	{
		int Start;    // +0x00  YRpp: dwUnknown; the frame the state begins at
		int Count;    // +0x04  YRpp: FrameCount
		int Duration; // +0x08  YRpp: FrameDuration
	};

	// One of the 21 animations a building plays (YRpp BuildingAnimStruct;
	// BuildingAnimSlot numbers them): the animation's names, where it is
	// drawn, and when it plays. 0x44 bytes.
	struct BuildingAnimData
	{
		char Anim[0x10] = {};        // +0x00
		char Damaged[0x10] = {};     // +0x10
		char Garrisoned[0x10] = {};  // +0x20
		Point2D Position{};          // +0x30
		int ZAdjust = 0;             // +0x38
		int YSort = 0;               // +0x3C
		bool Powered = false;       // +0x40
		bool PoweredLight = false;   // +0x41
		bool PoweredEffect = false;  // +0x42
		bool PoweredSpecial = false; // +0x43
	};

	int ArrayIndex = -1;                 // +0xDF8
	CellStruct * FoundationData = nullptr; // +0xDFC  cell offsets of the footprint, ended by (0x7FFF, 0x7FFF)

	SHPStruct * Buildup = nullptr;       // +0xE00  the build-up animation's shape
	bool BuildupLoaded = false;          // +0xE04
	char BuildupFile[0x10] = {};         // +0xE5C  the build-up shape's file name, without ".SHP"
	int BuildupSound = -1;               // +0xE6C  played while the building builds up (-1: the rules' Construction sound)
	int PackupSound = -1;                // +0xE70  YRpp's names: sound indices, -1 for none
	int CreateUnitSound = -1;            // +0xE74
	int UnitEnterSound = -1;             // +0xE78
	int UnitExitSound = -1;              // +0xE7C
	int WorkingSound = -1;               // +0xE80
	int NotWorkingSound = -1;            // +0xE84
	int BuildCat = 0;                    // +0xE08  YRpp BuildCat: 5 is Combat (a defense)
	CoordStruct HalfDamageSmokeLocation1{}; // +0xE0C  YRpp's name
	CoordStruct HalfDamageSmokeLocation2{}; // +0xE18  YRpp's name
	double GateCloseDelay = 0.0;         // +0xE28  a gate stays open this long (minutes of 900 frames) once clear
	int LightVisibility = 0;             // +0xE30  the type's light: how far it reaches,
	int LightIntensity = 0;              // +0xE34  how strong it is (0: no light),
	int LightRedTint = 0;                // +0xE38  and its tint
	int LightGreenTint = 0;              // +0xE3C
	int LightBlueTint = 0;               // +0xE40
	// Where the building's weapons fire from, in screen pixels from its
	// centre; the INI constructor's (0xFFFF, 0xFFFF) is none.
	Point2D PrimaryFirePixelOffset{0xFFFF, 0xFFFF};   // +0xE44
	Point2D SecondaryFirePixelOffset{0xFFFF, 0xFFFF}; // +0xE4C
	OverlayTypeClass * ToOverlay = nullptr; // +0xE54  the overlay the building turns into (a wall)
	IsometricTileTypeClass * ToTile = nullptr; // +0xE58  the tile the building turns into
	UnitTypeClass * FreeUnit = nullptr;  // +0xEA0  the vehicle that comes with the building
	char PowersUpBuilding[0x18] = {};    // +0xE88  the ID of the building this one is an upgrade of (the PowersUpBuilding key, read at 0x45FE50); empty for an ordinary building
	InfantryTypeClass * SecretInfantry = nullptr; // +0xEA4  what a secret lab of this type gives (BuildingClass::GetSecretProduction): an infantry,
	UnitTypeClass * SecretUnit = nullptr;         // +0xEA8  else a vehicle,
	BuildingTypeClass * SecretBuilding = nullptr; // +0xEAC  else a building
	int field_EB0 = 0;                   // +0xEB0  YRpp's name; the INI constructor sets -1
	int Adjacent = 0;                    // +0xEB4  how far from a base the building may be placed
	AbstractType Factory = AbstractType::None; // +0xEB8  the kind of object it produces
	CoordStruct TargetCoordOffset{};     // +0xEBC  added to the position for shots at it
	CoordStruct ExitCoord{};             // +0xEC8  where produced units appear, relative to the position; (0, 0, 0) for none
	CellStruct * FoundationOutside = nullptr; // +0xED4  YRpp's name: the cells around the footprint, ended by (0x7FFF, 0x7FFF) (ReadINI 0x45FE50 points it into the table at 0x89D368)
	int field_ED8 = 0;                   // +0xED8  YRpp's name: its low byte is the facing a finished building is turned to (Mission_Construction)
	int DeployFacing = 0;                // +0xEDC
	int Power = 0;                       // +0xEE0  power produced (YRpp: PowerBonus)
	int Drain = 0;                       // +0xEE4  power consumed (YRpp: PowerDrain)
	int ExtraPowerBonus = 0;             // +0xEE8
	int ExtraPowerDrain = 0;             // +0xEEC
	Foundation Shape = Foundation::_1x1; // +0xEF0  YRpp: Foundation
	int Height = 0;                      // +0xEF4  in levels
	int OccupyHeight = 0;                // +0xEF8  in levels: how far up the screen it hides what stands behind it
	int MidPoint = 0;                    // +0xEFC
	int DoorStages = 0;                  // +0xF00  frames of DoorAnim per look (healthy, damaged)
	BuildingAnimFrame BuildingAnimFrame[6] = {}; // +0xF04  one per BState
	BuildingAnimData BuildingAnim[21] = {}; // +0xF4C  one per BuildingAnimSlot
	int Upgrades = 0;                    // +0x14E0  how many upgrades the type takes
	SHPStruct * DeployingAnim = nullptr; // +0x14E4  drawn instead of the shape while a unit drives out
	bool DeployingAnimLoaded = false;    // +0x14E8  the shape is the type's own, to free
	SHPStruct * UnderDoorAnim = nullptr; // +0x14EC  what shows under the open door
	bool UnderDoorAnimLoaded = false;    // +0x14F0
	SHPStruct * Rubble = nullptr;        // +0x14F4  the shape of what a destroyed building leaves
	bool RubbleLoaded = false;           // +0x14F8
	SHPStruct * RoofDeployingAnim = nullptr;  // +0x14FC  the same two for a unit leaving through the roof
	bool RoofDeployingAnimLoaded = false;     // +0x1500
	SHPStruct * UnderRoofDoorAnim = nullptr;  // +0x1504
	bool UnderRoofDoorAnimLoaded = false;     // +0x1508
	SHPStruct * DoorAnim = nullptr;      // +0x150C  the door drawn opening and closing while a unit drives out
	SHPStruct * SpecialZOverlay = nullptr; // +0x1510
	int SpecialZOverlayZAdjust = 0;      // +0x1514
	SHPStruct * BibShape = nullptr;      // +0x1518  the picture of the building's bib
	bool BibShapeLoaded = false;         // +0x151C
	int NormalZAdjust = 0;               // +0x1520  added to the depth the shape is drawn at
	int AntiAirValue = 0;                // +0x1524
	int AntiArmorValue = 0;              // +0x1528
	int AntiInfantryValue = 0;           // +0x152C
	Point2D ZShapePointMove{};           // +0x1530  moves the depth shape under the picture
	RectangleStruct ImageBounds{0, 0, 0, 0}; // +0x1538  (?) what GetImageBounds worked out; all zero until then
	short ExtraLight = 0;                // +0x1548  added to the cell's light when the building is drawn
	bool TogglePower = false;            // +0x154A
	bool HasSpotlight = false;           // +0x154B
	bool IsTemple = false;               // +0x154C
	bool IsPlug = false;                 // +0x154D
	bool BaseNormal = false;             // +0x154F other buildings may be placed next to it
	bool EligibileForAllyBuilding = false; // +0x1550 YRpp's spelling; allies may build next to it
	bool EligibleForDelayKill = false;   // +0x1551 a delay-kill (C4-style) warhead leaves it at 1 strength with C4Timer running (TechnoClass::ReceiveDamage)
	bool NeedsEngineer = false;          // +0x1552 dead until an engineer walks in (BuildingClass::HasEngineer)
	int CaptureEvaEvent = -1;            // +0x1554 the announcement played to the player who takes it (-1: none)
	int ProduceCashStartup = 0;          // +0x1558 the cash its first owner after a neutral one is paid
	bool HoverPad = false;               // +0x154E a pad that comes with an aircraft ([General] PadAircraft)
	int ProduceCashAmount = 0;           // +0x155C YRpp's name
	int ProduceCashDelay = 0;            // +0x1560 frames between the cash it produces (0: none)
	int InfantryGainSelfHeal = 0;        // +0x1564 the steps of self-healing the owner's infantry gains
	int UnitsGainSelfHeal = 0;           // +0x1568 the same for vehicles
	int RefinerySmokeFrames = 0;         // +0x156C YRpp's name; the INI constructor sets 0x19
	bool Bib = false;                    // +0x1570 has a bib row below the footprint
	bool Wall = false;                   // +0x1571 placed as its ToOverlay
	bool Capturable = false;             // +0x1572 an engineer may take it
	bool Powered = false;                // +0x1573 stops working without power
	bool PoweredSpecial = false;         // +0x1574 stops working during a power blackout or drain
	bool Overpowerable = false;          // +0x1575
	bool Spyable = false;                // +0x1576 a spy may walk in
	bool CanC4 = false;                  // +0x1577
	bool WantsExtraSpace = false;        // +0x1578 YRpp's name
	bool Unsellable = false;             // +0x1579
	bool ClickRepairable = false;        // +0x157A the player may toggle repair on it
	bool CanBeOccupied = false;          // +0x157B infantry may garrison it
	bool CanOccupyFire = false;          // +0x157C the garrison may fire
	int MaxNumberOccupants = 0;          // +0x1580
	bool ShowOccupantPips = false;       // +0x1584
	Point2D MuzzleFlash[10] = {};        // +0x1588  where each occupant's shots show, in pixels from the building's corner
	Point2D DamageFireOffset[8] = {};    // +0x15D8
	Point2D QueueingCell{};              // +0x1618 YRpp's name
	int NumberImpassableRows = 0;        // +0x1620  how many columns of the footprint block; -1: all
	Point2D RemoveOccupy[8] = {};        // +0x1624 cells taken out of the hiding footprint (MapClass::AddContentAt)
	Point2D AddOccupy[8] = {};           // +0x1664 cells added to it
	bool Radar = false;                  // +0x16A4  gives its owner the radar
	bool SpySat = false;                 // +0x16A5
	bool ChargeAnim = false;             // +0x16A6
	bool IsAnimDelayedFire = false;      // +0x16A7
	bool SiloDamage = false;             // +0x16A8  shows the house's ore storage in its damage frames
	bool UnitRepair = false;             // +0x16A9
	bool UnitReload = false;             // +0x16AA  rearms aircraft (BuildingClass::ReceiveCommand)
	bool Bunker = false;                 // +0x16AB
	bool Cloning = false;                // +0x16AC
	bool Grinding = false;               // +0x16AD
	bool UnitAbsorb = false;             // +0x16AE  a vehicle inside powers it (bio reactor)
	bool InfantryAbsorb = false;         // +0x16AF
	bool SecretLab = false;              // +0x16B0
	bool DoubleThick = false;            // +0x16B1  YRpp's name; TechnoClass::DrawObject draws such a building with the depth flags 6 instead of 4
	bool Flat = false;                   // +0x16B2
	bool DockUnload = false;             // +0x16B3  a harvester docks to unload (an ore refinery)
	bool Recoilless = false;             // +0x16B4
	bool HasStupidGuardMode = false;     // +0x16B5 YRpp's name; the INI constructor sets it
	bool BridgeRepairHut = false;        // +0x16B6  an Immune one takes no damage at all (BuildingClass::ReceiveDamage)
	bool Gate = false;                   // +0x16B7
	bool SAM = false;                    // +0x16B8
	bool ConstructionYard = false;       // +0x16B9
	bool NukeSilo = false;               // +0x16BA
	bool Refinery = false;               // +0x16BB
	bool Weeder = false;                 // +0x16BC
	bool WeaponsFactory = false;         // +0x16BD
	bool LaserFencePost = false;         // +0x16BE
	bool LaserFence = false;             // +0x16BF
	bool FirestormWall = false;          // +0x16C0
	bool Hospital = false;               // +0x16C1  infantry walk in to be healed
	bool Armory = false;                 // +0x16C2  infantry walk in to gain experience
	bool EMPulseCannon = false;          // +0x16C3  fires only when told to (no attack cursor, no fire)
	bool TickTank = false;               // +0x16C4
	bool TurretAnimIsVoxel = false;      // +0x16C5
	bool BarrelAnimIsVoxel = false;      // +0x16C6
	bool CloakGenerator = false;         // +0x16C7
	bool SensorArray = false;            // +0x16C8
	bool ICBMLauncher = false;           // +0x16C9 YRpp's name
	bool Artillary = false;              // +0x16CA YRpp's spelling
	bool Helipad = false;                // +0x16CB
	bool OrePurifier = false;            // +0x16CC
	bool FactoryPlant = false;           // +0x16CD  owning it scales the house's costs by the five bonuses below
	float InfantryCostBonus = 1.0f;      // +0x16D0  (HouseClass::CalculateCostMultipliers multiplies them up)
	float UnitsCostBonus = 1.0f;         // +0x16D4
	float AircraftCostBonus = 1.0f;      // +0x16D8
	float BuildingsCostBonus = 1.0f;     // +0x16DC
	float DefensesCostBonus = 1.0f;      // +0x16E0
	// YRpp's names: the building counts as the Allied, Soviet or Yuri
	// barracks for the jumpjet locomotor's barracks test.
	bool GDIBarracks = false;            // +0x16E4
	bool NODBarracks = false;            // +0x16E5
	bool YuriBarracks = false;           // +0x16E6
	float ChargedAnimTime = 999.0f;      // +0x16E8  minutes of charge left at which the superweapon anims switch (UpdateAnimations); above 990 never
	int DelayedFireDelay = 0;            // +0x16EC
	int SuperWeapon = -1;                // +0x16F0  the superweapon type the building grants, -1 for none
	int SuperWeapon2 = -1;               // +0x16F4  a second one
	int GateStages = 0;                  // +0x16F8
	int PowersUpToLevel = 0;             // +0x16FC  the level an upgrade brings its building to; -1: the next
	bool DamagedDoor = false;            // +0x1700  the door has a damaged set of DoorStages frames after the first
	bool InvisibleInGame = false;        // +0x1701
	bool TerrainPalette = false;         // +0x1702  YRpp's name; DrawObject draws such a building through its cell's light convert and terrain light
	bool PlaceAnywhere = false;          // +0x1703  YRpp's name; CanPlaceHere answers yes at once
	bool ExtraDamageStage = false;       // +0x1704
	bool AIBuildThis = false;            // +0x1705  YRpp's name; a computer house may put it in its base plan (HouseClass::GenerateBaseNodes)
	bool IsBaseDefense = false;          // +0x1706  YRpp's name; HouseClass::ForgetBaseNode drops such a building's node in a multiplayer game
	unsigned char CloakRadiusInCells = 0; // +0x1707  BuildingClass::SensorArrayDeactivate reads it sign-extended as its radius
	bool ConcentricRadialIndicator = false; // +0x1708  the range ring pulses (BuildingClass::DrawRadialIndicator)
	int PsychicDetectionRadius = 0;      // +0x170C
	// (?) The factor the voxel barrel is scaled by
	// (GetVoxelBarrelOffsetMatrix); named by behavior.
	double VoxelBarrelScale = 0.0;       // +0x1728
	// YRpp gives the file 0x1C bytes, over the scale above; the checksum
	// reads the scale as a double at +0x1728, so 0x14 here.
	char VoxelBarrelFile[0x14] = {};     // +0x1714
	CoordStruct VoxelBarrelOffsetToPitchPivotPoint{};    // +0x1730
	CoordStruct VoxelBarrelOffsetToRotatePivotPoint{};   // +0x173C
	CoordStruct VoxelBarrelOffsetToBuildingPivotPoint{}; // +0x1748
	CoordStruct VoxelBarrelOffsetToBarrelEnd{};          // +0x1754  where a shot leaves the barrel (BuildingClass::GetBarrelEndCoords)
	int BarrelStartPitch = 0;            // +0x1710  its low byte is the high byte of the barrel's first facing
	bool DemandLoad = false;             // +0x1760 the shape is read from its file when first asked for
	bool DemandLoadBuildup = false;      // +0x1761 the build-up shape likewise
	bool FreeBuildup = false;            // +0x1762 the build-up shape may be freed after use
	bool IsThreatRatingNode = false;     // +0x1763
	bool PrimaryFireDualOffset = false;  // +0x1764  PrimaryFirePixelOffset is added to the turret's FLH, not the corner
	bool ProtectWithWall = false;        // +0x1765 YRpp's name
	bool CanHideThings = false;          // +0x1766 tall enough to hide what stands behind it
	bool CrateBeneath = false;           // +0x1767 a crate is left where it stood (BuildingClass::AfterDestruction)
	bool LeaveRubble = false;            // +0x1768
	bool CrateBeneathIsMoney = false;    // +0x1769 that crate holds money
	char TheaterSpecificID[0x13] = {};   // +0x176A the shape file's name for the scenario's theater
	int NumberOfDocks = 0;               // +0x1780
	VectorClass<CoordStruct> DockingOffsets; // +0x1784  where each dock's visitor stands, from the centre (Items +0x1788)

	// Frees the build-up shape when FreeBuildup allows it.
	void ClearBuildUp();

	// Slot 48 (+0xC0), the class's own last slot: the build-up shape,
	// read on demand. With no Buildup yet, DemandLoadBuildup set and a
	// BuildupFile, the file "<BuildupFile>.SHP" with the theater's letter
	// (ImageName_SetTheaterLetter, the scenario's theater) is read whole;
	// when that gives nothing, the generic name. A shape read this way is
	// marked BuildupLoaded and sets the build-up state's frames
	// (BuildingAnimFrame[0]): from 0, half the shape's frames (a Gate:
	// GateStages + 1), each shown [General] BuildupTime * 900 / count
	// frames (1 without frames).
	virtual SHPStruct * LoadBuildup();

	// Slot 39 (+0x9C): the shape, read on demand. With no Image yet and
	// DemandLoad set, the file TheaterSpecificID names is read whole
	// (CCFileClass, FileClass::ReadWholeFile); when that gives nothing the
	// generic name is tried (ImageName_SetGenericLetter). A shape read
	// this way is the type's own (ImageAllocated). An empty
	// TheaterSpecificID reads nothing. The original is not const; the
	// base's slot is declared const, hence the cast in the body.
	SHPStruct * GetImage() const override;

	// (?) The shape and frame of the rubble the building leaves: with
	// LeaveRubble and an `image` to fill, the Rubble shape at frame 0;
	// without a Rubble shape the type's own shape (GetImage, written to
	// `image` even when the answer is no) at frame 3, provided half its
	// frames are more than 3. False otherwise, and then `frame` is not
	// written. Named by behavior.
	bool GetRubbleImage(SHPStruct ** image, int * frame);

	// (?) The rectangle the type's pictures cover, relative to the middle
	// of the image's frame area: the union (Drawing::Union, with its extra
	// pixel) of every frame of the image (slot 39), of every frame of the
	// build-up shape (slot 48; read for the occasion and freed again when
	// FreeBuildup allows and the type had none in memory) and of the bib's
	// first frame, moved left and up by half the image's Width and Height.
	// Worked out once and kept in ImageBounds; an all-zero result is
	// worked out again next time, and a type without an image answers
	// the zero rectangle. Named by behavior. Returns `result`.
	RectangleStruct * GetImageBounds(RectangleStruct * result);

	// Slot 35 (+0x8C): a new building of the type for `owner` (operator
	// new and BuildingClass's constructor); null when out of memory, and
	// while BuildingClass still has slots without a body (GameNew).
	ObjectClass * CreateObject(HouseClass * owner) override;

	// Slot 32 (+0x80): a new building of the type for `owner` put on the
	// map at the centre of `mapCoords` (its Unlimbo, facing 0); whether
	// that worked, false when no building was made.
	bool SpawnAtMapCoords(CellStruct * mapCoords, HouseClass * owner) override;

	// (?) Each frees one of the type's shapes when the type read it for
	// itself (its Loaded flag): the pointer is cleared and the flag with
	// it. Named by behavior.
	void FreeBibShape();
	void FreeDeployingAnim();
	void FreeUnderDoorAnim();
	void FreeRubble();
	void FreeRoofDeployingAnim();
	void FreeUnderRoofDoorAnim();

	// (?) DeployFacing. Named by behavior.
	int GetDeployFacing() const;

	// Slot 30 (+0x78): the extent in pixels for redrawing: the width of
	// the image's first frame (slot 39, SHPStruct::GetFrameBounds) both
	// ways and its height upward; all zero without an image.
	CoordStruct * vt_entry_78(CoordStruct * result) const override;

	// Slot 29 (+0x74): how many pips fit under the building: 60 pixels a
	// cell of foundation width, 8 a pip. A type that shows ore (PipScale
	// 2) at most its Storage (a Weeder: [General] WeedCapacity), none for
	// a negative amount; one that shows power (PipScale 4) the full row;
	// anything else TechnoTypeClass's answer.
	int GetPipMax() const override;

	// (?) The index in Array of the type whose Name (the display name)
	// is `name`, compared without case; -1 for none or null. Named by
	// behavior.
	static int FindIndexByName(char const * name);

	// (?) Nothing: an empty function the one-time startup (0x531680) calls
	// among the type classes' one-time loaders (after the first of
	// ObjectTypeClass's, 0x5F76B0). Named by its place there.
	static void One_Time();

	// (?) Reads the depth shape BUILDNGZ.SHA (MixFileClass::Retrieve) into
	// BuildingClass::BuildingZShape, once, and takes 0x41 off every pixel
	// of its first frame that is not 0. Named by behavior.
	static void LoadBuildingZShape();

	// (?) The cloak generators' mask and the ToTile= tiles made again (a
	// static): when some type has a CloakRadiusInCells above 0 (the
	// largest, signed), the old BuildingClass::CloakMask is deleted and a
	// new square BSurface made, one byte a pixel, the largest radius plus
	// 16 pixels wide; then each type reads ToTile= from its rules section
	// (CCINIClass::INI_Rules, 60 bytes, no default) and takes that tile
	// (IsometricTileTypeClass::FindIndex) when the index lies in the tile
	// array, keeping its ToTile otherwise. Named by behavior; a loaded game
	// calls it.
	static void Init_Cloak_And_ToTile();

	// (?) The cells around the footprint of the type's Shape
	// (FoundationOutsideCells): the 3x3 refinery's are the 3x3 list.
	// Unchecked for a shape past the lists. Nothing calls it (ReadINI
	// reads the table itself). Named by behavior.
	CellStruct * GetOutsideCells() const;

	// (?) The largest Drain of the types in `types` (a __thiscall on the
	// list), 0 for none or none above 0. Nothing calls it. Named by
	// behavior.
	static int MaxDrain(DynamicVectorClass<BuildingTypeClass *> const & types);

	// (?) Every type's art for `theater` (in ECX; a static): the depth
	// shape (LoadBuildingZShape), POWEROFF.SHP and WRENCH.SHP into
	// BuildingClass::PowerOffShape and WrenchShape (MixFileClass::
	// Retrieve, false). Then each type: a Theater one fetches its shape
	// ("<ImageFile>.<the theater's extension>") unless DemandLoad, when it
	// frees one of its own instead, and its build-up shape (BuildupFile
	// likewise) unless DemandLoadBuildup, likewise; with a build-up shape
	// the first state's animation (BuildingAnimFrame[0]) starts at 0 and
	// counts its frames, each 75 / frames long (1 for no frames). A
	// NewTheater one frees the DemandLoad shapes it owns and runs LoadArt
	// for `theater`. With any type the cloak mask is made as in
	// Init_Cloak_And_ToTile when the largest CloakRadiusInCells is not 0.
	// Quirk kept: a Theater shape held before is dropped, not freed. An
	// index outside the six theaters has no extension here. Named by
	// behavior.
	static void Init(int theater);

	// (?) The ToTile= tiles alone, as Init_Cloak_And_ToTile reads them:
	// each type reads ToTile= from its rules section (CCINIClass::
	// INI_Rules, 60 bytes, no default) and takes that tile when its index
	// (IsometricTileTypeClass::FindIndex) lies in the tile array, keeping
	// its ToTile otherwise. The scenario start (0x686B20) calls it. Named
	// by behavior.
	static void Init_ToTile();

	// (?) GetRubbleImage for the damaged look: without a Rubble shape the
	// type's own shape at half its frames plus 3, provided half its
	// frames are more than 3. Quirk kept: with a Rubble shape, the shape
	// and its middle frame are written and the answer is still false.
	// Named by behavior.
	bool GetDamagedRubbleImage(SHPStruct ** image, int * frame);

	// Slot 27 (+0x6C): `source` put on the ground: X and Y as given, Z the
	// map's height there (MapClass::GetZPos).
	CoordStruct * vt_entry_6C(CoordStruct * dest, CoordStruct * source) const override;

	// Footprint size in cells. YRpp declares both as short; the executable
	// returns a word.
	int GetFoundationWidth() const;
	int GetFoundationHeight(bool includeBib) const;

	// Slot 36 (+0x90): the footprint's cell offsets, or a one-entry list
	// holding only the (0x7FFF, 0x7FFF) terminator when the type has none.
	CellStruct * GetFoundationData(bool includeBib) const override;

	// (?) Named by behavior: makes room to place this type with its
	// foundation (slot 36, with the bib) at `cell` for `owner`. Each
	// foundation cell on the map is looked at: an overlay there (but the
	// wall tower's own wall, overlay 2, for the rules' WallTower) or a tree
	// is in the way (2 at once); of what stands there only the first object
	// counts, and only when it is a techno: a building must be able to
	// take this type as an upgrade (BuildingClass::CanTakeUpgrade), any
	// other techno must be an ally's foot (else 2); such a foot has the
	// cell's content scattered (CellClass::ScatterContent toward the zero
	// coordinate, ignoring missions and destinations) unless it heads for
	// a cell other than the one it stands in. 0 for the zero cell, then 1
	// when an ally's foot was found in the way, else 0.
	int FlushForPlacement(CellStruct const * cell, HouseClass * owner) const;

	// (?) BuildingAnimFrame[state] set to `start`, `count` and `duration`
	// (no bound on `state`). No caller in the executable. Named by
	// behavior.
	void SetAnimFrame(int state, int start, int count, int duration);

	// Slot 33 (+0x84): TechnoTypeClass's cost; when this is the first dock
	// of the first [General] PadAircraft and SeparateAircraft is off, plus
	// half the sum (truncated) of the costs of the second and the first
	// pad aircraft; plus the FreeUnit's cost, the total then held at zero
	// or more. The pad aircraft and the first one's dock are read
	// unchecked, as in the original (FIX BuildingTypeCostPadAircraftBound
	// skips the addition without them).
	int GetActualCost(HouseClass * house) const override;

	// Slot 43 (+0xAC): the Cost key less what GetActualCost adds: half the
	// two pad aircraft's Cost for their first dock (SeparateAircraft off),
	// and the FreeUnit's Cost, the result then held at zero or more.
	int GetCost() const override;

	// The size of the building in leptons: the foundation's width and
	// height in cells times 256, and Height levels times LevelHeight. Slot
	// 31 (+0x7C) of ObjectTypeClass's vtable (Dimension2 in YRpp); a plain
	// method here for the same reason.
	CoordStruct * Dimension2(CoordStruct * result) const override;

	// Slot 42 (+0xA8), YRpp's name: whether a building of the type may be
	// put at `cell` for `owner`: always for a PlaceAnywhere type, otherwise
	// TechnoTypeClass's answer (0x716150, called directly).
	virtual bool CanPlaceHere(CellStruct * cell, HouseClass * owner) const;

	// A one-cell building that unpacks into a vehicle (a deployed tank).
	bool IsVehicle() const;

	// (?) Whether a building of the type may deploy or unload (asked by
	// TechnoClass::CanDeploySlashUnload): never (xor al, al). Named by
	// behavior.
	// gamemd 0x465D30 BuildingTypeClass::CanDeploySlashUnload() const (?)
	bool CanDeploySlashUnload() const { return false; }

	// The index in BuildingTypeClass::Array of the type with this ID
	// (case-insensitive), or -1 (also for a null ID).
	static int FindIndex(char const * id);

	// All building types: the DynamicVectorClass<BuildingTypeClass*> at
	// 0xA83C68. ArrayItems and ArrayCount are references into it, kept for
	// the code written against the pair.
	static DynamicVectorClass<BuildingTypeClass *> Array; // 0xA83C68
	static BuildingTypeClass **& ArrayItems; // 0xA83C6C
	static int & ArrayCount;                 // 0xA83C78
};
