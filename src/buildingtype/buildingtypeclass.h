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
// their original offsets. The INI constructor is not converted yet (MERGE);
// the default constructor is the loading path (see AbstractTypeClass()).
class BuildingTypeClass : public TechnoTypeClass
{
public:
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
	long GetClassID(ClassID * id) const override;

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
	int BuildCat = 0;                    // +0xE08  YRpp BuildCat: 5 is Combat (a defense)
	OverlayTypeClass * ToOverlay = nullptr; // +0xE54  the overlay the building turns into (a wall)
	IsometricTileTypeClass * ToTile = nullptr; // +0xE58  the tile the building turns into
	UnitTypeClass * FreeUnit = nullptr;  // +0xEA0  the vehicle that comes with the building
	char PowersUpBuilding[0x18] = {};    // +0xE88  the ID of the building this one is an upgrade of (the PowersUpBuilding key, read at 0x45FE50); empty for an ordinary building
	InfantryTypeClass * SecretInfantry = nullptr; // +0xEA4  what a secret lab of this type gives (BuildingClass::GetSecretProduction): an infantry,
	UnitTypeClass * SecretUnit = nullptr;         // +0xEA8  else a vehicle,
	BuildingTypeClass * SecretBuilding = nullptr; // +0xEAC  else a building
	int Adjacent = 0;                    // +0xEB4  how far from a base the building may be placed
	AbstractType Factory = AbstractType::None; // +0xEB8  the kind of object it produces
	CoordStruct TargetCoordOffset{};     // +0xEBC  added to the position for shots at it
	CoordStruct ExitCoord{};             // +0xEC8  where produced units appear, relative to the position; (0, 0, 0) for none
	int Power = 0;                       // +0xEE0  power produced (YRpp: PowerBonus)
	int Drain = 0;                       // +0xEE4  power consumed (YRpp: PowerDrain)
	int ExtraPowerBonus = 0;             // +0xEE8
	int ExtraPowerDrain = 0;             // +0xEEC
	Foundation Shape = Foundation::_1x1; // +0xEF0  YRpp: Foundation
	int Height = 0;                      // +0xEF4  in levels
	int OccupyHeight = 0;                // +0xEF8  in levels: how far up the screen it hides what stands behind it
	BuildingAnimFrame BuildingAnimFrame[6] = {}; // +0xF04  one per BState
	BuildingAnimData BuildingAnim[21] = {}; // +0xF4C  one per BuildingAnimSlot
	SHPStruct * Rubble = nullptr;        // +0x14F4  the shape of what a destroyed building leaves
	SHPStruct * BibShape = nullptr;      // +0x1518  the picture of the building's bib
	int AntiAirValue = 0;                // +0x1524
	int AntiArmorValue = 0;              // +0x1528
	int AntiInfantryValue = 0;           // +0x152C
	bool HasSpotlight = false;           // +0x154B
	bool BaseNormal = false;             // +0x154F other buildings may be placed next to it
	bool EligibileForAllyBuilding = false; // +0x1550 YRpp's spelling; allies may build next to it
	bool NeedsEngineer = false;          // +0x1552 dead until an engineer walks in (BuildingClass::HasEngineer)
	bool Bib = false;                    // +0x1570 has a bib row below the footprint
	bool Capturable = false;             // +0x1572 an engineer may take it
	bool Powered = false;                // +0x1573 stops working without power
	bool PoweredSpecial = false;         // +0x1574 stops working during a power blackout or drain
	bool Overpowerable = false;          // +0x1575
	bool Spyable = false;                // +0x1576 a spy may walk in
	bool CanC4 = false;                  // +0x1577
	bool Unsellable = false;             // +0x1579
	bool ClickRepairable = false;        // +0x157A the player may toggle repair on it
	bool CanBeOccupied = false;          // +0x157B infantry may garrison it
	bool CanOccupyFire = false;          // +0x157C the garrison may fire
	int MaxNumberOccupants = 0;          // +0x1580
	Point2D RemoveOccupy[8] = {};        // +0x1624 cells taken out of the hiding footprint (MapClass::AddContentAt)
	Point2D AddOccupy[8] = {};           // +0x1664 cells added to it
	bool SiloDamage = false;             // +0x16A8  shows the house's ore storage in its damage frames
	bool UnitRepair = false;             // +0x16A9
	bool Bunker = false;                 // +0x16AB
	bool Cloning = false;                // +0x16AC
	bool UnitAbsorb = false;             // +0x16AE  a vehicle inside powers it (bio reactor)
	bool InfantryAbsorb = false;         // +0x16AF
	bool SecretLab = false;              // +0x16B0
	bool Gate = false;                   // +0x16B7
	bool ConstructionYard = false;       // +0x16B9
	bool Refinery = false;               // +0x16BB
	bool WeaponsFactory = false;         // +0x16BD
	bool LaserFencePost = false;         // +0x16BE
	bool LaserFence = false;             // +0x16BF
	bool FirestormWall = false;          // +0x16C0
	bool TickTank = false;               // +0x16C4
	bool TurretAnimIsVoxel = false;      // +0x16C5
	bool Artillary = false;              // +0x16CA YRpp's spelling
	bool Helipad = false;                // +0x16CB
	bool OrePurifier = false;            // +0x16CC
	bool FactoryPlant = false;           // +0x16CD  owning it scales the house's costs by the five bonuses below
	float InfantryCostBonus = 1.0f;      // +0x16D0  (HouseClass::CalculateCostMultipliers multiplies them up)
	float UnitsCostBonus = 1.0f;         // +0x16D4
	float AircraftCostBonus = 1.0f;      // +0x16D8
	float BuildingsCostBonus = 1.0f;     // +0x16DC
	float DefensesCostBonus = 1.0f;      // +0x16E0
	int SuperWeapon = -1;                // +0x16F0  the superweapon type the building grants, -1 for none
	int SuperWeapon2 = -1;               // +0x16F4  a second one
	int GateStages = 0;                  // +0x16F8
	bool InvisibleInGame = false;        // +0x1701
	unsigned char CloakRadiusInCells = 0; // +0x1707  BuildingClass::SensorArrayDeactivate reads it sign-extended as its radius
	bool DemandLoad = false;             // +0x1760 the shape is read from its file when first asked for
	bool DemandLoadBuildup = false;      // +0x1761 the build-up shape likewise
	bool FreeBuildup = false;            // +0x1762 the build-up shape may be freed after use
	bool CanHideThings = false;          // +0x1766 tall enough to hide what stands behind it
	bool LeaveRubble = false;            // +0x1768
	char TheaterSpecificID[0x13] = {};   // +0x176A the shape file's name for the scenario's theater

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

	// Footprint size in cells. YRpp declares both as short; the executable
	// returns a word.
	int GetFoundationWidth() const;
	int GetFoundationHeight(bool includeBib) const;

	// Slot 36 (+0x90): the footprint's cell offsets, or a one-entry list
	// holding only the (0x7FFF, 0x7FFF) terminator when the type has none.
	CellStruct * GetFoundationData(bool includeBib) const override;

	// Slot 33 (+0x84): TechnoTypeClass's cost; when this is the first dock
	// of the first [General] PadAircraft and SeparateAircraft is off, plus
	// half the sum (truncated) of the costs of the second and the first
	// pad aircraft; plus the FreeUnit's cost, the total then held at zero
	// or more. The original reads the pad aircraft unchecked; here a
	// missing aircraft or dock skips that addition.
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

	// A one-cell building that unpacks into a vehicle (a deployed tank).
	bool IsVehicle() const;

	// The index in BuildingTypeClass::Array of the type with this ID
	// (case-insensitive), or -1 (also for a null ID).
	static int FindIndex(char const * id);

	// All building types: the DynamicVectorClass<BuildingTypeClass*> at
	// 0xA83C68. ArrayItems and ArrayCount are references into it, kept for
	// the code written against the pair.
	static DynamicVectorClass<BuildingTypeClass *> Array;
	static BuildingTypeClass **& ArrayItems; // 0xA83C6C
	static int & ArrayCount;                 // 0xA83C78
};
