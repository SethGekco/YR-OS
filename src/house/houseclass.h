#pragma once

#include "platform/systemcall.h"
#include "abstract/abstractclass.h"
#include "base/baseclass.h"
#include "house/dropshipstruct.h"
#include "house/unittrackerclass.h"
#include "runtime/storageclass.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"
#include "session/sessionclass.h"

class AnimClass;
class ApplicationClass;
class BuildingClass;
class CCINIClass;
class BuildingTypeClass;
class BulletClass;
class FactoryClass;
class HouseClass;
class HouseTypeClass;
class ObjectClass;
class SuperClass;
class TagClass;
class TeamTypeClass;
class TechnoClass;
class TechnoTypeClass;
class UnitClass;
class WaypointPathClass;
struct WaypointClass;
struct IConnectionPoint;
struct IEnumConnectionPoints;

// The outside AI's interface (IAIHouse, {96F02EC4-6FE8-11D1-B6FD-
// 00A024DDAFD1}) as far as the game calls it: IUnknown's three slots (the
// destructor releases it through slot 2) and YRpp's two of its own
// (HouseClass::Update calls AI every frame). Nothing in the game makes one.
// Each slot is __stdcall, as every COM method is (OPENYR_SYSTEM_CALL).
struct OPENYR_NOVTABLE IAIHouse
{
	virtual long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) = 0; // +0x00
	virtual unsigned long OPENYR_SYSTEM_CALL AddRef() = 0;                                       // +0x04
	virtual unsigned long OPENYR_SYSTEM_CALL Release() = 0;                                      // +0x08
	virtual void OPENYR_SYSTEM_CALL Link_House(void * house) const = 0;                          // +0x0C  YRpp's name
	virtual void OPENYR_SYSTEM_CALL AI(int * result) = 0;                                        // +0x10  YRpp's name; Update passes a zeroed int

protected:
	~IAIHouse() = default;
};
enum class Mission : int; // mission/missioncontrolclass.h

// The automation interfaces a house has besides AbstractClass's, its bases
// at +0x24, +0x28 and +0x2C as in the executable (RTTI). Every slot is
// __stdcall with the interface pointer for `this` (OPENYR_SYSTEM_CALL) and
// pure here; HouseClass's bodies fill them (house/housecom.cpp and the
// other house files). Slot names are YRpp's.
//
// IHouse ({941582E0-86DA-11D1-B706-00A024DDAFD1}), vtable 0x7EA834.
struct OPENYR_NOVTABLE IHouse : public COM::IUnknown
{
	virtual long OPENYR_SYSTEM_CALL ID_Number() const = 0;                          // +0x0C
	virtual WideChar * OPENYR_SYSTEM_CALL Name() const = 0;                         // +0x10  a BSTR
	virtual ApplicationClass * OPENYR_SYSTEM_CALL Get_Application() const = 0;      // +0x14  the IApplication
	virtual long OPENYR_SYSTEM_CALL Available_Money() const = 0;                    // +0x18
	virtual long OPENYR_SYSTEM_CALL Available_Storage() const = 0;                  // +0x1C
	virtual long OPENYR_SYSTEM_CALL Power_Output() const = 0;                       // +0x20
	virtual long OPENYR_SYSTEM_CALL Power_Drain() const = 0;                        // +0x24
	virtual long OPENYR_SYSTEM_CALL Category_Quantity(int category) const = 0;      // +0x28
	virtual long OPENYR_SYSTEM_CALL Category_Power(int category) const = 0;         // +0x2C
	virtual CellStruct * OPENYR_SYSTEM_CALL Base_Center(CellStruct * result) const = 0; // +0x30
	virtual long OPENYR_SYSTEM_CALL Fire_Sale() = 0;                                // +0x34
	virtual long OPENYR_SYSTEM_CALL All_To_Hunt() = 0;                              // +0x38
};

// IPublicHouse ({CAACF210-86E3-11D1-B706-00A024DDAFD1}), vtable 0x7EA80C.
// Its ID_Number and Name are IHouse's (the executable's entries are thunks
// into them: one override here fills both); its other three slots have
// bodies of their own in the executable, copies of IHouse's compiled for
// this interface's pointer, so they are other functions here (Public_ and
// IHouse's name; named by behavior).
struct OPENYR_NOVTABLE IPublicHouse : public COM::IUnknown
{
	virtual long OPENYR_SYSTEM_CALL ID_Number() const = 0;                                 // +0x0C
	virtual WideChar * OPENYR_SYSTEM_CALL Name() const = 0;                                // +0x10
	virtual long OPENYR_SYSTEM_CALL Public_Category_Quantity(int category) const = 0;      // +0x14
	virtual long OPENYR_SYSTEM_CALL Public_Category_Power(int category) const = 0;         // +0x18
	virtual CellStruct * OPENYR_SYSTEM_CALL Public_Base_Center(CellStruct * result) const = 0; // +0x1C
	virtual bool OPENYR_SYSTEM_CALL Is_Power_Satisfied() const = 0;                        // +0x20
};

namespace COM {

// IConnectionPointContainer ({B196B284-BAB4-101A-B69C-00AA00341D07}),
// vtable 0x7EA7F4. In the COM namespace, as IUnknown is (the system's own
// has the name).
struct OPENYR_NOVTABLE IConnectionPointContainer : public IUnknown
{
	virtual long OPENYR_SYSTEM_CALL EnumConnectionPoints(IEnumConnectionPoints ** out) const = 0;                        // +0x0C
	virtual long OPENYR_SYSTEM_CALL FindConnectionPoint(ClassID const & interfaceId, IConnectionPoint ** out) const = 0; // +0x10
};

} // namespace COM

// One entry of HouseClass::StartingUnits (YRpp StartingTechnoStruct): a
// unit the house started the game with and where it stood.
struct StartingTechnoStruct
{
	TechnoTypeClass * Unit;  // +0x00
	CellStruct Cell;         // +0x04
};

// What a zone of the base (HouseClass::ZoneInfos) is worth against each
// kind of attacker (YRpp ZoneInfoStruct).
struct ZoneInfoStruct
{
	int Aircraft = 0;  // +0x00
	int Armor = 0;     // +0x04
	int Infantry = 0;  // +0x08
};
static_assert(sizeof(ZoneInfoStruct) == 0xC);

// One entry of HouseClass::ScoutNodes (YRpp ScoutStruct).
struct ScoutStruct
{
	HouseClass * House;  // +0x00
	bool IsPreferred;    // +0x04
};

// Equality for DynamicVectorClass<ScoutStruct>::FindItemIndex.
inline bool operator==(ScoutStruct const & left, ScoutStruct const & right)
{
	return left.House == right.House && left.IsPreferred == right.IsPreferred;
}

// One entry of HouseClass::AngerNodes (YRpp AngerStruct): how much a house
// resents another.
struct AngerStruct
{
	HouseClass * House;  // +0x00
	int AngerLevel;      // +0x04
};

// Equality for DynamicVectorClass<AngerStruct>::FindItemIndex (YRpp defines
// it as a member); both fields must match.
inline bool operator==(AngerStruct const & left, AngerStruct const & right)
{
	return left.House == right.House && left.AngerLevel == right.AngerLevel;
}

// The vector members the executable has of its own for these two element
// types: SetCapacity builds every element as zeroes (the template's body
// leaves new storage raw). Defined in house/housevectors.cpp.
template<>
bool VectorClass<AngerStruct>::SetCapacity(int capacity, AngerStruct * items);
template<>
bool DynamicVectorClass<AngerStruct>::SetCapacity(int capacity, AngerStruct * items);
template<>
bool VectorClass<ScoutStruct>::SetCapacity(int capacity, ScoutStruct * items);
template<>
bool DynamicVectorClass<ScoutStruct>::SetCapacity(int capacity, ScoutStruct * items);
// And the (capacity, items) constructor builds every element as zeroes,
// in a new block and in the caller's buffer alike (0x5106E0, 0x510780).
template<>
VectorClass<AngerStruct>::VectorClass(int capacity, AngerStruct * items);
template<>
VectorClass<ScoutStruct>::VectorClass(int capacity, ScoutStruct * items);

// What HouseClass::CanBuild answers (YRpp CanBuildResult).
enum class CanBuildResult : int
{
	TemporarilyUnbuildable = -1,  // at its BuildLimit for now
	Unbuildable = 0,
	Buildable = 1,
};

// A player (YRpp HouseClass): an AbstractClass (0x24 bytes) followed by the
// house state. Only the fields the converted functions touch are declared,
// with their original offsets. The vtable (0x7EA8A0) has AbstractClass's
// 24 slots; the kind and the array index are written from it (MERGE: the
// other slots).
class HouseClass : public AbstractClass, public IHouse, public IPublicHouse, public COM::IConnectionPointContainer
{
public:
	// (?) One choice of the base-building code; only pointers to it are
	// held so far (the name is the one in its vector's vtable,
	// DynamicVectorClass<HouseClass::BuildChoiceClass*>).
	class BuildChoiceClass;

	// Slot 3 (+0x0C), IPersist: the class id
	// {D9D4A910-87C6-11D1-B707-00A024DDAFD1}; E_POINTER without `id`.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Not a game function: a blank house, every field its initializer (the
	// tests' houses).
	HouseClass() = default;

	// 0x4F54A0 (house/houseconstruct.cpp), the class factory's and the
	// scenario's constructor: every field its first value (the multipliers
	// 1.0, the timers started now, TechLevel 1, the AI ratios 100 and 75,
	// SideIndex from the type's side 0, 1 or 2, else -1); listed with the
	// five notification lists (type, factory, waypoint, tag, object) and,
	// with a type, given an anger and a scout node for every house there
	// is (and each of those one for it); appended to HouseClass::Array at
	// ArrayIndex; one superweapon per superweapon type; the type's ID as
	// PlainName and its UIName; the ten trackers sized to the type counts;
	// AttackTimer started for a random 450..1800 times Rules' AttackDelay;
	// and its connection point (unknown_1607C) made and listed in
	// WaypointPath.
	explicit HouseClass(HouseTypeClass * type);

	// Slot 11 (+0x2C): mov eax, 0xD.
	// gamemd 0x50E360 HouseClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::House; }

	// Slot 16 (+0x40): mov eax, [ecx+0x30].
	// gamemd 0x50E370 HouseClass::GetArrayIndex() const
	int GetArrayIndex() const override { return ArrayIndex; }

	// Slot 0 (+0x00), IUnknown: E_POINTER without `out`; `*out` is cleared,
	// then set to the object for IUnknown, IPersist or IPersistStream and
	// to the interface for IHouse (+0x24), IPublicHouse (+0x28) or
	// IConnectionPointContainer (+0x2C), with one more reference (through
	// the AddRef slot), answering 0; E_NOINTERFACE for any other id. Every
	// interface's entry is this one (the compiler's thunks). Quirk kept: a
	// house does not answer IRTTITypeInfo, which AbstractClass's body does.
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) override;

	// Slot 8's body (house/housedestructor.cpp): the death announced
	// (AbstractClass::AnnounceExpiredPointer, removed) and Type cleared;
	// the twelve planning paths and every superweapon deleted (slot 8),
	// the superweapons' list cleared; an outside AI released while a game
	// is on; the related tags deleted until none is left; the starting
	// units freed; each connection point released until it lets go; the
	// house taken out of the type, factory, waypoint, tag and object
	// notification lists, out of 0x89C374 and out of HouseClass::Array;
	// then the members' and AbstractClass's destructors.
	~HouseClass() override;

	// Slots 1 and 2 (+0x04, +0x08): the IUnknown reference count of every
	// interface; a house is never counted, both answer 1.
	unsigned long OPENYR_SYSTEM_CALL AddRef() override;
	unsigned long OPENYR_SYSTEM_CALL Release() override;

	// Slot 12 (+0x30): the object's size for saving, 0x160B8 bytes.
	// AbstractClass does not declare the slot yet.
	virtual int Size() const;

	// Slot 6 (+0x18), IPersistStream: the object image (Internal_Save),
	// then the base plan (BaseClass slot 1) and the twelve counters
	// (CounterClass's save), whose answers are not looked at; then, each
	// as a count and its entries, Supers, RelatedTags, AngerNodes and
	// ScoutNodes (8 bytes each), the eleven building lists from ConYards
	// to FactoryPlants and StartingUnits (each entry's type id, then its
	// cell's X and Y as 2 bytes each); a failed write ends it with its
	// answer. Last a word that says whether AIGeneral is set, whose answer
	// is the result.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 5 (+0x14), IPersistStream: what the house holds is let go first
	// (the eleven building lists cleared, the starting units freed, each
	// connection point released until it lets go, each superweapon
	// deleted); then the object image (Internal_Load), the loading
	// constructor (ConstructNoInit), the base plan (BaseClass slot 0) and
	// the twelve counters (CounterClass's load), whose answers are not
	// looked at; the pointers of the image are handed to the swizzle
	// manager, then the lists come back in Save's order, each a count and
	// its entries (a failed read ends the load with its answer). Last the
	// word that says whether an outside AI was saved: when it is not 0 the
	// AI is made from the stream (OleLoadFromStream for IAIHouse) and its
	// answer is the result; otherwise the word's read is.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// 0x4F5190, the loading constructor run over a loaded house: every list
	// (RelatedTags, the eleven building lists, StartingUnits, Supers,
	// AngerNodes, ScoutNodes, WaypointPath) constructed anew, empty with a
	// growth of 10 (what the image held is forgotten, nothing freed); the
	// repair timer started now with nothing left; the twelve counters'
	// and the base plan's loading constructors (0x49F9B0, 0x42F1E0); the
	// three drop ships constructed again.
	void ConstructNoInit();

	// Not game functions: the image of the 0x160B8 bytes (see
	// AbstractClass::Pack_Image). The vectors and counters go in with
	// their headers (vtable words zero, Items as an id), the base plan
	// with its own; Unpack_Image takes back everything but those headers.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	int ArrayIndex = -1;                 // +0x30   index in HouseClass::Array
	HouseTypeClass * Type = nullptr;     // +0x34
	DynamicVectorClass<TagClass *> RelatedTags;     // +0x38  the tags whose triggers name this house (YRpp's name)
	// The house's buildings by what they are for (YRpp's names; each a
	// list the building's Unlimbo / Limbo keep).
	DynamicVectorClass<BuildingClass *> ConYards;   // +0x50  its construction yards
	DynamicVectorClass<BuildingClass *> Buildings;  // +0x68  the house's placed buildings
	DynamicVectorClass<BuildingClass *> UnitRepairStations;  // +0x80
	DynamicVectorClass<BuildingClass *> Grinders;   // +0x98
	DynamicVectorClass<BuildingClass *> Absorbers;  // +0xB0
	DynamicVectorClass<BuildingClass *> Bunkers;    // +0xC8
	DynamicVectorClass<BuildingClass *> Occupiables;  // +0xE0
	DynamicVectorClass<BuildingClass *> CloningVats;  // +0xF8
	DynamicVectorClass<BuildingClass *> SecretLabs;     // +0x110  its secret labs (Count at +0x120); CanBuild asks each what it gives
	DynamicVectorClass<BuildingClass *> PsychicDetectionBuildings;  // +0x128
	DynamicVectorClass<BuildingClass *> FactoryPlants;  // +0x140  its buildings with FactoryPlant=yes (Items at +0x144, Count at +0x150)
	int CountResourceGatherers = 0;      // +0x158  owned technos of a ResourceGatherer type
	int CountResourceDestinations = 0;   // +0x15C  the same for ResourceDestination types
	int CountWarfactories = 0;           // +0x160  owned buildings of a WeaponsFactory type that is not Naval
	int InfantrySelfHeal = 0;            // +0x164  hospitals owned (steps of self-healing)
	int UnitsSelfHeal = 0;               // +0x168  the same for vehicles
	DynamicVectorClass<StartingTechnoStruct *> StartingUnits;  // +0x16C
	int AIDifficulty = 0;                // +0x184  YRpp AIDifficulty: 0 hard, 1 normal, 2 easy
	double FirepowerMultiplier = 1.0;    // +0x188
	double GroundspeedMultiplier = 1.0;  // +0x190
	double AirspeedMultiplier = 1.0;     // +0x198
	double ArmorMultiplier = 1.0;        // +0x1A0
	double ROFMultiplier = 1.0;          // +0x1A8
	double CostMultiplier = 1.0;         // +0x1B0
	double BuildTimeMultiplier = 1.0;    // +0x1B8
	double RepairDelay = 0.0;            // +0x1C0
	double BuildDelay = 0.0;             // +0x1C8
	int IQLevel = 0;                     // +0x1D0
	int TechLevel = 1;                   // +0x1D4  1 from the constructor; a type above it cannot be built
	unsigned AltAllies = 0;              // +0x1D8  YRpp's name: one bit per house ArrayIndex, kept only while a scenario is being set up (MakeAlly / MakeEnemy)
	int StartingCredits = 0;             // +0x1DC
	int StartingEdge = 0;                // +0x1E0  YRpp Edge: 0 north, 1 east, 2 south, 3 west
	int AIState_1E4 = 0;                 // +0x1E4  YRpp's name: a state word of the computer player
	int SideIndex = 0;                   // +0x1E8  YRpp SideIndex: the side the house plays as
	bool IsHumanPlayer = false;          // +0x1EC  controlled by a human (any computer)
	bool IsInPlayerControl = false;      // +0x1ED  controlled by the player at this computer
	bool Production = false;             // +0x1EE  YRpp: AI production has begun
	bool AutocreateAllowed = false;      // +0x1EF
	bool NodeLogic_1F0 = false;          // +0x1F0  YRpp's name: the building pick (0x4FE3E0) keeps a Naval node while it is set
	bool ShipYardConst_1F1 = false;      // +0x1F1  YRpp's name; UnitClass's deploy code (GotoClearSpot) reads and clears it
	bool AITriggersActive = false;       // +0x1F2
	bool AutoBaseBuilding = false;       // +0x1F3  YRpp's name: the AI builds its base by itself
	bool DiscoveredByPlayer = false;     // +0x1F4
	bool Defeated = false;               // +0x1F5
	bool IsGameOver = false;             // +0x1F6
	bool IsWinner = false;               // +0x1F7
	bool IsLoser = false;                // +0x1F8
	bool CiviliansEvacuated = false;     // +0x1F9  the CivEvac triggers' flag
	bool FirestormActive = false;        // +0x1FA  the firestorm defense is switched on
	bool HasThreatNode = false;          // +0x1FB
	bool RecheckTechTree = false;        // +0x1FC
	int IPAddress = 0;                   // +0x200  YRpp's name: the player's address, sent in the statistics packet (IPA?)
	int TournamentTeamID = 0;            // +0x204  YRpp's name: the tournament team (CID?)
	bool LostConnection = false;         // +0x208  YRpp's name: the player's connection was lost (NetQueue sets it)
	int SelectedPathIndex = 0;           // +0x20C  the planning path being edited
	WaypointPathClass * PlanningPaths[12] = {};  // +0x210  made on demand
	char Visionary = 0;                  // +0x240  YRpp's name ("exe says so"); TActionClass 0x6E0FE0 sets it
	bool MapIsClear = false;             // +0x241
	bool IsTiberiumShort = false;        // +0x242  YRpp's name: a computer house's ore harvesters keep to guard (UnitClass::Mission_Guard)
	bool HasBeenSpied = false;           // +0x243  YRpp's name; the constructor clears it, nothing converted reads it
	bool HasBeenThieved = false;         // +0x244  a thief entered something of this house
	bool Repairing = false;              // +0x245  YRpp's name; Update clears it once RepairTimer has run out
	bool IsBuiltSomething = false;       // +0x246  YRpp's name: RegisterJustBuilt sets it
	bool IsResigner = false;             // +0x247  YRpp's name: the player resigned (NetQueue sets it)
	bool IsGiverUpper = false;           // +0x248  YRpp's name: the house's player left the game (an Exit event, EventClass::Execute_DoList 0x64C380, sets it)
	bool AllToHunt = false;              // +0x249  YRpp's name: All_To_Hunt was run for this house
	bool IsParanoid = false;             // +0x24A  YRpp's name: AllyAIHouses sets it for every computer house
	bool IsToLook = false;               // +0x24B  YRpp's name; the player's house: Update clears it and has the map's sight worked out again
	int IQLevel2 = 0;                    // +0x24C  YRpp's name: a second IQ level beside the one at +0x1D0
	int AIMode = 0;                      // +0x250  YRpp enum AIMode
	DynamicVectorClass<SuperClass *> Supers;  // +0x254  one per superweapon type (Items at +0x258, Count at +0x264)
	int LastBuiltBuildingType = -1;      // +0x26C  type indexes of what the house built last, per kind
	int LastBuiltInfantryType = -1;      // +0x270
	int LastBuiltAircraftType = -1;      // +0x274
	int LastBuiltVehicleType = -1;       // +0x278
	int AllowWinBlocks = 0;              // +0x27C
	CDTimerClass RepairTimer;            // +0x280  YRpp: for the AI
	CDTimerClass AlertTimer;             // +0x28C
	CDTimerClass BorrowedTime;           // +0x298  the grace period after the game is over for this house
	CDTimerClass PowerBlackoutTimer;     // +0x2A4
	CDTimerClass RadarBlackoutTimer;     // +0x2B0
	bool Side2TechInfiltrated = false;   // +0x2BC  a spy entered a tech building of that side (YRpp's order: 2, 1, 0)
	bool Side1TechInfiltrated = false;   // +0x2BD
	bool Side0TechInfiltrated = false;   // +0x2BE
	bool BarracksInfiltrated = false;    // +0x2BF  a spy entered a barracks: new infantry starts veteran
	bool WarFactoryInfiltrated = false;  // +0x2C0  the same for a war factory and vehicles
	unsigned InfantryAltOwner = 0;       // +0x2C4  country bits CanBuild also accepts per kind (YRpp: never set)
	unsigned UnitAltOwner = 0;           // +0x2C8
	unsigned AircraftAltOwner = 0;       // +0x2CC
	unsigned BuildingAltOwner = 0;       // +0x2D0
	int AirportDocks = 0;                // +0x2D4  YRpp's name: the aircraft the house's airports hold
	int PoweredUnitCenters = 0;          // +0x2D8
	int CreditsSpent = 0;                // +0x2DC  everything TakeMoney took
	int HarvestedCredits = 0;            // +0x2E0  YRpp's name: sent in the statistics packet (HRV?)
	int StolenBuildingsCredits = 0;      // +0x2E4  YRpp's name; the constructor clears it, nothing converted reads it
	int OwnedUnits = 0;                  // +0x2E8
	int OwnedNavy = 0;                   // +0x2EC  the naval part of OwnedUnits
	int OwnedBuildings = 0;              // +0x2F0  buildings the house has on the map
	int OwnedInfantry = 0;               // +0x2F4
	int OwnedAircraft = 0;               // +0x2F8
	StorageClass OwnedTiberium{};        // +0x2FC
	int Balance = 0;                     // +0x30C  credits
	int TotalStorage = 0;                // +0x310  the ore capacity of all buildings
	StorageClass OwnedWeed{};            // +0x314
	int unknown_324 = 0;                 // +0x324  the constructor leaves it; nothing converted reads it
	// What the house ever had of each type, per kind, for the score screen
	// (YRpp's names; 0x808 bytes each).
	UnitTrackerClass BuiltAircraftTypes; // +0x328
	UnitTrackerClass BuiltInfantryTypes; // +0xB30
	UnitTrackerClass BuiltUnitTypes;     // +0x1338
	UnitTrackerClass BuiltBuildingTypes; // +0x1B40
	// What it destroyed of each type, per kind, and the buildings it took
	// over (YRpp's names, the same counters).
	UnitTrackerClass KilledAircraftTypes;  // +0x2348
	UnitTrackerClass KilledInfantryTypes;  // +0x2B50
	UnitTrackerClass KilledUnitTypes;      // +0x3358
	UnitTrackerClass KilledBuildingTypes;  // +0x3B60
	UnitTrackerClass CapturedBuildings;    // +0x4368
	// The powerups the house picked up, per powerup, in a game of mode 4
	// (CellClass::CollectCrate; YRpp's name).
	UnitTrackerClass CollectedCrates;      // +0x4B70
	int NumAirpads = 0;                  // +0x5378
	int NumBarracks = 0;                 // +0x537C
	int NumWarFactories = 0;             // +0x5380
	int NumConYards = 0;                 // +0x5384
	int NumShipyards = 0;                // +0x5388
	int NumOrePurifiers = 0;             // +0x538C
	float CostInfantryMult = 1.0f;       // +0x5390  the FactoryPlant bonuses, multiplied together
	float CostUnitsMult = 1.0f;          // +0x5394
	float CostAircraftMult = 1.0f;       // +0x5398
	float CostBuildingsMult = 1.0f;      // +0x539C
	float CostDefensesMult = 1.0f;       // +0x53A0
	int PowerOutput = 0;                 // +0x53A4
	int PowerDrain = 0;                  // +0x53A8
	FactoryClass * Primary_ForAircraft = nullptr;   // +0x53AC
	FactoryClass * Primary_ForInfantry = nullptr;   // +0x53B0
	FactoryClass * Primary_ForVehicles = nullptr;   // +0x53B4
	FactoryClass * Primary_ForShips = nullptr;      // +0x53B8
	FactoryClass * Primary_ForBuildings = nullptr;  // +0x53BC
	FactoryClass * Primary_Unused1 = nullptr;       // +0x53C0  YRpp's names; PointerExpired clears them
	FactoryClass * Primary_Unused2 = nullptr;       // +0x53C4
	FactoryClass * Primary_Unused3 = nullptr;       // +0x53C8
	FactoryClass * Primary_ForDefenses = nullptr;   // +0x53CC
	// One flag per kind of factory (YRpp's names for the bytes); what the
	// flags record is not known, see FlagFactoryKind.
	unsigned char AircraftType_53D0 = 0;  // +0x53D0
	unsigned char InfantryType_53D1 = 0;  // +0x53D1
	unsigned char VehicleType_53D2 = 0;   // +0x53D2
	unsigned char ShipType_53D3 = 0;      // +0x53D3
	unsigned char BuildingType_53D4 = 0;  // +0x53D4
	// The constructor clears each; nothing converted reads them.
	unsigned char unknown_53D5 = 0;       // +0x53D5
	unsigned char unknown_53D6 = 0;       // +0x53D6
	unsigned char unknown_53D7 = 0;       // +0x53D7
	unsigned char DefenseType_53D8 = 0;   // +0x53D8
	// The flag of capture-the-flag (YRpp: OurFlagCarrier, a UnitClass *):
	// the unit carrying it or, once dropped (DroppedFlag), the cell it
	// lies on; and the cell the flag stands on at home.
	AbstractClass * OurFlagCarrier = nullptr;  // +0x53DC
	CellStruct OurFlagCoords{};          // +0x53E0
	// For the score screen: what this house destroyed, per victim house
	// ArrayIndex (twenty houses only, as YRpp notes) and in all.
	// TechnoClass::SetOwningHouse moves a captured object's count.
	int KilledUnitsOfHouses[20] = {};    // +0x53E4
	int TotalKilledUnits = 0;            // +0x5434
	int KilledBuildingsOfHouses[20] = {}; // +0x5438
	int TotalKilledBuildings = 0;        // +0x5488
	int WhoLastHurtMe = -1;              // +0x548C  a house index
	CellStruct BaseSpawnCell{};          // +0x5490
	CellStruct BaseCenter{};             // +0x5494  set by map actions 137 and 138
	int Radius = 0;                      // +0x5498  YRpp's name: the base's radius in leptons
	ZoneInfoStruct ZoneInfos[5]{};       // +0x549C  the base and the zones north, east, south and west of it
	// YRpp's names: the frame the house was last attacked (LATime) and the
	// index of the house that did it (LAEnemy); BuildingClass::
	// ReceiveDamage sets them.
	int LATime = 0;                      // +0x54D8
	int LAEnemy = -1;                    // +0x54DC
	AbstractClass * ToCapture = nullptr; // +0x54E0  YRpp's name (an int there); PointerExpired clears it
	unsigned RadarVisibleTo = 0;         // +0x54E4  one bit per house ArrayIndex (YRpp IndexBitfield): the houses that see what this one reveals
	int PointTotal = 0;                  // +0x54E8  (?) the running score; the offset is GiveTiberium's, the name YRpp's for it
	int PreferredTargetType = 0;         // +0x54EC  YRpp QuarryType
	CellStruct PreferredTargetCell{};    // +0x54F0  where targetable superweapons fire
	CellStruct PreferredDefensiveCell{}; // +0x54F4  where the force shield goes
	CellStruct PreferredDefensiveCell2{}; // +0x54F8
	int PreferredDefensiveCellStartTime = 0;  // +0x54FC  the frame PreferredDefensiveCell was set
	// Counts per type ArrayIndex (YRpp's names): what the house owns, what
	// of it is active, and what its factories have produced.
	CounterClass OwnedBuildingTypes;            // +0x5500
	CounterClass OwnedUnitTypes;                // +0x5514
	CounterClass OwnedInfantryTypes;            // +0x5528
	CounterClass OwnedAircraftTypes;            // +0x553C
	CounterClass ActiveBuildingTypes;           // +0x5550
	CounterClass ActiveUnitTypes;               // +0x5564
	CounterClass ActiveInfantryTypes;           // +0x5578
	CounterClass ActiveAircraftTypes;           // +0x558C
	CounterClass FactoryProducedBuildingTypes;  // +0x55A0
	CounterClass FactoryProducedUnitTypes;      // +0x55B4
	CounterClass FactoryProducedInfantryTypes;  // +0x55C8
	CounterClass FactoryProducedAircraftTypes;  // +0x55DC
	CDTimerClass AttackTimer;            // +0x55F0
	int InitialAttackDelay = 0;          // +0x55FC
	int EnemyHouseIndex = -1;            // +0x5600
	DynamicVectorClass<AngerStruct> AngerNodes;  // +0x5604
	DynamicVectorClass<ScoutStruct> ScoutNodes;  // +0x561C
	CDTimerClass AITimer;                // +0x5634  YRpp's name: a computer house's next think (0x4FD500)
	// YRpp's name: AI_Think picks an enemy (the nearest by its measure)
	// only once it has run out; the scenario start (0x686890) starts it.
	CDTimerClass Unknown_Timer_5640;     // +0x5640
	int ProducingBuildingTypeIndex = -1; // +0x564C
	int ProducingUnitTypeIndex = -1;     // +0x5650
	int ProducingInfantryTypeIndex = -1; // +0x5654
	int ProducingAircraftTypeIndex = -1; // +0x5658
	int RatioAITriggerTeam = 0;          // +0x565C  set by map actions (TActionClass 0x6E3300 .. 0x6E3360)
	int RatioTeamAircraft = 0;           // +0x5660
	int RatioTeamInfantry = 0;           // +0x5664
	int RatioTeamBuildings = 0;          // +0x5668
	int BaseDefenseTeamCount = 0;        // +0x566C  the base-defense teams alive (the TeamClass constructor counts them)
	DropshipStruct DropshipData[3];      // +0x5670  YRpp's name (0x2C bytes each)
	int CurrentDropshipIndex = 0;        // +0x56F4  YRpp's name: the drop ship being loaded
	unsigned char HasCloakingRanges = 0; // +0x56F8  YRpp's name ("don't ask"): a count kept by the cloak generators' Unlimbo / Limbo
	// The house's colour on the radar and in drawing (YRpp: Color, then
	// LaserColor), three bytes each.
	ColorStruct Color{};                 // +0x56F9
	ColorStruct LaserColor{};            // +0x56FC
	BaseClass Base;                      // +0x5700  the AI's base plan (0x78 bytes)
	bool RecheckPower = false;           // +0x5778
	bool RecheckRadar = false;           // +0x5779
	bool SpySatActive = false;           // +0x577A  YRpp's name: a spy satellite lifts the shroud for this house
	bool IsBeingDrained = false;         // +0x577B
	int Edge = 0;                        // +0x577C  YRpp Edge, the side reinforcements come from
	CellStruct EMPTarget{};              // +0x5780  YRpp's name: the cell an EMPulseCannon was told to fire at
	CellStruct NukeTarget{};             // +0x5784  YRpp's name: the cell a nuclear silo was told to fire at (SuperClass::Launch)
	unsigned Allies = 0;                 // +0x5788 one bit per house ArrayIndex (YRpp IndexBitfield)
	// YRpp's name; the constructor starts it for Rules' DamageDelay times
	// 900 frames (wave 19a). Nothing converted reads it yet.
	CDTimerClass DamageDelayTimer;       // +0x578C
	CDTimerClass TeamDelayTimer;         // +0x5798
	// YRpp's names. Update restarts TriggerDelayTimer for 90 frames
	// whenever it runs out or something was built; the two speech timers
	// space the player's low power and low money announcements.
	CDTimerClass TriggerDelayTimer;      // +0x57A4
	// YRpp's name; the constructor starts it with 1 frame (wave 19a).
	CDTimerClass SpeakAttackDelayTimer;  // +0x57B0
	CDTimerClass SpeakPowerDelayTimer;   // +0x57BC
	// YRpp's name; the constructor starts it with 1 frame (wave 19a).
	CDTimerClass SpeakMoneyDelayTimer;   // +0x57C8
	CDTimerClass SpeakMaxedDelayTimer;   // +0x57D4  (the insufficient-funds and full-silo waits)
	// YRpp IAIHouse * AIGeneral: an outside AI's interface. Nothing in the
	// game sets it (the constructors and 0x501080 clear it, the destructor
	// releases it, Save writes whether it is set).
	IAIHouse * AIGeneral = nullptr;      // +0x57E0
	// The threat the AI estimates per 4x4 block of cells; GetThreatPosed
	// reads [y / 4 + 1][x / 4 + 1] (the executable folds the +1s into the
	// offset, 0x59F0).
	unsigned ThreatPosedEstimates[130][130] = {}; // +0x57E4
	char PlainName[21] = {};             // +0x15FF4
	// YRpp's name: the CSF label the scenario's UIName= gives the house
	// (Read_INI writes its first 32 bytes).
	char UINameString[33] = {};          // +0x16009
	WideChar UIName[21] = {};            // +0x1602A the display name (the UIName= string, or the country's)
	int ColorSchemeIndex = 0;            // +0x16054
	// The multiplayer start position the spawner gave the house (0x687F10
	// copies NodeNameType::GetStartPoint): an index into the start cells,
	// -2 when it is to be picked. YRpp calls it StartingCell. The
	// constructor leaves it unwritten.
	int StartPoint = 0;                  // +0x16058
	// The multiplayer team the spawner put the house on (0x687F10 copies it
	// from the session's player data; 0x5C3220 logs "House1 %s team is
	// %d"); -1 and -2 are no team. YRpp calls it StartingAllies. The
	// constructor leaves it unwritten.
	int Team = 0;                        // +0x1605C
	// (?) The defence grid PlanBaseDefense (0x506EF0) works on, for
	// ScoreByDefense: set while it plans, null otherwise (YRpp:
	// unknown_16060). Named by behavior.
	int * PlanningGrid = nullptr;        // +0x16060
	// YRpp's name (it holds the connection points the
	// IConnectionPointContainer interface at +0x2C hands out, so that
	// interface's code reads it at +0x1603C / +0x16048: Items and Count).
	// The model has no connection points yet; nothing adds to it.
	DynamicVectorClass<IConnectionPoint *> WaypointPath; // +0x16064
	// YRpp unknown_1607C: the connection point the constructor (0x4F54A0)
	// makes (ConnectionPointClass, 0x4A0870) and adds to WaypointPath; the
	// destructor clears it.
	IConnectionPoint * unknown_1607C = nullptr; // +0x1607C
	int unknown_16080 = 0;               // +0x16080  the constructor clears it; nothing converted reads it
	// YRpp's names (unused_16088, unused_16090): two doubles the
	// constructor sets to 1.0 and nothing converted reads (wave 19a).
	double unused_16088 = 1.0;           // +0x16088
	double unused_16090 = 1.0;           // +0x16090
	int unknown_16098 = 0;               // +0x16098  the constructor leaves it; nothing converted reads it
	// YRpp's names: the shares of vehicles, aircraft and infantry the AI
	// expects of its enemy's forces (UpdateEnemyPrediction writes them,
	// 0x506EF0 reads them). The constructor sets each to 0.33f (YRpp:
	// "defaults to 0.33"); a blank house has 0.
	float PredictionEnemyArmor = 0.0f;     // +0x1609C
	float PredictionEnemyAir = 0.0f;       // +0x160A0
	float PredictionEnemyInfantry = 0.0f;  // +0x160A4
	// What the technos the house has are worth (TechnoTypeClass::
	// GetActualCost for this house), by kind; RegisterGain adds to them.
	int TotalOwnedInfantryCost = 0;      // +0x160A8
	int TotalOwnedVehicleCost = 0;       // +0x160AC
	int TotalOwnedAircraftCost = 0;      // +0x160B0
	// YRpp's name: the power the AI keeps spare (the building pick,
	// 0x4FE3E0, and 0x50A5C0 take it off PowerOutput). Nothing in the
	// executable but the constructor writes it (0).
	int PowerSurplus = 0;                // +0x160B4

	// The house of the player at this computer.
	static HouseClass * CurrentPlayer; // 0xA83D4C

	// The house of the player who only watches (YRpp: HouseClass::Observer);
	// null when the player takes part.
	static HouseClass * Observer; // 0xAC1198

	// (?) A house pointer nothing in the executable sets: the destructor is
	// the only code that names it, clearing it when it is the house that
	// dies.
	static HouseClass * Unknown_89C374; // 0x89C374

	// All houses (YRpp: HouseClass::Array), the vector at 0xA80228 (vtable
	// 0x7E9EE4); the constructor appends each house, the destructor takes
	// it out.
	static DynamicVectorClass<HouseClass *> Array; // 0xA80228
	// The vector's Items and Count under the names the older code uses,
	// bound to Array's own words.
	static HouseClass ** & ArrayItems; // 0xA8022C
	static int & ArrayCount;           // 0xA80238
	// The same vector's Capacity and IsAllocated. Whoever lends ArrayItems
	// sets ArrayCapacity with it; a block the constructor grew is the
	// array's own (ArrayAllocated), freed by its destructor at exit.
	static int & ArrayCapacity;        // 0xA80230
	static bool & ArrayAllocated;      // 0xA80235

	// (?) A list of build choices at 0xA8EFC8 (vtable 0x7EA7B4): its
	// initializer (0x4F50F0) makes it empty and its exit routine (0x4F5130,
	// not a ledger function) destroys it; no other code of the executable
	// names it. Named by behavior.
	static DynamicVectorClass<BuildChoiceClass *> BuildChoices; // 0xA8EFC8

	// Whether the player at this computer may give this house orders.
	bool IsControlledByCurrentPlayer() const;

	// Whether any human controls this house.
	bool IsControlledByHuman() const;

	// Allied with the house, or with the house owning the object, or with
	// the house of that ArrayIndex. A house is allied with itself.
	bool IsAlliedWith(HouseClass const * house) const;
	bool IsAlliedWith(ObjectClass const * object) const;
	bool IsAlliedWith(int houseIndex) const;

	// Adds to Balance (a negative amount takes).
	void GiveMoney(int amount);

	// Takes `amount` credits and counts what was taken in CreditsSpent.
	// The cash balance pays first. What it cannot cover is paid in ore:
	// building by building, one unit of the building's first held kind
	// at a time, each unit worth its Value times the country's
	// IncomeMult (truncated), until the rest is paid; a unit worth more
	// than the rest gives its change back into Balance. With too little
	// ore the house simply ends up at zero with less spent than asked.
	// The silos are redrawn afterwards (UpdateAllSilos).
	void TakeMoney(int amount);

	// Slot 13 (+0x34): AbstractClass's part, then the difficulty, the
	// country, the nine multipliers and delays, five flags, the AI
	// settings, the time left on three timers, the owned counts, money and
	// storage, the factory-kind counts, power, two more values and at last
	// the base plan's nodes.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 10: forgets `object` wherever the house points at it: ToCapture,
	// RelatedTags (a tag), the twelve planning paths and the nine primary
	// factories; a building going away for good (`removed`) also leaves the
	// eleven building lists (ConYards .. FactoryPlants, Buildings), and the
	// cost multipliers are worked out again. AbstractClass's slot is not
	// called.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Slot 23 (+0x5C): the house's logic for one frame (YRpp HouseClass::
	// Update); LogicClass::Update calls it on every house. In order: the
	// blackout timers' last frame asks for a power and radar recheck,
	// which runs (UpdatePower, UpdateRadar unless the player only
	// watches, UpdateSpySat); every 100 frames the anger towards each
	// house cools by one (not below 1); the outside AI's AI slot; a
	// computer house at the rules' IQ for production builds its base by
	// itself; the end of the game once BorrowedTime has run out (after
	// up to 120 ticks of the announcer finishing: win, loss, or every
	// object destroyed); power held at 0 or more; a random number burnt
	// from the scenario's generator when the player's corner cell of the
	// map was revealed (see BurnCorner); the flag's home cell cleared
	// every 15 frames; new AI teams when TeamDelayTimer runs out; for the
	// player the sell mode left without buildings, the low money,
	// full-silo and low power announcements; the flag carrier redrawn;
	// TriggerDelayTimer; the charged superweapons' cameos redrawn;
	// defeat when nothing is left; the tags' event 8 every 8 frames; the
	// AI's think timer and its production every 8 frames by AIState_1E4;
	// a tech tree recheck; Repairing and IsToLook.
	void Update() override;

	// The low power announcement was made and power is still low (the
	// executable's 0xA8F040, an int; Update clears it once power is
	// enough). Named by behavior (?).
	static int LowPowerSpoken; // 0xA8F040
	// (?) Which corner cell Update's random burn looks at: the first time
	// it is needed (guard bit 1 of 0xA8F03C, BurnCornerPicked here) the
	// game-wide generator's 0 .. 1. Named by behavior.
	static int BurnCorner;          // 0xA8EFE8
	static bool BurnCornerPicked;   // 0xA8F03C bit 1

	// Sets the five Cost...Mult to the product of the cost bonuses of the
	// house's FactoryPlants (1 without any), each a single-precision
	// product chopped after every step as the x87 does.
	void CalculateCostMultipliers();

	// Credits `amount` ore of a type: Balance grows by amount * the type's
	// Value * the country's IncomeMult, the score by amount * 5, both
	// truncated. Returns `amount`.
	float GiveTiberium(float amount, int tiberiumIndex);

	// Output over drain, as the x87 divides it: 1 when the output covers
	// the drain (or there is no drain), 0 without output.
	double GetPowerPercentage() const;

	// Whether this house may take the object over (YRpp: TechnoClass *;
	// only ObjectClass members are read): it is an object with an owner
	// this house is allied with.
	bool CanOverpower(ObjectClass const * techno) const;

	// Sets AIDifficulty and the multipliers from the matching
	// [Easy]/[Normal]/[Difficult] biases (times GameSpeedBias for the
	// speeds and build time; times the country's own multipliers outside
	// the campaign) and restarts TeamDelayTimer with the difficulty's
	// [General] TeamDelays entry plus 175 frames per ArrayIndex. Returns
	// the previous difficulty.
	int AssignHandicap(int difficulty);

	// The primary factory for a kind of object (AbstractType of the object
	// or its type): Unit / UnitType pick vehicles or, with `naval`, ships;
	// Building / BuildingType pick defenses for BuildCat 5 (Combat), else
	// buildings; Aircraft and Infantry their own; anything else null.
	FactoryClass * GetPrimaryFactory(AbstractType type, bool naval, int buildCat) const;
	void SetPrimaryFactory(FactoryClass * factory, AbstractType type, bool naval, int buildCat);

	// The index of the house whose PlainName is `name` (case-sensitive),
	// or -1.
	static int FindIndexByName(char const * name);

	// Adds `scoreAdd` to the anger at `house` and picks the angriest node
	// whose house is alive and not an ally as EnemyHouseIndex (-1 when
	// there is none).
	void UpdateAngerNodes(int scoreAdd, HouseClass * house);

	// Starts the power / radar blackout timer for `duration` frames and
	// flags the house for a recheck.
	void CreatePowerOutage(int duration);
	void CreateRadarOutage(int duration);

	// Sets HasThreatNode.
	void AcquiredThreatNode();

	// Redraws the ore silos (buildings of a SiloDamage type on the map,
	// marked Change) when the storage fill level in fifths, rounded, has
	// changed: the previous level from `prevStorage` over
	// `prevTotalStorage` (0 without a capacity), the current one from the
	// ore held over TotalStorage.
	void UpdateAllSilos(int prevStorage, int prevTotalStorage);

	// Self-heal per hospital / repair depot times the rules' amount.
	int GetInfSelfHealStep() const;
	int GetUnitSelfHealStep() const;

	// Whether a powered-unit center exists (the type argument is not read).
	bool GainedPoweredCenter(TechnoTypeClass * type) const;

	// Weed held over [General] WeedCapacity; 0 when nothing is held.
	double GetWeedStoragePercentage() const;

	// Always false in this build.
	bool IonSensitivesShouldBeOffline() const;

	// The house index of a "<Player @ A>" .. "<Player @ H>" name (4475 ..
	// 4482), or -1.
	static int GetPlayerAtFromString(char const * name);

	// The first house whose country has the given ArrayIndex, or null.
	static HouseClass * FindByCountryIndex(int countryIndex);

	// Whether a house index names one of the eight multiplayer slots
	// (YRpp PlayerAtA .. PlayerAtH, 4475 .. 4482).
	static bool Index_IsMP(int index);

	// The country's armor multiplier for a kind of type: infantry, vehicles,
	// aircraft, or buildings (defenses, BuildCat Combat, have their own);
	// 1 for anything else. A float field widened as the x87 does.
	double GetArmorMultiplier(TechnoTypeClass const * type) const;

	// (?) The same selection over the country's cost, speed and build time
	// multipliers (speed has no building entry: 1 for buildings), and over
	// this house's own FactoryPlant cost multipliers. Named by behavior
	// after GetArmorMultiplier.
	double GetCountryCostMultiplier(TechnoTypeClass const * type) const;
	double GetFactoryPlantCostMultiplier(TechnoTypeClass const * type) const;
	double GetCountrySpeedMultiplier(TechnoTypeClass const * type) const;
	double GetCountryBuildTimeMultiplier(TechnoTypeClass const * type) const;

	// (?) Whether the house owns a hospital / a repair depot that heals.
	bool HasInfantrySelfHeal() const;
	bool HasUnitsSelfHeal() const;

	// (?) The edge reinforcements come from and the one facing it, and
	// the starting edge, each clamped to 0..3 (north, east, south, west);
	// an out-of-range value reads as north.
	int GetEdge() const;
	int GetOppositeEdge() const;
	int GetStartingEdge() const;

	// The centre of the base: BaseCenter unless unset (zero), then the
	// spawn cell. GetBaseCenterCoords gives the centre of that cell in
	// leptons, or (0, 0, 0) when both are unset (?). YRpp names the first.
	CellStruct * GetBaseCenter(CellStruct * result) const;
	CoordStruct * GetBaseCenterCoords(CoordStruct * result) const;

	// (?) Sends the house's units to its base: a free 4 x 4 place is
	// looked for near the base centre (GetBaseCenter's rule; NearByLocation
	// with speed type 0, any zone, bridges allowed) and, when one is
	// found, every techno of the house in TechnoClass::Array (the count
	// read once) but buildings, aircraft and those that deploy into a
	// construction yard is given the cell one further on both axes as its
	// destination (slot 288), loses its archive target and queues a Move
	// mission (not started at once). Nobody is sent while both base cells
	// are zero. Named by behavior; UnitClass (0x7393C0) calls it.
	void SendUnitsToBase();

	// (?) Setters named by behavior: the spawn cell; the base centre and
	// its reset to unset (zero); the preferred target cell and its reset;
	// the preferred defensive cell (stamped with the current frame) and
	// its reset (both cells unset, the stamp -100).
	void SetBaseSpawnCell(CellStruct cell);
	void SetBaseCenter(CellStruct cell);
	void ClearBaseCenter();
	void SetPreferredTargetCell(CellStruct cell);
	void ClearPreferredTargetCell();
	void SetPreferredDefensiveCell(CellStruct cell);
	void ClearPreferredDefensiveCell();

	// (?) Marks the game over for this house and starts BorrowedTime
	// (unless it has already won, lost or is over); answers IsGameOver.
	// Named by behavior.
	bool MarkGameOver();

	// The planning path `index` (0..11) is made when it does not exist yet.
	void EnsurePlanningPathExists(int index);

	// The waypoint of any planning path that lies in `cell`, or null; paths
	// are made on the way. GetPlanningWaypointProperties finds which path
	// and which index a waypoint is (false, -1 and 0 when it is in none).
	WaypointClass * GetPlanningWaypointAt(CellStruct const * cell);
	bool GetPlanningWaypointProperties(WaypointClass const * waypoint, int & pathIndex, unsigned char & waypointIndex);

	// (?) Whether the selected planning path has a waypoint in the cell of
	// `waypoint` (WaypointPathClass::WaypointExistsAt, which also selects
	// it), making the path first. Named by behavior.
	bool SelectedPathWaypointExistsAt(WaypointClass const * waypoint);

	// (?) Whether another waypoint may be added to the selected planning
	// path: a valid index, fewer waypoints than [General]
	// MaxWaypointPathLength, no current waypoint. The executable reads a
	// missing path through null (FIX HousePathRoomNoPath, see
	// SelectedPathHasRoom, answers false).
	bool SelectedPathHasRoom() const;

	// (?) The first planning path (0..11) without waypoints, -1 when all
	// twelve have some. Quirk kept: for a slot that has no path a fresh one
	// is made (the default WaypointPathClass constructor, so it joins
	// WaypointPathClass::Array) and asked, then dropped without being kept
	// in the slot - the slot answers as free. Named by behavior.
	int FindFreePlanningPath();

	// Whether every prerequisite of `item` is in the first `count` entries
	// of `buildings`: a non-negative entry names a building type by index,
	// a negative one a generic kind (-1 power, -2 factory, -3 barracks, -4
	// radar, -5 tech, -6 refinery) satisfied by any building of the rules'
	// list for it. An item without prerequisites qualifies.
	bool AllPrerequisitesAvailable(TechnoTypeClass const * item, DynamicVectorClass<BuildingTypeClass *> const & buildings, int count) const;

	// (?) The per-kind factory flags (AircraftType_53D0 ..), selected like
	// GetPrimaryFactory: set to 1, read, or set to `value`. Named by
	// behavior; what the flags mean is not known.
	void FlagFactoryKind(AbstractType type, bool naval, int buildCat);
	bool IsFactoryKindFlagged(AbstractType type, bool naval, int buildCat) const;
	void SetFactoryKindFlag(AbstractType type, bool naval, int buildCat, bool value);

	// (?) How many factories of a kind the house owns (NumAirpads,
	// NumBarracks, NumWarFactories or NumShipyards, NumConYards); 0 for
	// any other kind.
	int GetFactoryCount(AbstractType type, bool naval) const;

	// (?) The type being produced for a kind (the Producing*TypeIndex entry
	// of the kind's type array), or null.
	TechnoTypeClass * GetProducingType(AbstractType type) const;

	// (?) Sets the colour scheme (on the house and its country) and the
	// starting credits (as StartingCredits and Balance); the middle
	// argument is not read. Named by behavior.
	void SetColorSchemeAndCredits(int colorSchemeIndex, int unused, int credits);

	// (?) Adds `delta` (or takes it when negative) to the threat estimate
	// at flat index `index` of ThreatPosedEstimates and, halved and
	// quartered, to its eight neighbours; no estimate drops below zero.
	// The executable indexes the array without a check, past its ends for
	// an index at its edge (FIX HouseThreatPosedBound, see
	// AdjustThreatPosed, leaves those cells alone).
	void AdjustThreatPosed(int index, int delta);

	// (?) Adds `count` units of weed of a kind, one at a time, while the
	// weed held is under [General] WeedCapacity. Named by behavior.
	void GiveWeed(int count, int tiberiumIndex);

	// Every techno of the house (TechnoClass::Array, slot 226 with false)
	// cheers, and the rules' CheerSound plays (VocClass::PlayGlobal, panning
	// 0x2000, full volume).
	void Cheer();

	// Kills what the house owns (TechnoClass::GetOriginalOwner) and is on
	// the map: every building / everything that is not a building and not
	// of a Naval type / everything that is not a building and of a Naval
	// type. Each takes its own health as damage from the rules'
	// C4Warhead, defenses ignored and passengers kept from escaping (slot
	// 91), after a temporal weapon on it has let go. The walk stays on an
	// index whose object was killed (it is expected to leave the list) and
	// moves on only when the same object comes up twice.
	void DestroyAllBuildings();
	void DestroyAllNonBuildingsNonNaval();
	void DestroyAllNonBuildingsNaval();

	// Goes through StartingUnits from the last entry: for each building
	// type, a building of that type and of this house standing on the
	// entry's cell is healed (damage of minus its type's Strength from the
	// C4Warhead, slot 91); otherwise a new one is made (type slot 35) and
	// forced onto the map at the cell's position (slot 292), and destroyed
	// again (slot 62) when that fails.
	void RespawnStartingBuildings();

	// (?) StartingUnits bookkeeping: appends an entry; frees them all.
	void AddStartingUnit(TechnoTypeClass * type, CellStruct cell);
	void ClearStartingUnits();

	// (?) Marks every scout node of `house` as preferred.
	void PreferScout(HouseClass * house);

	// (?) A factory building left or joined the house: the counter of its
	// kind (the building type's Factory: NumWarFactories, or NumShipyards
	// for a Naval building type; NumAirpads; NumConYards; NumBarracks)
	// goes down or up by one. Anything that is not a building, or a
	// building that builds nothing, changes nothing. Named by behavior.
	void RemoveFactoryCount(ObjectClass * object);
	void AddFactoryCount(ObjectClass * object);

	// Deletes every techno the house owns, every trigger whose type names
	// the house's country, and then the house itself (the three scalar
	// deleting destructors of the executable). The loops stay on an index
	// after a deletion: they rely on the destructors taking the object
	// out of its array, as the executable's do.
	void SDDTORAllAndTriggers();

	// (?) Appends a StartingUnits entry (type and cell) for every techno
	// the house owns, last techno first. Named by behavior.
	void RecordStartingForces();

	// IHouse::Available_Money (slot 6 of the interface at +0x24, whose
	// vtable is at 0x7EA834): the credits the house can spend: the value
	// of the ore it stores times its country's IncomeMult, plus Balance.
	long OPENYR_SYSTEM_CALL Available_Money() const override;

	// IHouse::Fire_Sale (slot 13 of the interface at +0x24): sells every
	// building that is on the map and alive and answers 0 (S_OK); a house
	// with no buildings counted answers 1 (S_FALSE) and sells nothing.
	long OPENYR_SYSTEM_CALL Fire_Sale() override;

	// (?) How many teams of `type` the house owns. Named by behavior.
	int CountTeamsOfType(TeamTypeClass const * type) const;

	// (?) The first entry of `types` the house's parent country may own
	// (the country's bit in OwnerFlags), or null. A country that is not
	// found (-1) tests bit 31, as the executable's shift does.
	BuildingTypeClass * FirstOwnedFromArray(DynamicVectorClass<BuildingTypeClass *> const & types) const;

	// The first entry of `types` the house may build by its country and
	// side: the parent country's bit in OwnerFlags as above, the country's
	// own bit in RequiredHouses and not in ForbiddenHouses (each ignored
	// when all bits are set), and an AIBasePlanningSide of -1 or the
	// country's side. A type with a superweapon is passed over when super
	// weapons are switched off (Unsorted::SWAllowed false), unless it is
	// one of the rules' BuildTech or its superweapon is not
	// DisableableFromShell. Null for none.
	BuildingTypeClass * FirstBuildableFromArray(DynamicVectorClass<BuildingTypeClass *> const & types) const;

	// Whether the house may build `type`.
	//
	// Unless `buildLimitOnly`, the requirements come first. An
	// Unbuildable type never passes. A type one of whose
	// PrerequisiteOverride buildings is active, or that one of the
	// house's secret labs gives, skips the rest of them. Otherwise:
	// TechLevel is not -1 and not above the house's; the stolen tech it
	// requires was infiltrated; the country's bit (or, per kind, an
	// ...AltOwner bit) is in RequiredHouses and not in ForbiddenHouses
	// (each ignored when all bits are set); with superweapons switched off
	// a building granting a DisableableFromShell superweapon passes only
	// as one of the rules' BuildTech. A house no human controls is done
	// here and answers Buildable without looking at prerequisites or the
	// BuildLimit. For a human every entry of Prerequisite must be met: a
	// generic one (-1 to -6) by an active building of the rules' list (for
	// the refinery also an active PrerequisiteProcAlternate vehicle), an
	// ordinary building by being active, and an upgrade (a type with a
	// PowersUpBuilding) by sitting on the house's last powered building
	// that is neither in limbo nor being sold.
	//
	// Then the BuildLimit. Zero or negative: Unbuildable once the
	// factories have produced that many (infantry: Buildable otherwise
	// only after the count below), else Buildable. Positive: Buildable
	// below the limit of owned ones (for a VehicleThief infantry the ones
	// inside hijacked vehicles count too); at the limit
	// TemporarilyUnbuildable, unless `allowIfInProduction` and one of the
	// house's factories is making one right now (infantry: only exactly
	// at the limit).
	//
	// Not const: reading a count may grow the house's counters.
	CanBuildResult CanBuild(TechnoTypeClass const * type, bool buildLimitOnly, bool allowIfInProduction);

	// Rebuilds ThreatPosedEstimates from nothing: every techno that is on
	// the map, alive and poses a threat adds its GetThreatValue() around
	// its cell as AdjustThreatPosed does. Infantry, vehicles and aircraft
	// count at the cell they last stood on (not at all before they stood
	// on one), never for their own house, and for a house a human controls
	// not when they are allied; anything else (buildings) counts at its
	// cell whoever owns it, this house included.
	void AdjustThreats();

	// Makes a new techno of every StartingUnits entry, last entry first,
	// and puts it at the entry's cell (ForceCreate); one that cannot be
	// placed is deleted again (UnInit). The executable calls through a
	// null pointer for a type that makes no techno (FIX
	// HouseRespawnNoTechno, see RespawnStartingForces, skips the entry).
	void RespawnStartingForces();

	// Whether this house may take `other` as an ally: not itself, not a
	// house it is allied with already, not a house of the Civilian side
	// outside the campaign; while a scenario is being set up
	// (ScenarioInit) any other house may be. In a running game a defeated
	// house may not ally, and an alliance must leave an enemy: of the
	// houses that are neither defeated nor MultiplayPassive, more than one
	// must be outside this house's alliance (itself and its allies) as it
	// stands. The executable reads a null `other`'s country through null
	// (FIX HouseCanAllyNullHouse, see CanAlly, skips the Civilian test for
	// it).
	bool CanAlly(HouseClass const * other) const;

	// Counts a techno the house just got as owned: the techno's
	// CountedAsOwned is set whatever follows; a type that is Insignificant
	// or DontScore counts nowhere. Else, by kind: a vehicle counts in
	// OwnedUnits (and in OwnedNavy when its type is Naval and carries no
	// passengers), an aircraft in OwnedAircraft, a building in
	// OwnedBuildings (in OwnedUnits instead when it is strange, slot 32,
	// or undeploys into a ResourceGatherer), an infantry in OwnedInfantry
	// once (its CountedAsOwnedSpecial is set; an Absorbed one is passed
	// over). Every kind also adds one to its Owned...Types counter and to
	// its Built...Types tracker at the type's index. Other kinds of
	// object change nothing but the flag.
	void AddTracking(TechnoClass * techno);

	// Counts a techno into what the house has active (YRpp: "registering
	// in prereq counters"): CountResourceGatherers / -Destinations by the
	// type's flags; the type's cost for this house into
	// TotalOwnedVehicleCost (a vehicle that is not ConsideredAircraft and
	// spawns nothing), TotalOwnedInfantryCost (an infantry that is not
	// ConsideredAircraft) or TotalOwnedAircraftCost (aircraft and the
	// rest); one more in the kind's Active...Types counter unless the type
	// is DontScore (vehicles count regardless; an infantry Technician does
	// not count). A building also counts in CountWarfactories (a
	// WeaponsFactory type that is not Naval), adds its power drain
	// (AdjustPowerDrain), its type's Storage to TotalStorage and the ore
	// it holds to OwnedTiberium. `ownerChange` is not read.
	void RegisterGain(TechnoClass * techno, bool ownerChange);

	// Takes a techno out of what the house owns (the mirror image of
	// AddTracking): CountedAsOwned is cleared whatever follows; a type that
	// is Insignificant or DontScore changes nothing else. By kind: a
	// vehicle leaves OwnedUnits (and OwnedNavy when its type is Naval and
	// carries no passengers), an aircraft OwnedAircraft, a building
	// OwnedBuildings (OwnedUnits when it is strange or undeploys into a
	// ResourceGatherer), an infantry OwnedInfantry when its
	// CountedAsOwnedSpecial is set (which is cleared). Every kind takes one
	// from its Owned...Types counter at the type's index (the Built...Types
	// trackers keep their counts).
	void RemoveTracking(TechnoClass * techno);

	// (?) A random cell of one of five zones around the base centre
	// (GetBaseCenter; the scenario's random numbers): zone 0 is the base
	// itself, within Radius (kept between 0x300 and 0x800 leptons) of the
	// centre in any direction (MapClass::GetRandomCoordsNear, centred on
	// its cell); zones 1 to 4 lie Radius to twice Radius away, within an
	// eighth of a turn either side of north, east, south and west. A
	// result outside the usable area is moved into it
	// (MapClass::ClampToUsableArea). With no base centre, or any other
	// zone number, zone 0's cell is answered, and for zone 0 the unset
	// centre itself. Returns `result`. Named by behavior.
	CellStruct * RandomCellInZone(CellStruct * result, int zone);
	// (?) The middle cell of zone `zone` (RandomCellInZone's zones): 0 the
	// base centre (GetBaseCenter's rule, in line); 1 to 4 the cell three
	// times Radius away from the centre of the base centre's cell
	// (GetBaseCenterCoords' rule, in line: the zero position for no
	// centre) toward north, east, south and west: for 1, 2 and 4 the
	// position less the sine and plus the cosine of an angle of the
	// executable's (1.5707483884323126, -9.587672516830327e-05 and pi;
	// north and east a hair off), each product and sum chopped and
	// truncated; for 3 CoordAlong with the direction 0x8000. The cell is
	// the position's (each coordinate divided by 256 toward zero). Any
	// other zone: the zero cell. Nothing calls it in the executable.
	// Returns `result`. Named by behavior.
	CellStruct * ZoneCenterCell(CellStruct * result, int zone) const;

	// The point `distance` leptons from `from` in direction `facing` (a
	// 16-bit turn read as a signed short, north 0, clockwise), at from's
	// height. The executable's helper is register-called (result in ECX,
	// from in EDX); RandomCellInZone has the same arithmetic inline. Named
	// by behavior; it answers `result`.
	static CoordStruct * CoordAlong(CoordStruct * result, CoordStruct const & from, DirStruct const & facing,
		int distance);

	// The house's production line of a kind of type is looked over
	// (YRpp's name; `kind` is AircraftType, BuildingType (the defenses'
	// line for BuildCat 5), InfantryType or UnitType (the ships' line with
	// `naval`); nothing for any other kind or without a line): queued
	// orders no building of the house can build any more (slot 37
	// FindFactory, occupied factories counting, power not required) leave
	// the queue. Then the object in production: when nothing can build it,
	// production is abandoned and the next order started; when only
	// unpowered factories can, it is put on hold (and the player's sidebar
	// tab repainted); when it was on hold but not by hand, it resumes. A
	// line left with no object and no orders is deleted.
	void Update_FactoriesQueues(AbstractType kind, bool naval, int buildCat);

	// The house has won (YRpp's name; its parameter there is
	// bSavourSomething): nothing for a house that has won or lost
	// already, or whose game is over; else IsWinner is set. Unless
	// `atOnce`, the BorrowedTime timer starts with [General] SavourDelay
	// minutes (x 900 frames, truncated); in a multiplayer game other than
	// a skirmish the time left, or MaxAhead when that is not more, is
	// then stretched so that it ends on a frame that is a multiple of 10.
	// In the campaign, for a house the player controls, the input is
	// locked, "TXT_SCENARIO_WON" shown (TacticalClass::SetScreenText,
	// frame 0) and "EVA_MissionAccomplished" spoken; in any other game,
	// for the player's own house, "TXT_VICTORIOUS" (frame 2) and
	// "EVA_YouAreVictorious"; then the sidebar is redrawn. Answers
	// IsWinner.
	bool Win(bool atOnce);
	// The house has lost: IsWinner is cleared first; nothing more when
	// the game is over for it or it has lost already; else IsLoser is set
	// and the same timer started. In the campaign, for a house the player
	// controls: the input locked, "TXT_SCENARIO_LOST" (frame 1) and
	// "EVA_MissionFailed"; otherwise, for the player's own house,
	// "TXT_LOST" (frame 3) and, unless the player is the observer,
	// "EVA_YouHaveLost". Answers IsLoser.
	bool Lose(bool atOnce);
	// A house that has neither won nor lost wins (with the timer) and that
	// is all (a game-over house Win refuses keeps a BorrowedTime that never
	// ran); otherwise a BorrowedTime that never ran is stamped with the
	// current frame (YRpp's name).
	void ForceEnd();

	// The house starts making, or queues, the type of kind `kind` with
	// array index `index` (the name is the executable's own, from its log
	// lines; `kind` may be the object's or the type's: Unit / UnitType,
	// Aircraft / AircraftType, Building / BuildingType, Infantry /
	// InfantryType; `naval` picks the ships' line for a unit). Answers 0
	// when the order was taken and 3 when it was refused.
	//
	// The line's factory flag is cleared (SetFactoryKindFlag, with a
	// building type's BuildCat). The order is refused when no building of
	// the house can build the type now (slot 37 FindFactory, unoccupied,
	// powered) - with `queued` an occupied or unpowered one will do, and
	// the line is then put on hold after starting; when no line exists
	// and none can be made; or for a building type while the line is
	// running. A new line is made on demand and becomes the house's line
	// for the kind. Unless the line holds an object of this very type on
	// hold, the line takes the order (FactoryClass::DemandProduction with
	// `queued` as its begin-now flag); a refusal there also deletes a
	// line left with no object and no orders and clears the house's
	// pointer to it. An order that went into the queue behind others
	// (not `queued`, not the type on hold) only repaints the sidebar tab.
	// Otherwise the line resumes (Unsuspend). When it was not suspended
	// at that point (the line's own steps rule that out unless its queue
	// could not take the order), the house is a human's in a multiplayer
	// game and the factory flag was set before, the stage is set to
	// MaxAhead x RequestedFPS / 60 x 54 / the type's build speed steps
	// (at most 53), to make up for the order's delay. The player's
	// sidebar cameo gets the line (SidebarClass::SetCameoFactory).
	int Begin_Production(AbstractType kind, int index, bool naval, bool queued);

	// (?) Puts the house's line for `kind` on hold (FactoryClass::Suspend,
	// as by hand): vehicles (Unit, UnitType; the ship line with `naval`),
	// aircraft, infantry, and buildings (the defense line for a building
	// type of BuildCat 5, else the building line; the type is found from
	// `index` when it is not negative). The player's sidebar tab of the
	// type is repainted. 0 (the TS ProdFailType PROD_OK) when there was a
	// line, 3 (PROD_CANT) without one or for another kind.
	int Suspend_Production(AbstractType kind, int index, bool naval);

	// (?) Gives up production on the house's line for `kind` (chosen as
	// Suspend_Production chooses it; 3 without a line or for another kind,
	// else 0). With a queue and a type (`index` not negative, not a
	// defense), one order of the type leaves the queue, or with `all`
	// every order; a removal repaints the player's sidebar tab and, without
	// `all`, is all. Otherwise (and after `all`) an `index` other than -1
	// must name the type in production (nothing without an object). The
	// player's sidebar forgets the line's cameo and, for a building, the
	// placement (the building and type being placed, the -1 owner, the
	// active foundation). The line abandons its object
	// (FactoryClass::AbandonProduction); with orders left it starts the
	// next, else the house's pointer to it is cleared and it is deleted.
	int AbandonProduction(AbstractType kind, int index, bool naval, bool all);

	// (?) Puts the finished object of `kind`'s production line out (the
	// line chosen as AbandonProduction chooses it; false without one, for
	// another kind, or when the line is not done or holds nothing). With
	// a `cell` (neither the zero cell nor -1, -1) the object is a building
	// placed there: its factory building links to it, the object is
	// unlimboed at the cell's centre facing north; placed, a building's
	// slaves deploy and a firestorm or wall type turns into its overlay,
	// the line completes, the object tells the factory it is finished and
	// the production is given up (AbandonProduction, one order); the
	// player's object is discovered, the BuildingSlam sound plays and the
	// display forgets the placement. Not placed, the player hears
	// EVA_CannotDeployHere and the display takes the kept placement back
	// (the cursor set again from the mouse). The factory unlinks either
	// way. Without a cell the factory (any, or for an aircraft an occupied
	// one) kicks the object out: on failure a unit is refunded (the
	// production given up) and the answer is false; on success the house
	// that is the player's hears EVA_UnitReady with a radar event at the
	// factory, the line completes and the production is given up. A
	// placed object is registered as just built and a factory building's
	// CreateUnitSound plays at it. Named by behavior (EventClass::Execute's
	// Place event calls it).
	bool Place_Object(AbstractType kind, int index, bool naval, CellStruct const * cell);

	// (?) A house a human played is handed to the computer (a player who
	// left): not human or in the player's control any more, the rules'
	// top IQ, named "Computer" and TXT_COMPUTER, its production lines
	// suspended, given up and deleted, the handicap of its difficulty
	// (2 less AIDifficulty). With a construction yard of the rules'
	// BuildConst on the map (the last in its list), the base is planned
	// around it: the spawn cell and the base centre at the yard, allies
	// among the computer houses (AllyAIHouses, outside a campaign), a
	// base plan generated when there is none, its first node moved to the
	// yard, production, the AI triggers and base building on; the nodes
	// of types it has take the cells of its buildings, its walls are
	// offered for sale (SellWall, silently; refused, the house being no
	// longer human), its defenses fill the free nodes (a WallTower with
	// upgrades adds a node for its upgrade first) and its power plants
	// are put in where the plan's power would fall short. Named by
	// behavior (SessionClass::Destroy_Null_Connection calls it).
	void Become_Computer();

	// Grants the house every superweapon one of its buildings gives
	// (YRpp's name): for each superweapon that is not present yet (or is
	// one-time), a building on the map that names it (the type of one of
	// its upgrades, or its own first or second active superweapon) has it
	// granted (SuperClass::Grant, announced for the player, on hold when
	// the house's power output is below its drain) unless the type is
	// DisableableFromShell and superweapons are switched off; the
	// player's sidebar gets the cameo and a repaint. Nothing for a
	// defeated house.
	void AISupers();

	// (?) Whether the house may not have another `type` for now: a type's
	// BuildLimit above zero against what the house owns of it (infantry:
	// VehicleThief types count hijackers inside the house's vehicles too),
	// a limit of zero or below against what its factories ever produced;
	// either way plus what the kind's production line holds of it
	// (FactoryClass::CountTotal). An AirportBound aircraft type instead
	// compares the active and ordered aircraft of every [General]
	// PadAircraft type with AirportDocks. True for a null type; false for
	// anything that is not an aircraft, building, infantry or unit type.
	// Not const: reading a count may grow the house's counters. Named by
	// behavior.
	bool IsAtBuildLimit(TechnoTypeClass * type);

	// Sells the wall at `cell` (YRpp's name): the overlay there must be a
	// Wall owned by a house a human controls and be what a sellable
	// building type turns into (ToOverlay). The player hears the rules'
	// SellSound unless `silent` (?); the overlay, its frame and its owner
	// are cleared, the cell worked out afresh, its neighbours' joins, the
	// radar and the path-finder's zones updated, and whatever aimed at
	// the cell told to stop. See the function for two quirks (whose wall
	// it is; no refund). Nothing for the zero cell.
	void SellWall(CellStruct const & cell, bool silent);

	// (?) This house takes control of every building of `other` (from the
	// last of its list): the building changes owner (slot 245, not
	// announced) and remembers `other` as its original owner and this
	// house as the one controlling it. Named by behavior (the map action
	// 0x6E0CA0 calls it).
	void TakeControlOfBuildings(HouseClass * other);

	// (?) Gives back every building of this house (from the last of its
	// list) whose original owner is `other`: it changes owner to `other`
	// (slot 245, not announced) and forgets both houses. Named by behavior
	// (the map action 0x6E0D00 calls it).
	void ReturnControlOfBuildings(HouseClass * other);

	// (?) The zone a position lies in: -1 for the zero position and for
	// one more than four times Radius from the base centre, 0 within
	// Radius of it, else by the direction from the centre (see the
	// function for the quirk: the answers are 1, 2 and 4 only). Named by
	// behavior.
	int WhichZone(CoordStruct const & coords) const;

	// (?) The nearest enemy vehicle around `coords`: among the 369 cells of
	// the spread table around the cell of `coords` (on the bridge level:
	// CellClass::GetUnit(true)), a vehicle out of limbo, without an owning
	// house or owned by one neither this house nor allied with it, outside
	// its own owner's zones (WhichZone -1), not more than 20 leptons below
	// the ground and not cloaked; the one nearest to `coords` (a vehicle at
	// distance 0 is replaced by the next found). Null for none. Named by
	// behavior (AircraftClass::Mission_Guard asks it for a computer
	// player's aircraft).
	UnitClass * Nearest_Enemy_Unit(CoordStruct const & coords) const;

	// (?) Works out the base centre and its radius from the buildings on
	// the map: BaseSpawnCell becomes a free cell (MapClass::NearByLocation)
	// near the average position of the buildings, each weighted by one
	// more than its cost in thousands; Radius the summed distances of the
	// buildings from the centre over the summed weights, at least 0x200
	// (0x200 with one building's weight or less); ZoneInfos sum, per zone
	// (WhichZone), what the buildings there are worth against armor, air
	// and infantry. Without buildings (OwnedBuildings 0) all three are
	// left cleared. Named by behavior.
	void RecalcCenter();

	// (?) Where a techno of the house should go to gather: a free cell
	// (MapClass::NearByLocation, one cell, moving on foot, bridges
	// allowed, in the movement zone of the techno's own cell) near a
	// random cell of a zone (RandomCellInZone): the base (zone 0) for a
	// techno worth nothing against air, armor and infantry (slots 181 to
	// 183), a random one of zones 1 to 4 for any other. Returns `result`.
	// Named by behavior.
	CellStruct * WhereToGo(CellStruct * result, TechnoClass * techno);


	// Takes a techno out of what the house has active (the mirror image of
	// RegisterGain): CountResourceGatherers / -Destinations by the type's
	// flags; the sidebar is told (SidebarClass::OnTechnoDestroyed); the
	// type's cost for this house leaves the total RegisterGain added it to;
	// one less in the kind's Active...Types counter unless the type is
	// DontScore. A building also leaves CountWarfactories (a WeaponsFactory
	// type that is not Naval), flags the house for a power recheck and
	// takes its type's Storage from TotalStorage; the ore it holds leaves
	// OwnedTiberium, or with `cashInStorage` (?) is taken out of the
	// building and credited as GiveTiberium does, each kind's amount
	// truncated to a whole number first. A building that powers a unit
	// type (PowersUnit) and had registered as a source of that power is
	// unregistered; when it was the house's last one (PoweredUnitCenters
	// reaches 0), every techno of that type the house has on the map is
	// deactivated, and if any was, the player whose house this is hears
	// EVA_RobotTanksOffline (in a running game, outside scenario setup).
	void RegisterLoss(TechnoClass * techno, bool cashInStorage);

	// (?) In a running game every superweapon the house has (IsPresent)
	// is checked again, when it may be held and is not a present one-time
	// weapon, or whatever it is when the house is defeated. It stays
	// available while one of the house's buildings on the map (alive, out
	// of limbo, its owner's Fetch_ID equal to the house's) carries an
	// upgrade granting it (SuperWeapon or SuperWeapon2) or grants it
	// itself (FirstActiveSWIdx / SecondActiveSWIdx: its auxiliary building
	// still there); it is powered when the first such building has power
	// (HasPower). A weapon the "superweapons" game option may switch off
	// (DisableableFromShell) is unavailable while that option is off, and
	// none is powered while the house drains more power than it makes
	// (output below drain, drain not 0, output 0 or output / drain below
	// 1.0 in the x87's chop mode). An available weapon (of a house not
	// defeated) without power goes on hold when its type IsPowered
	// (SuperClass::SetOnHold(true)); one with power comes off hold
	// (SetOnHold(false)); any other is lost (SuperClass::Lose). When
	// something changed (for the lost one only with a player at this
	// computer) the house rechecks its tech tree (RecheckTechTree); for
	// the player's own house the sidebar's tab of that weapon is
	// repainted (GetObjectTabIdx with Super and the type's array index)
	// and a weapon being aimed (Unsorted::CurrentSWType) is put down (-1).
	// The tab is looked up before the change either way. YRpp's name;
	// the behavior read from the disassembly.
	void UpdateSuperWeaponsUnavailable();

	// The house's power counted afresh (YRpp's name; housepower.cpp):
	// RecheckPower is cleared and PowerOutput / PowerDrain summed over the
	// house's Buildings (the count read once) that are out of limbo and on
	// the map - in a campaign game, for a house a human controls, only
	// those the player has discovered (DiscoveredByCurrentPlayer).
	// IsBeingDrained is whether one of them is drained (a Psychic Tower's
	// victim, TechnoClass::IsBeingDrained) and puts out power. While the
	// power blackout timer runs (time left not 0) or a plant is drained,
	// the output is 0. Then the production rates are set
	// (UpdateFactoryRates); when the house went into or out of low power
	// (output below drain, drain not 0, output 0 or output / drain below
	// 1.0) the superweapons are checked (UpdateSuperWeaponsUnavailable).
	// RecheckRadar is set last.
	void UpdatePower();

	// (?) For the player's house (CurrentPlayer) only: RecheckRadar
	// cleared, then the radar made available or not (RadarClass's
	// SetAvailable, when that changes it): not while RadarBlackoutTimer
	// runs; always with the scenario's FreeRadar; otherwise with enough
	// power (as UpdatePower's low-power test) when the first of the
	// house's buildings that is powered, gives radar, is on the map and
	// out of limbo, counts for the house (a campaign house a human
	// controls counts only discovered ones) and is not being sold has no
	// EMP lock and is not being warped out. RecheckRadar is cleared for
	// every house. Named by behavior.
	void UpdateRadar();

	// (?) RecheckRadar cleared; then the spy satellite: the first of the
	// house's buildings with a SpySat type that is on the map and out of
	// limbo, counts for the house (UpdatePower's test) and is not being
	// sold turns it on unless it is being warped out. Turning on reveals
	// the map to the house (MapClass::Reveal), off reshrouds it
	// (Reshroud); SpySatActive follows, and the player's house hears the
	// rules' SpySatActivationSound / SpySatDeactivationSound. Named by
	// behavior.
	void UpdateSpySat();

	// (?) Every factory of FactoryClass::Array the house owns gets the
	// rate of its object (TechnoClass::TimeToBuild divided by 54, toward
	// zero; 0 for a factory with nothing) held to 1 .. 255 as its
	// Production.Rate. A thiscall on the house in the executable, among
	// the factory code. Named by behavior.
	void UpdateFactoryRates();

	// (?) Adds `delta` to PowerDrain and redraws the selected power plants
	// (RedrawSelectedPowerPlants). When that takes the house into or out
	// of low power (PowerOutput below PowerDrain) outside scenario setup
	// (ScenarioInit 0), the executable tells every event sink connected
	// to the house's connection point (the COM interface at +0x2C) so:
	// slot 4 of the sink for low power, slot 3 for power restored. This
	// model has no connection points (MERGE: IConnectionPointContainer),
	// so there is never a sink to tell and that step is empty. Named by
	// behavior.
	void AdjustPowerDrain(int delta);

	// (?) Marks for redraw (MarkType::Change) every selected building
	// (ObjectClass::CurrentObjects) of a type that gives power, that is
	// not IsOwnedByCurrentPlayer (+0x41A) and whose DisplayProductionTo
	// has the bit of the player's country (5 bits of its ArrayIndex).
	// Reads nothing of `this`; the executable reads the player through
	// null without one (FIX HouseRedrawPlantsNoPlayer, see
	// RedrawSelectedPowerPlants, redraws nothing then). Named by behavior.
	void RedrawSelectedPowerPlants();

	// The house of a multiplayer slot number (YRpp FindByPlayerAt /
	// FindByIndex): 4475 ("<Player @ A>") to 4482 name the scenario's
	// starting positions 0 to 7, whose house index is
	// ScenarioClass::HouseIndices; null for any other number, for a
	// position without a house and for an index outside the house array.
	// A __fastcall free function in the executable (number in ECX).
	static HouseClass * FindByPlayerAt(int playerAt);

	// IConnectionPointContainer::FindConnectionPoint (slot 4 of the
	// interface at +0x2C): the first of WaypointPath's connection points
	// whose GetConnectionInterface (slot 3) names `interfaceId` (all 16
	// bytes), handed out with one more reference (slot 1), answering 0;
	// 0x80040202 (CONNECT_E_NOCONNECTION) when none does, E_POINTER
	// without `out`. `*out` is cleared first.
	long OPENYR_SYSTEM_CALL FindConnectionPoint(ClassID const & interfaceId, IConnectionPoint ** out) const override;

	// IConnectionPointContainer::EnumConnectionPoints (slot 3 of the
	// interface at +0x2C): a new EnumConnectionPointsClass over
	// WaypointPath, handed out with one reference (slot 1), answering 0;
	// E_POINTER without `out`, 0x8007000E (E_OUTOFMEMORY) without memory.
	long OPENYR_SYSTEM_CALL EnumConnectionPoints(IEnumConnectionPoints ** out) const override;

	// IHouse::Available_Storage (slot 7 of the interface at +0x24): the
	// ore capacity left: TotalStorage less the ore held (truncated).
	long OPENYR_SYSTEM_CALL Available_Storage() const override;

	// IHouse::Power_Output and IHouse::Power_Drain (slots 8 and 9 of the
	// interface at +0x24): PowerOutput and PowerDrain.
	long OPENYR_SYSTEM_CALL Power_Output() const override;
	long OPENYR_SYSTEM_CALL Power_Drain() const override;

	// The rest of the automation interfaces IHouse (+0x24, vtable 0x7EA834)
	// and IPublicHouse (+0x28, vtable 0x7EA80C), whose structs are above.
	// ID_Number (IHouse slot 3, IPublicHouse slot 3): ArrayIndex.
	long OPENYR_SYSTEM_CALL ID_Number() const override;
	// Name (IHouse slot 4, IPublicHouse slot 4): a new BSTR
	// (Platform_SysAllocString) of the country's Name (+0x64), widened.
	WideChar * OPENYR_SYSTEM_CALL Name() const override;
	// Get_Application (IHouse slot 5): Game::Application through its
	// QueryInterface for IApplication (0x429360, called directly), which
	// adds a reference; the pointer it wrote. YRpp: IHouse::Get_Application.
	ApplicationClass * OPENYR_SYSTEM_CALL Get_Application() const override;
	// Category_Quantity (IHouse slot 10; IPublicHouse slot 5 the same body
	// again): how many technos (TechnoClass::Array) the house owns whose
	// type's Category (+0x3BC) is `category`.
	long OPENYR_SYSTEM_CALL Category_Quantity(int category) const override;
	long OPENYR_SYSTEM_CALL Public_Category_Quantity(int category) const override;
	// Category_Power (IHouse slot 11; IPublicHouse slot 6 the same body
	// again): over the same technos, the sum of their types' ThreatPosed
	// and Points (+0x670, +0x674).
	long OPENYR_SYSTEM_CALL Category_Power(int category) const override;
	long OPENYR_SYSTEM_CALL Public_Category_Power(int category) const override;
	// Base_Center (IHouse slot 12; IPublicHouse slot 7 the same body
	// again): the cell of GetBaseCenterCoords (each coordinate divided by
	// 256 toward zero); (0, 0) with no base centre or spawn cell.
	CellStruct * OPENYR_SYSTEM_CALL Base_Center(CellStruct * result) const override;
	CellStruct * OPENYR_SYSTEM_CALL Public_Base_Center(CellStruct * result) const override;
	// (?) IPublicHouse slot 8: whether the power plants cover the drain
	// (PowerOutput >= PowerDrain). Named by behavior.
	bool OPENYR_SYSTEM_CALL Is_Power_Satisfied() const override;

	// Fires the house's superweapon `index` at `cell` (YRpp's name): for a
	// PostClick type the weapon it depends on (PreDependent) hands over
	// its target cell (ChronoMapCoords) first; then SuperClass::ClickFire
	// (the player's when this is the player's house); a PostClick
	// weapon's dependent is then made unready and its pre-click animation
	// stopped. Last every house (from the last of the array; null entries
	// passed over) may react (DefendAgainstSuperWeapon). Always true.
	bool Fire_SW(int index, CellStruct const & cell);

	// (?) While the house has an enemy (EnemyHouseIndex not -1), `super`
	// is fired (Fire_SW with its index in Supers) at the zero cell.
	// A weapon that is not in Supers is fired at index -1 (Fire_SW reads
	// before the list; the fix HouseFireAtEnemyNotOwned fires nothing).
	// Named by behavior; nothing in the executable calls it directly.
	void FireAtEnemy(SuperClass * super);

	// (?) 0x509CC0: an empty handler (`ret 4`, no caller) between
	// FireAtEnemy and Fire_ParaDrop, a superweapon taken and nothing done.
	// Named by behavior.
	void Fire_Nothing(SuperClass * super);

	// (?) The AI's expectation of its enemy's forces: of the enemy house
	// (EnemyHouseIndex) the worth of its vehicles, aircraft and infantry
	// (TotalOwned...Cost), each plus 3000 and plus a random amount (the
	// scenario's generator, RandomRanged(-r, r)) of r = the rules'
	// AIForcePredictionFudge for this house's AIDifficulty times 0.01 times
	// that sum, truncated (aircraft drawn first, then vehicles, then
	// infantry); each one's share of their total goes to
	// PredictionEnemyArmor (vehicles), PredictionEnemyAir and
	// PredictionEnemyInfantry. Without an enemy, or a total not above 0,
	// all three are 0.33. Named by behavior; 0x506EF0 calls it.
	void UpdateEnemyPrediction();

	// (?) A base plan for a house that has none, after its construction
	// yard was set down (UnitClass's deploy, 0x7398D9): in a multiplayer
	// game a computer house first has the computer houses allied
	// (AllyAIHouses); then, while Base.BaseNodes is empty, the plan is
	// made (GenerateBaseNodes) with Unsorted::ScenarioInit 0 for the
	// duration. Named by behavior.
	//
	// Quirk kept: in the campaign the human test is made with
	// IsInPlayerControl as well, but its answer only matters outside the
	// campaign.
	void PlanBaseOnDeploy();

	// The superweapon targeting of the computer houses (wave 14b, middle
	// range; housesupertargets.cpp). YRpp's names.
	//
	// The cell of the greatest threat of the kind `quarry` (QuarryType;
	// QuarryToThreat) that the leader (TeamClass::FetchLeader) of the
	// first team of TeamClass::Array the house owns sees from where it
	// stands (slot 241 GreatestThreat, enemies of the house only), or the
	// zero cell when there is no such team or threat. `result` is
	// returned.
	CellStruct * PickTargetByType(CellStruct * result, int quarry) const;

	// Fires the genetic mutator (Supers index of `super`) at the cell of
	// an infantry of InfantryClass::Array (from the last; those in limbo
	// passed over) with the most infantry of other, unallied houses on
	// the ground in the ten cells of the spread table from the cell of
	// the infantry (the bridge layer when it stands on one); an earlier
	// tie wins. Only while PreferredTargetCell is the zero cell, and only
	// at a cell within the usable area (with the level check).
	void Fire_GenMutator(SuperClass * super);

	// The psychic dominator the same way, unless one is under way
	// (PsyDom::Active) or the house has no enemy (EnemyHouseIndex -1):
	// around FootClass::Array, 38 cells of the spread table, counting the
	// feet at the head of each cell's object list (FirstObject while the
	// Foot flag holds) that are not allied, on the ground and can be mind
	// controlled for good.
	void Fire_PsyDom(SuperClass * super);

	// Fires a paradrop (also the spy plane and the psychic reveal: the AI
	// fires those types the same way) at PreferredTargetCell or, while that
	// is the zero cell, at a cell picked for PreferredTargetType: for 1
	// (QuarryType Anything) a free place of 5 by 5 cells
	// (MapClass::NearByLocation, any zone, bridges allowed, picked by the
	// frame) near the base of the enemy house (EnemyHouseIndex; the house
	// itself without one), its BaseCenter or, while that is the zero cell,
	// BaseSpawnCell, moved two cells on in X and Y; for another type
	// PickTargetByType. Nothing at the zero cell.
	void Fire_ParaDrop(SuperClass * super);

	// Fires the lightning storm, unless one is under way
	// (LightningStorm::IsActive) or the house has no enemy
	// (EnemyHouseIndex -1), at PreferredTargetCell or, while that is the
	// zero cell, at PickIonCannonTarget's cell for PreferredTargetType 1
	// (Anything), PickTargetByType's for another. Nothing at the zero cell.
	void Fire_LightningStorm(SuperClass * super);

	// The computer house's superweapons (YRpp's name): nothing for a
	// house a human controls (IsControlledByHuman, in line). Each ready
	// (IsReady) superweapon of Supers, in order (null entries passed over),
	// by its type's Type: a nuke (0), with an enemy, as the lightning storm
	// picks its cell (no check for one under way); the lightning storm
	// (2) Fire_LightningStorm; the paradrops, spy plane and psychic reveal
	// (5, 6, 8, 11) Fire_ParaDrop; the dominator (7) Fire_PsyDom; the
	// genetic mutator (9) Fire_GenMutator; the force shield (10) at
	// PreferredDefensiveCell2 or, while that is the zero cell, at
	// PreferredDefensiveCell unless that is the zero cell too or was set
	// [General] AISuperDefenseFrames or more frames ago. Other types are
	// not fired.
	void AI_TryFireSW();

	// The cell of a techno of the enemy house (EnemyHouseIndex) chosen at
	// random among the eligible ones of the highest [General]
	// AIIonCannon...Value for the house's AIDifficulty, or the zero cell.
	// See housesupertargets.cpp. `result` is returned.
	CellStruct * PickIonCannonTarget(CellStruct * result) const;

	// A __fastcall function of the executable (the house in ECX, the type
	// index in EDX): sends `count` aircraft of AircraftTypeClass::Array's
	// `aircraftTypeIndex` in from a cell on the house's edge (StartingEdge,
	// else GetEdge; MapClass::PickCellOnEdge for a Winged object), each
	// made (slot 35 CreateObject, ScenarioInit raised around it) and
	// marked Spawned, given `mission` (queued), `destination` and `target`
	// when they are set, put down at the centre of the edge cell (slot 54
	// Unlimbo, facing north, ScenarioInit raised) and started on the
	// mission (slot 123). Answers the aircraft placed; when one cannot be
	// made, the count so far; when one cannot be put down, it is deleted
	// and the answer is the count so far less one (quirk kept). YRpp's
	// name.
	int OPENYR_FASTCALL SendSpyPlanes(int aircraftTypeIndex, int count, Mission mission, AbstractClass * target,
		AbstractClass * destination);

	// Picks the vehicle a computer house builds next into
	// ProducingUnitTypeIndex (only while it is -1); always answers 15 (the
	// frames until the next pick). See houseunitchoice.cpp. YRpp's name.
	int AI_VehicleConstructionUpdate();

	// The same teams' pick for infantry (ProducingInfantryTypeIndex) and
	// aircraft (ProducingAircraftTypeIndex), without the harvester step;
	// 15 always. See houseunitchoice.cpp. Named by behavior.
	int AI_InfantryConstructionUpdate();
	int AI_AircraftConstructionUpdate();

	// The building pick (YRpp's name; Update calls it): 15 at once while a
	// building is chosen (ProducingBuildingTypeIndex) or the house has no
	// construction yard; otherwise the next node of the base plan to build
	// (Base.NextBuildable) is looked at. A Naval node goes from the plan
	// unless NodeLogic_1F0 (the next one is taken); a -3 node goes and the
	// wall ring is planned (PlanBaseWalls), 1. A -1 node, or a WallTower
	// node without a cell, is planned: by the rules' AIPickWallDefensePercent
	// for the AI's difficulty (a draw 0..99 below it) walls go around the
	// last walled building (PlanWallAroundBuilding) and the node leaves the
	// plan; else a defence is planned at it (PlanBaseDefense, on Cells_38
	// when that has cells); when nothing could be planned the node (and,
	// for a WallTower node, the one then in its place) leaves the plan; 1
	// either way, except after a successful defence plan, which goes on as
	// below. A -2 node answers 15. A node whose type's drain would leave
	// the house short of power (PowerDrain + Drain above PowerOutput less
	// PowerSurplus), unless the type is a BuildConst or drains nothing, the
	// power blackout is running or the house is being drained, gets the
	// side's power plant (GDIPowerPlant for side 0, ThirdPowerPlant for 2,
	// else NodAdvancedPower when its prerequisites are met, else
	// NodRegularPower) put in before it, 1. Otherwise an upgrade node (its
	// type's PowersUpToLevel -1, a PowersUpBuilding and a cell) loses its
	// cell when no building of the upgraded type stands there or that
	// building can take no more; the node's type becomes the building
	// chosen, 15. See housebaseplan.cpp for the quirks.
	int AI_BaseConstructionUpdate();

	// The house gives up (YRpp's name; Update calls it when nothing is
	// left in a multiplayer game): Defeated is set; a computer house of
	// the rules' top IQ makes the computer houses paranoid (AllyAIHouses,
	// with Paranoid rules in a multiplayer game); in capture the flag the
	// flag comes off its holder or its home cell; with the scenario's
	// 0x800 flag in a multiplayer game its living vehicles go (UnInit).
	// The player at this computer becomes an observer: beacons deleted,
	// the thumb bar closed (DefeatClosedThumb), the map cleared of shroud,
	// the radar on, the chat sent to all, the diplomacy dialog refreshed
	// when on top, and unless that player is the Observer
	// "TXT_PLAYER_DEFEATED" in the message list and "EVA_YouHaveLost".
	// Another taking-part house has MapIsClear set and, unless it is the
	// Observer, the same message and "EVA_PlayerDefeated". Then the living
	// taking-part houses are counted (alive, humans); while two of them
	// are not allied both ways and more than one is alive with a human
	// among them the game goes on. Otherwise (the game seen as complete
	// when all are allied: SawCompletion, and one counted alive) the thumb
	// bar reopens when this call (or an earlier one) closed it, and the
	// player at this computer wins when not defeated, else wins when one
	// is alive in a cooperative mode (slots 1 and 2) with a human house
	// left, else loses. See houseendgame.cpp.
	void AcceptDefeat();

	// (?) Whether AcceptDefeat closed the thumb bar for the defeated
	// player at this computer; it reopens it when the game ends. Set or
	// cleared only on that player's defeat, kept between calls. Named by
	// behavior.
	static bool DefeatClosedThumb; // 0x824410

	// (?) The computer player's think, every AITimer (Update starts the
	// timer with the answer: 106 .. 112 frames, a random 1 .. 7 of the
	// scenario's generator plus 105). See houseaithink.cpp: an enemy picked
	// in a multiplayer game, a defeated enemy forgotten, superweapons
	// fired (AI_TryFireSW), the AI mode kept (AIMode: 0 / 1 by money under
	// 25 credits, 3 for 900 frames after an attack, 4 selling everything),
	// and in a multiplayer game a fire sale when no factory stands and
	// money raised (AI_RaiseMoney) when CheckRaiseMoney asks. Named by
	// behavior.
	int AI_Think();

	// (?) Whether the house has an economy or can buy one back: true with
	// a refinery and a gatherer; otherwise by what it has (gatherers, war
	// factories, construction yards or an MCV of its BaseUnit on the map)
	// and what Available_Money covers: the country's harvester, the first
	// buildable war factory and refinery (see the definition for the
	// cases and the null types the executable calls through). Named by
	// behavior.
	bool IsEconomyViable();

	// (?) Whether the computer player must raise money for its economy:
	// 0 for a house a human controls or whose economy stands
	// (IsEconomyViable); with a refinery, 0 while one of the first two
	// BuildRefinery types is being built up (see the definition for the
	// quirk), else 1 unless the money covers the country's harvester (its
	// cost, or what its factory still needs while it is being made); with
	// none, the same for the first buildable refinery (or war factory).
	// Named by behavior.
	int CheckRaiseMoney();

	// (?) Raises money for the house's economy: the goal is the country's
	// harvester, the first buildable refinery or war factory (see the
	// definition); the base is sold from its last node (upgrades first)
	// until the balance and the refunds pass the goal's cost. Then every
	// factory of the house is deleted, nothing is in production, and the
	// harvester is produced (AIState_1E4 2) or the building goes into the
	// plan at the next node to build (AIState_1E4 1, the building pick
	// runs). Stopping at the first node, or running out of nodes, sends
	// the house hunting (All_To_Hunt). Always false; `urgency` is not
	// read. Named by behavior.
	bool AI_RaiseMoney(int urgency);

	// Not a game function: DynamicVectorClass<BaseNodeClass>'s insert as
	// the executable inlines it (0x50EB70's body): `node` goes in after
	// index `after` (moving the rest up), the list grown by its increment
	// when full (only storage of its own or none); nothing when it cannot
	// grow. An index past the count writes there and counts one more.
	static void InsertBaseNode(DynamicVectorClass<BaseNodeClass> & nodes, BaseNodeClass const & node, int after);

	// (?) Plans the naval yard of node `nodeIndex` of the base plan (wave
	// 26, w26c05; no caller in the executable reaches it): from the base's
	// cell (BaseCenter, or BaseSpawnCell while that is the zero cell), a
	// map with no water zone of 3,000 water cells or more, no spot within
	// 25 rings for the side's first BuildNavalYard type (its foundation
	// plus one each way), or no harvester way of at most 25 cells from
	// the land next to the base to the land next to a spot, takes the
	// node out of the plan and clears NodeLogic_1F0. Otherwise the spots
	// go by the path estimate to the land next to them (AttemptPath)
	// times their count plus their index; a "HARV" made for the search
	// tries them in that order (the first that has a way wins) and is
	// deleted. Along the way, from its last step onto a base-spacing cell
	// of this house (or from its start), every fourth cell from the third
	// gets a node of the side's first BuildDummy type before the yard's,
	// and the yard's node gets the spot. See housebaseplan.cpp for the
	// quirks. Named by behavior.
	void PlanNavalYard(int nodeIndex);

	// Wave 25b, the code between the functions (house/housegaps.cpp): the
	// functions no analysis had made, most of them reached by no caller.

	// (?) Update's cameo step on its own (0x4F9370): every superweapon of
	// the house whose charge moved on (HasChargeProgressed, asked with
	// whether this is the player's house) has its cameo redrawn when this
	// is the player's house.
	void Update_Super_Cameos();

	// (?) The building of Buildings that is on the map, of a type with
	// Storage, whose store has the most room left (Storage less the amount
	// it holds; the first of equal ones), or null (0x4F9670).
	BuildingClass * Find_Storage_With_Room() const;

	// (?) SuggestedTeams for this house, returned by value (0x4FA210): the
	// list TeamTypeClass::SuggestedTeams builds, copied (capacity and items
	// as VectorClass's copy has them, then Count and CapacityIncrement).
	DynamicVectorClass<TeamTypeClass *> Suggested_Teams(bool unused);

	// (?) Whether another house that is neither this one by index nor an
	// ally (an index of -1 counts as no ally) has at least one active
	// building of type index `typeIndex` (ActiveBuildingTypes) (0x4FBD00).
	bool Enemy_Has_Building(int typeIndex) const;

	// (?) The building type being produced (ProducingBuildingTypeIndex),
	// or null for -1 (0x4FD040).
	BuildingTypeClass * Producing_Building_Type() const;

	// (?) The zero position whatever is asked (0x4FD120: the CoordStruct at
	// 0xA8EFF8 copied into `result`; `unused` is not read).
	CoordStruct * Zero_Coords(CoordStruct * result, int unused) const;

	// (?) AI_Think's fire-sale urgency on its own (0x4FD940): 0 in AIMode
	// 3 or with a building on the map, alive and not in limbo, whose type
	// has a Factory; otherwise 4 (critical).
	int Check_Fire_Sale() const;

	// (?) At urgency 4 the house sells its base and hunts (IHouse
	// Fire_Sale then All_To_Hunt) and true; otherwise false (0x4FDCE0).
	bool AI_Fire_Sale(int urgency);

	// (?) The zone of `object`'s position (slot 18), -1 for null (0x4FFD50).
	int Which_Zone(ObjectClass const * object) const;

	// (?) The zone of the centre of `cell` (0x4FFD90).
	int Which_Zone(CellStruct const & cell) const;

	// (?) PowerOutput changed by `delta`, as AdjustPowerDrain changes the
	// drain, while the game is active (0x501750); the power plants
	// selected are redrawn and, when the house's being low on power
	// changes outside the scenario's start, its connection points are
	// told (none exist in this model).
	void Adjust_Power_Output(int delta);

	// (?) Whether no planning path but the selected one has a waypoint in
	// `cell` (0x5022F0): the twelve paths are made on demand as
	// GetPlanningWaypointAt makes them.
	bool Cell_Free_Of_Other_Paths(CellStruct const * cell);

	// (?) `waypoint` added to the selected planning path (0x502160, ret 4)
	// unless another path already has a waypoint in its cell (the same
	// test as Cell_Free_Of_Other_Paths, made in line); the twelve paths
	// made on demand, the selected one too. No caller in the executable.
	void Add_Planning_Waypoint(WaypointClass const * waypoint);

	// (?) The zero cell into `result`; the two other words are not read
	// (0x501AA0, ret 0xC).
	static CellStruct * Zero_Cell(CellStruct * result, int unused1, int unused2);

	// (?) A __fastcall (0x506CD0): `cell` brought into `rect` (each
	// coordinate at least the rectangle's start and below its end, where
	// it becomes the last cell, 16-bit sums) into `result`.
	static CellStruct * Clamp_To_Rect(CellStruct * result, RectangleStruct const * rect, CellStruct const * cell);

	// (?) The anger this house holds against `house` taken back
	// (UpdateAngerNodes with the negated level of its first node); nothing
	// for a house with no node (0x5093C0).
	void Forgive_House(HouseClass * house);

	// (?) The nuke kind (0x509B20), the body AI_TryFireSW holds in line
	// for its Nuke case: with an enemy (EnemyHouseIndex not -1), at the
	// preferred target cell, else at PickIonCannonTarget's (QuarryType 1)
	// or PickTargetByType's cell; nothing at the zero cell. No caller in
	// the executable reaches it. Named by behavior.
	void Fire_Nuke(SuperClass * super);

	// (?) The five settings from IQLevel to StartingEdge (+0x1D0 to
	// +0x1E0) as the constructor leaves them: IQ 0, tech level 1, no
	// allies, no starting credits, edge -1. In the executable a
	// constructor of the 20-byte block itself (`this` is the house plus
	// 0x1D0); HouseClass's constructor (0x4F54A0) holds the same five
	// stores in line and nothing calls this one. Named by behavior.
	void ResetStartingSettings();

	// (?) FireAtEnemy's ion cannon kind (0x509C10): with an enemy, at the
	// preferred target cell, else at PickIonCannonTarget's (QuarryType 1)
	// or PickTargetByType's cell; nothing at the zero cell.
	void Fire_Ion_Cannon(SuperClass * super);

	// (?) The force shield kind (0x509EC0): at PreferredDefensiveCell2,
	// else at PreferredDefensiveCell while AISuperDefenseFrames have not
	// passed since it was set; nothing at the zero cell.
	void Fire_Force_Shield(SuperClass * super);

	// (?) With an enemy, at the cell of the enemy's building (newest first)
	// that poses the greatest threat to this house (MapClass::
	// GetThreatPosed; a building of Translucency 15 counts a random 0 to
	// 100 instead); nothing when the enemy has none (0x50A350).
	void Fire_At_Enemy_Building(SuperClass * super);

	// (?) The country's IncomeMult (0x50C160).
	float Get_Income_Multiplier() const;

	// (?) PreferredDefensiveCell2 set (0x50DA40).
	void Set_Preferred_Defensive_Cell2(CellStruct cell);

	// (?) LostPoweredCenter's and RegainedPoweredCenter's work without the
	// count (0x50E1C0, 0x50E280): the house's units of `type` not in limbo
	// are deactivated (or reactivated), with the EVA line when any was and
	// the player hears this house.
	void Deactivate_Powered_Units(TechnoTypeClass * type);
	void Reactivate_Powered_Units(TechnoTypeClass * type);

	// (?) A __thiscall on a combo box (0x510D10): the eight entries
	// "<Player @ A>" to "<Player @ H>" added in that order (CB_ADDSTRING),
	// each with its item data 0x117B to 0x1182 (CB_SETITEMDATA). No caller.
	static void Fill_Player_Slot_Combo(void * combo);

	// (?) A superweapon was fired at `cell`: a computer house (no human,
	// its country not MultiplayPassive) defends against a type that is
	// AIDefendAgainst when the cell lies within [General]
	// AISuperDefenseDistance of its base (BaseCenter, else BaseSpawnCell;
	// the zero coordinate when both are unset) and a draw of 0..99 is at
	// most its difficulty's AISuperDefenseProbability: the preferred
	// defensive cell becomes its first construction yard's cell (or, with
	// none, the base cell) and is stamped with the current frame. Named
	// by behavior.
	void DefendAgainstSuperWeapon(SuperClass * super, CellStruct const & cell);

	// Whether the house can field every entry of the type's task force:
	// an entry whose type some factory of the house can build now (slot 37
	// FindFactory: occupied factories count, power required, CanBuild not
	// asked) passes; otherwise, in the campaign only (SessionClass GameMode
	// 0), a foot of the house of exactly that type (GetTechnoType) that the
	// team type may recruit (TeamTypeClass::CanRecruitUnit), looked for
	// from the last of FootClass::Array. False without a type or a task
	// force. YRpp's name.
	bool CanFillTaskForce(TeamTypeClass * type) const;

	// (?) The owner name of a multiplayer slot house: "<Player @ A>" for
	// 4475 up to "<Player @ H>" for 4482, the empty string for any other
	// number. Nothing is written when `size` is under 1. The executable
	// (a __fastcall free function: number in ECX, buffer in EDX) checks
	// only that `size` is at least 16 or clears the first byte, then
	// copies the whole name whatever the size (FIX HousePlayerAtNameBound,
	// see GetPlayerAtName, writes only what fits). Named by behavior.
	static void GetPlayerAtName(int houseNumber, char * buffer, int size);

	// (YRpp Unsorted::MuteSWLaunches; MERGE: game/globals.h.) Non-zero
	// keeps MakeAlly from speaking when an alliance becomes mutual. The
	// int at 0xA8B538 is SessionClass's MultiplayerObserver (+0x300), which
	// AcceptDefeat sets for the defeated player at this computer: bound to
	// it (wave 18b), so the two names are one int as in the executable.
	static int & MuteSWLaunches; // 0xA8B538

	// Ends the alliance with `other` on both sides. Nothing in a
	// multiplayer game when either country is MultiplayPassive. Sight is
	// taken back and given again around the change (DisplayClass::
	// RemoveAllSight / UpdateAllSight) and the anger at `other` grows by
	// one. Only when this house was allied with `other`: its bit leaves
	// Allies, the threat estimates are rebuilt, and when `other` was
	// allied back the same happens there (and `mutual` holds). In a
	// multiplayer game outside scenario setup a human's house then puts
	// "TXT_AT_WAR" with both names into the message list and redraws the
	// sidebar; with `announce`, when the break was mutual and either house
	// is the player's, "EVA_AllianceBroken" is spoken. See the function
	// for three quirks around AltAllies and the anger nodes.
	void MakeEnemy(HouseClass * other, bool announce);

	// Makes every computer house (not defeated, no human in control)
	// paranoid: IsParanoid is set and it allies with every other computer
	// house and breaks with every human one, without announcements. Only
	// when the game mode's slot 1 or the rules' AlliesAllowed says so and
	// the scenario has no teams. Reads nothing of `this`.
	void AllyAIHouses();

	// Allies this house with `other` (one-sided; nothing when CanAlly
	// refuses): the bit enters Allies, the threat estimates are rebuilt,
	// the anger at `other` is taken back and it stops being the enemy.
	// While a scenario is set up the bit is also kept in AltAllies, and
	// outside the cooperative campaign nothing more happens then.
	// Otherwise: a human's alliance in a multiplayer game with a
	// taking-part country sets the computer houses against the humans when
	// the rules are Paranoid (AllyAIHouses); every techno of this house in
	// the logic list that aims at something of this house or of an ally
	// loses its target; in a multiplayer game a human's house puts
	// "TXT_HAS_ALLIED" into the message list and, with `announce`, the
	// announcer speaks (formed / enemy alliance formed when `other` is
	// allied back, else requesting / requested for the player's side of
	// it); the sidebar is redrawn. Sight is taken back and given again
	// around all of it.
	void MakeAlly(HouseClass * other, bool announce);

	// IHouse::All_To_Hunt (slot 14 of the interface at +0x24): every
	// techno of the house on the map goes hunting: foot objects leave
	// their team and queue Mission::Hunt, a building with occupants sends
	// them out (0x457DE0). An Insignificant object held under a unit's
	// mind control is destroyed instead when no human plays the house.
	// AllToHunt is set; answers 0 (S_OK).
	long OPENYR_SYSTEM_CALL All_To_Hunt() override;

	// Kills everything whose original owner (TechnoClass::
	// GetOriginalOwner) is this house, each with its own health as damage
	// from the rules' C4Warhead (defenses ignored, passengers kept in),
	// after a temporal weapon on it has let go. An object another house
	// holds under mind control is passed over when its controller's
	// capture manager answers 0x472330. The walk stays on an index whose
	// object was killed and moves on when the same object comes up twice.
	void DestroyAll();

	// (?) The map action TeleportAll: every vehicle and infantry of the
	// house that is not inside a transport, from the last of
	// FootClass::Array, is chrono-warped (FootClass slot 322) to the next
	// cell around `cell` in spread-table order that it may enter (slot
	// 107); infantry to a free spot of that cell. The place in the table
	// carries over from object to object and the walk ends for good past
	// entry 0x15E. Nothing for the zero cell. Named by behavior.
	void ChronoWarpForcesTo(CellStruct cell);

	// (?) Works out which edge of the map the base is nearest and stores
	// it in Edge: the position is `building`'s when it is a primary
	// factory that builds buildings, else that of the house's primary
	// construction yard, else its last construction yard on the map, else
	// its first building there; the edge is the nearest of the four edge
	// midpoints of the visible area (north, east, south, west = 0..3).
	// Without a position Edge is left alone. Answers GetEdge(). Named by
	// behavior (a construction yard coming online calls it).
	int UpdateEdgeFromBase(BuildingClass * building);

	// (?) The base plan forgets `building`: outside Armageddon mode, the
	// first node of the plan (Base.BaseNodes) with the building's type at
	// the building's cell is looked for; every other node at that cell is
	// moved to the zero cell (the static at 0xA8EF98), and in a
	// multiplayer game (SessionClass::GameMode not 0) the node itself,
	// when its type IsBaseDefense, gets type -1 and the zero cell. Nothing
	// without such a node. Named by behavior (BuildingClass::Limbo calls
	// it).
	void ForgetBaseNode(BuildingClass * building);

	// (?) Fills the base plan (Base.BaseNodes, emptied first) with the
	// building types the AI house would build, in order: the candidates
	// are the types of its parent country's owner bit, of its side (or
	// any), AIBuildThis, within its tech level, its required / forbidden
	// houses and (superweapons off) not a superweapon the options may
	// switch off unless BuildTech. The construction yard and the power
	// plant (BuildConst, BuildPower: FirstBuildableFromArray) come first,
	// then the candidates in passes as their prerequisites are met (the
	// barracks and the war factory tried first, a GAPLUG when nothing
	// else fits), extra refineries at random places behind the first, and
	// the side's base defence gaps (-1) at random places from the fourth
	// entry. Each node has no cell. Named by behavior.
	void GenerateBaseNodes();

	// (?) Moves every node of the base plan by `delta` (BaseNodeClass::
	// ShiftBy), the last node first. Named by behavior (the map's resize,
	// 0x565C10, moves each house's base with the map).
	void ShiftBaseNodes(CellStruct delta);

	// The scorers FindBuildLocation ranks candidate cells with: the cell,
	// its place in the list and the direction asked for; the lowest score
	// wins. The executable passes their address (they take the house in
	// ECX and the cell in EDX).
	using BaseCellScorer = int (HouseClass::*)(CellStruct const & cell, int index, int direction) const;

	// (?) A scorer: `index` plus 1000 for each cell the larger of the two
	// distances from Base.Center along X and Y; `direction` is not read.
	// Named by behavior (the building AI, 0x443C60, passes it).
	int OPENYR_FASTCALL ScoreByDistance(CellStruct const & cell, int index, int direction) const;

	// (?) A scorer for PlanBaseDefense: `index` plus 1000 times (the
	// defence grid's value at the cell (PlanningGrid over the base area)
	// times 128, plus, unless `direction` is -1, how far the cell's
	// direction from Base.Center (a 256 step turn) is from `direction`
	// eighths: 0 .. 128 (255 less the gap past half a turn, a quirk
	// kept)). Named by behavior.
	int OPENYR_FASTCALL ScoreByDefense(CellStruct const & cell, int index, int direction) const;

	// (?) Where the AI puts a building of `type`, into `result` (the zero
	// cell for none). A Naval type: the free place for the first buildable
	// Shipyard's foundation plus two each way nearest BaseCenter (else
	// BaseSpawnCell), refused beyond AINavalYardAdjacency cells from the
	// first construction yard. Otherwise BaseCenter (else BaseSpawnCell)
	// while Base.Center is zero; else the cells of Base.Cells_24 are
	// ranked by `scorer` (a CloakGenerator by the distance from the base
	// centre instead) and, in that order, each with neighbours of the
	// house's base spacing is tried: the foundation is put on the side away
	// from them (AIBaseSpacing, one more for ProtectWithWall or
	// WantsExtraSpace) and three places along that side are tried, then
	// three a step closer with the spacing taken off; the first that is
	// free (MapClass::IsAreaFree with the spacing around), placeable
	// (slot 42), within two levels of the centre's cell and near the base
	// spacer (IsNearBaseSpacer) is the answer. Named after TS's
	// HouseClass::Find_Build_Location.
	CellStruct * FindBuildLocation(CellStruct * result, BuildingTypeClass * type, BaseCellScorer scorer,
		int direction);

	// (?) Adds `value` (at least 1) to the cells of `grid` (the base
	// area's cells, row by row: base.BaseAreaX .. Width, BaseAreaY ..
	// Height) within six cells of `object` (its Location's cell, the
	// distance by Math::sqrt): value / (1 + (distance - 1) / 10), the
	// distance taken as 1 below 1, added to the cell's value in double and
	// truncated. Named by behavior; a free function in the executable.
	static void AddDefenseValue(ObjectClass const * object, int value, int * grid, BaseClass const & base);

	// (?) Plans a base defence for node `nodeIndex`: the house's buildings
	// sum their anti-air, anti-armor and anti-infantry values by the
	// quarter (north, east, south, west) of the base they stand in, each
	// into its grid (AddDefenseValue); the quarter with the least (among
	// those holding cells of `cells`, when given) is the weak side. The
	// kind most wanted is the one whose share there falls furthest short
	// of the enemy prediction (UpdateEnemyPrediction); its list (the
	// side's base defences the house may build, AntiAirDefenses ..; the
	// first non-empty of armor, infantry, air when empty) gives the type,
	// by weight at random when there are several. For a node of a type
	// (a WallTower) that type is placed and the pick goes in the next node
	// when that is -1 (and with `cells` a wall node planned at the cell
	// leaves the plan); a -1 node becomes the pick. The cell: the best
	// FindBuildLocation by ScoreByDefense toward the weak side, or with
	// `cells` the least defended cell of that quarter, which leaves the
	// list. False when no type or no cell was found. PlanningGrid is the
	// chosen grid meanwhile. Named by behavior.
	bool PlanBaseDefense(int nodeIndex, DynamicVectorClass<CellStruct> * cells);

	// (?) The side's base defences (AlliedBaseDefenses, SovietBaseDefenses
	// or ThirdBaseDefenses by the country's SideIndex), last first, that
	// the parent country may own, within the house's TechLevel, with an
	// anti-air (anti-armor, anti-infantry) value above 0 and whose
	// prerequisites are among `owned`. Named by behavior.
	DynamicVectorClass<BuildingTypeClass *> AntiAirDefenses(DynamicVectorClass<BuildingTypeClass *> const & owned) const;
	DynamicVectorClass<BuildingTypeClass *> AntiArmorDefenses(DynamicVectorClass<BuildingTypeClass *> const & owned) const;
	DynamicVectorClass<BuildingTypeClass *> AntiInfantryDefenses(DynamicVectorClass<BuildingTypeClass *> const & owned) const;

	// (?) Plans the wall ring round the base: the base area grown by a cell
	// each way; along each side (top, bottom, left, right, without the
	// corners twice) runs of good cells (within two levels of the base
	// centre, the cell and the one outside not water, rock or ice, no
	// overlay, building or terrain object on either, flat, in the usable
	// area) become wall nodes (the first buildable ConcreteWalls), a run of
	// five or more with a gate (EWGates along rows, NSGates along columns,
	// three cells) at its middle. A run ends at a bad cell; one that ends
	// at a cell that is only covered (an overlay or a slope) is walled
	// whatever its length, without a gate, and so is the run after such
	// cells. The walls, then the gates, go at the end of the plan; the
	// base area becomes the grown one. Named by behavior.
	void PlanBaseWalls();

	// (?) Walls round the last building of the plan before node `index`
	// that is built, ProtectWithWall and not already followed by a wall
	// node: wall nodes (the first ConcreteWalls of the house's side or of
	// any side) on the ring of cells round its foundation, each put in
	// right after the building's node. False when there is no such
	// building. Named by behavior.
	bool PlanWallAroundBuilding(int index);

	// (?) The map action that hands a house its base back: the last
	// building of a BuildConst type that is on the map becomes the base:
	// BaseSpawnCell is its cell, a computer house in a multiplayer game
	// runs AllyAIHouses, an empty base plan is generated (as in a running
	// game), and the plan's first node and Base.Center move to the cell.
	// Nothing without such a building. Named by behavior.
	void RestartBaseAtConYard();

	// MakeAlly with the house of ArrayIndex `index` (unchecked).
	void MakeAlly(int index, bool announce);

	// MakeEnemy with the house of ArrayIndex `index` (unchecked).
	void MakeEnemy(int index, bool announce);

	// (?) MakeAlly with the house that owns `object` (its slot 15,
	// GetOwningHouse); nothing for a null object. No caller in the
	// executable. Named by behavior (house/houseowner.cpp).
	void MakeAllyOfOwner(AbstractClass * object, bool announce);

	// (?) MakeEnemy with the house that owns `object` (its slot 15,
	// GetOwningHouse); nothing for a null object. No caller in the
	// executable. Named by behavior (house/houseowner.cpp).
	void MakeEnemyOfOwner(AbstractClass * object, bool announce);

	// (?) Reads the house's section of a scenario (named PlainName):
	// TechLevel (the scenario's by default), Credits (times 100 into
	// StartingCredits), PlayerControl; Balance is StartingCredits, plus the
	// rules' CampaignMoneyDeltaEasy / Hard for the player's house in a
	// campaign on easy / hard (Campaign::Difficulty 0 / 2), not below 0.
	// UIName= (31 characters into UINameString) makes UIName the string
	// table's text for it, else the country's UIName is copied. Then the
	// ratios (RatioAITriggerTeam by default its own, the others 75; the
	// RatioTeamUnits key goes to RatioTeamBuildings), SideIndex from the
	// country (-1 as 0), IQ (above the rules' MaxIQLevels it is 1) into
	// both IQ levels, Edge (-1 by default) into StartingEdge, Color (by
	// default the scheme index it has) with Color and LaserColor made from
	// it (see the definition), AIGeneral cleared, an alliance with itself
	// and the Allies list (MakeAlly, quietly), TeamDelayTimer started as
	// AssignHandicap does, the base plan's own section (BaseClass::Read_INI
	// at +0x5700) and Base.Owner set to the house. Two quirks around the name
	// and the timer are kept (see the definition). Named by behavior.
	void Read_INI(CCINIClass & ini);

	// (?) Read_INI's counterpart: the house's section (PlainName) emptied
	// (INIClass::Clear), then Country (the type's ID), TechLevel, Credits
	// (StartingCredits / 100, toward zero), IQ (IQLevel), Edge
	// (StartingEdge), PlayerControl, Color (the scheme's name), Allies (the
	// AltAllies bits of the houses that exist, by ArrayIndex), UIName when
	// it is not empty, and the base plan's keys (BaseClass::Write_INI at
	// +0x5700). Named by behavior.
	void Write_INI(CCINIClass & ini);
	// (?) The map's houses written (the INI in ECX, a __fastcall; the
	// scenario writer calls it): [Houses] emptied (INIClass::Clear), then
	// for each house in HouseClass::Array order the key "%d" of its index
	// set to its PlainName; then every house writes its own section
	// (Write_INI). The count is read again each round. Named by behavior;
	// LoadFromINIList's counterpart.
	static void Write_INI_List(CCINIClass & ini);

	// The map's houses (YRpp; the INI in ECX, a __fastcall): for each key
	// of [Houses] a house of the country its section's Country= names (-1
	// as 0) is made, PlainName the key's value (20 characters); then every
	// house reads its section (Read_INI) and, outside a network game
	// (SessionClass::GameMode 0), gets the scenario's Difficulty1 as its
	// handicap when a human controls it (IsHumanPlayer or
	// IsInPlayerControl), Difficulty2 otherwise (AssignHandicap). Without
	// any house one is made for every country and reads its section.
	// A house that could not be made has its name written through null
	// (the fix HouseListNoMemory skips it).
	static void LoadFromINIList(CCINIClass * ini);

	// (?) Color from the house's colour scheme: an index below 0 becomes
	// 5 and a scheme that is missing is replaced by scheme 5 (the
	// executable logs it, through the logger that does nothing); the pixel
	// of the scheme's MainShadeIndex in its LightConvert's PaletteData (a
	// byte or a word by its BytesPerPixel) is unpacked with the display's
	// shifts (each channel: down by the ShiftLeft global, low byte up by
	// the ShiftRight one). Named by behavior; ScenarioClass::AssignHouses
	// calls it, Read_INI has its own copy.
	void SetColorFromScheme();

	// (?) Scales the vector (`red`, `green`, `blue`) to a length of 240,
	// each part held to at most 255 (a NaN part stays); all three become
	// 255 for a zero (or NaN) length. The length is the game's table
	// square root (Math::sqrt) of the squares summed red, blue, green;
	// computed with the game's chopped rounding (runtime/fpu.h). A
	// __fastcall (`red` in ECX, `green` in EDX); Read_INI's LaserColor
	// goes through it. Named by behavior.
	static void Scale_Color(double * red, double * green, double * blue);

	// (?) The computer player's money state (AIState_1E4) after a
	// production step of `kind` (the building AI passes Aircraft or
	// Building, or a type's kind), in a multiplayer game only, for a house
	// no human controls. Against the rules'
	// AIAlternateProductionCreditCutoff and Available_Money: state 0 goes
	// to 1 (2 for a building) below the cutoff; 1 back to 0 at or above
	// it, else to 2 for a building; 2 back to 0 at or above it, else stays
	// when the house has an active barracks and war factory of the rules'
	// BuildBarracks / BuildWeapons, PowerDrain <= PowerOutput and the
	// scenario's random 0 .. 1 gives 1, else goes to 1 unless for a
	// building; 3 back to 0 above it. Named by behavior.
	void UpdateAIState(AbstractType kind);

	// (?) LaserColor made from Color as Read_INI makes it: scaled to a
	// length of 240 (parts held to 255, all 255 for black), parts under 96
	// dropped (not for black), scaled again (Scale_Color in line, the
	// squares summed blue, green, red) and truncated. Named by behavior;
	// ScenarioClass::AssignHouses calls it after SetColorFromScheme.
	void UpdateLaserColor();

	// (?) Whether a building of `type` at `cell` would be near this
	// house's base: always in the campaign; otherwise whether any cell
	// around the foundation carries the house's bit in BaseSpacerOfHouses:
	// from the rules' AIBaseSpacing + 1 cells before the foundation to
	// 2 * AIBaseSpacing + 1 past it, both ways (a quirk kept). Named by
	// behavior; the AI's placement code (0x5060B0, 0x443C60) asks it.
	bool IsNearBaseSpacer(BuildingTypeClass * type, CellStruct const & cell) const;

	// (?) Where the AI puts the upgrade `upgrade`: the cell of the house's
	// building of the type named by its PowersUpBuilding that can take it
	// (BuildingClass::CanTakeUpgrade): for an upgrade to the next level
	// (PowersUpToLevel -1) the one with the fewest upgrades, the first of
	// them (one with fewer than the type's Upgrades + 10); for an upgrade
	// to a set level the last one with none. {0, 0} when the name is no
	// building type or no building qualifies. The cell is the building's
	// Location over 256 (rounded toward zero). Written to `result`, which
	// is also the answer. Named by behavior; the building AI (0x443C60)
	// asks it.
	CellStruct * FindUpgradeCell(CellStruct * result, BuildingTypeClass const * upgrade) const;

	// (?) Whether the AI may build its base plan's `node` now: yes for a
	// node without a type, no for a type index past BuildingTypeClass's
	// array; a refinery (ResourceGatherer and ResourceDestination) while
	// CountResourceGatherers is below the rules' AISlaveMinerNumber for
	// the house's AIDifficulty; in the campaign anything else; otherwise a
	// type with a primary weapon or that makes power, a wall when one of
	// the eight cells around the node holds a building of the house, and
	// anything else once AIRestrictReplaceTime frames have passed since
	// LATime. Named by behavior.
	bool IsBaseNodeReady(BaseNodeClass const & node) const;

	// The ore held (OwnedTiberium) over TotalStorage; 0 when the amount
	// truncates to nothing. Not tested against a zero capacity.
	double GetStoragePercentage() const;

	// The house's factory whose object in production is of `type`; null
	// when none.
	FactoryClass * GetFactoryProducing(TechnoTypeClass const * type) const;

	// The first building of BuildingTypeClass::Array index `typeIndex`
	// the house has on the map (and in zone `zone` of the base, WhichZone,
	// unless it is -1); null when OwnedBuildingTypes counts none or none
	// is found.
	BuildingClass * FindBuildingOfType(int typeIndex, int zone);

	// (?) One more building that powers units of `type`: on the first
	// (PoweredUnitCenters becomes 1) every unit of that type the house
	// has on the map is reactivated and, in a running game when the
	// player hears it and no scenario is being set up,
	// "EVA_RobotTanksBackOnline" is spoken. Named by behavior.
	void RegainedPoweredCenter(TechnoTypeClass * type);

	// The reverse: when the last one goes (PoweredUnitCenters 0) the units
	// of `type` are deactivated and "EVA_RobotTanksOffline" is spoken.
	void LostPoweredCenter(TechnoTypeClass * type);

	// Takes the flag from `holder`: a unit drops it (UnitClass::
	// FlagRemove), anything else has the flag taken off the cell under it
	// (only on the map). When that worked and `holder` is the flag's
	// holder, the house's holder is cleared. With `clearHome` the flag's
	// home cell (OurFlagCoords, when set) loses its overlay index and is
	// unset. Answers whether the flag came off; false at once for a null
	// holder.
	bool UpdateFlagCoords(AbstractClass * holder, bool clearHome);

	// `unit` picks up the flag (capture the flag): unless it is null or
	// in limbo (then false), the flag is taken from its holder first
	// (UpdateFlagCoords with `clearHome`), attached to the unit
	// (UnitClass::FlagAttach with this house's country index) and the unit
	// becomes the holder; true.
	bool PickedUpFlag(UnitClass * unit, bool clearHome);

	// The flag is dropped at `where` (capture the flag): nothing (false)
	// off the map. Otherwise the flag is first taken from its holder
	// (UpdateFlagCoords with `clearHome`, its answer dropped) and planted
	// on `where`'s cell (CellClass::PlaceFlag with the country's index);
	// failing that, on the cell NearByLocation finds around `where` (speed
	// 1, no zone, 1 x 1, bridges allowed, nearest the zero cell, so picked
	// by the frame number), false when none is found or it fails there
	// too. Planted, the cell becomes the flag's holder (OurFlagCarrier);
	// true.
	bool DroppedFlag(CellStruct const & where, bool clearHome);

	// The whole map covered again for this house (MapClass::Reshroud),
	// unless a spy satellite keeps it open (SpySatActive).
	void ReshroudMap();

	// (?) The warning animation of a psychic dominator: `animName`'s type
	// over `target`, carrying `bullet`, owned by `house`, invisible.
	// (A __fastcall free function in the executable: house in ECX, target
	// in EDX.)
	static AnimClass * PsiWarn(HouseClass * house, AbstractClass * target, BulletClass * bullet, char const * animName);

	// A building of this house is under attack (a strange building is
	// not): the house the player hears about reports it on the radar and
	// speaks "EVA_OurBaseIsUnderAttack" with the rules' base-under-attack
	// sound, or "EVA_OreMinerUnderAttack" without a sound for a resource
	// gatherer that undeploys into a vehicle; a house allied to the
	// player (not a passive country in a multiplayer game) reports
	// "EVA_OurAllyIsUnderAttack". The radar event decides whether anything
	// is said. Then every tag of the house hears event 6.
	void BuildingUnderAttack(BuildingClass * building);

	// The house has just made `techno`: IsBuiltSomething and
	// RecheckTechTree are set, the type's index is kept as the last one
	// built of its kind and counted in the matching FactoryProduced*
	// counter (unless the type is DontScore), and the type's CreateSound
	// (or the rules' sound for the kind) plays at the object.
	void RegisterJustBuilt(TechnoClass * techno);

	// (?) The player starts placing `building`, the finished product of the
	// factory building `factory` (SelectClass::Action calls it when a ready
	// cameo is clicked). Only for the player's house, when nothing is
	// being placed (DisplayClass::CurrentBuildingType) and with both
	// pointers given; else false. Everything is deselected, the repair and
	// sell modes are switched off, the power, planning and beacon modes
	// and the aimed superweapon cleared; the building, its type
	// (BuildingClass::Type, read unchecked: the product is a building) and
	// this house's ArrayIndex become the map's placement state; the
	// building's foundation (slot 66 with the bib) is the active one, the
	// cursor goes to the factory's cell (slot 110) and the factory is
	// marked for a redraw (slot 73, Change); true. YRpp's sub_4FB840; named
	// by behavior.
	bool BeginPlacement(BuildingClass * factory, TechnoClass * building);
};

// One candidate cell of the AI's base planning (YRpp BasePlanningCell).
struct BasePlanningCell
{
	int Weight;           // +0x00
	CellStruct Position;  // +0x04
};
static_assert(sizeof(BasePlanningCell) == 8);

// The list the base planning routines collect cells in (YRpp
// BasePlanningCellContainer, GeneralStructures.h).
struct BasePlanningCellContainer
{
	BasePlanningCell * Items = nullptr;  // +0x00
	int Count = 0;                       // +0x04
	int Capacity = 0;                    // +0x08
	bool Sorted = false;                 // +0x0C
	unsigned Unknown_10 = 0;             // +0x10

	// Moves the items to a new block `additionalCapacity` cells larger
	// and clears Unknown_10; false (and nothing changed) for a negative
	// amount or when the allocation fails. Sorted is left alone.
	bool AddCapacity(int additionalCapacity);

	// The qsort order, by Weight ascending: 1 when the first weighs
	// more, -1 when less, 0 on a tie.
	static int Comparator(void const * left, void const * right);
};

// (?) The campaign difficulty chosen in the menus (0 easy, 1 normal, 2
// hard): the dialogs at 0x4E1DE0 and 0x55FAA0 store it, the scenario start
// (0x686B20) and HouseClass::Read_INI read it. Named by behavior; declared
// here with its first converted reader until a menu or scenario header
// takes it (MERGE). It is the options' Difficulty
// (GameOptionsClass::Instance, +0x04) by its address.
namespace Campaign {
extern int & Difficulty; // 0xA8EB64
} // namespace Campaign
