#pragma once

#include "runtime/structures.h"
#include "runtime/vectorclass.h"

class AbstractClass;
class EventClass;
class HouseClass;
class INoticeSink;
class ObjectClass;
class TargetClass;
class TechnoClass;
class PlanningNodeClass;
class PlanningTokenClass;
enum class Mission : int; // mission/missioncontrolclass.h
enum class EventType : unsigned char; // event/eventclass.h

// The waypoint planning mode (YRpp PlanningTokenClass.h for the names and
// offsets of the fields it knows; everything else is named by behavior).
// A PlanningTokenClass hangs on each techno with a planned path and lists
// the nodes of that path; a PlanningNodeClass is one waypoint and lists a
// member for every techno that passes through it; the members that share an
// order at the node share a PlanningBranchClass.

// One techno at one node. 0x10 bytes, no vtable.
class PlanningMemberClass
{
public:
	// The field accessors the executable holds as functions (all dead).
	void SetOwner(TechnoClass * owner);
	void SetPacket(EventClass * packet);
	void SetBranch(int branch);
	void SetSelected(bool selected);
	TechnoClass * GetOwner() const;
	EventClass * GetPacket() const;
	int GetBranch() const;
	bool IsSelected() const;

	// gamemd 0x633A20 PlanningMemberClass::PlanningMemberClass() (?)
	// The constructor is these initializers: no owner, no packet, no
	// branch (-1), not selected. Not declared, so the class stays an
	// aggregate (the tests build members as {owner}).
	TechnoClass * Owner = nullptr; // +0x00
	EventClass * Packet = nullptr; // +0x04  the order given at the node, a copy the member owns
	int Branch = -1;               // +0x08  (?) index into the node's PlanningBranches, -1 none
	bool Selected = false;         // +0x0C  (?) counted in the node's SelectedCount
};

// One order shared by members of a node. 0x78 bytes, no vtable.
class PlanningBranchClass
{
public:
	PlanningBranchClass();

	// The field accessors the executable holds as functions (all dead).
	// SetPacket and GetPacket copy the 0x6F bytes of an order in and out.
	void SetPacket(EventClass const * packet);
	void SetMemberCount(int count);
	void SetUnknown_74(int value);
	// At 0x633B20, in the padding after SetUnknown_74 (wave 25b's gap
	// row; the ledger has no function there): MemberCount cleared.
	void ClearMemberCount();
	void IncrementMemberCount();
	void DecrementMemberCount();
	void GetPacket(EventClass * packet) const;
	int GetMemberCount() const;
	int GetUnknown_74() const;

	unsigned char Packet[0x6F] = {}; // +0x00  an EventClass; only its first byte (the type) is touched here
	int MemberCount = 0;             // +0x70  (?) members whose Branch is this one
	int unknown_74 = -1;             // +0x74
};

// One waypoint of the planning mode. No vtable of its own: the first
// member is a vector.
class PlanningNodeClass
{
public:
	PlanningNodeClass() = default;
	// (0x633CC0) An empty node of order frame `frame` (field_18): the two
	// vectors empty, not pending, the type byte of unknown_38 cleared,
	// SelectedCount 0 and the three pixels -1. Nothing calls it (AddOrder
	// builds its nodes in line).
	explicit PlanningNodeClass(int frame);
	~PlanningNodeClass();

	// The index of `techno`'s member, -1 when it has none here.
	int FindMemberIndex(TechnoClass const * techno) const;
	// `techno`'s member, null when it has none here.
	PlanningMemberClass * FindMember(TechnoClass const * techno) const;
	// The owner of member `index` (unchecked, as in the original).
	TechnoClass * GetMemberOwner(int index) const;
	// Copies the order of member `index` (unchecked) to `packet`.
	void GetMemberPacket(EventClass * packet, int index) const;
	// Copies the order of `techno`'s member to `packet`.
	void GetPacketOf(EventClass * packet, TechnoClass const * techno) const;
	// The owner of the first selected member, null when none is.
	TechnoClass * GetSelectedOwner() const;
	// (?) Selects (slot 83) the owner of every member that is not
	// selected by the player yet; the member count is read once, before
	// the first selection. Named by behavior.
	void SelectMembers();
	// The branch of `techno`'s member, null when it has none.
	PlanningBranchClass * GetBranchOf(TechnoClass const * techno) const;
	// Where this node stands in `techno`'s token (-1: not in it).
	int IndexInTokenOf(TechnoClass const * techno);
	// Whether this node is where `techno`'s closed loop starts.
	bool IsLoopStartOf(TechnoClass const * techno);

	// Takes `member` out of the selection.
	void DeselectMember(PlanningMemberClass * member);
	// Deselects `member` and takes it off its branch; a branch that empties
	// queues the node in PendingNodes.
	void DetachMember(PlanningMemberClass * member);
	// Deletes every branch and resets every member.
	void ClearBranches();
	// Forgets the current branch; with `all`, every branch's too.
	void ResetCurrent(bool all);
	// Deselects (ObjectClass slot 84) every member's owner that is selected.
	void DeselectOwners();
	// Removes `techno`'s member; a node left without members deletes itself.
	void RemoveMember(TechnoClass * techno);
	// (?) Lists the node in PendingNodes unless it is listed already
	// (IsPending). Named by behavior. The executable also returns for a
	// null node; that test is dropped here.
	void MarkPending();
	// (?) Takes the node out of PendingNodes, Unknown1 and Unknown2 and out
	// of the three node pointers below (the destructor's tail). Named by
	// behavior.
	void Unlist();
	// (?) The branch `techno`'s member here would join: the node before
	// this one on `techno`'s path (the last one when this is the first; this
	// node itself on a path of one) holds `techno`'s order, and the first
	// branch with members whose order aims at the same place answers. -1
	// when this node is not on the path, when the node before is the path's
	// last, or when no branch matches. Named by behavior.
	int FindBranchFor(TechnoClass * techno);
	// (?) Puts `member` on its branch (FindBranchFor), or on a new branch
	// made of the order at the node before on its path; no branch when the
	// node before is the path's last. Named by behavior.
	void AssignBranch(PlanningMemberClass * member);
	// (?) Selects the members whose closed loop starts here (their path's
	// StepsToClosedLoop is this node's index on it); the first one copies
	// the order of its path's last node to unknown_38; unknown_B0 becomes
	// the branch aiming where that order aims. Named by behavior.
	void GatherLoopMembers();
	// (?) The point on the screen where the first member's order aims
	// (Planning::EventCoords, TacticalClass::CoordsToClient, moved by the
	// corner of DSurface::ViewBounds). Named by behavior.
	Point2D * GetScreenPoint(Point2D * result) const;
	// (?) Where the node is: Planning::EventCoords of the first member's
	// order (the member list is not checked for entries). Named by
	// behavior.
	CoordStruct * GetCoords(CoordStruct * result) const;
	// (?) Whether GetCoords answers (x, y, z). Named by behavior.
	bool IsAt(int x, int y, int z) const;
	// (?) The node's square on the screen: 8 by 8 with its corner 4 up and
	// left of GetScreenPoint's point (computed in line). Named by behavior.
	RectangleStruct * GetScreenRect(RectangleStruct * result) const;
	// (?) `techno` joins the node: a member (Branch -1, not selected) owning
	// a copy of `packet` is added to PlanningMembers, the node to the end
	// of the techno's path (its token, not checked for null; each add
	// refused quietly when its list is full and cannot grow, the copies
	// then kept by nobody), the path's field_8C set to the new last index
	// when it was -1, and the member given a branch (AssignBranch). Named
	// by behavior.
	void AddMember(TechnoClass * techno, EventClass const * packet);
	// (?) The branches built anew: ClearBranches, a branch for each member
	// (AssignBranch; the count read once), the loop members gathered
	// (GatherLoopMembers), and the node no longer pending. Named by
	// behavior.
	void RebuildBranches();
	// (?) The node's 8 by 8 outline (GetScreenPoint's point less 4, the
	// clip TacticalClass::ViewBounds) on DSurface::Composite in `color`;
	// a node whose square meets the clip is listed in Unknown2 (the shown
	// nodes; a full list that cannot grow refuses it quietly). Named by
	// behavior.
	void DrawMarker(unsigned color);
	// (?) The node's 6 by 6 fill around its point (less 3) in `color`.
	// Named by behavior.
	void FillMarker(unsigned color);
	// (?) The pixel of branch `index` (kept in its unknown_74; -1 asks
	// anew): the colour of the house (HouseClass::ArrayItems by the owner's
	// ArrayIndex, the current player's when the owner's house is controlled
	// by the current player) of the last member on the branch, 0x50/256
	// toward 0xA83CD9's black when a member on it is before its path's
	// field_8C (or the path's field_8C is -1; the first such member
	// decides), else 100/256 toward white; -1 (not kept) when no member is
	// on the branch. Named by behavior.
	unsigned GetBranchPixel(int index);
	// (?) The loop's pixel (kept in unknown_AC; -1 asks anew): as
	// GetBranchPixel over the selected members, toward black for the first
	// whose path has field_98 clear, else toward white for the last one;
	// -1 when none is selected. Named by behavior.
	unsigned GetLoopPixel();
	// (?) The node's own pixel (kept in unknown_B4; -1 asks anew): the
	// first member's owner's house colour (as GetBranchPixel takes it)
	// 0x50/256 toward black (AdjustedPixel), kept; answered as it is when a
	// branch has that very pixel, or when there is no branch and the node
	// is before the owner's path's field_8C (or that is -1); else that
	// colour 100/256 toward white, kept. Named by behavior.
	unsigned GetNodePixel();
	// (?) The node's underlay (Planning::DrawUnderlays). For each branch,
	// four solid lines (DrawOffsetLine, offsets -1 to 2) in MemberPixel of
	// the first member's owner from the branch's place to the node's point
	// (GetCoords, ScreenPoint): EventCoordsOf the branch's packet, or, for
	// one without a place, EventCoordsOr of a copy of it with the owner of
	// the first member on the branch. When the first member's order shows a
	// cursor (OrderCursorFrame not -1) and the line is at least 37 long
	// (Magnitude, the table root) a 21 by 21 outline goes at its middle.
	// Then, with selected members and unknown_B0 at -1, the loop's line
	// (DrawThickLine 4) from unknown_38's place (EventScreenPoint with
	// GetSelectedOwner for none) and DrawMidpointBox when a cursor shows.
	// Last DrawMarker in that pixel. Named by behavior.
	void DrawUnderlay();
	// (?) The node's overlay (Planning::DrawOverlays): per branch two dashed
	// lines (offsets 0 and 1) in GetBranchPixel from the branch's place (as
	// DrawUnderlay finds it) to the node's point, and DrawOrderCursor
	// (outline the branch's pixel, fill MemberPixel of the first member's
	// owner) when the first member's order shows a cursor; then the loop as
	// DrawUnderlay has it, dashed 4 wide (DrawThickDashedLine) in
	// GetLoopPixel, with its cursor. Last FillMarker in GetNodePixel. Named
	// by behavior.
	void DrawOverlay();
	// (?) Asks for the node to be deleted: the object the first member's
	// order aims at (Planning::EventTargetObject's body in line), when
	// there is one, goes in a PlanNodeDelete event of the current player's
	// house, queued with the current frame (EventClass::QueueStamped).
	// Named by behavior.
	void QueueDelete();
	// (?) The node's debug dump: every branch, its members and the loop
	// members. Only the questions it asks stay (GetType and GetMapCoords of
	// each member's owner); the prints are compiled out. Named by behavior.
	void DumpBranches() const;

	// The node functions nothing calls (wave 25b). Named by behavior.
	// (?) field_18, the frame of the order that made the node.
	int GetFrame() const;
	int GetMemberCount() const;
	// (?) The node before (PreviousOn) or after (NextOn) this one on
	// `techno`'s path (its token, not checked): this node itself on a path
	// of one; around to the last (first) past the start (end), an index
	// past the end wrapping inside the closed loop as GetNode does (in
	// line); null when the node is not on the path, or past the end without
	// a loop.
	PlanningNodeClass * PreviousOn(TechnoClass * techno);
	PlanningNodeClass * NextOn(TechnoClass * techno);
	// (?) Whether `techno` has a member here (the count read anew each
	// step).
	bool HasMember(TechnoClass const * techno) const;
	// (?) The house of the first member's owner (not checked for entries).
	HouseClass * GetHouse() const;
	// (?) Whether (x, y) is in the node's 8 by 8 square (SquareAround of
	// ScreenPoint of the first member's order) grown by 4 (in line).
	bool IsUnderPoint(int x, int y) const;
	// (?) Whether the node is in the closed loop of its first member's path
	// (its index there at least the path's StepsToClosedLoop, not -1);
	// false without members.
	bool IsInLoop();
	// (?) Every member's Move order (the MegaMission byte at +0x0C, 2)
	// becomes AttackMove (0x1D); the count read once.
	void MakeAttackMoves();
	int GetBranchCount() const;
	// (?) Whether a member is selected (SelectedCount above 0), and that
	// with no branch for the loop (unknown_B0 -1).
	bool HasSelected() const;
	bool HasUnbranchedLoop() const;
	// (?) The owner of the first member on branch `branch`; null for none.
	TechnoClass * FirstOwnerOnBranch(int branch) const;
	// Branch `index`, unchecked.
	PlanningBranchClass * GetBranch(int index) const;
	// (?) unknown_38, the loop's order (0x6F bytes).
	unsigned char * GetLoopPacket();
	// (?) Planning::EventCoords of branch `index`'s order (unchecked), or of
	// the loop's order (unknown_38); and those through ScreenPoint's body
	// (in line).
	CoordStruct * GetBranchCoords(CoordStruct * result, int index) const;
	CoordStruct * GetLoopCoords(CoordStruct * result) const;
	Point2D * GetBranchScreenPoint(Point2D * result, int index) const;
	Point2D * GetLoopScreenPoint(Point2D * result) const;
	// (?) IsPending set and read.
	void SetPending();
	bool GetIsPending() const;
	// (?) unknown_B0 becomes -1, then, with selected members, the first
	// branch (the count read once) whose order aims where unknown_38's does
	// (EventCoords of copies of both). The tail of GatherLoopMembers as a
	// function of its own.
	void FindLoopBranch();
	// (?) Three nested outlines in `color` (DrawRectEx, each 1 smaller as
	// Inflate by -1 does it in line), clipped to TacticalClass::ViewBounds:
	// from the node's 8 by 8 square grown by 4 (16 by 16), or, for the wide
	// form, from that square grown by 4 (Planning::Inflate) and by 4 again
	// in line (24 by 24; the square is SquareAround of the GetCoords point).
	void DrawThickMarker(unsigned color);
	void DrawWideMarker(unsigned color);
	// (?) The 16 by 16 square centred on the node's point (computed in
	// line), and the 24 by 24 one (its 8 by 8 square grown by 8 in line).
	RectangleStruct * GetMarkerRect(RectangleStruct * result) const;
	RectangleStruct * GetWideRect(RectangleStruct * result) const;
	// (?) FillMarker in the node's own pixel (GetNodePixel, asked first).
	void FillNodeMarker();
	// (?) Planning::MemberPixel of the first member's owner (in line; not
	// checked for entries).
	unsigned GetMemberPixel() const;

	DynamicVectorClass<PlanningMemberClass *> PlanningMembers;  // +0x00
	int field_18 = 0;                                           // +0x18
	bool IsPending = false;                                     // +0x1C  (?) listed in PendingNodes
	DynamicVectorClass<PlanningBranchClass *> PlanningBranches; // +0x20
	unsigned char unknown_38[0x70] = {};                        // +0x38
	int SelectedCount = 0;                                      // +0xA8  (?) members with Selected set
	int unknown_AC = -1;                                        // +0xAC
	int unknown_B0 = -1;                                        // +0xB0
	int unknown_B4 = -1;                                        // +0xB4

	// YRpp Unknown1 (0xAC4B30) and Unknown2 (0xAC4C18): the generated
	// PlanningNodeClass_Unknown1 and _Unknown2 of game/initialvalues.h.
	static DynamicVectorClass<PlanningNodeClass *> & Unknown1;
	static DynamicVectorClass<PlanningNodeClass *> & Unknown2;
	// (?) YRpp Unknown3 (0xAC4C98): the nodes a branch of which emptied
	// (the generated PlanningNodeClass_Unknown3).
	static DynamicVectorClass<PlanningNodeClass *> & PendingNodes;
	// 0xAC4CCC, 0xAC4C38, 0xAC4BF0: three nodes the mode points at; a node
	// that goes away is taken out of each.
	static PlanningNodeClass * unknown_AC4CCC;
	static PlanningNodeClass * unknown_AC4C38;
	static PlanningNodeClass * unknown_AC4BF0;
	// (?) 0xAC4C3C: the node under the mouse that may not be picked (another
	// house's, not the one being edited, or one the selection's paths stand
	// against); null when the node under the mouse may be. Named by
	// behavior.
	static PlanningNodeClass * RefusedHover;
	// 0xAC4CF4 (YRpp).
	static bool PlanningModeActive;

	// (?) 0xAC4CF6: set while TechnoClass::SelectPlanningNodeMembers runs,
	// so that the selections it makes do not start it again. Named by
	// behavior.
	static bool SelectingMembers;
};

// The path of one techno. 0x9C bytes, no vtable.
class PlanningTokenClass
{
public:
	explicit PlanningTokenClass(TechnoClass * owner);
	~PlanningTokenClass();

	// Whether there is a node left to go to.
	bool HasNodes() const;
	int GetNodeCount() const;
	// Appends a node; the first one becomes the current node.
	void AddNode(PlanningNodeClass * node);
	// Node `index`; an index past the end wraps inside the closed loop.
	PlanningNodeClass * GetNode(int index) const;
	PlanningNodeClass * GetLastNode() const;
	// Takes the owner out of every node, forgets the path and deletes the
	// token (what the TechnoClass destructor calls).
	void Destroy();
	// The owner's order at the first node, copied to `packet` (returned)
	// and kept in LastPacket; the node leaves the front of the path. A node
	// before the closed loop loses the owner (and is deleted when that was
	// its last member); the node the loop starts with goes back to the end
	// of the path instead. With the path used up the owner leaves
	// PlannedTechnos and its house's PlannedCount drops.
	EventClass * TakeNextPacket(EventClass * packet);
	// (?) Takes the owner out of every node (a node left without members is
	// deleted); with a path, the owner leaves PlannedTechnos and its house's
	// PlannedCount drops; the path is forgotten. Named by behavior.
	void ClearPath();
	// (?) Takes node `index` off the path: the owner leaves it (a node left
	// without members is deleted) and the counters move with the removal
	// (field_8C, StepsToClosedLoop; a loop left shorter than 3 is opened).
	// Named by behavior.
	void RemoveNodeAt(int index);
	// (?) Deletes every token and clears the planning mode's state. Named by
	// behavior.
	static void Clear_All();

	// (?) Whether two paths end together: both empty (or absent) is true,
	// one empty false; else the last node of each (GetNode's body in line
	// with the last index) must list the other's owner among its members.
	// A __fastcall (`first` in ECX, `second` in EDX). Named by behavior.
	static bool EndTogether(PlanningTokenClass const * first, PlanningTokenClass const * second);

	// (?) Forgets the chosen branches ahead: with field_98 set, the loop's
	// first node (StepsToClosedLoop, when not -1 and the node is there)
	// loses unknown_B4, its branches' unknown_74 and unknown_AC (all -1)
	// and field_98 is cleared; then every node from field_8C on (from the
	// first for -1) the same; field_8C becomes -1. Named by behavior.
	void ResetBranches();
	// (?) `techno` (with a planning token of its own; nothing otherwise)
	// joins nodes `start` to `start + count - 1` of this path: at each the
	// order of this path's owner, aimed at `techno` (Whom), is added for it
	// (PlanningNodeClass::AddMember's body in line). A node without this
	// owner's member is read through null, as in the original. Named by
	// behavior.
	void ShareNodes(TechnoClass * techno, int start, int count);

	// The token functions nothing calls (wave 25b). Named by behavior.
	TechnoClass * GetOwner() const;
	// (?) field_1C (an order of the path is taken and waiting) set, cleared
	// and read.
	void SetField_1C();
	void ClearField_1C();
	bool GetField_1C() const;
	// (?) Whether the owner (not checked) waits: its CurrentMission or
	// QueuedMission is Wait.
	bool IsOwnerWaiting() const;
	// (?) `techno` (with a token of its own; nothing otherwise) joins nodes
	// `start` to the end (the count read before the check) of this path as
	// ShareNodes does. A node without this owner's member is read through
	// null (a fault).
	void ShareNodesFrom(TechnoClass * techno, int start);
	int GetField_8C() const;
	// (?) Whether `index` is at or after field_8C (false for -1).
	bool IsAtOrAfterNext(int index) const;
	// (?) field_8C, or the node count for -1.
	int GetNextIndex() const;
	// (?) The nodes from field_8C to the end (0 for -1).
	int GetNodesFromNext() const;
	// (?) Whether `node` is on the path, and its index there (-1: not on
	// it); the vector's slot 4.
	bool HasNode(PlanningNodeClass * node) const;
	int IndexOf(PlanningNodeClass * node) const;
	// (?) The owner's order at node `index` (unchecked) copied to `packet`.
	// A node without the owner's member is read through null (a fault).
	void GetNodePacket(EventClass * packet, int index) const;
	// (?) LastPacket copied to `packet`.
	void GetLastPacket(EventClass * packet) const;
	// (?) The node the closed loop starts at (unchecked), null for -1.
	PlanningNodeClass * GetLoopStart() const;
	// (?) ClosedLoopNodeCount and StepsToClosedLoop set, field_98 set.
	void SetLoop(int count, int steps);
	int GetClosedLoopNodeCount() const;
	int GetStepsToClosedLoop() const;
	// (?) StepsToClosedLoop at least 0, above 0, and 0.
	bool HasLoop() const;
	bool IsBeforeLoop() const;
	bool IsAtLoop() const;
	bool GetField_98() const;
	bool GetField_99() const;
	// (?) StepsToClosedLoop one lower, not below 0.
	void StepTowardLoop();
	// (?) The token leaves Array (the removal in line), unless ArrayClearing.
	void RemoveFromArray();

	TechnoClass * OwnerUnit = nullptr;                      // +0x00
	DynamicVectorClass<PlanningNodeClass *> PlanningNodes;  // +0x04
	bool field_1C = false;                                  // +0x1C
	unsigned char LastPacket[0x6F] = {};                    // +0x1D  an EventClass: the order taken last; the constructor sets only its type byte (0)
	int field_8C = -1;                                      // +0x8C  (?) the node gone to next
	int ClosedLoopNodeCount = -1;                           // +0x90
	int StepsToClosedLoop = -1;                             // +0x94
	bool field_98 = false;                                  // +0x98
	bool field_99 = false;                                  // +0x99

	// Every token (YRpp, 0xAC4C78): the generated PlanningTokenClass_Array
	// of game/initialvalues.h.
	static DynamicVectorClass<PlanningTokenClass *> & Array; // 0xAC4C78
	// (?) 0xAC4CF5: set while Array is torn down as a whole; a token then
	// does not take itself out of it.
	static bool ArrayClearing;
	// (?) 0xAC4C40: the technos that have a planned path (the generated
	// g_ac4c40 of game/initialvalues.h).
	static DynamicVectorClass<TechnoClass *> & PlannedTechnos;
	// (?) 0xAC4B84: how many technos of each house index (0 to 23) have a
	// planned path.
	static int PlannedCount[24];
	// (?) 0xAC4B48: copies of the orders taken off the paths, waiting to be
	// sent (the generated g_ac4b48 of game/initialvalues.h).
	static DynamicVectorClass<EventClass *> & TakenPackets;
};

namespace Planning {

// (?) Lowers PlannedCount[houseIndex], not below 0; nothing for an index
// outside 0 to 23.
void DecrementPlannedCount(int houseIndex);
// Vector removals by value the executable holds as functions of their own.
bool RemoveTechno(DynamicVectorClass<TechnoClass *> & list, TechnoClass * const & techno);
bool RemoveNode(DynamicVectorClass<PlanningNodeClass *> & list, PlanningNodeClass * const & node);
bool RemoveMember(DynamicVectorClass<PlanningMemberClass *> & list, PlanningMemberClass * const & member);

// (?) Clears the mode's state at 0xAC4CF4 and after.
void ResetState();
bool IsActive();
// (?) A MegaMission `event` (taken by value) is marked as planned
// (MegaMission.IsPlanningEvent) and queued with the current frame
// (EventClass::QueueStamped); any other kind is dropped. Named by
// behavior.
void QueuePlannedEvent(EventClass event);
// (?) False only for action 4 while the mode is on.
bool AllowsAction(int action);
// (?) What the selection allows in the planning mode: -1 when every
// selected object is a techno that can use waypoints (TechnoClass slot
// 303); otherwise for the first one that cannot: 0 for an aircraft, 1 for
// a building, 2 for anything else (also a selected object that is not a
// techno, or a null entry). The count is read once. Named by behavior.
int SelectionMode();
PlanningNodeClass * GetUnknownNode_AC4BF0();
// The right mouse button: pressed at (x, y), and let go at (x, y).
void RightButtonDown(int x, int y);
void RightButtonUp(int x, int y);
// 0xAC4B80.
void SetUnknown_AC4B80(INoticeSink * value);
// (?) The planning mode started (0x6379C0): unless it is on already, it
// is turned on, StartPlanningModeSound played (VocClass::PlayGlobal,
// priority 0x2000, volume 1) and the notice sink (unknown_AC4B80) told
// PlanningModeStarted when there is one. Named by behavior.
void Start_Mode();
// (?) The planning mode ended (0x637A10): when it is on, a PlanCommit
// event of the current player's house queued (EventClass::QueueStamped,
// its answer dropped), the three nodes the mode points at forgotten, the
// mode turned off, EndPlanningModeSound played as above and the notice
// sink told PlanningModeEnded. Named by behavior.
void End_Mode();

// (?) The square of side `size` centred on (x, y): its corner is size / 2
// (toward zero) up and left of the point. Named by behavior.
RectangleStruct * SquareAround(RectangleStruct * result, int size, int x, int y);
// (?) Grows `rect` by `amount` on every side; a shrink empties it only
// when twice the (negative) amount is at least its width or height (quirk
// kept). Named by behavior.
void Inflate(RectangleStruct * rect, int amount);
// (?) The point on the screen of `coords`: TacticalClass::CoordsToClient
// moved by the corner of DSurface::ViewBounds. Named by behavior.
Point2D * ScreenPoint(Point2D * result, CoordStruct const * coords);
// (?) The centre of the object a MegaMission event aims at (its Target,
// else its Follow, else its Destination); -1, -1, -1 for another event or
// no object. Named by behavior.
CoordStruct * EventCoords(CoordStruct * result, EventClass const * event);
// (?) How `node` stands for the selection: 1 when a selected techno's path
// already closes a loop, 5 when the node is not on its path, 2 when it is
// the path's last node, 3 the one before; the first techno with a path
// that answers decides; -1 when none does. Named by behavior.
int NodeStanding(PlanningNodeClass * node);
// (?) EventCoords of `event` copied to `result` (a __thiscall on the
// event); answers `result`. Named by behavior.
CoordStruct * EventCoordsOf(EventClass const * event, CoordStruct * result);
// (?) EventCoords of `event`, or the centre of `fallback` (AbstractClass
// slot 22) when that is -1, -1, -1 and `fallback` is given. A __fastcall
// (`result` in ECX, `event` in EDX). Named by behavior.
CoordStruct * EventCoordsOr(CoordStruct * result, EventClass const * event, AbstractClass * fallback);
// (?) The point on the screen of EventCoordsOr (TacticalClass::
// CoordsToClient moved by DSurface::ViewBounds' corner); -1, -1 for no
// event (fallback then unused). A __fastcall (`result` in ECX, `event` in
// EDX). Named by behavior.
Point2D * EventScreenPoint(Point2D * result, EventClass const * event, AbstractClass * fallback);
// (?) The object a MegaMission-shaped event aims at: TargetClass::
// As_Abstract of its Target, else its Follow, else its Destination (the
// first with a kind); null for none. The event's type is not checked.
// Named by behavior.
AbstractClass * EventTargetObject(EventClass const * event);
// (?) A copy of `event` (a __thiscall on it) is kept in
// PlanningTokenClass::TakenPackets; a MegaMission's IsPlanningEvent byte
// becomes 2. When the list is full and cannot grow, the copy is dropped
// unfreed. Named by behavior.
void TakePacket(EventClass const * event);
// (?) The taken packets (PlanningTokenClass::TakenPackets) put in front of
// the events to execute, from the last to the first: each one queued
// (EventClass::Queue_Front), taken out of the list (RemoveItem, inline)
// and freed (operator delete). Game::MainLoop calls it twice a frame
// (wave 18a). Named by behavior.
void Queue_Taken_Packets();
// (?) For Area_Guard: true without a target (RTTI 0), else whether
// `object`'s cell (slot 110, asked twice) is the target's: the target's
// cell (MapCoords), a techno target's cell (slot 110), or for any other
// target `object`'s own (true). False for any other mission. A __fastcall
// (`object` in ECX, `mission` in EDX). Named by behavior.
bool IsAtTargetCell(ObjectClass * object, Mission mission, TargetClass target);
// (?) An Attack or Area_Guard order on a cell, or an Area_Guard with no
// target. A __fastcall with `mission` in ECX (EDX is not read). Named by
// behavior.
bool IsCellOrder(Mission mission, TargetClass target);
// (?) Whether `techno` (null: false) guards (Guard), or holds a cell order
// (IsCellOrder with its Target, +0x2B4). Named by behavior.
bool HoldsCellOrder(TechnoClass * techno);
// (?) Whether `techno` area-guards (slot 97, asked before the null test)
// with nothing to go to: true for a null techno or one without the techno
// flag, else with neither Destination (+0x5A4, read as FootClass's) nor
// Target. Named by behavior.
bool IsIdleAreaGuard(TechnoClass * techno);
// (?) Whether `point` is inside `rect` (right and bottom edges
// excluded). Named by behavior.
bool RectContains(RectangleStruct const * rect, Point2D const * point);
// (?) How `event` stands to `techno`'s path: 0 for a Deploy, Idle or
// Scatter event, or when IsAtTargetCell holds for its mission and target;
// otherwise the order of the owner at the path's last node decides: 1 for
// an Enter, Capture or Eaten mission, 2 for a cell order (as IsCellOrder);
// -1 for anything else, no path or no nodes. A last node without the
// owner's member is read through null in the original; -1 here. A
// __fastcall (`techno` in ECX, `event` in EDX). Named by behavior.
int PathEndOrder(TechnoClass * techno, EventClass const * event);
// (?) Every member of `from` (the count read once) joins `node` with
// `event` aimed at its owner (Whom): PlanningNodeClass::AddMember's body
// in line. A __fastcall (`node` in ECX, `from` in EDX). Named by behavior.
void JoinMembers(PlanningNodeClass * node, PlanningNodeClass const * from, EventClass event);
// (?) Takes `node` (nothing for null; a __thiscall on it in the original,
// with the null test) off the path of every member, last member first
// (PlanningTokenClass::RemoveNodeAt at its index there; the node deletes
// itself when the last member leaves); then the node after it on the first
// member's path (GetNode, around to the first; the node itself on a path of
// one) has its branches rebuilt (RebuildBranches's body in line), unless
// that is the node itself or there is none. Named by behavior.
void DeleteNode(PlanningNodeClass * node);
// (?) When a member of the first node of `techno`'s path can attack on the
// move (TechnoClass slot 304), every Move order (+0x0C) at the nodes from
// the path's StepsToClosedLoop to its end becomes AttackMove (29). A path
// without nodes, or a node GetNode does not find (no loop: index -1), is
// read through null in the original; nothing here. Named by behavior.
void MakeAttackMoves(TechnoClass * techno);
// (?) The refusals told once (WarnOnce's body in line): by `event`'s type
// MSG:PlanningModeNoDeploy, MSG:PlanningModeNoStop (Idle) or
// MSG:PlanningModeNoScatter, then the rules' ScoldSound once more for any
// event (so twice when the message was told). A __thiscall on the event.
// Named by behavior.
void WarnEventKind(EventClass const * event);
// (?) MSG:PlanningModeNoGuardArea told once (WarnOnce's body). Named by
// behavior.
void WarnNoGuardArea();
// (?) The selection dropped (TacticalClass::UnselectAll), then refusal
// `kind` told once: 0 MSG:PostTerminatingCommand, 1 MSG:PostContinualCommand,
// 2 MSG:NodeMaximum, nothing for another. A __fastcall with `kind` in ECX.
// Named by behavior.
void TellRefusal(int kind);

// The planning mode's drawing helpers, all on DSurface::Composite, clipped
// to TacticalClass::ViewBounds. Named by behavior.
// (?) `color` packed into a pixel (Drawing's shifts). A __thiscall on the
// colour.
unsigned ColorPixel(ColorStruct const * color);
// (?) `color` moved `ratio`/256 toward `toward` (AdjustColor on a copy),
// packed. A __fastcall (`color` in ECX, `toward` in EDX).
unsigned AdjustedPixel(ColorStruct const * color, ColorStruct const * toward, int ratio);
// (?) The pixel for `techno`'s path: the colour at 0xA83CD9 (black), but
// white (0xA80220) when the node unknown_AC4BF0 lists `techno` as a member,
// or, with no such node, when `techno` is selected (IsSelected).
unsigned MemberPixel(TechnoClass const * techno);
// (?) The 6 by 6 outline (DrawRectEx) and the 4 by 4 fill (FillRectEx)
// centred on (x, y). A __thiscall shape with `color` in ECX.
void DrawNodeBox(unsigned color, int x, int y);
void FillNodeBox(unsigned color, int x, int y);
// (?) A 21 by 21 outline at the middle of the line (x1, y1)-(x2, y2) (each
// half toward zero, less 10) when the line is longer than 36 (the length
// x87 square root, truncated). `color` in ECX.
void DrawMidpointBox(unsigned color, int x1, int y1, int x2, int y2);
// (?) The line (x1, y1)-(x2, y2) moved `offset` pixels across (down for
// a line wider than tall, else right), cut to the view (Line_In_Bounds)
// and drawn (DrawLine), or dashed (DrawDashedLine with the pattern at
// 0x836880, starting at (-timeGetTime() >> 5) & 15). A __fastcall
// (`offset` in ECX, `color` in EDX).
void DrawOffsetLine(int offset, unsigned color, int x1, int y1, int x2, int y2, bool dashed);
// (?) `width` parallel lines (DrawOffsetLine, offsets from width / 2 -
// width + 1 to width / 2, halves toward zero); dashed, the same for width -
// 2 (one at offset 0 for a width below 3). __fastcall (`width` in ECX,
// `color` in EDX).
void DrawThickLine(int width, unsigned color, int x1, int y1, int x2, int y2);
void DrawThickDashedLine(int width, unsigned color, int x1, int y1, int x2, int y2);
// (?) The frame of the cursor an order shows on its path: Game::GuardAreaFrame
// for an Area_Guard order, Game::AttackMoveFrame for an AttackMove one (the
// MegaMission byte at +0x0C, read signed), -1 for any other. ECX = event.
int OrderCursorFrame(EventClass const * event);
// (?) An order's cursor at the middle of (x1, y1)-(x2, y2) (each half toward
// zero) when the line is at least 37 long (the x87 root, truncated): a 19 by
// 19 outline in `outline`, its inside (Inflate by -1 in line) filled with
// `fill`, and frame `frame` of DisplayClass::MouseShape (through
// WWMouseClass::MousePalette, flag 0x400, brightness 1000) placed half its
// size up and left of the middle and one more to the left, all clipped to
// TacticalClass::ViewBounds. __fastcall (`outline` in ECX, `fill` in EDX).
void DrawOrderCursor(unsigned outline, unsigned fill, int x1, int y1, int x2, int y2, int frame);
// (?) The two passes that draw the planning paths, each over
// PlanningNodeClass::Unknown1 and then TechnoClass::Array (each count read
// once; DrawOverlays reads the node count once for both of its node loops)
// for the nodes whose first member's owner's house, and the technos whose
// house, is allied with the current player (HouseClass::IsAlliedWith).
// DrawUnderlays empties Unknown2 first (DynamicVectorClass::Clear in line;
// DrawMarker lists the shown nodes again), then DrawUnderlay and
// DrawTechnoUnderlay. DrawOverlays: DrawOverlay, then each node's 8 x 8
// square (SquareAround) less 1 filled in GetNodePixel, then
// DrawTechnoOverlay. Named by behavior.
void DrawUnderlays();
void DrawOverlays();
// (?) A techno's part of the paths, from its point (the centre on the
// screen). The underlay is drawn in MemberPixel (outlines, solid lines);
// the overlay in its controlling house's colour 0x50/256 toward black
// (fills, dashed lines; a path's first leg 100/256 toward white when the
// path's field_8C is neither -1 nor above 0), with MemberPixel as the fill
// of its cursors. A techno whose path owner waits (CurrentMission or
// QueuedMission Wait) shows the leg to the place of the path's LastPacket
// (its centre for none) with that order's cursor and squares at both ends.
// Otherwise, unless it guards (Guard, or IsIdleAreaGuard) or has neither
// nodes nor IsSelected: a techno in limbo only a square at its attack
// coordinates (slot 267); else the leg to them with squares at both ends
// and the cursor of its mega mission (AttackMove, when it has one and no
// attack-move target) or of Area_Guard, and with an attack-move target
// (slot 300) the leg on to it (slot 302: DrawThickLine 3 / one dashed
// line), its AttackMove cursor and a square there; without one the path's
// first leg (below) from the attack coordinates, 3 wide. A techno that
// shows nothing of that but has nodes draws the first leg from its point,
// 4 wide. The first leg runs to the first node's point (EventScreenPoint
// of the techno's branch there when it has one, then with a square there
// too) with the square at its start and the midpoint box (underlay) or
// cursor (overlay) of the techno's order at that node. Named by behavior.
void DrawTechnoUnderlay(TechnoClass * techno);
void DrawTechnoOverlay(TechnoClass * techno);

// (?) The two checks DisplayClass::LeftMouseButtonUp asks before it gives
// the selection an order in planning mode (both true outside it). The
// first: the selection is empty, or every selected object is a techno
// whose path ends together with the first selected techno's
// (PlanningTokenClass::EndTogether; a selection without any techno is
// refused without a word). The second: the player's house's planned
// technos (PlanningTokenClass::PlannedCount, 0 for an index outside 0 to
// 23) and the selected technos with no path yet (no token or no nodes)
// stay within 128. A refusal tells the player once (MSG:PlanningModeHeteroSel
// or MSG:PlannerMaximum for 480 frames, PrintMessage, and the rules'
// ScoldSound) unless WarningShown is set already, which it sets. Named by
// behavior.
bool IsSelectionHomogeneous();
bool IsWithinPlannerMaximum();

// (?) 0xAC4C08: set when one of the planning mode's refusals was told to
// the player; cleared when the mode starts and ends (0x6370B0, 0x637270),
// so each is told once a time. Named by behavior.
extern bool WarningShown;

// (?) Vector removal by value (DynamicVectorClass::Remove of the token
// list), as its own function in the executable.
bool RemoveToken(DynamicVectorClass<PlanningTokenClass *> & list, PlanningTokenClass * const & token);
// (?) The refusal told once: when WarningShown is clear it is set, the
// string `label` is shown for 480 frames (PrintMessage) and the rules'
// ScoldSound plays. A __fastcall with `label` in ECX. Named by behavior.
void WarnOnce(char const * label);
// (?) Which node the mouse is over (the first of PlanningNodeClass::Unknown2
// whose 8 x 8 square, grown by 4, holds the mouse); nothing while the right
// button is down. A change of node is taken in unknown_AC4CCC, unless the
// node may not be picked (RefusedHover). Named by behavior.
void UpdateHoveredNode();
// (?) The cursor over the planning mode's nodes: false, with nothing done,
// while the mode is off or the right button is down. The hovered node
// (unknown_AC4CCC) counts when (x, y) is in its 8 x 8 square grown by 4
// (computed in line). With no node being edited (unknown_AC4C38) a hit
// shows cursor 0 in its minimap form, no hit answers false; with one, cursor
// 0 is shown, in its minimap form when the hit is that node. True when a
// cursor was asked for (the Map object's SetCursor, its answer dropped).
// Named by behavior.
bool UpdateHoverCursor(int x, int y);
// (?) The outlines of the hovered node (unknown_AC4CCC: its 8 x 8 square
// grown by 4) and of the node unknown_AC4BF0 (its screen
// square grown by 4 twice): three white outlines each (DrawRectEx on
// DSurface::Composite, clipped to TacticalClass::ViewBounds), each 1
// smaller than the one before (the shrink of Inflate by -1 in line).
// Named by behavior.
void DrawHighlights();
// (?) A planned order (`event`, a MegaMission of the house HouseIndex) for
// `techno` becomes a node of its path; true when it is on the path. Not for
// a null techno or an order without a place (EventCoords -1, -1, -1). The
// node is the first of Unknown1 at that place with the order's Frame (or
// any for -1) whose first member's controlling house is the order's house
// (or any for -1); a node that already has the techno answers true at
// once. A path that already ends in an order that cannot be followed
// (PathEndOrder) refuses it: with the current player's house as the
// order's, the refusal is told once (WarnOnce: PlanningModeNoDeploy,
// NoStop or NoScatter for 0 and those kinds, PostTerminatingCommand for 1,
// PostContinualCommand for 2). The techno gets a token when it has none
// (listed in PlanningTokenClass::Array). For the current player: the
// refusal of the frame (PendingRefusal) becomes 0 for an Enter, Capture or
// Eaten order and for a cell order (IsCellOrder), else 2 when the path
// holds 15 nodes. A closed loop (StepsToClosedLoop 0 or more) refuses it
// (MSG:PostLoop for the current player), as does a path of 16 nodes
// (MSG:NodeMaximum); the path's first node lists the techno in
// PlannedTechnos and counts it in PlannedCount (the order's house, 0 to
// 23). A new node (Frame from the order) goes in Unknown1. Every member of
// the path's last node joins the node with the order aimed at it
// (JoinMembers), or the techno alone when the path is empty; the current
// player hears the rules' AddPlanningModeCommandSound. A __fastcall.
// Named by behavior.
bool AddOrder(TechnoClass * techno, EventClass const * event);
// (?) `techno`'s path is closed into a loop at `node` (on the path): the
// loop starts at the node's index (StepsToClosedLoop), runs to the end
// (ClosedLoopNodeCount), field_98 set. Once a frame (unknown_AC4CC8), for
// a techno of a house the current player controls, the members of the
// path's last node (read through null for an empty path in the original)
// that are selected are deselected (slot 84); then its moves become attack
// moves (MakeAttackMoves). The node's loop members are gathered
// (GatherLoopMembers). A __fastcall. Named by behavior.
void CloseLoopAt(TechnoClass * techno, PlanningNodeClass * node);
// (?) `techno` (not on `node`) joins the path of the node's first member
// from that node on (PlanningTokenClass::ShareNodes) and takes over its
// loop: with no loop there, none (-1, no node); a loop that starts after
// the node: the loop's first node (GetNode) on the techno's path; else the
// path's nodes from the loop's start up to the node are joined as well
// (the first member's order aimed at the techno) and the loop starts at
// the node on the techno's path. field_98 is set; the loop's first node, if
// any, gathers its loop members. Once a frame (unknown_AC4CD0), for a
// techno of a house the current player controls, the members of the
// path's last node are deselected (slot 84) when there is a loop node,
// selected (slot 83) when there is none. A __fastcall. Named by behavior.
void JoinLoopAt(TechnoClass * techno, PlanningNodeClass * node);
// (?) A planning event carried out: PlanCommit (every techno of the
// event's house, by controlling house: a path with a token has its chosen
// branches forgotten, and one that had no node to go to while it holds a
// cell order moves on, TechnoClass::TryNextPlanningTokenNode);
// PlanConnect (the techno Archive.Whom1 and the node at the place of the
// object Archive.Whom2 of the event's house, or any for -1: on the
// techno's path (a token made when it has none) the loop is closed there,
// CloseLoopAt, else it joins there, JoinLoopAt); PlanNodeDelete (the node
// at the object's place of that house is deleted, DeleteNode; the node
// after it on its first member's path becomes unknown_AC4BF0 for the
// current player); any other kind is an order added for the techno
// MegaMission.Whom names (AddOrder). A __thiscall on the event. Named by
// behavior.
void ExecuteEvent(EventClass const * event);
// (?) The selection is connected to the node being edited (unknown_AC4C38,
// cleared): with nothing selected the node becomes unknown_AC4BF0 and the
// delete tip is shown (ShowHint 4). Otherwise the technos taken are each
// selected techno without a path (or with an empty one) and the members of
// each other one's last node, every techno once; for each a PlanConnect
// event of the current player's house (the techno, and the object the
// edited node's first order aims at, when there is one) is queued with the
// current frame (EventClass::QueueStamped); with any techno taken the loop
// tip is shown (ShowHint 3's body in line). Named by behavior.
void ConnectSelection();
// (?) The mouse at (x, y) picks a node: false while the mode is off. On the
// hovered node's screen square grown by 4 (RectContains) other than the one
// being edited, it becomes the one edited (unknown_AC4C38) with cursor 0's
// minimap form shown. Otherwise, on a node's 8 x 8 square grown by 4 (the
// first of Unknown1) that the selection's paths stand against
// (NodeStanding), MSG:PlanningModeInvalidNodeX is told once (WarnOnce's body
// in line) and true answered; on no node, a selection the mode cannot take
// (SelectionMode) is told once (MSG:PlanningModeNoAircraft,
// NoBuildings, NoUnknowns for 0, 1, 2) and true answered. Else true when a
// node was being edited or the hovered one was hit. Named by behavior.
bool PickNodeAt(int x, int y);
// (?) The mouse let go at (x, y): false while the mode is off. On the
// hovered node's 8 x 8 square grown by 4 when it is the node being edited,
// cursor 0's minimap form is shown and the selection connected
// (ConnectSelection); true. Otherwise, on a node of Unknown1 that the
// selection's paths stand against (NodeStanding), true with nothing else;
// else the node being edited is let go (unknown_AC4C38 cleared) and true
// answered when there was one or the hovered node was hit. Named by
// behavior.
bool ReleaseNodeAt(int x, int y);
// (?) The planning mode's step at the end of each frame (Game::MainLoop):
// the hovered node, every path's nodes whose order no longer aims at an
// object taken off, the pending nodes' branches rebuilt, the refusal of
// the frame told. Named by behavior.
void Update();
// (?) The planning mode's tips: each is shown (PrintMessage, 480 frames)
// while its count in HintCounts is below a limit, and counted. ShowIntro
// picks MSG:PlanningModeIntro1Button (`button` and `intro1`, count 0),
// MSG:PlanningModeIntro1Key (`intro1` alone, count 1) or
// MSG:PlanningModeIntro3 (not `intro1`, count 2); with `button` the tip is
// shown every time, without it only the first time. ShowHint shows tip
// `index` the first time (MSG:PlanningModeLoopHelp for 3,
// MSG:PlanningModeDeleteHelp for 4, nothing shown for another index but
// counted). Both __fastcall. Named by behavior.
void ShowIntro(bool button, bool intro1);
void ShowHint(int index);

// (?) 0xAC4BF4: how often each tip was shown (ShowIntro, ShowHint).
extern int HintCounts[5];
// (?) 0xAC4C90: the refusal to tell at the end of the frame (Update): 0
// MSG:PostTerminatingCommand, 1 MSG:PostContinualCommand, 2
// MSG:NodeMaximum; -1 none.
extern int PendingRefusal;
// (?) 0xAC4CC8 and 0xAC4CD0: set once a frame by the two ways of closing a
// loop of the player's (0x639740, 0x639800) so that its members are
// deselected once; cleared at the end of the frame.
extern bool unknown_AC4CC8;
extern bool unknown_AC4CD0;

// 0xAC4B80: the map object's notice part (TabClass +0x5518, which the
// map's constructor 0x6CFE20 sets), told when the mode starts and ends.
extern INoticeSink * unknown_AC4B80;
// The Planning functions nothing calls (wave 25b), in address order. Named
// by behavior.
// (?) EventCoords of `event` through ScreenPoint's body (in line). A
// __thiscall on the event.
Point2D * EventPointOf(EventClass const * event, Point2D * result);
// (?) `techno` (in ECX) leaves the planned technos: its house's
// PlannedCount drops (DecrementPlannedCount's body, the controlling
// house's index) and it leaves PlannedTechnos (the removal in line).
void ForgetPlanned(TechnoClass * techno);
// (?) Every pending node has its branches rebuilt (RebuildBranches's body,
// the count read once), then PendingNodes is emptied (Clear in line).
void RebuildPendingNodes();
// (?) PlanCommit's step of ExecuteEvent for the house `house` (in ECX): the
// same loop with ResetBranches, HoldsCellOrder and
// TechnoClass::TryNextPlanningTokenNode in line.
void CommitPlans(int house);
// (?) `node` (in ECX) listed in Unknown2 (the shown nodes) or Unknown1 (the
// AddItem in line; a full list that cannot grow refuses it quietly);
// Unknown2 emptied (Clear in line).
void ListShown(PlanningNodeClass * node);
bool IsHaltingEvent(EventType type);
void ListNode(PlanningNodeClass * node);
void ClearShown();
// (?) Deploy, Idle and Scatter; the Enter, Capture and Eaten missions.
bool IsEnterMission(Mission mission);
// (?) The hovered node (unknown_AC4CCC) when (x, y) is in its 8 by 8
// square grown by 4 (in line), else null.
PlanningNodeClass * HoveredNodeAt(int x, int y);
// (?) The first node of Unknown1 (the count read once) at (x, y, z)
// (EventCoords of its first order) of frame `frame` (any for -1) whose
// first member's controlling house is `house` (any for -1). __fastcall
// (`house` in ECX, `frame` in EDX).
PlanningNodeClass * FindNode(int house, int frame, int x, int y, int z);
// (?) The first node of Unknown1 (NodeAtPoint) or Unknown2
// (ShownNodeAtPoint) whose 8 by 8 square (GetCoords, ScreenPoint) grown by
// 4 holds (x, y); the first of Unknown2 at (x, y, z) (ShownNodeAt). Counts
// read once.
PlanningNodeClass * NodeAtPoint(int x, int y);
PlanningNodeClass * ShownNodeAtPoint(int x, int y);
PlanningNodeClass * ShownNodeAt(int x, int y, int z);
// (?) A PlanConnect event of the current player's house for `techno` and
// the object `node`'s first order aims at (EventTargetObject's body in
// line, on a copy), queued with the current frame; nothing when the order
// aims at nothing. __fastcall.
void ConnectTo(TechnoClass * techno, PlanningNodeClass * node);
// (?) `techno` gets a token when it has none (listed in Array); then, with
// `node` on its path, the loop is closed there (CloseLoopAt's body in
// line), else it joins there (JoinLoopAt). __fastcall.
void LoopAt(TechnoClass * techno, PlanningNodeClass * node);
// (?) PlannedCount[houseIndex] raised, and read (0 outside 0 to 23).
// __fastcall with the index in ECX.
void IncrementPlannedCount(int houseIndex);
int PlannedCountOf(int houseIndex);
// (?) The string `label` (in ECX) shown for 480 frames (PrintMessage).
void Tell(char const * label);
// (?) WarnEventKind without the extra ScoldSound: only a Deploy, Idle or
// Scatter event tells its refusal once (WarnOnce's body in line). A
// __thiscall on the event.
void WarnEventKindOnce(EventClass const * event);
// (?) The selection kind's refusal told once (WarnOnce's body in line): 0
// MSG:PlanningModeNoAircraft, 1 NoBuildings, 2 NoUnknowns, nothing for
// another. `kind` in ECX.
void WarnSelectionKind(int kind);
// (?) The refusal an order (`event`) meets on `token`'s path, as AddOrder
// sets PendingRefusal: 0 for an Enter, Capture or Eaten order and for a
// cell order (IsCellOrder's test in line), else 2 when the path holds 15
// nodes, else -1. __fastcall (`token` in ECX, `event` in EDX).
int RefusalFor(PlanningTokenClass const * token, EventClass const * event);
// (?) PendingRefusal set (`value` in ECX).
void SetPendingRefusal(int value);
// (?) The node being edited (unknown_AC4C38) set and read, and
// unknown_AC4BF0 set and cleared. The value in ECX.
void SetEditedNode(PlanningNodeClass * node);
PlanningNodeClass * GetEditedNode();
void SetUnknownNode_AC4BF0(PlanningNodeClass * node);
void ClearUnknownNode_AC4BF0();
// (?) The colour of `techno`'s controlling house (HouseClass::Array,
// +0x56F9) 0x50/256 toward black (0xA83CD9), or 100/256 toward white
// (0xA80220), packed. `techno` in ECX.
unsigned HouseDarkPixel(TechnoClass const * techno);
unsigned HouseLightPixel(TechnoClass const * techno);
// (?) Game::GuardAreaFrame when `techno`'s current mission (slot 97) is
// Area_Guard, Game::AttackMoveFrame when its mega mission (slot 301) is
// AttackMove; -1 otherwise. `techno` in ECX.
int GuardCursorFrame(TechnoClass * techno);
int AttackMoveCursorFrame(TechnoClass * techno);

extern int RightDownX;          // 0xAC4C68  (?) -1 when the press is not tracked
extern int RightDownY;          // 0xAC4C6C
extern bool RightButtonIsDown;  // 0xAC4CB0  (?)

} // namespace Planning
