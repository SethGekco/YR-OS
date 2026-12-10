#pragma once

#include "core/basicstructures.h"
#include "platform/systemcall.h"
#include "runtime/structures.h"
#include "runtime/vectorclass.h"

class BuildingClass;
class BuildingTypeClass;
class CCINIClass;
class CRCEngine;
class HouseClass;
struct IStream;

// One planned building of an AI base (YRpp HouseClass.h, class
// BaseNodeClass), 16 bytes.
struct BaseNodeClass
{
	BaseNodeClass() = default;

	// gamemd 0x50E450 BaseNodeClass::BaseNodeClass(int, CellStruct const &)
	// A node of type `buildingTypeIndex` at `cell`, not placed, no
	// attempts.
	BaseNodeClass(int buildingTypeIndex, CellStruct const & cell)
		: BuildingTypeIndex(buildingTypeIndex), MapCoords(cell), Placed(false), Attempts(0) {}

	// Not a game function: every field given (the brace lists of
	// converted code and tests).
	BaseNodeClass(int buildingTypeIndex, CellStruct const & cell, bool placed, int attempts = 0)
		: BuildingTypeIndex(buildingTypeIndex), MapCoords(cell), Placed(placed), Attempts(attempts) {}

	int BuildingTypeIndex = 0; // +0x00
	CellStruct MapCoords{};    // +0x04
	bool Placed = false;       // +0x08
	int Attempts = 0;          // +0x0C

	// (?) Moves the node's cell by `delta` (word by word). Named by
	// behavior; HouseClass moves every node of its base with it.
	void ShiftBy(CellStruct delta);
};

// Equality for DynamicVectorClass<BaseNodeClass>::FindItemIndex as the
// executable's instantiation has it inlined (0x42F5E0): the type and the
// cell; Placed and Attempts are not compared. The executable's own copy
// is a member (`left` in ECX); no caller.
// gamemd 0x42E640 BaseNodeClass::operator==(BaseNodeClass const &) const
inline bool operator==(BaseNodeClass const & left, BaseNodeClass const & right)
{
	return left.BuildingTypeIndex == right.BuildingTypeIndex
		&& left.MapCoords.X == right.MapCoords.X
		&& left.MapCoords.Y == right.MapCoords.Y;
}

// Its negation, compared the same way. A member in the executable; no
// caller.
// gamemd 0x42E670 BaseNodeClass::operator!=(BaseNodeClass const &) const
inline bool operator!=(BaseNodeClass const & left, BaseNodeClass const & right)
{
	return !(left.BuildingTypeIndex == right.BuildingTypeIndex
		&& left.MapCoords.X == right.MapCoords.X
		&& left.MapCoords.Y == right.MapCoords.Y);
}

// The AI's base plan: the nodes to build and where (YRpp HouseClass.h,
// class BaseClass), 0x78 bytes at HouseClass +0x5700. The vtable (0x7E3880)
// has three slots: Load, Save and ComputeCRC (the first two __stdcall in
// the executable, `this` on the stack: OPENYR_SYSTEM_CALL). The fields
// carry YRpp's names.
class BaseClass
{
public:
	// An empty plan (HouseClass's constructor builds its base with it): the
	// three lists empty (capacity 0, growing by 10), PercentBuilt, Center,
	// the base area, the undeclared words +0x64 .. +0x70 and Owner zero.
	BaseClass();

	// Slot 0 (+0x00): the object's 0x78 bytes read back over it, the three
	// lists made empty again (the loading constructor's work on them, what
	// they held forgotten, nothing freed), then the nodes (a count, 16 bytes
	// each), the cells of Cells_24 and of Cells_38 (a count, 4 bytes each)
	// appended, and Owner handed to the swizzle manager. Quirk kept: the
	// answer is 0 whatever failed; a failed read only stops the reading.
	virtual long OPENYR_SYSTEM_CALL Load(IStream * stream);
	// Slot 1 (+0x04): the object's 0x78 bytes (see Pack_Image), then the
	// nodes and the two cell lists as Load reads them. Quirk kept: a failed
	// write answers 0 (S_OK); success answers the last write's HRESULT.
	virtual long OPENYR_SYSTEM_CALL Save(IStream * stream);
	// Slot 2 (+0x08): the node count, then each node's type index and
	// cell (X, Y); Placed and Attempts are left out.
	virtual void ComputeCRC(CRCEngine & crc) const;

	// The loading constructor (HouseClass's loading constructor builds its
	// base with it): the three lists empty, as the constructors of
	// VectorClass (0x42FC40) and DynamicVectorClass (0x42F670) leave them;
	// what they held is forgotten, nothing freed. The other fields are left
	// alone.
	void ConstructNoInit();

	// The scenario's part of a house's section (HouseClass::Read_INI hands
	// it on): PercentBuilt (the old value the default), NodeCount and the
	// nodes "000", "001", ... as "<type>,<x>,<y>", appended to BaseNodes. A
	// type starting with '-' is a number, any other a building type's ID
	// (-1 when there is none). The INI's current section is reset first.
	void Read_INI(CCINIClass & ini, char const * section);

	// Not game functions: the object's 0x78 bytes in the executable's
	// layout (Load and Save move them raw). The vtable word and the bytes
	// the class does not declare (+0x64 .. +0x73) are zero, the lists'
	// headers are their fields (Items as an id), Owner is an id.
	void Pack_Image(unsigned char * image) const;
	// The declared fields back from such an image (the lists' headers are
	// not: Load rebuilds the lists).
	void Unpack_Image(unsigned char const * image);

	// Counts one more failed attempt to place `node`; the new count, 0 for
	// a null node.
	int FailedToPlaceNode(BaseNodeClass * node);

	// (?) The building standing for node `index`: the building in the
	// node's cell (a node without a cell or type has none) whose cell
	// (slot 110) is the node's and whose house is the base's, when it is
	// of the node's type. For a node whose type is an upgrade
	// (PowersUpBuilding set), the building carrying it, when it carries
	// more of that upgrade than the nodes before `index` that plan it at
	// the building's cell. Null otherwise. Named after TS's
	// BaseClass::Get_Building.
	BuildingClass * GetBuilding(int index) const;

	// (?) Whether node `index` is built: it has its building (GetBuilding),
	// or its type is a wall (Wall) and the node's cell carries the wall's
	// overlay or any building. Named after TS's BaseClass::Is_Built.
	bool IsBuilt(int index) const;

	// (?) The index of the first node still to build: of type `type` (a
	// BuildingTypeClass index), or of any type for -1. Outside a campaign
	// an unbuilt node already placed once counts only when the house finds
	// it ready again (HouseClass::IsBaseNodeReady), and then loses its cell
	// (the zero cell at 0x89C310). -1 for none. Named after TS's
	// BaseClass::Next_Buildable_Index.
	int NextBuildableIndex(int type);

	// (?) That node (NextBuildableIndex), or null. Named after TS's
	// BaseClass::Next_Buildable.
	BaseNodeClass * NextBuildable(int type);

	// (?) The plan into `section` of `ini`: PercentBuilt, NodeCount, then
	// one key per node ("000", "001", ...) of its type's ID and cell
	// ("ID,X,Y"; a node without a type gives its index: "-1,X,Y"). Named
	// after TS's BaseClass::Write_INI (Read_INI's counterpart).
	void Write_INI(CCINIClass & ini, char const * section);

	// (?) Notes that `building` stands: a building of this base's house
	// marks the node planned for its type at its cell (slot 110) as placed
	// with no failed attempts. When there is no such node, or the
	// building is another house's, a building whose type unpacks into a
	// vehicle (UndeploysInto) marks the first unplaced node of its type
	// instead. Named by behavior.
	void MarkNodePlaced(BuildingClass * building);

	// (?) Node `index`'s Placed flag, unchecked. No caller in the
	// executable. Named by behavior.
	bool IsNodePlaced(int index) const;

	// (?) Whether `building` stands for a node of this base: a building of
	// the base's house whose type and cell (slot 110) are a node's. No
	// caller in the executable. Named after TS's BaseClass::Is_Node.
	bool IsNode(BuildingClass * building) const;

	// (?) That node (as IsNode finds it), or null. No caller in the
	// executable. Named after TS's BaseClass::Get_Node.
	BaseNodeClass * GetNode(BuildingClass * building);

	// (?) The first node planned at `cell`, of any type, or null. No
	// caller in the executable. Named after TS's BaseClass::Get_Node.
	BaseNodeClass * GetNode(CellStruct const & cell);

	// (?) The first node of `type` not placed yet, or null: MarkNodePlaced's
	// second search out of line. No caller in the executable. Named by
	// behavior.
	BaseNodeClass * FirstUnplacedNode(BuildingTypeClass const * type);

	DynamicVectorClass<BaseNodeClass> BaseNodes; // +0x04
	int PercentBuilt = 0;                        // +0x1C
	DynamicVectorClass<CellStruct> Cells_24;     // +0x20  YRpp's name: the cells on the rim of the base-spacing area (BuildingClass::MarkBaseSpacing)
	DynamicVectorClass<CellStruct> Cells_38;     // +0x38  YRpp's name
	CellStruct Center{};                         // +0x50  the centre of the base (map action 0x89 stores it)
	// (?) The rectangle of cells the base-spacing areas of the house's
	// buildings cover: left column and top row (0 until a building stands),
	// then width and height. YRpp has these sixteen bytes in unknown_54;
	// named by behavior (BuildingClass::MarkBaseSpacing keeps them).
	int BaseAreaX = 0;                           // +0x54
	int BaseAreaY = 0;                           // +0x58
	int BaseAreaWidth = 0;                       // +0x5C
	int BaseAreaHeight = 0;                      // +0x60
	// (?) The base area grown by a cell each way, where the wall plan
	// (HouseClass::PlanBaseWalls) runs; it becomes the base area when the
	// plan is done. Named by behavior (YRpp: part of unknown_54).
	int WallAreaX = 0;                           // +0x64
	int WallAreaY = 0;                           // +0x68
	int WallAreaWidth = 0;                       // +0x6C
	int WallAreaHeight = 0;                      // +0x70
	HouseClass * Owner = nullptr;                // +0x74
};
