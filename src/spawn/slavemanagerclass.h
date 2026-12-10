#pragma once

#include "abstract/abstractclass.h"
#include "core/basicstructures.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"

class CellClass;
class InfantryClass;
class InfantryTypeClass;
class TechnoClass;

// One slave of a slave miner. Names from YRpp's SlaveManagerClass.h.
struct SlaveControl
{
	// YRpp SlaveControlStatus.
	enum : int
	{
		Unknown = 0,
		ScanningForTiberium = 1,
		MovingToTiberium = 2,
		Harvesting = 3,
		BringingItBack = 4,
		Respawning = 5,
		Dead = 6,
	};

	// 0x14 bytes in the executable (32-bit pointers).
	InfantryClass * Slave = nullptr;  // +0x00
	int State = 0;                    // +0x04
	CDTimerClass RespawnTimer;        // +0x08
};

// The slaves of a slave miner (YRpp SlaveManagerClass.h), 0x64 bytes: an
// AbstractClass (0x24 bytes) followed by the fields below; of the embedded
// DynamicVectorClass<SlaveControl*> SlaveNodes at +0x38 only Items and
// Count are declared. The vtable at 0x7F31F8 has AbstractClass's 24 slots.
// Since wave 23b Update 0x6AF5F0 (slot 23) and its 0x6AF6C0, 0x6AFD60 and
// 0x6B04C0 are converted.
class SlaveManagerClass : public AbstractClass
{
public:
	// YRpp SlaveManagerStatus.
	enum : int
	{
		Ready = 0,
		Scanning = 1,
		Travelling = 2,
		Deploying = 3,
		Working = 4,
		ScanningAgain = 5,
		PackingUp = 6,
	};

	// Slot 11 (+0x2C): 72, YRpp AbstractType::SlaveManager.
	// gamemd 0x6B1380 SlaveManagerClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::SlaveManager; }

	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x6B1370 SlaveManagerClass::Size() const
	int Size() const override { return 0x64; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 5 (+0x14), IPersistStream: Internal_Load, then the loading
	// constructor (the node vector emptied, the respawn timer restarted
	// at 0 frames), the node count and each node's 0x14 bytes read into a
	// new node; then every node's slave, the owner and the slave type go
	// to the swizzle manager. The last read's result.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): Internal_Save, the node count and each node's 0x14
	// bytes; stops at the first failed write. The last write's result.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 13 (+0x34): AbstractClass's, then the manager's state and every
	// node's, last node first.
	void ComputeCRC(CRCEngine & crc) const override;

	// Builds the slave of `node` from SlaveType for the owner's house and
	// takes it off the map; the node keeps whatever CreateObject answered,
	// null included.
	void CreateSlave(SlaveControl * node);

	// Marks the node holding `slave` dead and starts its respawn countdown
	// (RegenRate frames); the slave forgets its owner.
	void LostSlave(InfantryClass * slave);

	// The miner packs up: the manager turns Ready and every living slave
	// is told to guard.
	void AllGuard();

	// (?) The miner starts out (undeploys to look for ore): a Ready
	// manager turns Scanning with no further scan planned (LastScanFrame
	// 0x7FFFFFFF), and every living slave is told to guard (slot 244),
	// from the last node down. Nothing in any other state. Named by
	// behavior.
	void StartScanning();

	// The miner deploys: a Ready manager turns Working and every living
	// slave is told to guard.
	void Deploy2();

	// (?) The same body as Deploy2 (a second copy in the executable): a
	// Ready manager turns Working, no further scans, every living slave
	// guards. UnitClass::TryToDeploy calls this one. Named by behavior.
	void Deploy();

	// Whether a Ready miner should deploy now: always for a house no
	// human plays, when it stands on ore, or when ore lies within
	// [General] SlaveMinerShortScan and the last look is
	// SlaveMinerKickFrameDelay frames old.
	bool ShouldWakeUpNow();

	// The owner is gone (`killer` killed it, or `houseKiller` did): every
	// slave is set free. Nothing without an owner, and the owner is
	// forgotten at the end. In a running game each slave loses its
	// SlaveOwner; one in limbo registers its destruction by `killer` (slot
	// 56) and goes away (slot 62). The others change sides (slot 245) to
	// the killer's owner, else to `houseKiller`, else to the first house
	// whose type is of side "Civilian", then guard (slot 244) and cheer
	// (slot 226, forced); with no house to go to a slave takes its whole
	// health as damage from [CombatDamage] C4Warhead (slot 91) instead.
	// SlavesFreeSound plays at the first slave freed (the last in the
	// list), outside scenario set-up.
	void Killed(TechnoClass * killer, HouseClass * houseKiller);

	// (?) The cell the slaves come home to, written through `result`,
	// which is answered: for a building owner the cell on its east edge
	// half way down its foundation (its cell plus width - 1 and height / 2,
	// the bib left out), else the owner's cell. The owner is not checked
	// for null on the second path. Named by behavior.
	CellStruct * HomeCell(CellStruct * result) const;

	// (?) Whether `cell` is home for `slave`: the map cell of the home
	// (computed as HomeCell does), or, for a building owner, the cell north
	// of HomeCell when the owner covers it; and `slave` is one of this
	// manager's (the nodes searched from the last). Named by behavior.
	bool IsHomeCell(InfantryClass * slave, CellClass * cell) const;

	// (?) A cell near `cell` where the owner, the size of what it deploys
	// to, can be put down (0x6B0300): the size is the owner's foundation
	// for a building owner (width, then the height without the bib), the
	// foundation of the type's DeploysInto otherwise (1 x 1 without one);
	// the place is the map's NearByLocation around `cell` for speed type 1
	// in the zone the owner's cell has for movement zone 0 (not on a
	// bridge), with no overlay, any level, no bridge head, nearest `cell`,
	// and the block buildable. The zero cell (0xB0B5B8) when none is found;
	// otherwise one cell more east when the width is above 2 and one more
	// south when the height is. Written through `result`, which is
	// answered. The owner is not checked for null on the second path (the
	// original reads its type through null). Named by behavior.
	CellStruct * NearByDeployCell(CellStruct * result, CellStruct cell) const;

	// (?) The manager moves on with its miner (0x6B0DB0): for a vehicle
	// owner with a Destination, the deploy cell near the destination's
	// cell (NearByDeployCell); none: the manager turns Ready, its last
	// scan now, and the owner queues Guard; else the owner is sent to that
	// cell (slot 288, true), queues Move, the manager turns Travelling with
	// no further scan planned (LastScanFrame 0x7FFFFFFF) and every living
	// slave guards (slot 244, the last node first). For a building owner
	// with an ArchiveTarget the same search around the archive target's
	// cell: found, the owner's ArchiveTarget becomes that cell, the
	// manager turns PackingUp with no further scan planned and the slaves
	// guard; none, nothing changes. Any other owner queues Guard and the
	// manager turns Ready, its last scan now. Without an owner the mission
	// is queued through null (see FIX SlaveRelocateNoOwner, which changes
	// only the manager's state and last scan). Named by behavior; a slave
	// miner's base being sold (BuildingClass::Mission_Selling) calls it.
	void Relocate();

	// Slot 23 (+0x5C): once every 10 frames (RespawnTimer, started again
	// with 10 when its time is up; nothing while it runs) a manager with an
	// owner runs its slaves (UpdateSlaves) and then its miner
	// (UpdateMiner).
	void Update() override;

	// (?) The slaves' frame (0x6AF6C0), node by node from the first (the
	// count read again after each). A node without a slave that is not
	// Dead turns Dead with its respawn countdown started (RegenRate). Then
	// by the node's state:
	// - ScanningForTiberium: ore within [General] SlaveMinerSlaveScan
	//   (leptons over 256, toward zero) of the slave (slot 206, 0): the
	//   slave is sent to its cell (slot 288, true), queues Move and the node
	//   turns MovingToTiberium; none: the slave drops its archive target,
	//   is sent home (HomeCell) the same way and the node turns
	//   BringingItBack.
	// - MovingToTiberium: on ore land (the slave's cell, IsTiberiumLand) it
	//   queues Harvest and the node turns Harvesting; without a destination
	//   the node turns ScanningForTiberium.
	// - Harvesting: fully loaded, the slave keeps its cell as archive
	//   target, is sent home, queues Move, and the node turns
	//   BringingItBack; off ore land it queues Guard, and when not
	//   harvesting any more, the node turns ScanningForTiberium.
	// - BringingItBack: at home (its map cell is HomeCell) without a
	//   destination it unloads to the owner (UnloadTiberiumTo), leaves the
	//   map (slot 53) and the node turns Respawning, the countdown started
	//   with ReloadRate; otherwise without a destination, or with one whose
	//   cell is more than [General] ApproachTargetResetMultiplier cells
	//   from home (Magnitude of the difference as a short), it is sent home
	//   again (slot 288, Move).
	// - Respawning: when the countdown is up the slave is healed to its
	//   type's Strength (Health and EstimatedHealth) and the node turns
	//   Unknown.
	// - Dead: when the countdown is up a new slave is made (CreateSlave).
	// Named by behavior.
	void UpdateSlaves();

	// (?) The miner's frame (0x6AFD60), by State:
	// - Ready: a building owner neither being sold nor built turns
	//   ScanningAgain.
	// - Scanning: a vehicle owner with a destination turns Travelling;
	//   else ore within SlaveMinerLongScan of the owner (slot 206, 1) with a
	//   deploy cell near it (NearByDeployCell): the owner is sent there
	//   (slot 288, true), queues Move, and the manager turns Travelling;
	//   none: Ready, the last scan now.
	// - Travelling: a vehicle owner that has arrived (no destination)
	//   deploys (TryToDeploy): Working; it cannot: Deploying, the respawn
	//   timer started with 30. Not a vehicle: Ready, the last scan now.
	// - Deploying: a vehicle owner deploys: Working, cannot: Scanning; not
	//   a vehicle: Ready, the last scan now.
	// - Working: a building owner in a state animation other than 0
	//   (BState) turns ScanningAgain; a vehicle owner not deploying whose
	//   current mission is Guard turns Travelling.
	// - ScanningAgain: a vehicle owner turns Ready, the last scan now. For
	//   another, with no ore within SlaveMinerShortScan: the ore within
	//   SlaveMinerLongScan, the deploy cell near it, and the miner is sold
	//   to move on (unknown_bool_4F8 set, its cell its archive target,
	//   mission Selling queued, PackingUp) when SlaveMinerScanCorrection
	//   (over 256) plus the deploy cell's distance from the ore is below
	//   the owner's distance from it (both Ftol of the square root, as
	//   shorts). Unless PackingUp, the slaves are put down (DeploySlaves).
	// - PackingUp: a vehicle owner's slaves guard and it turns Scanning.
	// Every state change but those to Ready plans no further scan
	// (LastScanFrame 0x7FFFFFFF). The owner is not checked for null on
	// three paths (the original calls through null). Named by behavior.
	void UpdateMiner();

	// (?) Whether the owner finds ore close by: its ScanForTiberium (slot
	// 206) within SlaveMinerShortScan (leptons over 256, toward zero),
	// flag 0, answers a cell other than the zero cell (0x6B0260, in the gap
	// after UpdateMiner's jump table; the ledger has no function there;
	// UpdateMiner's ScanningAgain case holds the same scan in line). The
	// owner is not checked for null. Nothing calls it. Named by behavior.
	bool IsOreNear() const;

	// (?) The ore the miner looks for far away (0x6B02C0): the owner's
	// ScanForTiberium (slot 206) within [General] SlaveMinerLongScan
	// (leptons over 256, toward zero), flag 1, written through `result`,
	// which is answered (UpdateMiner's Scanning case holds the same scan in
	// line). The owner is not checked for null. Nothing calls it. Named by
	// behavior.
	CellStruct * LongScanOre(CellStruct * result) const;

	// (?) The cell north of the home cell, when the owner covers it
	// (0x6B0750; IsHomeCell holds the same steps in line): for a building
	// owner, HomeCell's sum (CellStruct::operator+) one cell north, kept
	// when the map cell there has the owner as its building; otherwise,
	// and for no owner or one of another kind, the zero cell (0xB0B5B8).
	// Written through `result`, which is answered. Nothing calls it. Named
	// by behavior.
	CellStruct * HomeCellNorth(CellStruct * result) const;

	// (?) LostSlave by node (0x6B0A90): node `index` (unchecked) loses its
	// slave, which forgets its owner, turns Dead and starts its respawn
	// countdown (RegenRate frames). Nothing calls it. Named by behavior.
	void KillNode(int index);

	// (?) The state set (0x6B10D0): `state`, LastScanFrame the current frame
	// for Ready and 0x7FFFFFFF (no further scan) for any other. The other
	// members hold it in line. Nothing calls it. Named by behavior.
	void SetState(int state);

	// (?) The slaves put down at home (0x6B04C0), from the last node: an
	// Unknown node whose HomeCell is not the zero cell and whose cell
	// centre has an infantry spot (MapClass::PickInfantrySublocation, the
	// two "none" answers 0,0,0 and 128,128,0 skipped) puts its slave there
	// (slot 54, facing 0); when that works the slave scatters from the
	// owner's position (slot 93, both flags set) and the node turns
	// ScanningForTiberium. Named by behavior.
	void DeploySlaves();

	// (?) Every living slave guards (0x6B0490; wave 22u): from the last
	// node to the first, a node that is not Dead and has a slave sends it
	// to guard (slot 244). Relocate, Deploy and the others hold the same
	// loop in line. Named by behavior.
	void All_Slaves_Guard();

	// Hands the manager, with its slaves, to `owner`: the old owner
	// forgets it; a slave manager `owner` had of its own is told its
	// owner died (Killed(null, null)) and deleted; `owner` takes this
	// one; and every slave that exists gets `owner` as its SlaveOwner.
	// Neither owner is checked for null.
	void SetOwner(TechnoClass * owner);

	// The loading path and the tests: everything zero, no nodes, not in
	// Array. The executable's argument-free constructor, the one its class
	// factory makes a saved game's managers with, is ConstructNoInit.
	SlaveManagerClass() = default;

	// 0x6AF360, the class factory's constructor (CreateInstance 0x6C0B90)
	// run over an object the C++ default constructor made (AbstractClass's
	// part, 0x410170, and the empty node vector there): no owner, slave
	// type or counts, the respawn timer started now with nothing left,
	// state 0, last scan frame 0; the manager joins Array (a full array
	// that cannot grow leaves it out). No id is made.
	void ConstructNoInit();

	// (?) 0x6AF440, YRpp's noinit_t constructor run over an object the
	// C++ default constructor made (AbstractClass's no-init part,
	// 0x4101C0): the node vector made new and empty (no storage, a step
	// of 10; the executable drops the old Items pointer, here the vector
	// frees it) and the respawn timer started now with nothing left. Not
	// added to Array; nothing else changes. No caller in the executable.
	void ConstructLoading();

	// The slaves of `owner`: `slaveCount` nodes, each with a new object of
	// `slaveType` made for the owner's house (type slot 35), put in limbo
	// and told who owns it; a node whose object could not be made is kept
	// with a null slave. The respawn timer starts at 10 frames; the
	// manager joins Array.
	SlaveManagerClass(TechnoClass * owner, InfantryTypeClass * slaveType, int slaveCount, int regenRate, int reloadRate);

	// Slot 8 (+0x20): frees the nodes (last first; the slaves are not
	// touched), empties the vector and leaves Array.
	~SlaveManagerClass() override;

	// Not game functions: the saved-game image (AbstractClass).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Every slave manager: the vector at 0xB0B5F0 (the generated
	// SlaveManagerClass_Array of game/initialvalues.h).
	static DynamicVectorClass<SlaveManagerClass *> & Array; // 0xB0B5F0

	TechnoClass * Owner = nullptr;               // +0x24
	InfantryTypeClass * SlaveType = nullptr;     // +0x28
	int SlaveCount = 0;                          // +0x2C
	int RegenRate = 0;                           // +0x30  frames a dead slave takes to come back
	int ReloadRate = 0;                          // +0x34
	DynamicVectorClass<SlaveControl *> SlaveNodes; // +0x38  (Items at +0x3C, Count at +0x48)
	CDTimerClass RespawnTimer;                   // +0x50
	int State = 0;                               // +0x5C  SlaveManagerStatus
	int LastScanFrame = 0;                       // +0x60
};

// (?) The length of a cell offset (0x6B1A70; wave 22u, a __thiscall on the
// CellStruct): the square root (Math::sqrt) of X squared plus Y squared,
// the x87 work chopped, truncated to an int (the 64-bit _ftol's low
// word). Its one caller is the slave manager's 0x6AF6C0 (UpdateSlaves). Named
// by behavior, after Point2D's Magnitude (0x4C1B50).
int Magnitude(CellStruct const & cell);
