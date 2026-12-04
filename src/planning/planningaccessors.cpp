#include "planning/planningtokenclass.h"

#include <cstring>

#include "abstract/abstractclass.h"
#include "audio/vocclass.h"
#include "color/colorstruct.h"
#include "drawing/drawing.h"
#include "event/eventclass.h"
#include "game/initialvalues.h"
#include "game/typeselecting.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "mission/missioncontrolclass.h"
#include "object/objectclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "tactical/tacticalclass.h"
#include "target/targetclass.h"
#include "techno/technoclass.h"
#include "text/stringtable.h"
#include "trigger/printmessage.h"

// The planning mode's small functions that nothing in the executable calls
// (wave 25b): field accessors of the four planning classes, and helpers
// whose bodies the callers hold in line. Each is converted as written.

// gamemd 0x63EFB0 VectorClass<PlanningNodeClass *>::VectorClass(int, PlanningNodeClass * *)
template VectorClass<PlanningNodeClass *>::VectorClass(int, PlanningNodeClass **);

namespace {

// The controlling house's index of `techno` as TechnoClass::GetControllingHouse
// (0x6339B0) answers it, in line in these functions.
int ControllingHouseOf(TechnoClass const * techno)
{
	HouseClass const * const house = techno->Owner; // +0x21C
	int index = house->ArrayIndex; // +0x30
	if (house->IsControlledByCurrentPlayer() && HouseClass::CurrentPlayer != nullptr) { // 0x50B6F0; 0xA83D4C
		index = HouseClass::CurrentPlayer->ArrayIndex;
	}
	return index;
}

// Whether (x, y) is in `square` grown by 4 on every side (in line).
bool InGrownSquare(RectangleStruct const & square, int x, int y)
{
	return square.X - 4 <= x && x < square.X - 4 + square.Width + 8 && square.Y - 4 <= y
		&& y < square.Y - 4 + square.Height + 8;
}

// The 8 by 8 square of `node` as the hit tests build it (CRect's
// constructor): GetCoords through ScreenPoint, its corner 4 up and left.
RectangleStruct NodeSquare(PlanningNodeClass const * node)
{
	CoordStruct coords;
	node->GetCoords(&coords); // 0x6343C0
	Point2D point;
	Planning::ScreenPoint(&point, &coords); // 0x6339E0
	return RectangleStruct{point.X - 4, point.Y - 4, 8, 8};
}

// Three nested outlines from `rect`, each 1 smaller (0x6357D0's body in
// line), clipped to `clip`.
void ThreeOutlines(RectangleStruct const & clip, RectangleStruct rect, unsigned color)
{
	for (int i = 0; i < 3; ++i) {
		DSurface::Composite->DrawRectEx(&clip, &rect, color); // 0x88731C, slot 21
		Planning::Inflate(&rect, -1);
	}
}

// The colour of `techno`'s controlling house moved `ratio`/256 toward
// `toward`, packed (in line in 0x63CF10 and 0x63CFC0).
unsigned HousePixelOf(TechnoClass const * techno, int ratio, ColorStruct const & toward)
{
	ColorStruct color = HouseClass::ArrayItems[ControllingHouseOf(techno)]->Color; // 0xA8022C; +0x56F9
	AdjustColor(color, ratio, toward); // 0x6612C0
	return Drawing::RGB_To_Int(color.R, color.G, color.B); // in line
}

} // namespace

// --- PlanningMemberClass ---

// gamemd 0x633A40 PlanningMemberClass::SetOwner(TechnoClass *) (?)
void PlanningMemberClass::SetOwner(TechnoClass * owner)
{
	Owner = owner; // +0x00
}

// gamemd 0x633A50 PlanningMemberClass::SetPacket(EventClass *) (?)
void PlanningMemberClass::SetPacket(EventClass * packet)
{
	Packet = packet; // +0x04
}

// gamemd 0x633A60 PlanningMemberClass::SetBranch(int) (?)
void PlanningMemberClass::SetBranch(int branch)
{
	Branch = branch; // +0x08
}

// gamemd 0x633A70 PlanningMemberClass::SetSelected(bool) (?)
void PlanningMemberClass::SetSelected(bool selected)
{
	Selected = selected; // +0x0C
}

// gamemd 0x633A80 PlanningMemberClass::GetOwner() const (?)
TechnoClass * PlanningMemberClass::GetOwner() const
{
	return Owner;
}

// gamemd 0x633A90 PlanningMemberClass::GetPacket() const (?)
EventClass * PlanningMemberClass::GetPacket() const
{
	return Packet;
}

// gamemd 0x633AA0 PlanningMemberClass::GetBranch() const (?)
int PlanningMemberClass::GetBranch() const
{
	return Branch;
}

// gamemd 0x633AB0 PlanningMemberClass::IsSelected() const (?)
bool PlanningMemberClass::IsSelected() const
{
	return Selected;
}

// --- PlanningBranchClass ---

// gamemd 0x633AE0 PlanningBranchClass::SetPacket(EventClass const *) (?)
void PlanningBranchClass::SetPacket(EventClass const * packet)
{
	std::memcpy(Packet, packet, sizeof(Packet)); // 27 words, a word and a byte
}

// gamemd 0x633B00 PlanningBranchClass::SetMemberCount(int) (?)
void PlanningBranchClass::SetMemberCount(int count)
{
	MemberCount = count; // +0x70
}

// gamemd 0x633B10 PlanningBranchClass::SetUnknown_74(int) (?)
void PlanningBranchClass::SetUnknown_74(int value)
{
	unknown_74 = value; // +0x74
}

// gamemd 0x633B20 PlanningBranchClass::ClearMemberCount() (?)
void PlanningBranchClass::ClearMemberCount()
{
	MemberCount = 0; // +0x70
}

// gamemd 0x633B30 PlanningBranchClass::IncrementMemberCount() (?)
void PlanningBranchClass::IncrementMemberCount()
{
	++MemberCount;
}

// gamemd 0x633B40 PlanningBranchClass::DecrementMemberCount() (?)
void PlanningBranchClass::DecrementMemberCount()
{
	--MemberCount;
}

// gamemd 0x633B50 PlanningBranchClass::GetPacket(EventClass *) const (?)
void PlanningBranchClass::GetPacket(EventClass * packet) const
{
	std::memcpy(static_cast<void *>(packet), Packet, sizeof(Packet));
}

// gamemd 0x633B70 PlanningBranchClass::GetMemberCount() const (?)
int PlanningBranchClass::GetMemberCount() const
{
	return MemberCount;
}

// gamemd 0x633B80 PlanningBranchClass::GetUnknown_74() const (?)
int PlanningBranchClass::GetUnknown_74() const
{
	return unknown_74;
}

// --- Planning ---

// gamemd 0x633C60 Planning::EventPointOf(EventClass const *, Point2D *) (?)
Point2D * Planning::EventPointOf(EventClass const * event, Point2D * result)
{
	CoordStruct coords;
	EventCoords(&coords, event); // 0x633BC0
	Point2D client;
	TacticalClass::Instance->CoordsToClient(&coords, &client); // 0x887324; 0x6D2140
	result->X = client.X + DSurface::ViewBounds.X; // 0x886FA0
	result->Y = client.Y + DSurface::ViewBounds.Y; // 0x886FA4
	return result;
}

// --- PlanningNodeClass ---

// gamemd 0x633CC0 PlanningNodeClass::PlanningNodeClass(int) (?)
PlanningNodeClass::PlanningNodeClass(int frame)
{
	// The two vectors as their default constructors leave them (in line:
	// no storage, initialized, CapacityIncrement 10).
	field_18 = frame; // +0x18
	IsPending = false; // +0x1C
	// Only the type byte of unknown_38 is written; the rest stays as the
	// heap gave it (zeroed here).
	unknown_38[0] = 0;
	SelectedCount = 0; // +0xA8
	unknown_AC = -1;
	unknown_B0 = -1;
	unknown_B4 = -1;
}

// gamemd 0x633E50 PlanningNodeClass::GetFrame() const (?)
int PlanningNodeClass::GetFrame() const
{
	return field_18; // +0x18
}

// gamemd 0x633E60 PlanningNodeClass::GetMemberCount() const (?)
int PlanningNodeClass::GetMemberCount() const
{
	return PlanningMembers.Count; // +0x10
}

namespace {

// GetNode's body as PreviousOn and NextOn hold it in line. Their index is
// always inside the path by then, so the wrap is never taken.
PlanningNodeClass * NodeOfToken(PlanningTokenClass const * token, int index)
{
	int const count = token->PlanningNodes.Count; // +0x14
	if (count == 0) {
		return nullptr;
	}
	if (count <= index) {
		int const steps = token->StepsToClosedLoop; // +0x94
		if (steps < 0) {
			return nullptr;
		}
		index = (index - steps) % token->ClosedLoopNodeCount + steps; // +0x90; not reached
	}
	if (index >= 0 && index < count) {
		return token->PlanningNodes.Items[index]; // +0x08
	}
	return nullptr;
}

} // namespace

// gamemd 0x633EA0 PlanningNodeClass::PreviousOn(TechnoClass *) (?)
PlanningNodeClass * PlanningNodeClass::PreviousOn(TechnoClass * techno)
{
	PlanningTokenClass const * const token = techno->GetPlanningToken(); // 0x705D20, not checked
	PlanningNodeClass * self = this;
	int index = token->PlanningNodes.FindItemIndex(self); // the vector's slot 4
	if (index == -1) {
		return nullptr;
	}
	int const count = token->PlanningNodes.Count;
	if (count == 1) {
		return this;
	}
	--index;
	if (index < 0) {
		index = count - 1;
	}
	return NodeOfToken(token, index);
}

// gamemd 0x633F20 PlanningNodeClass::NextOn(TechnoClass *) (?)
PlanningNodeClass * PlanningNodeClass::NextOn(TechnoClass * techno)
{
	PlanningTokenClass const * const token = techno->GetPlanningToken(); // 0x705D20, not checked
	PlanningNodeClass * self = this;
	int index = token->PlanningNodes.FindItemIndex(self); // the vector's slot 4
	if (index == -1) {
		return nullptr;
	}
	int const count = token->PlanningNodes.Count;
	if (count == 1) {
		return this;
	}
	++index;
	if (count <= index) {
		index = 0;
	}
	return NodeOfToken(token, index);
}

// gamemd 0x634360 PlanningNodeClass::HasMember(TechnoClass const *) const (?)
bool PlanningNodeClass::HasMember(TechnoClass const * techno) const
{
	for (int i = 0; i < PlanningMembers.Count; ++i) { // +0x10, read anew each step
		if (PlanningMembers.Items[i]->Owner == techno) {
			return true;
		}
	}
	return false;
}

// gamemd 0x6343B0 PlanningNodeClass::GetHouse() const (?)
HouseClass * PlanningNodeClass::GetHouse() const
{
	return PlanningMembers.Items[0]->Owner->Owner; // +0x04; +0x21C
}

// gamemd 0x634470 PlanningNodeClass::IsUnderPoint(int, int) const (?)
bool PlanningNodeClass::IsUnderPoint(int x, int y) const
{
	CoordStruct coords;
	Planning::EventCoords(&coords, PlanningMembers.Items[0]->Packet); // 0x633BC0
	Point2D point;
	Planning::ScreenPoint(&point, &coords); // 0x6339E0
	RectangleStruct square;
	Planning::SquareAround(&square, 8, point.X, point.Y); // 0x634510
	return InGrownSquare(square, x, y);
}

// gamemd 0x634630 PlanningNodeClass::IsInLoop() (?)
bool PlanningNodeClass::IsInLoop()
{
	if (PlanningMembers.Count == 0) { // +0x10
		return false;
	}
	PlanningTokenClass const * const token = PlanningMembers.Items[0]->Owner->GetPlanningToken(); // 0x705D20, not checked
	PlanningNodeClass * self = this;
	int const index = token->PlanningNodes.FindItemIndex(self); // the vector's slot 4
	int const steps = token->StepsToClosedLoop; // +0x94
	return steps != -1 && index >= steps;
}

// gamemd 0x634680 PlanningNodeClass::MakeAttackMoves() (?)
void PlanningNodeClass::MakeAttackMoves()
{
	int const count = PlanningMembers.Count; // read once
	for (int i = 0; i < count; ++i) {
		EventClass * const packet = PlanningMembers.Items[i]->Packet; // +0x04
		if (packet->MegaMission.Mission == static_cast<unsigned char>(Mission::Move)) { // +0x0C
			packet->MegaMission.Mission = static_cast<unsigned char>(Mission::AttackMove);
		}
	}
}

// gamemd 0x634700 PlanningNodeClass::GetBranchCount() const (?)
int PlanningNodeClass::GetBranchCount() const
{
	return PlanningBranches.Count; // +0x30
}

// gamemd 0x634710 PlanningNodeClass::HasSelected() const (?)
bool PlanningNodeClass::HasSelected() const
{
	return SelectedCount > 0; // +0xA8
}

// gamemd 0x634720 PlanningNodeClass::HasUnbranchedLoop() const (?)
bool PlanningNodeClass::HasUnbranchedLoop() const
{
	return SelectedCount > 0 && unknown_B0 == -1; // +0xA8; +0xB0
}

// gamemd 0x634740 PlanningNodeClass::FirstOwnerOnBranch(int) const (?)
TechnoClass * PlanningNodeClass::FirstOwnerOnBranch(int branch) const
{
	for (int i = 0; i < PlanningMembers.Count; ++i) {
		if (PlanningMembers.Items[i]->Branch == branch) { // +0x08
			return PlanningMembers.Items[i]->Owner;
		}
	}
	return nullptr;
}

// gamemd 0x6347A0 PlanningNodeClass::GetBranch(int) const (?)
PlanningBranchClass * PlanningNodeClass::GetBranch(int index) const
{
	return PlanningBranches.Items[index]; // +0x24
}

// gamemd 0x634800 PlanningNodeClass::GetLoopPacket() (?)
unsigned char * PlanningNodeClass::GetLoopPacket()
{
	return unknown_38; // +0x38
}

// gamemd 0x634810 PlanningNodeClass::GetBranchCoords(CoordStruct *, int) const (?)
CoordStruct * PlanningNodeClass::GetBranchCoords(CoordStruct * result, int index) const
{
	CoordStruct coords;
	Planning::EventCoords(&coords, reinterpret_cast<EventClass const *>(PlanningBranches.Items[index]->Packet)); // 0x633BC0
	*result = coords;
	return result;
}

// gamemd 0x634850 PlanningNodeClass::GetLoopCoords(CoordStruct *) const (?)
CoordStruct * PlanningNodeClass::GetLoopCoords(CoordStruct * result) const
{
	CoordStruct coords;
	Planning::EventCoords(&coords, reinterpret_cast<EventClass const *>(unknown_38)); // 0x633BC0
	*result = coords;
	return result;
}

// gamemd 0x634880 PlanningNodeClass::GetBranchScreenPoint(Point2D *, int) const (?)
Point2D * PlanningNodeClass::GetBranchScreenPoint(Point2D * result, int index) const
{
	CoordStruct coords;
	Planning::EventCoords(&coords, reinterpret_cast<EventClass const *>(PlanningBranches.Items[index]->Packet)); // 0x633BC0
	Point2D client;
	TacticalClass::Instance->CoordsToClient(&coords, &client); // 0x6D2140
	result->X = client.X + DSurface::ViewBounds.X;
	result->Y = client.Y + DSurface::ViewBounds.Y;
	return result;
}

// gamemd 0x6348F0 PlanningNodeClass::GetLoopScreenPoint(Point2D *) const (?)
Point2D * PlanningNodeClass::GetLoopScreenPoint(Point2D * result) const
{
	CoordStruct coords;
	Planning::EventCoords(&coords, reinterpret_cast<EventClass const *>(unknown_38)); // 0x633BC0
	Point2D client;
	TacticalClass::Instance->CoordsToClient(&coords, &client); // 0x6D2140
	result->X = client.X + DSurface::ViewBounds.X;
	result->Y = client.Y + DSurface::ViewBounds.Y;
	return result;
}

// gamemd 0x634950 PlanningNodeClass::SetPending() (?)
void PlanningNodeClass::SetPending()
{
	IsPending = true; // +0x1C
}

// gamemd 0x634960 PlanningNodeClass::GetIsPending() const (?)
bool PlanningNodeClass::GetIsPending() const
{
	return IsPending;
}

// gamemd 0x635210 PlanningNodeClass::FindLoopBranch() (?)
void PlanningNodeClass::FindLoopBranch()
{
	unknown_B0 = -1; // +0xB0
	if (SelectedCount == 0) { // +0xA8
		return;
	}
	int const count = PlanningBranches.Count; // +0x30, read once
	unsigned char loop[0x6F]; // the order's 0x6F bytes copied
	std::memcpy(loop, unknown_38, sizeof(loop));
	for (int i = 0; i < count; ++i) {
		unsigned char order[sizeof(loop)];
		std::memcpy(order, PlanningBranches.Items[i]->Packet, sizeof(order));
		CoordStruct at;
		Planning::EventCoords(&at, reinterpret_cast<EventClass const *>(order)); // 0x633BC0
		CoordStruct aim;
		Planning::EventCoords(&aim, reinterpret_cast<EventClass const *>(loop));
		if (at.X == aim.X && at.Y == aim.Y && at.Z == aim.Z) {
			unknown_B0 = i;
			return;
		}
	}
}

// gamemd 0x635560 PlanningNodeClass::DrawThickMarker(unsigned) (?)
void PlanningNodeClass::DrawThickMarker(unsigned color)
{
	RectangleStruct view;
	RectangleStruct const clip = *TacticalClass::ViewBounds(&view); // 0x72AD20
	CoordStruct coords;
	Planning::EventCoords(&coords, PlanningMembers.Items[0]->Packet); // 0x633BC0
	Point2D point;
	Planning::ScreenPoint(&point, &coords); // 0x6339E0
	RectangleStruct square;
	Planning::SquareAround(&square, 8, point.X, point.Y); // 0x634510
	RectangleStruct const box{square.X - 4, square.Y - 4, square.Width + 8, square.Height + 8}; // in line
	ThreeOutlines(clip, box, color);
}

// gamemd 0x635680 PlanningNodeClass::DrawWideMarker(unsigned) (?)
void PlanningNodeClass::DrawWideMarker(unsigned color)
{
	RectangleStruct view;
	RectangleStruct const clip = *TacticalClass::ViewBounds(&view); // 0x72AD20
	CoordStruct coords;
	GetCoords(&coords); // 0x6343C0
	Point2D point;
	Planning::ScreenPoint(&point, &coords); // 0x6339E0
	RectangleStruct square;
	Planning::SquareAround(&square, 8, point.X, point.Y); // 0x634510
	Planning::Inflate(&square, 4); // 0x6357D0
	RectangleStruct const box{square.X - 4, square.Y - 4, square.Width + 8, square.Height + 8}; // in line
	ThreeOutlines(clip, box, color);
}

// gamemd 0x635DF0 PlanningNodeClass::GetMarkerRect(RectangleStruct *) const (?)
RectangleStruct * PlanningNodeClass::GetMarkerRect(RectangleStruct * result) const
{
	CoordStruct coords;
	Planning::EventCoords(&coords, PlanningMembers.Items[0]->Packet); // 0x633BC0
	Point2D client;
	TacticalClass::Instance->CoordsToClient(&coords, &client); // 0x6D2140
	result->X = client.X + DSurface::ViewBounds.X - 8;
	result->Y = client.Y + DSurface::ViewBounds.Y - 8;
	result->Width = 16;
	result->Height = 16;
	return result;
}

// gamemd 0x635E90 PlanningNodeClass::GetWideRect(RectangleStruct *) const (?)
RectangleStruct * PlanningNodeClass::GetWideRect(RectangleStruct * result) const
{
	CoordStruct coords;
	Planning::EventCoords(&coords, PlanningMembers.Items[0]->Packet); // 0x633BC0
	Point2D point;
	Planning::ScreenPoint(&point, &coords); // 0x6339E0
	RectangleStruct square;
	Planning::SquareAround(&square, 8, point.X, point.Y); // 0x634510
	result->X = square.X - 8;
	result->Y = square.Y - 8;
	result->Width = square.Width + 16;
	result->Height = square.Height + 16;
	return result;
}

// --- PlanningTokenClass ---

// gamemd 0x636110 PlanningTokenClass::GetOwner() const (?)
TechnoClass * PlanningTokenClass::GetOwner() const
{
	return OwnerUnit; // +0x00
}

// gamemd 0x636520 PlanningTokenClass::SetField_1C() (?)
void PlanningTokenClass::SetField_1C()
{
	field_1C = true; // +0x1C
}

// gamemd 0x636530 PlanningTokenClass::ClearField_1C() (?)
void PlanningTokenClass::ClearField_1C()
{
	field_1C = false;
}

// gamemd 0x636540 PlanningTokenClass::GetField_1C() const (?)
bool PlanningTokenClass::GetField_1C() const
{
	return field_1C;
}

// gamemd 0x636550 PlanningTokenClass::IsOwnerWaiting() const (?)
bool PlanningTokenClass::IsOwnerWaiting() const
{
	return OwnerUnit->CurrentMission == Mission::Wait || OwnerUnit->QueuedMission == Mission::Wait; // +0xAC, +0xB4
}

// gamemd 0x636980 PlanningTokenClass::ShareNodesFrom(TechnoClass *, int) (?)
void PlanningTokenClass::ShareNodesFrom(TechnoClass * techno, int start)
{
	int const count = PlanningNodes.Count; // +0x14, read before the check
	if (techno->GetPlanningToken() == nullptr) { // 0x705D20
		return;
	}
	for (int i = start; i < count; ++i) {
		PlanningNodeClass * const node = PlanningNodes.Items[i]; // +0x08
		PlanningMemberClass const * const held = node->FindMember(OwnerUnit); // the search in line
		if constexpr (Fixes::Enabled) {
			// FIX PlanShareNoMember: the executable copies the order of a
			// null member (its packet read at address 4, a fault) when the
			// node lacks this path's owner; this passes the node over.
			if (held == nullptr) {
				continue;
			}
		}
		EventClass packet = *held->Packet;
		TargetClass const whom(techno); // 0x6E6AB0
		packet.MegaMission.Whom = EventTarget{whom.m_ID, whom.m_RTTI}; // +0x07
		node->AddMember(techno, &packet); // 0x633FA0's body in line
	}
}

// gamemd 0x636D90 PlanningTokenClass::GetField_8C() const (?)
int PlanningTokenClass::GetField_8C() const
{
	return field_8C; // +0x8C
}

// gamemd 0x636DA0 PlanningTokenClass::IsAtOrAfterNext(int) const (?)
bool PlanningTokenClass::IsAtOrAfterNext(int index) const
{
	if (field_8C == -1) {
		return false;
	}
	return index >= field_8C;
}

// gamemd 0x636DD0 PlanningTokenClass::GetNextIndex() const (?)
int PlanningTokenClass::GetNextIndex() const
{
	return field_8C == -1 ? PlanningNodes.Count : field_8C;
}

// gamemd 0x636DE0 PlanningTokenClass::GetNodesFromNext() const (?)
int PlanningTokenClass::GetNodesFromNext() const
{
	return field_8C == -1 ? 0 : PlanningNodes.Count - field_8C;
}

// gamemd 0x636EC0 PlanningTokenClass::HasNode(PlanningNodeClass *) const (?)
bool PlanningTokenClass::HasNode(PlanningNodeClass * node) const
{
	return PlanningNodes.FindItemIndex(node) != -1; // the vector's slot 4
}

// gamemd 0x636EE0 PlanningTokenClass::IndexOf(PlanningNodeClass *) const (?)
int PlanningTokenClass::IndexOf(PlanningNodeClass * node) const
{
	return PlanningNodes.FindItemIndex(node); // the vector's slot 4
}

// gamemd 0x636F00 PlanningTokenClass::GetNodePacket(EventClass *, int) const (?)
void PlanningTokenClass::GetNodePacket(EventClass * packet, int index) const
{
	PlanningNodeClass const * const node = PlanningNodes.Items[index]; // unchecked
	PlanningMemberClass const * const held = node->FindMember(OwnerUnit); // the search in line
	if constexpr (Fixes::Enabled) {
		// FIX PlanPacketNoMember: the executable copies the order of a null
		// member (its packet read at address 4, a fault) when the node lacks
		// the owner; this copies nothing.
		if (held == nullptr) {
			return;
		}
	}
	std::memcpy(static_cast<void *>(packet), held->Packet, sizeof(EventClass));
}

// gamemd 0x636F60 PlanningTokenClass::GetLastPacket(EventClass *) const (?)
void PlanningTokenClass::GetLastPacket(EventClass * packet) const
{
	std::memcpy(static_cast<void *>(packet), LastPacket, sizeof(LastPacket)); // +0x1D
}

// gamemd 0x636F80 PlanningTokenClass::GetLoopStart() const (?)
PlanningNodeClass * PlanningTokenClass::GetLoopStart() const
{
	if (StepsToClosedLoop == -1) { // +0x94
		return nullptr;
	}
	return PlanningNodes.Items[StepsToClosedLoop]; // unchecked
}

// gamemd 0x636FA0 PlanningTokenClass::SetLoop(int, int) (?)
void PlanningTokenClass::SetLoop(int count, int steps)
{
	ClosedLoopNodeCount = count; // +0x90
	StepsToClosedLoop = steps; // +0x94
	field_98 = true; // +0x98
}

// gamemd 0x636FC0 PlanningTokenClass::GetClosedLoopNodeCount() const (?)
int PlanningTokenClass::GetClosedLoopNodeCount() const
{
	return ClosedLoopNodeCount;
}

// gamemd 0x636FD0 PlanningTokenClass::GetStepsToClosedLoop() const (?)
int PlanningTokenClass::GetStepsToClosedLoop() const
{
	return StepsToClosedLoop;
}

// gamemd 0x636FE0 PlanningTokenClass::HasLoop() const (?)
bool PlanningTokenClass::HasLoop() const
{
	return StepsToClosedLoop >= 0;
}

// gamemd 0x637000 PlanningTokenClass::IsBeforeLoop() const (?)
bool PlanningTokenClass::IsBeforeLoop() const
{
	return StepsToClosedLoop > 0;
}

// gamemd 0x637010 PlanningTokenClass::IsAtLoop() const (?)
bool PlanningTokenClass::IsAtLoop() const
{
	return StepsToClosedLoop == 0;
}

// gamemd 0x637020 PlanningTokenClass::GetField_98() const (?)
bool PlanningTokenClass::GetField_98() const
{
	return field_98;
}

// gamemd 0x637030 PlanningTokenClass::GetField_99() const (?)
bool PlanningTokenClass::GetField_99() const
{
	return field_99;
}

// gamemd 0x637040 PlanningTokenClass::StepTowardLoop() (?)
void PlanningTokenClass::StepTowardLoop()
{
	int const steps = StepsToClosedLoop - 1;
	StepsToClosedLoop = steps; // written twice in the original
	StepsToClosedLoop = steps <= 0 ? 0 : steps;
}

// gamemd 0x637750 PlanningTokenClass::RemoveFromArray() (?)
void PlanningTokenClass::RemoveFromArray()
{
	if (ArrayClearing) { // 0xAC4CF5
		return;
	}
	PlanningTokenClass * self = this;
	int const index = Array.FindItemIndex(self); // 0xAC4C78, slot 4
	if (index != -1) {
		Array.RemoveItem(index); // in line (refused past the count)
	}
}

// --- Planning ---

// gamemd 0x6377B0 Planning::ForgetPlanned(TechnoClass *) (?)
void Planning::ForgetPlanned(TechnoClass * techno)
{
	int const house = ControllingHouseOf(techno);
	if (house >= 0 && house < 24) { // DecrementPlannedCount's body in line
		int const lowered = PlanningTokenClass::PlannedCount[house] - 1; // 0xAC4B84
		PlanningTokenClass::PlannedCount[house] = lowered < 0 ? 0 : lowered;
	}
	TechnoClass * const self = techno;
	int const index = PlanningTokenClass::PlannedTechnos.FindItemIndex(self); // 0xAC4C40, slot 4
	if (index != -1) {
		PlanningTokenClass::PlannedTechnos.RemoveItem(index); // in line (refused past the count)
	}
}

// gamemd 0x637920 Planning::RebuildPendingNodes() (?)
void Planning::RebuildPendingNodes()
{
	DynamicVectorClass<PlanningNodeClass *> & pending = PlanningNodeClass::PendingNodes; // 0xAC4C98
	int const count = pending.Count; // read once
	for (int i = 0; i < count; ++i) {
		pending.Items[i]->RebuildBranches(); // 0x634970's body in line
	}
	pending.Clear(); // in line: Count 0, the storage freed when its own
}

// gamemd 0x637AB0 Planning::CommitPlans(int) (?)
void Planning::CommitPlans(int house)
{
	DynamicVectorClass<TechnoClass *> const & technos = TechnoClass::Array; // 0xA8EC78
	int const count = technos.Count; // read once
	for (int i = 0; i < count; ++i) {
		TechnoClass * const techno = technos.Items[i];
		if (ControllingHouseOf(techno) != house) {
			continue;
		}
		PlanningTokenClass * const token = techno->GetPlanningToken(); // 0x705D20
		if (token == nullptr) {
			continue;
		}
		bool const had = token->HasNodes(); // 0x636570's body in line
		token->ResetBranches(); // 0x636CE0's body in line
		bool const holds = HoldsCellOrder(techno); // 0x638C70's body in line
		if (!had && holds) {
			techno->TryNextPlanningTokenNode(); // 0x6385C0's body in line
		}
	}
}

// gamemd 0x638A20 Planning::ListShown(PlanningNodeClass *) (?)
void Planning::ListShown(PlanningNodeClass * node)
{
	PlanningNodeClass::Unknown2.AddItem(node); // 0xAC4C18, AddItem in line
}

// gamemd 0x638B50 Planning::IsHaltingEvent(EventType) (?)
bool Planning::IsHaltingEvent(EventType type)
{
	return type == EventType::Deploy || type == EventType::Idle || type == EventType::Scatter;
}

// gamemd 0x638C20 Planning::IsEnterMission(Mission) (?)
bool Planning::IsEnterMission(Mission mission)
{
	return mission == Mission::Enter || mission == Mission::Capture || mission == Mission::Eaten;
}

// gamemd 0x638DC0 Planning::ListNode(PlanningNodeClass *) (?)
void Planning::ListNode(PlanningNodeClass * node)
{
	PlanningNodeClass::Unknown1.AddItem(node); // 0xAC4B30, AddItem in line
}

// gamemd 0x638E20 Planning::ClearShown() (?)
void Planning::ClearShown()
{
	PlanningNodeClass::Unknown2.Clear(); // in line
}

// gamemd 0x638F90 Planning::HoveredNodeAt(int, int) (?)
PlanningNodeClass * Planning::HoveredNodeAt(int x, int y)
{
	PlanningNodeClass * const node = PlanningNodeClass::unknown_AC4CCC; // 0xAC4CCC
	if (node != nullptr && InGrownSquare(NodeSquare(node), x, y)) {
		return node;
	}
	return nullptr;
}

// gamemd 0x639210 Planning::FindNode(int, int, int, int, int) (?)
PlanningNodeClass * Planning::FindNode(int house, int frame, int x, int y, int z)
{
	DynamicVectorClass<PlanningNodeClass *> const & nodes = PlanningNodeClass::Unknown1; // 0xAC4B30
	int const count = nodes.Count; // read once
	for (int i = 0; i < count; ++i) {
		PlanningNodeClass * const node = nodes.Items[i];
		CoordStruct coords;
		EventCoords(&coords, node->PlanningMembers.Items[0]->Packet); // 0x633BC0
		if (coords.X != x || coords.Y != y || coords.Z != z) {
			continue;
		}
		if (frame != -1 && frame != node->field_18) { // +0x18
			continue;
		}
		int const controller = ControllingHouseOf(node->PlanningMembers.Items[0]->Owner);
		if (house == -1 || house == controller) {
			return node;
		}
	}
	return nullptr;
}

// gamemd 0x6392D0 Planning::NodeAtPoint(int, int) (?)
PlanningNodeClass * Planning::NodeAtPoint(int x, int y)
{
	DynamicVectorClass<PlanningNodeClass *> const & nodes = PlanningNodeClass::Unknown1; // 0xAC4B30
	int const count = nodes.Count; // read once
	for (int i = 0; i < count; ++i) {
		if (InGrownSquare(NodeSquare(nodes.Items[i]), x, y)) {
			return nodes.Items[i];
		}
	}
	return nullptr;
}

// gamemd 0x6393A0 Planning::ShownNodeAtPoint(int, int) (?)
PlanningNodeClass * Planning::ShownNodeAtPoint(int x, int y)
{
	DynamicVectorClass<PlanningNodeClass *> const & nodes = PlanningNodeClass::Unknown2; // 0xAC4C18
	int const count = nodes.Count; // read once
	for (int i = 0; i < count; ++i) {
		if (InGrownSquare(NodeSquare(nodes.Items[i]), x, y)) {
			return nodes.Items[i];
		}
	}
	return nullptr;
}

// gamemd 0x639470 Planning::ShownNodeAt(int, int, int) (?)
PlanningNodeClass * Planning::ShownNodeAt(int x, int y, int z)
{
	DynamicVectorClass<PlanningNodeClass *> const & nodes = PlanningNodeClass::Unknown2; // 0xAC4C18
	int const count = nodes.Count; // read once
	for (int i = 0; i < count; ++i) {
		CoordStruct coords;
		EventCoords(&coords, nodes.Items[i]->PlanningMembers.Items[0]->Packet); // 0x633BC0
		if (coords.X == x && coords.Y == y && coords.Z == z) {
			return nodes.Items[i];
		}
	}
	return nullptr;
}

// gamemd 0x6394E0 Planning::ConnectTo(TechnoClass *, PlanningNodeClass *) (?)
void Planning::ConnectTo(TechnoClass * techno, PlanningNodeClass * node)
{
	EventClass const order = *node->PlanningMembers.Items[0]->Packet; // a copy
	AbstractClass * const object = EventTargetObject(&order); // 0x63B050's body in line
	if (object == nullptr) {
		return;
	}
	TargetClass const destination(object); // 0x6E6AB0
	TargetClass const source(techno);
	EventClass const event(HouseClass::CurrentPlayer->ArrayIndex, EventType::PlanConnect, source, destination); // 0xA83D4C; 0x4C6780
	EventClass::QueueStamped(event); // 0x6521C0; its answer is dropped
}

// gamemd 0x6395B0 Planning::LoopAt(TechnoClass *, PlanningNodeClass *) (?)
void Planning::LoopAt(TechnoClass * techno, PlanningNodeClass * node)
{
	PlanningTokenClass * token = techno->GetPlanningToken(); // 0x705D20
	if (token == nullptr) {
		// 0x9C bytes (0x7C8E17), the constructor 0x635F20 in line (its node
		// vector through 0x63EFB0).
		token = new PlanningTokenClass(techno);
		PlanningTokenClass::Array.AddItem(token); // 0x63EB80
		techno->SetPlanningToken(token); // 0x705D10
	}
	PlanningNodeClass * const self = node;
	if (token->PlanningNodes.FindItemIndex(self) == -1) { // the vector's slot 4
		JoinLoopAt(techno, node); // 0x639800
		return;
	}
	CloseLoopAt(techno, node); // 0x639740's body in line
}

// gamemd 0x639F60 Planning::IncrementPlannedCount(int) (?)
void Planning::IncrementPlannedCount(int houseIndex)
{
	if (houseIndex >= 0 && houseIndex < 24) {
		++PlanningTokenClass::PlannedCount[houseIndex]; // 0xAC4B84
	}
}

// gamemd 0x639FB0 Planning::PlannedCountOf(int) (?)
int Planning::PlannedCountOf(int houseIndex)
{
	if (houseIndex < 0 || houseIndex > 23) {
		return 0;
	}
	return PlanningTokenClass::PlannedCount[houseIndex];
}

// gamemd 0x63A210 Planning::Tell(char const *) (?)
void Planning::Tell(char const * label)
{
	PrintMessage(StringTable::LoadString(label, nullptr, "D:\\ra2mdpost\\PlanMgr.cpp", 0xCA1), 0x1E0); // 0x734E60; 0x730A90
}

// gamemd 0x63A280 Planning::WarnEventKindOnce(EventClass const *) (?)
void Planning::WarnEventKindOnce(EventClass const * event)
{
	switch (event->Type) {
	case EventType::Deploy:
		WarnOnce("MSG:PlanningModeNoDeploy"); // 0x836C34; WarnOnce's body in line
		break;
	case EventType::Idle:
		WarnOnce("MSG:PlanningModeNoStop"); // 0x836C1C
		break;
	case EventType::Scatter:
		WarnOnce("MSG:PlanningModeNoScatter"); // 0x836C00
		break;
	default:
		break;
	}
}

// gamemd 0x63A360 Planning::WarnSelectionKind(int) (?)
void Planning::WarnSelectionKind(int kind)
{
	if (kind == 0) {
		WarnOnce("MSG:PlanningModeNoAircraft"); // 0x836D60; WarnOnce's body in line
	} else if (kind == 1) {
		WarnOnce("MSG:PlanningModeNoBuildings"); // 0x836D44
	} else if (kind == 2) {
		WarnOnce("MSG:PlanningModeNoUnknowns"); // 0x836D28
	}
}

// gamemd 0x63A440 Planning::RefusalFor(PlanningTokenClass const *, EventClass const *) (?)
int Planning::RefusalFor(PlanningTokenClass const * token, EventClass const * event)
{
	unsigned char const mission = event->MegaMission.Mission; // +0x0C
	if (mission == static_cast<unsigned char>(Mission::Enter) || mission == static_cast<unsigned char>(Mission::Capture)
		|| mission == static_cast<unsigned char>(Mission::Eaten)) {
		return 0;
	}
	unsigned char const kind = event->MegaMission.Target.RTTI; // +0x12
	if ((mission == static_cast<unsigned char>(Mission::Attack) || mission == static_cast<unsigned char>(Mission::Area_Guard))
		&& (kind == static_cast<unsigned char>(AbstractType::Cell)
			|| (mission == static_cast<unsigned char>(Mission::Area_Guard) && kind == 0))) {
		return 0;
	}
	return token->PlanningNodes.Count == 15 ? 2 : -1; // +0x14
}

// gamemd 0x63A4A0 Planning::SetPendingRefusal(int) (?)
void Planning::SetPendingRefusal(int value)
{
	PendingRefusal = value; // 0xAC4C90
}

// gamemd 0x63AD30 Planning::SetEditedNode(PlanningNodeClass *) (?)
void Planning::SetEditedNode(PlanningNodeClass * node)
{
	PlanningNodeClass::unknown_AC4C38 = node; // 0xAC4C38
}

// gamemd 0x63AD40 Planning::GetEditedNode() (?)
PlanningNodeClass * Planning::GetEditedNode()
{
	return PlanningNodeClass::unknown_AC4C38;
}

// gamemd 0x63B080 Planning::SetUnknownNode_AC4BF0(PlanningNodeClass *) (?)
void Planning::SetUnknownNode_AC4BF0(PlanningNodeClass * node)
{
	PlanningNodeClass::unknown_AC4BF0 = node; // 0xAC4BF0
}

// gamemd 0x63B090 Planning::ClearUnknownNode_AC4BF0() (?)
void Planning::ClearUnknownNode_AC4BF0()
{
	PlanningNodeClass::unknown_AC4BF0 = nullptr;
}

// gamemd 0x63CE40 PlanningNodeClass::FillNodeMarker() (?)
void PlanningNodeClass::FillNodeMarker()
{
	unsigned const color = GetNodePixel(); // 0x635830
	RectangleStruct view;
	RectangleStruct const clip = *TacticalClass::ViewBounds(&view); // 0x72AD20
	CoordStruct coords;
	Planning::EventCoords(&coords, PlanningMembers.Items[0]->Packet); // 0x633BC0
	Point2D client;
	TacticalClass::Instance->CoordsToClient(&coords, &client); // 0x6D2140
	int const x = client.X + DSurface::ViewBounds.X;
	int const y = client.Y + DSurface::ViewBounds.Y;
	RectangleStruct const box{x - 3, y - 3, 6, 6};
	DSurface::Composite->FillRectEx(clip, box, color); // slot 4
}

// gamemd 0x63CF10 Planning::HouseDarkPixel(TechnoClass const *) (?)
unsigned Planning::HouseDarkPixel(TechnoClass const * techno)
{
	ColorStruct const black{InitialValues::g_a83cd9, InitialValues::g_a83cda, InitialValues::g_a83cdb}; // 0xA83CD9
	return HousePixelOf(techno, 0x50, black);
}

// gamemd 0x63CFC0 Planning::HouseLightPixel(TechnoClass const *) (?)
unsigned Planning::HouseLightPixel(TechnoClass const * techno)
{
	ColorStruct const white{InitialValues::RGBClass_White, InitialValues::g_a80221, InitialValues::g_a80222}; // 0xA80220
	return HousePixelOf(techno, 100, white);
}

// gamemd 0x63D2D0 PlanningNodeClass::GetMemberPixel() const (?)
unsigned PlanningNodeClass::GetMemberPixel() const
{
	return Planning::MemberPixel(PlanningMembers.Items[0]->Owner); // 0x63D0F0's body in line
}

// gamemd 0x63D500 Planning::GuardCursorFrame(TechnoClass *) (?)
int Planning::GuardCursorFrame(TechnoClass * techno)
{
	if (techno->GetCurrentMission() == Mission::Area_Guard) { // slot 97
		return Game::GuardAreaFrame(); // 0x731CE0
	}
	return -1;
}

// gamemd 0x63D520 Planning::AttackMoveCursorFrame(TechnoClass *) (?)
int Planning::AttackMoveCursorFrame(TechnoClass * techno)
{
	if (techno->GetMegaMission() == Mission::AttackMove) { // slot 301
		return Game::AttackMoveFrame(); // 0x731CD0
	}
	return -1;
}
