#include "planning/planningtokenclass.h"

#include <cstring>
#include <new>

#include "abstract/abstractclass.h"
#include "audio/vocclass.h"
#include "cell/cellclass.h"
#include "color/colorstruct.h"
#include "display/displayclass.h"
#include "drawing/clip.h"
#include "drawing/drawing.h"
#include "event/eventclass.h"
#include "foot/footclass.h"
#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "object/objectclass.h"
#include "platform/time.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "rules/rulesclass.h"
#include "runtime/noticesink.h"
#include "tactical/tacticalclass.h"
#include "target/targetclass.h"
#include "techno/technoclass.h"

// The planning mode's small node, event and drawing helpers (wave 17b).

namespace {

// The object an event's target names (TargetClass::As_Abstract on the
// five bytes in the event).
AbstractClass * TargetObject(EventTarget const & target)
{
	TargetClass held(static_cast<AbstractClass *>(nullptr));
	held.m_ID = target.ID;
	held.m_RTTI = target.RTTI;
	return held.As_Abstract(); // 0x6E6E20
}

// The point on the screen of `coords` (TacticalClass::CoordsToClient moved
// by DSurface::ViewBounds' corner), in line in the callers.
Point2D ScreenOf(CoordStruct const & coords)
{
	Point2D client;
	TacticalClass::Instance->CoordsToClient(&coords, &client); // 0x887324; 0x6D2140
	return Point2D{client.X + DSurface::ViewBounds.X, client.Y + DSurface::ViewBounds.Y}; // 0x886FA0, 0x886FA4
}

// The length of the line, as the x87 has it: the square root of dx * dx +
// dy * dy (exact in double for screen coordinates), truncated.
int LineLength(int x1, int y1, int x2, int y2)
{
	double const dx = x1 - x2;
	double const dy = y1 - y2;
	return FPU::Ftol(Math::sqrt(dy * dy + dx * dx)); // 0x4CAC40, 0x7C5F00
}

// The dash pattern at 0x836880: four on, four off, twice.
bool const DashPattern[16] = {
	true, true, true, true, false, false, false, false,
	true, true, true, true, false, false, false, false,
};

} // namespace

// gamemd 0x6343C0 PlanningNodeClass::GetCoords(CoordStruct *) const (?)
CoordStruct * PlanningNodeClass::GetCoords(CoordStruct * result) const
{
	// The first member's order, unchecked (+0x04).
	CoordStruct coords;
	*result = *Planning::EventCoords(&coords, PlanningMembers.Items[0]->Packet); // 0x633BC0
	return result;
}

// gamemd 0x634550 PlanningNodeClass::IsAt(int, int, int) const (?)
bool PlanningNodeClass::IsAt(int x, int y, int z) const
{
	CoordStruct coords;
	Planning::EventCoords(&coords, PlanningMembers.Items[0]->Packet); // 0x633BC0
	return coords.X == x && coords.Y == y && coords.Z == z;
}

// gamemd 0x6345A0 PlanningNodeClass::GetScreenRect(RectangleStruct *) const (?)
RectangleStruct * PlanningNodeClass::GetScreenRect(RectangleStruct * result) const
{
	CoordStruct coords;
	Planning::EventCoords(&coords, PlanningMembers.Items[0]->Packet); // 0x633BC0
	Point2D const point = ScreenOf(coords);
	*result = RectangleStruct{point.X - 4, point.Y - 4, 8, 8};
	return result;
}

// gamemd 0x633FA0 PlanningNodeClass::AddMember(TechnoClass *, EventClass const *) (?)
void PlanningNodeClass::AddMember(TechnoClass * techno, EventClass const * packet)
{
	// operator new(0x10) (0x7C8E17) and the member's constructor in line;
	// the packet copy is operator new(0x6F) with the type byte cleared,
	// then all 0x6F bytes copied over it. A null answer skips only the
	// constructor (or the clearing of the type byte): the owner and the
	// bytes are written through it all the same.
	void * const block = ::operator new(sizeof(PlanningMemberClass), std::nothrow);
	PlanningMemberClass * const member = block != nullptr ? new (block) PlanningMemberClass : nullptr;
	if constexpr (Fixes::Enabled) {
		// FIX PlanMemberNotMade: the executable writes the owner through a
		// member, and copies the packet into a block, that operator new
		// could not make (null: a fault); this adds no member then.
		if (member == nullptr) {
			return;
		}
	}
	member->Owner = techno;
	EventClass * const copy = static_cast<EventClass *>(::operator new(sizeof(EventClass), std::nothrow));
	if constexpr (Fixes::Enabled) {
		if (copy == nullptr) { // FIX PlanMemberNotMade
			::operator delete(block); // the member, never added
			return;
		}
	}
	std::memcpy(static_cast<void *>(copy), packet, sizeof(EventClass));
	member->Packet = copy;
	// Each add is DynamicVectorClass::AddItem in line; a refusal is quiet.
	PlanningMembers.AddItem(member);
	PlanningTokenClass * const token = techno->GetPlanningToken(); // 0x705D20, not checked
	PlanningNodeClass * const self = this;
	token->PlanningNodes.AddItem(self);
	if (token->field_8C == -1) { // +0x8C
		token->field_8C = token->PlanningNodes.Count - 1;
	}
	AssignBranch(member); // 0x634E10
}

// gamemd 0x634970 PlanningNodeClass::RebuildBranches() (?)
void PlanningNodeClass::RebuildBranches()
{
	ClearBranches(); // 0x635120
	int const count = PlanningMembers.Count; // +0x10, read once
	for (int i = 0; i < count; ++i) {
		AssignBranch(PlanningMembers.Items[i]); // 0x634E10
	}
	GatherLoopMembers(); // 0x6349B0
	IsPending = false; // +0x1C
}

namespace {

// One node's chosen branches forgotten (in line twice in 0x636CE0).
void ForgetChoice(PlanningNodeClass * node)
{
	node->unknown_B4 = -1; // +0xB4
	int const branches = node->PlanningBranches.Count; // +0x30, read once
	for (int i = 0; i < branches; ++i) {
		node->PlanningBranches.Items[i]->unknown_74 = -1; // +0x74
	}
	node->unknown_AC = -1; // +0xAC
}

} // namespace

// gamemd 0x636CE0 PlanningTokenClass::ResetBranches() (?)
void PlanningTokenClass::ResetBranches()
{
	if (field_98) { // +0x98
		if (StepsToClosedLoop != -1) { // +0x94
			if (PlanningNodeClass * const node = PlanningNodes.Items[StepsToClosedLoop]) {
				ForgetChoice(node);
			}
		}
		field_98 = false;
	}
	int const count = PlanningNodes.Count; // +0x14, read once
	for (int i = field_8C != -1 ? field_8C : 0; i < count; ++i) { // +0x8C
		if (PlanningNodeClass * const node = PlanningNodes.Items[i]) {
			ForgetChoice(node);
		}
	}
	field_8C = -1;
}

namespace Planning {

// gamemd 0x633B90 Planning::EventCoordsOf(EventClass const *, CoordStruct *) (?)
CoordStruct * EventCoordsOf(EventClass const * event, CoordStruct * result)
{
	CoordStruct coords;
	*result = *EventCoords(&coords, event); // 0x633BC0
	return result;
}

// gamemd 0x63CA80 Planning::EventCoordsOr(CoordStruct *, EventClass const *, AbstractClass *) (?)
CoordStruct * EventCoordsOr(CoordStruct * result, EventClass const * event, AbstractClass * fallback)
{
	CoordStruct coords;
	EventCoords(&coords, event); // 0x633BC0
	if (coords.X == -1 && coords.Y == -1 && coords.Z == -1 && fallback != nullptr) {
		CoordStruct centre;
		coords = *fallback->GetCenterCoords(&centre); // slot 22
	}
	*result = coords;
	return result;
}

// gamemd 0x63D210 Planning::EventScreenPoint(Point2D *, EventClass const *, AbstractClass *) (?)
Point2D * EventScreenPoint(Point2D * result, EventClass const * event, AbstractClass * fallback)
{
	Point2D point{-1, -1};
	if (event != nullptr) {
		// EventCoordsOr's body in line. The executable asks EventCoords about
		// a copy of the event on its stack; the answer is the same.
		CoordStruct coords;
		EventCoords(&coords, event); // 0x633BC0
		if (coords.X == -1 && coords.Y == -1 && coords.Z == -1 && fallback != nullptr) {
			CoordStruct centre;
			coords = *fallback->GetCenterCoords(&centre); // slot 22
		}
		point = ScreenOf(coords);
	}
	*result = point;
	return result;
}

// gamemd 0x63B050 Planning::EventTargetObject(EventClass const *) (?)
AbstractClass * EventTargetObject(EventClass const * event)
{
	EventClass::MEGAMISSION const & mega = event->MegaMission;
	if (mega.Target.RTTI != 0) { // +0x12
		return TargetObject(mega.Target); // +0x0E
	}
	if (mega.Follow.RTTI != 0) { // +0x1C
		return TargetObject(mega.Follow); // +0x18
	}
	if (mega.Destination.RTTI != 0) { // +0x17
		return TargetObject(mega.Destination); // +0x13
	}
	return nullptr;
}

// gamemd 0x6375B0 Planning::TakePacket(EventClass const *) (?)
void TakePacket(EventClass const * event)
{
	// operator new(0x6F), the type byte cleared, the event copied over it.
	EventClass * const copy = static_cast<EventClass *>(::operator new(sizeof(EventClass)));
	std::memcpy(static_cast<void *>(copy), event, sizeof(EventClass));
	if (copy->Type == EventType::MegaMission) {
		// Quirk kept: the byte gets 2, not the 1 QueuePlannedEvent stores
		// (written as a byte; the field is declared bool).
		reinterpret_cast<unsigned char *>(copy)[0x1D] = 2; // MegaMission.IsPlanningEvent
	}
	// Quirk kept: when the list refuses the copy it is not freed.
	PlanningTokenClass::TakenPackets.AddItem(copy); // 0xAC4B48
}

// gamemd 0x637550 Planning::Queue_Taken_Packets() (?)
void Queue_Taken_Packets()
{
	DynamicVectorClass<EventClass *> & packets = PlanningTokenClass::TakenPackets; // 0xAC4B48
	for (int index = packets.Count - 1; index >= 0; --index) { // +0x10
		EventClass * const event = packets.Items[index];
		event->Queue_Front(); // 0x652230
		packets.RemoveItem(index); // inline
		::operator delete(event); // 0x7C8B3D
	}
}

// gamemd 0x638B70 Planning::IsAtTargetCell(ObjectClass *, Mission, TargetClass) (?)
bool IsAtTargetCell(ObjectClass * object, Mission mission, TargetClass target)
{
	if (mission != Mission::Area_Guard) {
		return false;
	}
	if (target.m_RTTI == 0) { // +0x04
		return true;
	}
	if (object == nullptr) {
		return false;
	}
	CellStruct own;
	CellStruct const cell = *object->GetMapCoords(&own); // slot 110
	CellStruct other;
	CellStruct aimed = *object->GetMapCoords(&other); // asked again: kept for a target that is neither
	if (CellClass * const targetCell = target.As_Cell()) { // 0x6E7C20
		aimed = targetCell->MapCoords; // +0x24
	} else if (TechnoClass * const techno = target.As_Techno()) { // 0x6E6F20
		CellStruct where;
		aimed = *techno->GetMapCoords(&where); // slot 110
	}
	return cell.X == aimed.X && cell.Y == aimed.Y;
}

// gamemd 0x638C40 Planning::IsCellOrder(Mission, TargetClass) (?)
bool IsCellOrder(Mission mission, TargetClass target)
{
	if (mission != Mission::Attack && mission != Mission::Area_Guard) {
		return false;
	}
	if (target.m_RTTI == static_cast<unsigned char>(AbstractType::Cell)) { // +0x04
		return true;
	}
	return mission == Mission::Area_Guard && target.m_RTTI == 0;
}

// gamemd 0x638C70 Planning::HoldsCellOrder(TechnoClass *) (?)
bool HoldsCellOrder(TechnoClass * techno)
{
	if (techno == nullptr) {
		return false;
	}
	Mission const mission = techno->GetCurrentMission(); // slot 97
	if (mission == Mission::Guard) {
		return true;
	}
	TargetClass const target(techno->Target); // +0x2B4; 0x6E6AB0
	if (mission != Mission::Attack && mission != Mission::Area_Guard) {
		return false;
	}
	if (target.m_RTTI == static_cast<unsigned char>(AbstractType::Cell)) {
		return true;
	}
	return mission == Mission::Area_Guard && target.m_RTTI == 0;
}

// gamemd 0x63BE10 Planning::IsIdleAreaGuard(TechnoClass *) (?)
bool IsIdleAreaGuard(TechnoClass * techno)
{
	// The mission is asked before the null test (the test is dead).
	if (techno->GetCurrentMission() != Mission::Area_Guard) { // slot 97
		return false;
	}
	if (techno == nullptr || (techno->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) { // +0x14
		return true;
	}
	// +0x5A4 read as FootClass::Destination: the callers pass technos with a
	// planned path, which are foot units (SelectionMode keeps aircraft and
	// buildings out of the mode).
	return static_cast<FootClass const *>(techno)->Destination == nullptr && techno->Target == nullptr; // +0x5A4, +0x2B4
}

// gamemd 0x63DB20 Planning::RectContains(RectangleStruct const *, Point2D const *) (?)
bool RectContains(RectangleStruct const * rect, Point2D const * point)
{
	return rect->X <= point->X && point->X < rect->Width + rect->X
		&& rect->Y <= point->Y && point->Y < rect->Height + rect->Y;
}

// gamemd 0x63DAD0 Planning::ColorPixel(ColorStruct const *) (?)
unsigned ColorPixel(ColorStruct const * color)
{
	return Drawing::RGB_To_Int(color->R, color->G, color->B); // the shifts at 0x8A0DD0, in line
}

// gamemd 0x63D070 Planning::AdjustedPixel(ColorStruct const *, ColorStruct const *, int) (?)
unsigned AdjustedPixel(ColorStruct const * color, ColorStruct const * toward, int ratio)
{
	ColorStruct moved = *color;
	AdjustColor(moved, ratio, *toward); // 0x6612C0
	return Drawing::RGB_To_Int(moved.R, moved.G, moved.B); // in line
}

// gamemd 0x63D0F0 Planning::MemberPixel(TechnoClass const *) (?)
unsigned MemberPixel(TechnoClass const * techno)
{
	// The two colours are the generated constants: 0xA83CD9 (0, 0, 0) and
	// RGBClass::White at 0xA80220.
	unsigned const plain = Drawing::RGB_To_Int(InitialValues::g_a83cd9, InitialValues::g_a83cda,
		InitialValues::g_a83cdb);
	if (techno == nullptr) {
		return plain;
	}
	unsigned const marked = Drawing::RGB_To_Int(InitialValues::RGBClass_White, InitialValues::g_a80221,
		InitialValues::g_a80222);
	PlanningNodeClass const * const node = PlanningNodeClass::unknown_AC4BF0;
	if (node == nullptr) {
		return techno->IsSelected ? marked : plain; // +0x83
	}
	for (int i = 0; i < node->PlanningMembers.Count; ++i) { // +0x10
		if (node->PlanningMembers.Items[i]->Owner == techno) {
			return marked;
		}
	}
	return plain;
}

// gamemd 0x63D400 Planning::DrawNodeBox(unsigned, int, int) (?)
void DrawNodeBox(unsigned color, int x, int y)
{
	RectangleStruct view;
	RectangleStruct const clip = *TacticalClass::ViewBounds(&view); // 0x72AD20
	RectangleStruct const box{x - 3, y - 3, 6, 6};
	DSurface::Composite->DrawRectEx(&clip, &box, color); // 0x88731C, slot 21
}

// gamemd 0x63D480 Planning::FillNodeBox(unsigned, int, int) (?)
void FillNodeBox(unsigned color, int x, int y)
{
	RectangleStruct view;
	RectangleStruct const clip = *TacticalClass::ViewBounds(&view); // 0x72AD20
	RectangleStruct const box{x - 2, y - 2, 4, 4};
	DSurface::Composite->FillRectEx(clip, box, color); // slot 4
}

// gamemd 0x63D560 Planning::DrawMidpointBox(unsigned, int, int, int, int) (?)
void DrawMidpointBox(unsigned color, int x1, int y1, int x2, int y2)
{
	if (LineLength(x1, y1, x2, y2) <= 0x24) {
		return;
	}
	RectangleStruct view;
	RectangleStruct const clip = *TacticalClass::ViewBounds(&view); // 0x72AD20
	RectangleStruct const box{(x2 + x1) / 2 - 10, (y2 + y1) / 2 - 10, 0x15, 0x15};
	DSurface::Composite->DrawRectEx(&clip, &box, color); // slot 21
}

// gamemd 0x63D810 Planning::DrawOffsetLine(int, unsigned, int, int, int, int, bool) (?)
void DrawOffsetLine(int offset, unsigned color, int x1, int y1, int x2, int y2, bool dashed)
{
	int const dx = x2 - x1;
	int const dy = y2 - y1;
	bool const wide = (dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy);
	Point2D start{x1, y1};
	Point2D end{x2, y2};
	if (wide) {
		start.Y += offset;
		end.Y += offset;
	} else {
		start.X += offset;
		end.X += offset;
	}
	RectangleStruct const bounds = DSurface::ViewBounds; // 0x886FA0, copied
	if (!Line_In_Bounds(&start, &end, &bounds)) { // 0x7BC2B0
		return;
	}
	if (dashed) {
		int const phase = static_cast<int>(0u - Platform_TimeGetTime()) >> 5 & 0xF; // timeGetTime
		DSurface::Composite->DrawDashedLine(&start, &end, static_cast<int>(color), DashPattern, phase); // slot 18
		return;
	}
	DSurface::Composite->DrawLine(&start, &end, color); // slot 12
}

// gamemd 0x63D910 Planning::DrawThickLine(int, unsigned, int, int, int, int) (?)
void DrawThickLine(int width, unsigned color, int x1, int y1, int x2, int y2)
{
	int const last = width / 2;
	for (int offset = last - width + 1; offset <= last; ++offset) {
		DrawOffsetLine(offset, color, x1, y1, x2, y2, false); // 0x63D810
	}
}

// gamemd 0x63D960 Planning::DrawThickDashedLine(int, unsigned, int, int, int, int) (?)
void DrawThickDashedLine(int width, unsigned color, int x1, int y1, int x2, int y2)
{
	int const lines = width - 2;
	int first = 0;
	int last = 0;
	if (lines >= 1) {
		last = lines / 2;
		first = last - lines + 1;
	}
	for (int offset = first; offset <= last; ++offset) {
		DrawOffsetLine(offset, color, x1, y1, x2, y2, true); // 0x63D810
	}
}

} // namespace Planning

namespace {

// The colours at 0xA83CD9 (black) and 0xA80220 (RGBClass::White), the
// generated constants.
ColorStruct Black()
{
	return ColorStruct{InitialValues::g_a83cd9, InitialValues::g_a83cda, InitialValues::g_a83cdb};
}

ColorStruct White()
{
	return ColorStruct{InitialValues::RGBClass_White, InitialValues::g_a80221, InitialValues::g_a80222};
}

// The colour of `owner`'s house as the path colours take it (in line in
// 0x635A40 and 0x635C10): the owner's house's ArrayIndex, or the current
// player's when that house is controlled by the current player; the colour
// of that entry of HouseClass::Array (+0x56F9), moved `ratio`/256 toward
// `toward`, packed.
unsigned HousePixel(TechnoClass const * owner, int ratio, ColorStruct const & toward)
{
	HouseClass const * const house = owner->Owner; // +0x21C
	int index = house->ArrayIndex; // +0x30
	if (house->IsControlledByCurrentPlayer() && HouseClass::CurrentPlayer != nullptr) { // 0x50B6F0; 0xA83D4C
		index = HouseClass::CurrentPlayer->ArrayIndex;
	}
	ColorStruct color = HouseClass::ArrayItems[index]->Color; // 0xA8022C; +0x56F9
	AdjustColor(color, ratio, toward); // 0x6612C0
	return Drawing::RGB_To_Int(color.R, color.G, color.B); // in line
}

// The node's point on the screen: Planning::EventCoords of the first
// member's order through TacticalClass::CoordsToClient, moved by
// DSurface::ViewBounds' corner.
Point2D NodePoint(PlanningNodeClass const * node)
{
	CoordStruct coords;
	Planning::EventCoords(&coords, node->PlanningMembers.Items[0]->Packet); // 0x633BC0
	return ScreenOf(coords);
}

} // namespace

// gamemd 0x635350 PlanningNodeClass::DrawMarker(unsigned) (?)
void PlanningNodeClass::DrawMarker(unsigned color)
{
	RectangleStruct view;
	RectangleStruct const clip = *TacticalClass::ViewBounds(&view); // 0x72AD20
	CoordStruct coords;
	Planning::EventCoords(&coords, PlanningMembers.Items[0]->Packet); // 0x633BC0
	Point2D point;
	Planning::ScreenPoint(&point, &coords); // 0x6339E0
	RectangleStruct const box{point.X - 4, point.Y - 4, 8, 8};
	DSurface::Composite->DrawRectEx(&clip, &box, color); // 0x88731C, slot 21
	// The overlap test in line.
	if (clip.X < box.X + box.Width && clip.Y < box.Y + box.Height && box.X < clip.Width + clip.X
		&& box.Y < clip.Y + clip.Height) {
		PlanningNodeClass * const self = this;
		Unknown2.AddItem(self); // 0xAC4C18, AddItem in line
	}
}

// gamemd 0x635490 PlanningNodeClass::FillMarker(unsigned) (?)
void PlanningNodeClass::FillMarker(unsigned color)
{
	RectangleStruct view;
	RectangleStruct const clip = *TacticalClass::ViewBounds(&view); // 0x72AD20
	Point2D const point = NodePoint(this);
	RectangleStruct const box{point.X - 3, point.Y - 3, 6, 6};
	DSurface::Composite->FillRectEx(clip, box, color); // slot 4
}

// gamemd 0x635A40 PlanningNodeClass::GetBranchPixel(int) (?)
unsigned PlanningNodeClass::GetBranchPixel(int index)
{
	PlanningBranchClass * const branch = PlanningBranches.Items[index]; // +0x24
	if (branch->unknown_74 != -1) { // +0x74
		return static_cast<unsigned>(branch->unknown_74);
	}
	TechnoClass * owner = nullptr;
	int const count = PlanningMembers.Count; // +0x10, read once
	for (int i = 0; i < count; ++i) {
		PlanningMemberClass const * const member = PlanningMembers.Items[i];
		if (member->Branch != index) { // +0x08
			continue;
		}
		owner = member->Owner;
		PlanningTokenClass * const token = owner->GetPlanningToken(); // 0x705D20
		PlanningNodeClass * const self = this;
		int const at = token->PlanningNodes.FindItemIndex(self); // the vector's slot 4
		if (token->field_8C == -1 || at < token->field_8C) { // +0x8C
			unsigned const pixel = HousePixel(owner, 0x50, Black());
			branch->unknown_74 = static_cast<int>(pixel);
			return pixel;
		}
	}
	if (owner == nullptr) {
		return 0xFFFFFFFFu;
	}
	unsigned const pixel = HousePixel(owner, 100, White());
	branch->unknown_74 = static_cast<int>(pixel);
	return pixel;
}

// gamemd 0x635C10 PlanningNodeClass::GetLoopPixel() (?)
unsigned PlanningNodeClass::GetLoopPixel()
{
	if (unknown_AC != -1) { // +0xAC
		return static_cast<unsigned>(unknown_AC);
	}
	TechnoClass * owner = nullptr;
	int const count = PlanningMembers.Count; // +0x10, read once
	for (int i = 0; i < count; ++i) {
		PlanningMemberClass const * const member = PlanningMembers.Items[i];
		if (!member->Selected) { // +0x0C
			continue;
		}
		owner = member->Owner;
		if (!owner->GetPlanningToken()->field_98) { // 0x705D20; +0x98
			unsigned const pixel = HousePixel(owner, 0x50, Black());
			unknown_AC = static_cast<int>(pixel);
			return pixel;
		}
	}
	if (owner == nullptr) {
		return 0xFFFFFFFFu;
	}
	unsigned const pixel = HousePixel(owner, 100, White());
	unknown_AC = static_cast<int>(pixel);
	return pixel;
}

// gamemd 0x635830 PlanningNodeClass::GetNodePixel() (?)
unsigned PlanningNodeClass::GetNodePixel()
{
	if (unknown_B4 != -1) { // +0xB4
		return static_cast<unsigned>(unknown_B4);
	}
	TechnoClass * const owner = PlanningMembers.Items[0]->Owner; // not checked for entries
	// The house colour as HousePixel takes it, moved by 0x63D070.
	HouseClass const * const house = owner->Owner; // +0x21C
	int index = house->ArrayIndex; // +0x30
	if (house->IsControlledByCurrentPlayer() && HouseClass::CurrentPlayer != nullptr) { // 0x50B6F0; 0xA83D4C
		index = HouseClass::CurrentPlayer->ArrayIndex;
	}
	ColorStruct const color = HouseClass::ArrayItems[index]->Color; // 0xA8022C; +0x56F9
	ColorStruct const black = Black();
	unsigned const pixel = Planning::AdjustedPixel(&color, &black, 0x50); // 0x63D070 (0xA83CD9 in edx)
	unknown_B4 = static_cast<int>(pixel);
	int const branches = PlanningBranches.Count; // +0x30
	for (int i = 0; i < branches; ++i) {
		if (PlanningBranches.Items[i]->unknown_74 == unknown_B4) { // +0x24; +0x74
			return pixel;
		}
	}
	if (branches == 0) {
		PlanningTokenClass * const token = owner->GetPlanningToken(); // 0x705D20, not checked
		PlanningNodeClass * const self = this;
		int const at = token->PlanningNodes.FindItemIndex(self); // the vector's slot 4
		if (token->field_8C == -1 || at < token->field_8C) { // +0x8C
			return static_cast<unsigned>(unknown_B4);
		}
	}
	unknown_B4 = static_cast<int>(HousePixel(owner, 100, White())); // 0x6612C0 toward 0xA80220, in line
	return static_cast<unsigned>(unknown_B4);
}

// gamemd 0x637D00 PlanningNodeClass::QueueDelete() (?)
void PlanningNodeClass::QueueDelete()
{
	// A copy of the first member's order; EventTargetObject's body in line.
	EventClass const packet = *PlanningMembers.Items[0]->Packet;
	AbstractClass * const object = Planning::EventTargetObject(&packet);
	if (object == nullptr) {
		return;
	}
	TargetClass const target(object); // 0x6E6AB0
	EventClass const event(HouseClass::CurrentPlayer->ArrayIndex, EventType::PlanNodeDelete, target.m_ID,
		target.m_RTTI); // 0xA83D4C (+0x30); 0x4C65E0
	EventClass::QueueStamped(event); // 0x6521C0; its answer is dropped
}

// gamemd 0x6367B0 PlanningTokenClass::ShareNodes(TechnoClass *, int, int) (?)
void PlanningTokenClass::ShareNodes(TechnoClass * techno, int start, int count)
{
	if (techno->GetPlanningToken() == nullptr) { // 0x705D20
		return;
	}
	int const end = start + count;
	for (int i = start; i < end; ++i) {
		PlanningNodeClass * const node = PlanningNodes.Items[i]; // +0x08
		PlanningMemberClass const * const held = node->FindMember(OwnerUnit); // the search in line
		if constexpr (Fixes::Enabled) {
			// FIX PlanShareRangeNoMember: the executable copies the order of
			// a null member (its packet read at address 4, a fault) when the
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

namespace Planning {

// gamemd 0x638CE0 Planning::PathEndOrder(TechnoClass *, EventClass const *) (?)
int PathEndOrder(TechnoClass * techno, EventClass const * event)
{
	EventType const type = event->Type;
	if (type == EventType::Deploy || type == EventType::Idle || type == EventType::Scatter) {
		return 0;
	}
	EventClass::MEGAMISSION const & mega = event->MegaMission;
	TargetClass target(static_cast<AbstractClass *>(nullptr));
	target.m_ID = mega.Target.ID; // +0x0E
	target.m_RTTI = mega.Target.RTTI; // +0x12
	// The mission byte is read signed (movsx).
	Mission const mission = static_cast<Mission>(static_cast<signed char>(mega.Mission)); // +0x0C
	if (IsAtTargetCell(techno, mission, target)) { // 0x638B70
		return 0;
	}
	PlanningTokenClass const * const token = techno->GetPlanningToken(); // 0x705D20
	if (token == nullptr || token->PlanningNodes.Count <= 0) { // +0x14
		return -1;
	}
	PlanningNodeClass const * const last = token->PlanningNodes.Items[token->PlanningNodes.Count - 1];
	int const index = last->FindMemberIndex(token->OwnerUnit); // 0x634290
	if (index == -1) {
		return -1; // read through null in the original
	}
	EventClass const * const held = last->PlanningMembers.Items[index]->Packet; // copied in the original
	int const order = static_cast<signed char>(held->MegaMission.Mission); // +0x0C, movsx
	if (order == static_cast<int>(Mission::Enter) || order == static_cast<int>(Mission::Capture)
		|| order == static_cast<int>(Mission::Eaten)) {
		return 1;
	}
	unsigned char const kind = held->MegaMission.Target.RTTI; // +0x12
	if ((order == static_cast<int>(Mission::Attack) || order == static_cast<int>(Mission::Area_Guard))
		&& (kind == static_cast<unsigned char>(AbstractType::Cell)
			|| (order == static_cast<int>(Mission::Area_Guard) && kind == 0))) {
		return 2;
	}
	return -1;
}

// gamemd 0x639A50 Planning::JoinMembers(PlanningNodeClass *, PlanningNodeClass const *, EventClass) (?)
void JoinMembers(PlanningNodeClass * node, PlanningNodeClass const * from, EventClass event)
{
	if constexpr (Library::Points) {
		// LIBRARY Delta4 (Phobos 0.4): an order to go in (an engineer's,
		// a spy's, an occupier's) is not given to the rest of the group.
		if (Library::Delta4::Join_Members(node, from, &event)) {
			return;
		}
	}
	int const count = from->PlanningMembers.Count; // +0x10, read once
	for (int i = 0; i < count; ++i) {
		TechnoClass * const owner = from->PlanningMembers.Items[i]->Owner;
		TargetClass const whom(owner); // 0x6E6AB0
		event.MegaMission.Whom = EventTarget{whom.m_ID, whom.m_RTTI}; // +0x07 of the argument
		node->AddMember(owner, &event); // 0x633FA0's body in line
	}
}

} // namespace Planning

namespace Planning {

// gamemd 0x6379C0 Planning::Start_Mode() (?)
void Start_Mode()
{
	if (PlanningNodeClass::PlanningModeActive) { // 0xAC4CF4
		return;
	}
	PlanningNodeClass::PlanningModeActive = true;
	VocClass::PlayGlobal(RulesClass::Instance->StartPlanningModeSound, 0x2000, 1.0f, nullptr); // 0x8871E0 +0x1D4; 0x750920
	if (unknown_AC4B80 != nullptr) { // 0xAC4B80
		unknown_AC4B80->Receive_Notice(INoticeSink::PlanningModeStarted, 0); // slot 0, its answer dropped
	}
}

// gamemd 0x637A10 Planning::End_Mode() (?)
void End_Mode()
{
	if (!PlanningNodeClass::PlanningModeActive) { // 0xAC4CF4
		return;
	}
	EventClass const event(HouseClass::CurrentPlayer->ArrayIndex, EventType::PlanCommit); // 0xA83D4C +0x30; 0x4C66C0
	EventClass::QueueStamped(event); // 0x6521C0; its answer is dropped
	PlanningNodeClass::unknown_AC4CCC = nullptr;
	PlanningNodeClass::unknown_AC4C38 = nullptr;
	PlanningNodeClass::unknown_AC4BF0 = nullptr;
	PlanningNodeClass::PlanningModeActive = false;
	VocClass::PlayGlobal(RulesClass::Instance->EndPlanningModeSound, 0x2000, 1.0f, nullptr); // +0x1E0; 0x750920
	if (unknown_AC4B80 != nullptr) {
		unknown_AC4B80->Receive_Notice(INoticeSink::PlanningModeEnded, 0); // slot 0, its answer dropped
	}
}

// gamemd 0x639BC0 Planning::DeleteNode(PlanningNodeClass *) (?)
void DeleteNode(PlanningNodeClass * node)
{
	if (node == nullptr) {
		return;
	}
	PlanningTokenClass const * const first = node->PlanningMembers.Items[0]->Owner->GetPlanningToken(); // 0x705D20
	PlanningNodeClass * const self = node;
	int const at = first->PlanningNodes.FindItemIndex(self); // the vector's slot 4
	PlanningNodeClass * next = nullptr;
	if (at != -1) {
		int const count = first->PlanningNodes.Count; // +0x14
		if (count == 1) {
			next = node;
		} else {
			int index = at + 1;
			if (index >= count) {
				index = 0;
			}
			next = first->GetNode(index); // in line
		}
	}
	// Last member first; the count read once. RemoveNodeAt deletes the
	// node when its last member leaves, which is the last step here.
	for (int i = node->PlanningMembers.Count - 1; i >= 0; --i) {
		PlanningTokenClass * const token = node->PlanningMembers.Items[i]->Owner->GetPlanningToken();
		token->RemoveNodeAt(token->PlanningNodes.FindItemIndex(self)); // 0x636B50
	}
	// Only the address of the (possibly deleted) node is compared.
	if (next != nullptr && next != self) {
		next->RebuildBranches(); // 0x634970's body in line
	}
}

// gamemd 0x639CB0 Planning::MakeAttackMoves(TechnoClass *) (?)
void MakeAttackMoves(TechnoClass * techno)
{
	PlanningTokenClass const * const token = techno->GetPlanningToken(); // 0x705D20
	int const count = token->PlanningNodes.Count; // +0x14
	int const start = token->StepsToClosedLoop; // +0x94
	PlanningNodeClass const * const head = token->GetNode(0); // in line
	if (head == nullptr) {
		return; // read through null in the original
	}
	bool any = false;
	int const heads = head->PlanningMembers.Count; // read once
	for (int i = 0; i < heads; ++i) {
		if (head->PlanningMembers.Items[i]->Owner->CanAttackOnTheMove()) { // slot 304
			any = true;
			break;
		}
	}
	if (!any) {
		return;
	}
	for (int index = start; index < count; ++index) {
		PlanningNodeClass const * const node = token->GetNode(index); // in line
		if (node == nullptr) {
			return; // read through null in the original: nothing more here
		}
		int const members = node->PlanningMembers.Count;
		for (int i = 0; i < members; ++i) {
			EventClass * const packet = node->PlanningMembers.Items[i]->Packet;
			if (packet->MegaMission.Mission == static_cast<unsigned char>(Mission::Move)) { // +0x0C
				packet->MegaMission.Mission = static_cast<unsigned char>(Mission::AttackMove);
			}
		}
	}
}

// gamemd 0x639FD0 Planning::WarnEventKind(EventClass const *) (?)
void WarnEventKind(EventClass const * event)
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
	VocClass::PlayGlobal(RulesClass::Instance->ScoldSound, 0x2000, 1.0f, nullptr); // +0x700; 0x750920
}

// gamemd 0x63A0D0 Planning::WarnNoGuardArea() (?)
void WarnNoGuardArea()
{
	WarnOnce("MSG:PlanningModeNoGuardArea"); // 0x836C80; WarnOnce's body in line
}

// gamemd 0x63A4B0 Planning::TellRefusal(int) (?)
void TellRefusal(int kind)
{
	TacticalClass::Instance->UnselectAll(); // 0x887324; 0x6DA740
	if (kind == 0) {
		WarnOnce("MSG:PostTerminatingCommand"); // 0x836BB8; in line
	} else if (kind == 1) {
		WarnOnce("MSG:PostContinualCommand"); // 0x836B9C
	} else if (kind == 2) {
		WarnOnce("MSG:NodeMaximum"); // 0x836B8C
	}
}

} // namespace Planning

namespace Planning {

// gamemd 0x63AB60 Planning::UpdateHoverCursor(int, int) (?)
bool UpdateHoverCursor(int x, int y)
{
	PlanningNodeClass const * const editing = PlanningNodeClass::unknown_AC4C38; // read first
	if (!PlanningNodeClass::PlanningModeActive) { // 0xAC4CF4
		return false;
	}
	if (RightButtonIsDown) { // 0xAC4CB0
		return false;
	}
	PlanningNodeClass const * hit = nullptr;
	PlanningNodeClass const * const hovered = PlanningNodeClass::unknown_AC4CCC;
	if (hovered != nullptr) {
		CoordStruct coords;
		hovered->GetCoords(&coords); // 0x6343C0
		Point2D point;
		ScreenPoint(&point, &coords); // 0x6339E0
		RectangleStruct const square{point.X - 4, point.Y - 4, 8, 8}; // CRect in line
		int const left = square.X - 4;
		int const top = square.Y - 4;
		if (x >= left && x < left + square.Width + 8 && y >= top && y < top + square.Height + 8) {
			hit = hovered;
		}
	}
	bool miniMap;
	if (editing == nullptr) {
		if (hit == nullptr) {
			return false;
		}
		miniMap = true;
	} else {
		miniMap = hit == editing;
	}
	DisplayClass::Instance.SetCursor(0, miniMap); // the Map object 0x87F7E8; 0x5BDA80
	return true;
}

namespace {

// The three outlines of DrawHighlights, each 1 smaller than the one before.
void ThreeOutlines(RectangleStruct const & clip, RectangleStruct rect, unsigned color)
{
	for (int i = 0; i < 3; ++i) {
		DSurface::Composite->DrawRectEx(&clip, &rect, color); // 0x88731C, slot 21
		Inflate(&rect, -1); // 0x6357D0's body in line
	}
}

} // namespace

// gamemd 0x63B2F0 Planning::DrawHighlights() (?)
void DrawHighlights()
{
	ColorStruct const white = White();
	unsigned const color = Drawing::RGB_To_Int(white.R, white.G, white.B); // in line
	if (PlanningNodeClass const * const hovered = PlanningNodeClass::unknown_AC4CCC) {
		RectangleStruct view;
		RectangleStruct const clip = *TacticalClass::ViewBounds(&view); // 0x72AD20
		Point2D point;
		hovered->GetScreenPoint(&point); // 0x634400
		RectangleStruct square;
		SquareAround(&square, 8, point.X, point.Y); // 0x634510
		RectangleStruct const grown{square.X - 4, square.Y - 4, square.Width + 8, square.Height + 8}; // in line
		ThreeOutlines(clip, grown, color);
	}
	if (PlanningNodeClass const * const other = PlanningNodeClass::unknown_AC4BF0) {
		RectangleStruct view;
		RectangleStruct const clip = *TacticalClass::ViewBounds(&view); // 0x72AD20
		RectangleStruct rect;
		other->GetScreenRect(&rect); // 0x6345A0
		Inflate(&rect, 4); // 0x6357D0
		Inflate(&rect, 4);
		ThreeOutlines(clip, rect, color);
	}
}

} // namespace Planning
