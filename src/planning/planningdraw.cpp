#include "planning/planningtokenclass.h"

#include <cstring>

#include "abstract/abstractclass.h"
#include "color/colorstruct.h"
#include "core/basicstructures.h"
#include "display/displayclass.h"
#include "drawing/drawing.h"
#include "drawing/shapedraw.h"
#include "event/eventclass.h"
#include "game/initialvalues.h"
#include "game/typeselecting.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "object/objectclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/structures.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"
#include "ui/wwmouseclass.h"

// The planning mode's paths on the screen (wave 17b): the underlay and
// overlay passes over the nodes and the technos, and the order cursors.

namespace {

// The point on the screen of `coords`: TacticalClass::CoordsToClient moved
// by DSurface::ViewBounds' corner, in line in the callers.
Point2D ScreenOf(CoordStruct const & coords)
{
	Point2D client;
	TacticalClass::Instance->CoordsToClient(&coords, &client); // 0x887324; 0x6D2140
	return Point2D{client.X + DSurface::ViewBounds.X, client.Y + DSurface::ViewBounds.Y}; // 0x886FA0, 0x886FA4
}

// Whether `coords` is (-1, -1, -1), no place (the Vector3D at 0x41C230 or
// 0x437090 and the comparison, 0x459F60 or in line).
bool IsNowhere(CoordStruct const & coords)
{
	return coords.X == -1 && coords.Y == -1 && coords.Z == -1;
}

// The length of the line as the x87 has it: the square root of dx * dx +
// dy * dy (exact in double for screen coordinates), truncated.
int LineLength(int x1, int y1, int x2, int y2)
{
	double const dx = x1 - x2;
	double const dy = y1 - y2;
	return FPU::Ftol(Math::sqrt(dx * dx + dy * dy)); // 0x4CAC40, 0x7C5F00
}

// The clip of every drawing here, TacticalClass::ViewBounds' answer.
RectangleStruct ViewClip()
{
	RectangleStruct view;
	return *TacticalClass::ViewBounds(&view); // 0x72AD20
}

// The 21 by 21 outline at the middle of a line (each half toward zero, less
// 10; CRect::CRect, 0x42E410), drawn when the line, measured with
// Magnitude (the table root, 0x487F20 and 0x4C1B50), is at least 37 long.
// In line in the underlays.
void DrawMiddleBox(unsigned color, Point2D const & from, Point2D const & to)
{
	if (Magnitude(from - to) < 0x25) {
		return;
	}
	RectangleStruct const clip = ViewClip();
	RectangleStruct const box{(to.X + from.X) / 2 - 10, (to.Y + from.Y) / 2 - 10, 0x15, 0x15};
	DSurface::Composite->DrawRectEx(&clip, &box, color); // 0x88731C, slot 21
}

// The 6 by 6 square around a point (SquareAround), outlined (DrawRectEx) or
// shrunk by 1 (Inflate, 0x6357D0) and filled (FillRectEx). In line in the
// techno passes.
void OutlineSquare(unsigned color, Point2D const & point)
{
	RectangleStruct const clip = ViewClip();
	RectangleStruct box;
	Planning::SquareAround(&box, 6, point.X, point.Y); // 0x634510
	DSurface::Composite->DrawRectEx(&clip, &box, color); // slot 21
}

void FillSquare(unsigned color, Point2D const & point)
{
	RectangleStruct const clip = ViewClip();
	RectangleStruct box;
	Planning::SquareAround(&box, 6, point.X, point.Y); // 0x634510
	Planning::Inflate(&box, -1); // 0x6357D0
	DSurface::Composite->FillRectEx(clip, box, color); // slot 4
}

// The packet of a branch (its first 0x6F bytes) as an event.
EventClass const * BranchPacket(PlanningBranchClass const * branch)
{
	return reinterpret_cast<EventClass const *>(branch->Packet);
}

// The screen point a branch's lines start from, in line in both node
// passes: its packet's place; for a packet without one, EventCoordsOr of a
// copy of the packet with the owner of the first member on branch `index`
// (null for none), through ScreenPoint.
Point2D BranchPoint(PlanningNodeClass const * node, int index)
{
	PlanningBranchClass const * const branch = node->PlanningBranches.Items[index]; // +0x24
	CoordStruct place;
	Planning::EventCoordsOf(BranchPacket(branch), &place); // 0x633B90
	Point2D point = ScreenOf(place);
	if (!IsNowhere(place)) {
		return point;
	}
	TechnoClass * owner = nullptr;
	for (int i = 0; i < node->PlanningMembers.Count; ++i) { // +0x10
		PlanningMemberClass const * const member = node->PlanningMembers.Items[i];
		if (member->Branch == index) { // +0x08
			owner = member->Owner;
			break;
		}
	}
	point = Point2D{-1, -1};
	if (branch != nullptr) {
		EventClass const packet = *BranchPacket(branch);
		CoordStruct coords;
		Planning::EventCoordsOr(&coords, &packet, owner); // 0x63CA80
		Planning::ScreenPoint(&point, &coords); // 0x6339E0
	}
	return point;
}

// The screen point of the node's loop (unknown_38): its packet's place, or
// EventScreenPoint with the first selected owner. In line in both passes.
Point2D LoopPoint(PlanningNodeClass const * node)
{
	EventClass const * const loop = reinterpret_cast<EventClass const *>(node->unknown_38); // +0x38
	CoordStruct place;
	Planning::EventCoordsOf(loop, &place); // 0x633B90
	Point2D point = ScreenOf(place);
	if (IsNowhere(place)) {
		Planning::EventScreenPoint(&point, loop, node->GetSelectedOwner()); // 0x634770; 0x63D210
	}
	return point;
}

// The node's point (GetCoords, ScreenPoint) and the frame of the first
// member's order's cursor (OrderCursorFrame on a copy of it; -1 without
// members). In line in both passes.
Point2D NodeScreenPoint(PlanningNodeClass const * node)
{
	CoordStruct coords;
	node->GetCoords(&coords); // 0x6343C0
	CoordStruct const place = coords;
	Point2D point;
	Planning::ScreenPoint(&point, &place); // 0x6339E0
	return point;
}

int NodeCursorFrame(PlanningNodeClass const * node)
{
	if (node->PlanningMembers.Count <= 0) { // +0x10
		return -1;
	}
	EventClass const packet = *node->PlanningMembers.Items[0]->Packet; // +0x04
	return Planning::OrderCursorFrame(&packet); // 0x63D540's body in line
}

// Whether the first member's owner of `node` belongs to a house allied with
// the current player (in line in both passes).
bool IsShownNode(PlanningNodeClass const * node)
{
	HouseClass const * const house = node->PlanningMembers.Items[0]->Owner->Owner; // +0x04; +0x00; +0x21C
	// LIBRARY Delta4 DebugPlanningPaths= (Phobos 0.4): the player's
	// houses, every house with the key in single player.
	return house->IsAlliedWith(HouseClass::CurrentPlayer) // 0xA83D4C; 0x4F9A50
		|| (Library::Points && Library::Delta4::Planning_Shown(house));
}

// Whether the owner of `token` waits (its CurrentMission or QueuedMission is
// Wait): the techno then shows the leg to the token's LastPacket.
bool IsWaiting(PlanningTokenClass const * token)
{
	TechnoClass const * const owner = token->OwnerUnit; // +0x00
	return owner->CurrentMission == Mission::Wait || owner->QueuedMission == Mission::Wait; // +0xAC, +0xB4
}

// Whether a techno shows its orders: not while it guards (Guard, or
// IsIdleAreaGuard), and only with nodes or while selected.
bool ShowsOrders(TechnoClass * techno, bool hasNodes)
{
	if (techno->GetCurrentMission() == Mission::Guard) { // slot 97
		return false;
	}
	if (Planning::IsIdleAreaGuard(techno)) { // 0x63BE10
		return false;
	}
	return hasNodes || techno->IsSelected; // +0x83
}

// The frame of the cursor of what the techno does now: its mega mission's
// (AttackMove only) when it has one and no attack-move target, else its
// current mission's (Area_Guard only).
int CurrentCursorFrame(TechnoClass * techno, bool mega, bool attackMove)
{
	if (mega && !attackMove) {
		if (techno->GetMegaMission() == Mission::AttackMove) { // slot 301
			return Game::AttackMoveFrame(); // 0x731CD0
		}
		return -1;
	}
	if (techno->GetCurrentMission() == Mission::Area_Guard) { // slot 97
		return Game::GuardAreaFrame(); // 0x731CE0
	}
	return -1;
}

// The order the techno's member at `node` holds, copied; zero bytes (no
// cursor) when it has no member there. The original copies from a stack
// block GetPacketOf leaves unwritten then (indeterminate bytes).
void PacketAt(PlanningNodeClass const * node, TechnoClass const * techno, unsigned char (&block)[sizeof(EventClass)])
{
	std::memset(block, 0, sizeof(block));
	node->GetPacketOf(reinterpret_cast<EventClass *>(block), techno); // 0x634310
}

// The path's first leg of a techno: from `from` to the first node's point
// (EventScreenPoint of the techno's branch there when it has one). The
// underlay draws DrawNodeBox at both ends (the far one only with a branch),
// DrawThickLine `width` wide and DrawMidpointBox when the techno's order at
// the node shows a cursor; the overlay the same with FillNodeBox,
// DrawThickDashedLine and DrawOrderCursor (`fill` inside).
struct FirstLeg
{
	PlanningNodeClass * Node;
	PlanningBranchClass * Branch;
	Point2D To;
};

FirstLeg FirstLegOf(PlanningTokenClass const * token, TechnoClass * techno)
{
	FirstLeg leg{};
	leg.Node = token->GetNode(0); // 0x636E60; the path has nodes
	leg.Node->GetScreenPoint(&leg.To); // 0x634400
	leg.Branch = leg.Node->GetBranchOf(techno); // 0x6347B0
	if (leg.Branch != nullptr) {
		Planning::EventScreenPoint(&leg.To, BranchPacket(leg.Branch), techno); // 0x63D210
	}
	return leg;
}

ColorStruct Black()
{
	return ColorStruct{InitialValues::g_a83cd9, InitialValues::g_a83cda, InitialValues::g_a83cdb}; // 0xA83CD9
}

ColorStruct White()
{
	return ColorStruct{InitialValues::RGBClass_White, InitialValues::g_a80221, InitialValues::g_a80222}; // 0xA80220
}

} // namespace

namespace Planning {

// gamemd 0x63D540 Planning::OrderCursorFrame(EventClass const *) (?)
int OrderCursorFrame(EventClass const * event)
{
	int const mission = static_cast<signed char>(event->MegaMission.Mission); // +0x0C, movsx
	if (mission == static_cast<int>(Mission::Area_Guard)) {
		return Game::GuardAreaFrame(); // 0x731CE0, a tail jump
	}
	if (mission == static_cast<int>(Mission::AttackMove)) {
		return Game::AttackMoveFrame(); // 0x731CD0, a tail jump
	}
	return -1;
}

// gamemd 0x63D630 Planning::DrawOrderCursor(unsigned, unsigned, int, int, int, int, int) (?)
void DrawOrderCursor(unsigned outline, unsigned fill, int x1, int y1, int x2, int y2, int frame)
{
	if (LineLength(x1, y1, x2, y2) < 0x25) {
		return;
	}
	int const middleX = (x1 + x2) / 2;
	int const middleY = (y1 + y2) / 2;
	RectangleStruct const clip = ViewClip();
	RectangleStruct box{middleX - 9, middleY - 9, 0x13, 0x13};
	DSurface::Composite->DrawRectEx(&clip, &box, outline); // 0x88731C, slot 21
	Inflate(&box, -1); // in line
	DSurface::Composite->FillRectEx(clip, box, fill); // slot 4
	SHPStruct * const shape = DisplayClass::MouseShape; // 0xABF294
	if (shape == nullptr) {
		// The original reads the size of the missing shape and faults.
		return;
	}
	Point2D const where{middleX - shape->Width / 2 - 1, middleY - shape->Height / 2}; // +0x02, +0x04 (signed)
	CC_Draw_Shape(DSurface::Composite, WWMouseClass::MousePalette, shape, frame, &where, &clip, 0x400, nullptr, 0, 0,
		1000, 0, nullptr, 0, 0, 0); // 0x4AED70; 0x87F6C8
}

} // namespace Planning

// gamemd 0x63C690 PlanningNodeClass::DrawUnderlay() (?)
void PlanningNodeClass::DrawUnderlay()
{
	Point2D const point = NodeScreenPoint(this);
	int const frame = NodeCursorFrame(this);
	unsigned const color = Planning::MemberPixel(GetMemberOwner(0)); // 0x6342D0; 0x63D0F0
	int const branches = PlanningBranches.Count; // +0x30, read once
	for (int i = 0; i < branches; ++i) {
		Point2D const start = BranchPoint(this, i);
		// DrawThickLine(4)'s offsets, in line.
		for (int offset = -1; offset <= 2; ++offset) {
			Planning::DrawOffsetLine(offset, color, start.X, start.Y, point.X, point.Y, false); // 0x63D810
		}
		if (frame != -1) {
			DrawMiddleBox(color, start, point);
		}
	}
	if (SelectedCount > 0 && unknown_B0 == -1) { // +0xA8; +0xB0
		Point2D const start = LoopPoint(this);
		Planning::DrawThickLine(4, color, start.X, start.Y, point.X, point.Y); // 0x63D910
		if (frame != -1) {
			Planning::DrawMidpointBox(color, start.X, start.Y, point.X, point.Y); // 0x63D560
		}
	}
	DrawMarker(color); // 0x635350
}

// gamemd 0x63CAE0 PlanningNodeClass::DrawOverlay() (?)
void PlanningNodeClass::DrawOverlay()
{
	Point2D const point = NodeScreenPoint(this);
	int const frame = NodeCursorFrame(this);
	unsigned const fill = Planning::MemberPixel(GetMemberOwner(0)); // 0x6342D0; 0x63D0F0
	int const branches = PlanningBranches.Count; // +0x30, read once
	for (int i = 0; i < branches; ++i) {
		unsigned const pixel = GetBranchPixel(i); // 0x635A40
		Point2D const start = BranchPoint(this, i);
		// DrawThickDashedLine(4)'s offsets, in line.
		for (int offset = 0; offset <= 1; ++offset) {
			Planning::DrawOffsetLine(offset, pixel, start.X, start.Y, point.X, point.Y, true); // 0x63D810
		}
		if (frame != -1) {
			Planning::DrawOrderCursor(pixel, fill, start.X, start.Y, point.X, point.Y, frame); // 0x63D630
		}
	}
	if (SelectedCount > 0 && unknown_B0 == -1) { // +0xA8; +0xB0
		unsigned const pixel = GetLoopPixel(); // 0x635C10
		Point2D const start = LoopPoint(this);
		Planning::DrawThickDashedLine(4, pixel, start.X, start.Y, point.X, point.Y); // 0x63D960
		if (frame != -1) {
			Planning::DrawOrderCursor(pixel, fill, start.X, start.Y, point.X, point.Y, frame); // 0x63D630
		}
	}
	FillMarker(GetNodePixel()); // 0x635830; 0x635490
}

namespace Planning {

// gamemd 0x63B0A0 Planning::DrawUnderlays() (?)
void DrawUnderlays()
{
	PlanningNodeClass::Unknown2.DynamicVectorClass<PlanningNodeClass *>::Clear(); // 0xAC4C18, in line
	int const nodes = PlanningNodeClass::Unknown1.Count; // 0xAC4B40, read once
	for (int i = 0; i < nodes; ++i) {
		PlanningNodeClass * const node = PlanningNodeClass::Unknown1.Items[i]; // 0xAC4B34
		if (IsShownNode(node)) {
			node->DrawUnderlay(); // 0x63C690
		}
	}
	DynamicVectorClass<TechnoClass *> const & technos = TechnoClass::Array; // 0xA8EC78
	int const count = technos.Count; // read once
	for (int i = 0; i < count; ++i) {
		TechnoClass * const techno = technos.Items[i];
		if (techno->Owner->IsAlliedWith(HouseClass::CurrentPlayer) // +0x21C; 0x4F9A50
			|| (Library::Points && Library::Delta4::Planning_Shown(techno->Owner))) { // LIBRARY Delta4
			DrawTechnoUnderlay(techno); // 0x63B550
		}
	}
}

// gamemd 0x63B150 Planning::DrawOverlays() (?)
void DrawOverlays()
{
	int const nodes = PlanningNodeClass::Unknown1.Count; // 0xAC4B40, read once for both loops
	for (int i = 0; i < nodes; ++i) {
		PlanningNodeClass * const node = PlanningNodeClass::Unknown1.Items[i];
		if (IsShownNode(node)) {
			node->DrawOverlay(); // 0x63CAE0
		}
	}
	for (int i = 0; i < nodes; ++i) {
		PlanningNodeClass * const node = PlanningNodeClass::Unknown1.Items[i];
		if (!IsShownNode(node)) {
			continue;
		}
		unsigned const pixel = node->GetNodePixel(); // 0x635830
		RectangleStruct const clip = ViewClip();
		Point2D const point = NodeScreenPoint(node);
		RectangleStruct box;
		SquareAround(&box, 8, point.X, point.Y); // 0x634510
		Inflate(&box, -1); // in line
		DSurface::Composite->FillRectEx(clip, box, pixel); // slot 4
	}
	DynamicVectorClass<TechnoClass *> const & technos = TechnoClass::Array; // 0xA8EC78
	int const count = technos.Count; // read once
	for (int i = 0; i < count; ++i) {
		TechnoClass * const techno = technos.Items[i];
		if (techno->Owner->IsAlliedWith(HouseClass::CurrentPlayer) // +0x21C; 0x4F9A50
			|| (Library::Points && Library::Delta4::Planning_Shown(techno->Owner))) { // LIBRARY Delta4
			DrawTechnoOverlay(techno); // 0x63BE60
		}
	}
}

// gamemd 0x63B550 Planning::DrawTechnoUnderlay(TechnoClass *) (?)
void DrawTechnoUnderlay(TechnoClass * techno)
{
	PlanningTokenClass * const token = techno->GetPlanningToken(); // 0x705D20
	CoordStruct centre;
	Point2D const here = ScreenOf(*techno->GetCenterCoords(&centre)); // slot 22
	// MemberPixel's body in line (ColorPixel, 0x63DAD0, of black and white).
	unsigned const color = MemberPixel(techno);
	bool const hasNodes = token != nullptr && token->PlanningNodes.Count > 0; // +0x14
	bool const shows = ShowsOrders(techno, hasNodes);

	if (token != nullptr && IsWaiting(token)) {
		unsigned char block[sizeof(EventClass)];
		std::memcpy(block, token->LastPacket, sizeof(block)); // +0x1D
		EventClass const * const packet = reinterpret_cast<EventClass const *>(block);
		CoordStruct place;
		EventCoords(&place, packet); // 0x633BC0
		if (IsNowhere(place) && techno != nullptr) {
			techno->GetCenterCoords(&place); // slot 22
		}
		Point2D const wait = ScreenOf(place);
		OutlineSquare(color, here);
		// DrawThickLine(3)'s offsets, in line.
		for (int offset = -1; offset <= 1; ++offset) {
			DrawOffsetLine(offset, color, here.X, here.Y, wait.X, wait.Y, false); // 0x63D810
		}
		if (OrderCursorFrame(packet) != -1) { // in line; only whether there is a frame counts
			DrawMiddleBox(color, here, wait);
		}
		OutlineSquare(color, wait);
		return;
	}

	Point2D from = here;
	int width = 4;
	if (shows) {
		bool const mega = techno->HaveMegaMission(); // slot 299
		bool const attackMove = techno->HaveAttackMoveTarget(); // slot 300
		CoordStruct coords;
		Point2D const aim = ScreenOf(*techno->GetAttackCoordinates(&coords)); // slot 267
		if (techno->InLimbo) { // +0x81
			OutlineSquare(color, aim);
			return;
		}
		OutlineSquare(color, here);
		for (int offset = -1; offset <= 1; ++offset) {
			DrawOffsetLine(offset, color, here.X, here.Y, aim.X, aim.Y, false); // 0x63D810
		}
		if (CurrentCursorFrame(techno, mega, attackMove) != -1) {
			DrawMiddleBox(color, here, aim);
		}
		OutlineSquare(color, aim);
		if (attackMove) {
			CoordStruct target;
			Point2D const move = ScreenOf(*techno->GetAttackMoveCoords(&target)); // slot 302
			DrawThickLine(3, color, aim.X, aim.Y, move.X, move.Y); // 0x63D910
			if (techno->GetMegaMission() == Mission::AttackMove && Game::AttackMoveFrame() != -1) { // slot 301
				DrawMidpointBox(color, aim.X, aim.Y, move.X, move.Y); // 0x63D560
			}
			DrawNodeBox(color, move.X, move.Y); // 0x63D400
			return;
		}
		from = aim;
		width = 3;
	}
	if (!hasNodes) {
		return;
	}
	FirstLeg const leg = FirstLegOf(token, techno);
	DrawNodeBox(color, from.X, from.Y); // 0x63D400
	DrawThickLine(width, color, from.X, from.Y, leg.To.X, leg.To.Y); // 0x63D910
	if (leg.Branch != nullptr) {
		DrawNodeBox(color, leg.To.X, leg.To.Y); // 0x63D400
	}
	unsigned char block[sizeof(EventClass)];
	PacketAt(leg.Node, techno, block);
	if (OrderCursorFrame(reinterpret_cast<EventClass const *>(block)) != -1) { // 0x63D540
		DrawMidpointBox(color, from.X, from.Y, leg.To.X, leg.To.Y); // 0x63D560
	}
}

// gamemd 0x63BE60 Planning::DrawTechnoOverlay(TechnoClass *) (?)
void DrawTechnoOverlay(TechnoClass * techno)
{
	PlanningTokenClass * const token = techno->GetPlanningToken(); // 0x705D20
	CoordStruct centre;
	Point2D const here = ScreenOf(*techno->GetCenterCoords(&centre)); // slot 22
	// The controlling house's colour (0x6339B0, HouseClass::ArrayItems +0x56F9),
	// asked twice.
	ColorStruct const house = HouseClass::ArrayItems[techno->GetControllingHouse()]->Color; // 0xA8022C
	ColorStruct const black = Black();
	unsigned const dark = AdjustedPixel(&house, &black, 0x50); // 0x63D070
	ColorStruct const again = HouseClass::ArrayItems[techno->GetControllingHouse()]->Color;
	ColorStruct const white = White();
	unsigned const light = AdjustedPixel(&again, &white, 100); // 0x63D070
	bool const hasNodes = token != nullptr && token->PlanningNodes.Count > 0; // +0x14
	bool const shows = ShowsOrders(techno, hasNodes);
	// MemberPixel's body in line (RGB_To_Int, 0x4355D0, of black; ColorPixel
	// of white), the fill of the cursors.
	unsigned const fill = MemberPixel(techno);

	if (token != nullptr && IsWaiting(token)) {
		unsigned char block[sizeof(EventClass)];
		std::memcpy(block, token->LastPacket, sizeof(block)); // +0x1D
		EventClass const * const packet = reinterpret_cast<EventClass const *>(block);
		CoordStruct place;
		EventCoords(&place, packet); // 0x633BC0
		if (IsNowhere(place) && techno != nullptr) {
			techno->GetCenterCoords(&place); // slot 22
		}
		Point2D const wait = ScreenOf(place);
		FillSquare(dark, here);
		DrawOffsetLine(0, dark, here.X, here.Y, wait.X, wait.Y, true); // 0x63D810
		int const frame = OrderCursorFrame(packet); // in line
		if (frame != -1) {
			DrawOrderCursor(dark, fill, here.X, here.Y, wait.X, wait.Y, frame); // 0x63D630
		}
		FillSquare(dark, wait);
		return;
	}

	Point2D from = here;
	int width = 4;
	if (shows) {
		bool const mega = techno->HaveMegaMission(); // slot 299
		bool const attackMove = techno->HaveAttackMoveTarget(); // slot 300
		CoordStruct coords;
		Point2D const aim = ScreenOf(*techno->GetAttackCoordinates(&coords)); // slot 267
		if (techno->InLimbo) { // +0x81
			FillSquare(dark, aim);
			return;
		}
		FillSquare(dark, here);
		DrawOffsetLine(0, dark, here.X, here.Y, aim.X, aim.Y, true); // 0x63D810
		int const frame = CurrentCursorFrame(techno, mega, attackMove);
		if (frame != -1) {
			DrawOrderCursor(dark, fill, here.X, here.Y, aim.X, aim.Y, frame); // 0x63D630
		}
		FillSquare(dark, aim);
		if (attackMove) {
			CoordStruct target;
			Point2D const move = ScreenOf(*techno->GetAttackMoveCoords(&target)); // slot 302
			DrawOffsetLine(0, dark, aim.X, aim.Y, move.X, move.Y, true); // 0x63D810
			if (techno->GetMegaMission() == Mission::AttackMove) { // slot 301
				int const moveFrame = Game::AttackMoveFrame(); // 0x731CD0
				if (moveFrame != -1) {
					DrawOrderCursor(dark, fill, aim.X, aim.Y, move.X, move.Y, moveFrame); // 0x63D630
				}
			}
			FillNodeBox(dark, move.X, move.Y); // 0x63D480
			return;
		}
		from = aim;
		width = 3;
	}
	if (!hasNodes) {
		return;
	}
	FirstLeg const leg = FirstLegOf(token, techno);
	// The first node (index 0) is before field_8C (or field_8C is -1): the
	// darker colour; otherwise the lighter one.
	int const next = token->field_8C; // +0x8C
	unsigned const color = (next == -1 || 0 < next) ? dark : light;
	FillNodeBox(color, from.X, from.Y); // 0x63D480
	DrawThickDashedLine(width, color, from.X, from.Y, leg.To.X, leg.To.Y); // 0x63D960
	if (leg.Branch != nullptr) {
		FillNodeBox(color, leg.To.X, leg.To.Y); // 0x63D480
	}
	unsigned char block[sizeof(EventClass)];
	PacketAt(leg.Node, techno, block);
	int const frame = OrderCursorFrame(reinterpret_cast<EventClass const *>(block)); // 0x63D540
	if (frame != -1) {
		DrawOrderCursor(color, fill, from.X, from.Y, leg.To.X, leg.To.Y, frame); // 0x63D630
	}
}

} // namespace Planning
