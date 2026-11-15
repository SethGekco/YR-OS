// The radar events on the radar: their steps, their squares drawn and
// erased, and their removal (wave 18g).
#include "radar/radareventclass.h"

#include "core/basicstructures.h"
#include "drawing/clip.h"
#include "drawing/drawing.h"
#include "graphics/matrix3d.h"
#include "graphics/matrix3dmath.h"
#include "graphics/surface.h"
#include "radar/radarclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"

#include <cmath>
#include <cstdlib>
#include <new>

namespace {

// The body 0x65FD50 and 0x660B00 share instruction for instruction: the
// events freed from the last to the first, each removed from Array when
// FindItemIndex (the vector's slot +0x10) finds it (RemoveItem in line,
// only an index inside the list).
void FreeEvents()
{
	DynamicVectorClass<RadarEventClass *> & events = RadarEventClass::Array; // 0xB04DA8
	for (int i = events.Count - 1; i >= 0; --i) { // 0xB04DB8
		RadarEventClass * const event = events.Items[i]; // 0xB04DAC
		if (event == nullptr) {
			continue;
		}
		int const index = events.FindItemIndex(event);
		if (index != -1) {
			events.RemoveItem(index);
		}
		::operator delete(event); // 0x7C8B3D: the memory only, no destructor
	}
}

// The colours of an event's square by kind (two jump tables over the
// kinds 0 to 12, compared unsigned; any other kind draws black): the
// colour at the start of a gradient and the one at its end (ColorStruct's
// constructor 0x4355B0, or the bytes stored in line).
void SquareColours(int type, ColorStruct & bright, ColorStruct & dim)
{
	switch (static_cast<unsigned>(type)) {
	case 0:
	case 3:
	case 4:
		bright = ColorStruct{0xFF, 0x00, 0xFF};
		dim = ColorStruct{0x80, 0x00, 0x80};
		break;
	case 1:
	case 2:
	case 11:
	case 12:
		Drawing::MakeColor(&bright, 0xFF, 0xFF, 0x00);
		Drawing::MakeColor(&dim, 0x80, 0x80, 0x00);
		break;
	case 5:
		Drawing::MakeColor(&bright, 0x00, 0xFF, 0xFF);
		Drawing::MakeColor(&dim, 0x00, 0x80, 0x80);
		break;
	default:
		Drawing::MakeColor(&bright, 0x00, 0x00, 0x00);
		Drawing::MakeColor(&dim, 0x00, 0x00, 0x00);
		break;
	}
}

// The corners of an event's square on the radar's surface: GetCorners
// moved to the event's radar pixel.
void PlacedCorners(RadarEventClass const & event, Point2D * corners)
{
	event.GetCorners(corners); // 0x660730
	for (int i = 0; i < 4; ++i) {
		corners[i].X += event.RadarX; // +0x04
		corners[i].Y += event.RadarY; // +0x08
	}
}

// The corners clipped in turn to the surface (Line_In_Bounds 0x7BC2B0
// writes the clipped ends back; each corner is clipped twice, the first
// one last), then, while the radar is up (unknown_14B0 and unknown_14AC
// both 1, read in that order), the pixel at each corner in the radar
// picture joins the area drawn afresh, cut to the picture.
void ClipAndMark(Surface * surface, Point2D * corners)
{
	for (int i = 0; i < 4; ++i) {
		RectangleStruct bounds;
		Line_In_Bounds(&corners[i], &corners[(i + 1) % 4], surface->GetRect(&bounds)); // slot 30
	}
	RadarClass & radar = RadarClass::Instance;
	if (radar.unknown_14B0 != 1 || radar.unknown_14AC != 1) { // 0x880C98, 0x880C94
		return;
	}
	for (int i = 0; i < 4; ++i) {
		Point2D const corner{radar.unknown_rect_149C.X, radar.unknown_rect_149C.Y}; // 0x880C84, 0x880C88
		RectangleStruct const pixel(corners[i] + corner, 1, 1); // 0x437F10, 0x45A130
		RectangleStruct grown;
		Drawing::Union(&grown, radar.unknown_rect_120C, pixel); // 0x487F40 on 0x8809F4
		RectangleStruct cut;
		Drawing::Intersect(&cut, grown, radar.unknown_rect_149C, nullptr, nullptr); // 0x421B60
		radar.unknown_rect_120C = cut;
	}
}

// gamemd 0x65FB60 RadarEventClass::RefreshPixel(Point2D *) (?)
// The point handed to the radar's RefreshCrd (0x6562D0 on 0x87F7E8): the
// pixel drawn again from the radar's picture. A __fastcall (the point in
// ECX) whose answer is whatever AL held; PlotLine does not read it. Not
// in the ledger (no function of its own there). Named by behavior.
bool RefreshPixel(Point2D * point)
{
	RadarClass::Instance.RefreshCrd(point);
	return false;
}

} // namespace

// gamemd 0x65FD50 RadarEventClass::FreeAll() (?)
void RadarEventClass::FreeAll()
{
	FreeEvents();
}

// gamemd 0x660B00 RadarEventClass::FreeAllAgain() (?)
void RadarEventClass::FreeAllAgain()
{
	FreeEvents();
}

// gamemd 0x65FDD0 RadarEventClass::UpdateAll() (?)
void RadarEventClass::UpdateAll()
{
	for (int i = 0; i < Array.Count; ++i) {
		Array.Items[i]->Update(); // 0x65FE00
	}
}

// gamemd 0x65FE00 RadarEventClass::Update() (?)
void RadarEventClass::Update()
{
	if (!Visible) { // +0x3D
		return;
	}
	if (!Rotating && VisibilityTimer.GetTimeLeft() == 0) { // +0x3C; +0x30 in line
		Visible = false;
	}
	Erase(); // 0x660540

	RulesClass const & rules = *RulesClass::Instance; // 0x8871E0
	// The square closes in, not below the radius (a NaN takes the radius;
	// the unrounded value goes on).
	double speed = FPU::Chop_Subtract(Speed, rules.RadarEventSpeed); // +0x0C; rules +0x80
	float const radius = static_cast<float>(rules.RadarEventMinRadius); // rules +0x7C
	if (!(speed > radius)) {
		speed = radius;
	}
	Speed = FPU::Chop_To_Float(speed);

	// The turn past the last quarter turn, an eighth of a turn on
	// (0x7E3D88 pi / 4, 0x7E4410 2 / pi, 0x7E2820 pi / 2).
	double const turned = FPU::Chop_Add(RotationValue, 0.7853981633974483); // +0x10
	int const quarters = FPU::Ftol(FPU::Chop_Multiply(turned, 0.6366197723675814));
	float const past = FPU::Chop_To_Float(FPU::Chop_Subtract(turned, FPU::Chop_Multiply(quarters, 1.5707963267948966)));

	if (Rotating) {
		double const off = FPU::Chop_Subtract(speed, rules.RadarEventMinRadius);
		// Both tests are true for a NaN (fcomp sets C0).
		if (!(std::fabs(off) >= 0.01)) { // 0x7E3808
			if (!(past >= RotationSpeed)) { // +0x14
				// Quirk kept: the turn past the quarter is added, not what
				// is left of it.
				RotationValue = FPU::Chop_To_Float(FPU::Chop_Add(past, RotationValue));
				Rotating = false;
				// Each timer is copied from a stack timer whose middle word
				// (Clock) was never written; Clock is left as it is here.
				VisibilityTimer.Start(Kinds[Type].VisibilityDuration); // +0x30; 0x7F099C
				DurationTimer.Start(Kinds[Type].Duration);             // +0x24; 0x7F09A0
			} else {
				RotationValue = FPU::Chop_To_Float(FPU::Chop_Add(RotationSpeed, RotationValue));
				// Slower by a fiftieth of the rules' speed, down to a third
				// of it (the floats 0x7F0AE8, 0x7ED968; a NaN takes the
				// slower value).
				double const third = FPU::Chop_Multiply(rules.RadarEventRotationSpeed, 0.3333333432674408); // rules +0x84
				float const slower = FPU::Chop_To_Float(
					FPU::Chop_Subtract(RotationSpeed, FPU::Chop_Multiply(rules.RadarEventRotationSpeed, 0.019999999552965164)));
				RotationSpeed = third > slower ? FPU::Chop_To_Float(third) : slower;
			}
		} else {
			RotationValue = FPU::Chop_To_Float(FPU::Chop_Add(RotationSpeed, RotationValue));
		}
	}
	if (RotationValue > 6.283185307179586) { // 0x7E3CC0
		RotationValue = FPU::Chop_To_Float(FPU::Chop_Subtract(RotationValue, 6.283185307179586));
	}

	// The colour swings between 0 and 1 (a NaN counts as below 0).
	double const colour = FPU::Chop_Add(ColorSpeed, ColorValue); // +0x1C, +0x18
	ColorValue = FPU::Chop_To_Float(colour);
	if (!(colour >= 0.0) && !(ColorSpeed >= 0.0f)) {
		ColorSpeed = -ColorSpeed;
		ColorValue = 0.0f;
		return;
	}
	if (colour > 1.0 && ColorSpeed > 0.0f) {
		ColorSpeed = -ColorSpeed;
		ColorValue = 1.0f;
	}
}

// gamemd 0x660000 RadarEventClass::DrawAll() (?)
void RadarEventClass::DrawAll()
{
	for (int i = 0; i < Array.Count; ++i) {
		RadarEventClass * const event = Array.Items[i];
		if (event->VisibilityTimer.GetTimeLeft() > 0 || event->Rotating) { // in line
			event->Draw(); // 0x660050
		}
	}
}

// gamemd 0x660050 RadarEventClass::Draw() (?)
void RadarEventClass::Draw()
{
	ColorStruct bright;
	ColorStruct dim;
	SquareColours(Type, bright, dim);
	if (bright.R == 0 && bright.G == 0 && bright.B == 0) {
		return;
	}
	Point2D corners[4];
	PlacedCorners(*this, corners);
	// One running colour for the four sides, and its step from the first
	// side's longer span (0x7F0AF0 sqrt 1/2).
	float amount = ColorValue; // +0x18
	int const down = std::abs(corners[0].Y - corners[1].Y);
	int const across = std::abs(corners[0].X - corners[1].X);
	int const longest = across > down ? across : down;
	double const reach = FPU::Chop_Multiply(FPU::Chop_Add(Speed, Speed), 0.7071067811865475);
	float step = FPU::Chop_To_Float(FPU::Chop_Multiply(FPU::Chop_Divide(reach, longest), ColorSpeed));

	// The radar's surface (0x880A04) is taken for a DSurface: slot 36 is
	// DSurface's own.
	Surface * const surface = RadarClass::Instance.unknown_121C;
	DSurface * const drawn = static_cast<DSurface *>(surface);
	for (int i = 0; i < 4; ++i) {
		RectangleStruct bounds;
		drawn->DrawGradientLine(surface->GetRect(&bounds), &corners[i], &corners[(i + 1) % 4], &bright, &dim, &step,
			&amount); // slots 30, 36
	}
	ClipAndMark(surface, corners);
}

// gamemd 0x6603B0 RadarEventClass::RemoveFinished() (?)
void RadarEventClass::RemoveFinished()
{
	for (int i = Array.Count - 1; i >= 0; --i) {
		RadarEventClass * const event = Array.Items[i];
		if (event->DurationTimer.GetTimeLeft() != 0 || event->Rotating) { // +0x24 in line; +0x3C
			continue;
		}
		// Read again and tested for null, as FreeAll does.
		RadarEventClass * const finished = Array.Items[i];
		if (finished == nullptr) {
			continue;
		}
		int const index = Array.FindItemIndex(finished);
		if (index != -1) {
			Array.RemoveItem(index);
		}
		::operator delete(finished);
	}
}

// gamemd 0x660460 RadarEventClass::IsSuppressed(int, CellStruct) (?)
bool RadarEventClass::IsSuppressed(int type, CellStruct cell)
{
	if (!Kinds[type].SuppressNear) { // 0x7F09A4
		return false;
	}
	for (int i = 0; i < Array.Count; ++i) {
		RadarEventClass const * const event = Array.Items[i];
		if (event->Type != type) {
			continue;
		}
		// As Create: 16-bit differences, dx * dx + dy * dy, the game's
		// square root (0x4CAC40), truncated and kept as a word.
		double const dy = static_cast<short>(cell.Y - event->MapCoords.Y);
		double const dx = static_cast<short>(cell.X - event->MapCoords.X);
		double const sum = FPU::Chop_Add(FPU::Chop_Multiply(dx, dx), FPU::Chop_Multiply(dy, dy));
		int const distance = static_cast<short>(FPU::Ftol(Math::sqrt(sum)));
		if (distance < Kinds[Array.Items[i]->Type].MinDistance) {
			return true;
		}
	}
	return false;
}

// gamemd 0x660530 RadarEventClass::IsEmpty() (?)
bool RadarEventClass::IsEmpty()
{
	return Array.Count == 0; // 0xB04DB8
}

// gamemd 0x660540 RadarEventClass::Erase() (?)
void RadarEventClass::Erase()
{
	Point2D corners[4];
	PlacedCorners(*this, corners);
	Surface * const surface = RadarClass::Instance.unknown_121C; // 0x880A04
	for (int i = 0; i < 4; ++i) {
		RectangleStruct bounds;
		surface->PlotLine(surface->GetRect(&bounds), &corners[i], &corners[(i + 1) % 4], RefreshPixel); // slots 30, 17
	}
	// The area drawn afresh grows by Drawing::Union's steps in line here.
	ClipAndMark(surface, corners);
}

// gamemd 0x660730 RadarEventClass::GetCorners(Point2D *) const (?)
void RadarEventClass::GetCorners(Point2D * corners) const
{
	Matrix3D turn;
	Matrix3D_MakeIdentity(&turn);           // 0x5AE860
	Matrix3D_RotateZ(&turn, RotationValue); // 0x5AF1A0; +0x10
	Vector3D<float> reach;
	reach.X = Speed; // +0x0C
	reach.Y = 0.0f;
	reach.Z = 0.0f;
	Vector3D<float> turned;
	Matrix3D_MatrixApply(&turned, &turn, &reach); // 0x5AFB80
	int const x = FPU::Ftol(turned.X);
	int const y = FPU::Ftol(turned.Y);
	corners[0] = Point2D{x, y};
	corners[1] = Point2D{-y, x};
	corners[2] = Point2D{-x, -y};
	corners[3] = Point2D{y, -x};
}
