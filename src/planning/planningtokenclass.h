#pragma once

#include "runtime/structures.h"
#include "runtime/vectorclass.h"

class EventClass;
class TechnoClass;
class PlanningNodeClass;
class PlanningTokenClass;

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

	unsigned char Packet[0x6F] = {}; // +0x00  an EventClass; only its first byte (the type) is touched here
	int MemberCount = 0;             // +0x70  (?) members whose Branch is this one
	int unknown_74 = -1;             // +0x74
};

// One waypoint of the planning mode. No vtable of its own: the first
// member is a vector.
class PlanningNodeClass
{
public:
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

	// (?) Whether two paths end together: both empty (or absent) is true,
	// one empty false; else the last node of each (GetNode's body in line
	// with the last index) must list the other's owner among its members.
	// A __fastcall (`first` in ECX, `second` in EDX). Named by behavior.
	static bool EndTogether(PlanningTokenClass const * first, PlanningTokenClass const * second);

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
	static DynamicVectorClass<PlanningTokenClass *> & Array;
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
void SetUnknown_AC4B80(void * value);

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

extern void * unknown_AC4B80;   // 0xAC4B80
extern int RightDownX;          // 0xAC4C68  (?) -1 when the press is not tracked
extern int RightDownY;          // 0xAC4C6C
extern bool RightButtonIsDown;  // 0xAC4CB0  (?)

} // namespace Planning
