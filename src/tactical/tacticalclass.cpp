#include "tactical/tacticalclass.h"

#include "game/initialvalues.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/systemtimer.h"
#include "saveload/classids.h"
#include "wave/waveclass.h"

#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "drawing/drawing.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/matrix3dmath.h"
#include "graphics/surface.h"
#include "library/performance.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"

#include <bit>
#include <cstdint>

#include <cstring>

TacticalSelectableStruct TacticalClass::TacticalSelectables[Library::Points ? 8192 : 500];
RectangleStruct TacticalClass::view_bound = {0, 0, 0, 0};
TacticalClass * TacticalClass::Instance = nullptr;
double & TacticalClass::HeightToPixelFactor = InitialValues::g_b0cd48;
double & TacticalClass::PixelToHeightFactor = InitialValues::LightningStorm_CloudHeightFactor;
CoordStruct TacticalClass::OffViewCoords = {0, 0, 0};

namespace {

// product / 256 rounded toward zero: the original adds 0xFF to a negative
// product before the arithmetic shift.
int Div256TowardZero(int product)
{
	return (product + ((product >> 31) & 0xFF)) >> 8;
}

float FloatBits(unsigned bits)
{
	float value;
	std::memcpy(&value, &bits, sizeof(value));
	return value;
}

// The view goes to `point`: ClampTacticalPos's answer unless the point was
// in range or the game is in Armageddon mode, then both coordinates, the
// view's origin and Redrawing (inlined twice in Update).
void MoveView(TacticalClass & view, Point2D point)
{
	Point2D clamped = point;
	if (view.ClampTacticalPos(&clamped) && !Unsorted::ArmageddonMode) {
		point = clamped;
	}
	view.TacticalCoord1 = point;
	view.TacticalCoord2 = point;
	view.UpdateViewOrigin();
	view.Redrawing = true;
}

} // namespace

// gamemd 0x6D1C20 TacticalClass::TacticalClass()
TacticalClass::TacticalClass()
{
	// AbstractClass() (0x410170) has run; then the stores in the
	// executable's order.
	LastAIFrame = -1;
	field_AC = false;
	field_AD = false;
	ZoomInFactor = 1.0;
	TacticalPos = Point2D{0, 0};
	LastTacticalPos = Point2D{0, 0};
	Point_C8 = Point2D{OffViewCoords.X, OffViewCoords.Y};
	Point_D0 = Point2D{OffViewCoords.X, OffViewCoords.Y};
	field_D8 = 0.0f;
	field_DC = 0.0f;
	VisibleCellCount = 0;
	TacticalCoord1 = Point2D{0, 0};
	field_D6C = 0;
	field_D70 = 0;
	TacticalCoord2 = Point2D{0, 0};
	field_D7C = true;
	Redrawing = false; // and the padding byte at +0xD7E
	ContainingMapCoords = RectangleStruct{InitialValues::g_b0cd60, InitialValues::g_b0cd64, InitialValues::g_b0cd68,
		InitialValues::g_b0cd6c};
	Band = LTRBStruct{0, 0, 0, 0};
	MouseFrameIndex = 0;
	// The countdown starts now on its clock (0x6C8C40) with nothing left.
	StartTime.StartTime = static_cast<int>(SystemTimer::GetTime());
	StartTime.TimeLeft = 0;
	SelectableCount = 0;
	for (CellClass *& cell : VisibleCells) { // rep stosd, 800 dwords
		cell = nullptr;
	}
	ScreenText[0] = 0;
	EndGameGraphicsFrame = -1;
	// The angles are the doubles 60 and 45 degrees in radians (0xB0CD88,
	// 0xB0CE98), the scale 60.0f / sqrt(131072) (0xB0CD78); each stored to
	// a float under the game's rounding.
	Matrix3D_MakeIdentity(&Unused_Matrix3D);
	Matrix3D_RotateX(&Unused_Matrix3D, FPU::Chop_To_Float(InitialValues::g_b0cd88));
	Matrix3D_RotateZ(&Unused_Matrix3D, FPU::Chop_To_Float(InitialValues::g_b0ce98));
	Matrix3D_Scale(&Unused_Matrix3D, FPU::Chop_To_Float(FPU::Chop_Divide(60.0, InitialValues::g_b0cd78)));
	float const third = FloatBits(0x408888CEu);  // 4.2666...
	float const twoThirds = FloatBits(0x410888CEu); // 8.5333...
	float const row[3][4] = {
		{third, twoThirds, 0.0f, 0.0f},
		{-third, twoThirds, 0.0f, 0.0f}, // 0xC08888CE
		{0.0f, 0.0f, 1.0f, 0.0f},
	};
	std::memcpy(IsoTransformMatrix.row, row, sizeof(row));
	Instance = this; // 0x887324
}

// gamemd 0x6D2540 TacticalClass::Update()
void TacticalClass::Update()
{
	if ((Unsorted::RecordingFlag & 2) != 0) { // a recording playing back
		return;
	}
	bool moved = false;
	if (LastAIFrame != Unsorted::CurrentFrame) {
		// field_D8 compared with 0.0f: equal or unordered (NaN) is no move.
		bool const stepping = !(field_D8 == 0.0f) && field_D8 == field_D8;
		if (Game::ScenarioStarted && (Point_D0.X != OffViewCoords.X || Point_D0.Y != OffViewCoords.Y) && stepping) {
			// flds; fadds; fsts: the float keeps the sum stored under the
			// game's rounding, the comparison sees the sum itself.
			double const sum = FPU::Chop_Add(field_DC, field_D8);
			field_DC = FPU::Chop_To_Float(sum);
			if (sum > 1.0) {
				field_DC = 1.0f;
			}
			Point2D point;
			LerpPoint(&point, &Point_C8, &Point_D0, field_DC);
			if (field_DC >= 1.0f) { // done: the move is forgotten
				Point_D0 = Point2D{0, 0};
				Point_C8 = Point2D{0, 0};
				field_D8 = 0.0f;
				field_DC = 0.0f;
			}
			MoveView(*this, point);
			moved = true;
		}
		// The countdown on SystemTimer's clock (0x6C8C40), inlined.
		int left = StartTime.TimeLeft;
		if (StartTime.StartTime != -1) {
			int const elapsed = static_cast<int>(SystemTimer::GetTime()) - StartTime.StartTime;
			left = elapsed < left ? left - elapsed : 0;
		}
		if (left == 0) {
			// A new countdown of WaypointAnimationSpeed ticks; the
			// executable copies a temporary's clock dword it never set
			// into +0xDA8 (StartTime.Clock, never read): 0 here.
			StartTime.StartTime = static_cast<int>(SystemTimer::GetTime());
			StartTime.Clock = 0;
			StartTime.TimeLeft = RulesClass::Instance->WaypointAnimationSpeed; // +0x50
			++MouseFrameIndex;
		}
	}
	LastAIFrame = Unsorted::CurrentFrame;
	if ((TacticalCoord2.X != TacticalCoord1.X || TacticalCoord2.Y != TacticalCoord1.Y) && !moved) {
		MoveView(*this, TacticalCoord2);
	}
}

// gamemd 0x6D20E0 TacticalClass::AdjustForZ(int height)
int TacticalClass::AdjustForZ(int height)
{
	// fild height; fmul factor; fiadd flag; fadd 0.5; _ftol.
	int flag = height >= 728 ? 1 : 0;
	return static_cast<int>(static_cast<double>(height) * HeightToPixelFactor + flag + 0.5);
}

// gamemd 0x6D1F10 TacticalClass::CoordsToScreen(Point2D * screen, CoordStruct const * coords) const
void TacticalClass::CoordsToScreen(Point2D * screen, CoordStruct const * coords) const
{
	// Each product is divided by 2 toward zero before the sum, as the
	// original's cdq/sub/sar sequence does.
	int x = (coords->X * 60) / 2 + (coords->Y * -60) / 2;
	int y = (coords->X * 30) / 2 + (coords->Y * 30) / 2;
	int rise = AdjustForZ(coords->Z);
	screen->X = Div256TowardZero(x);
	screen->Y = Div256TowardZero(y) - rise;
}

// gamemd 0x6D2140 TacticalClass::CoordsToClient(CoordStruct const * coords, Point2D * client) const
bool TacticalClass::CoordsToClient(CoordStruct const * coords, Point2D * client) const
{
	CoordsToScreen(client, coords);
	client->X -= TacticalPos.X;
	client->Y -= TacticalPos.Y;
	if (client->X < -360) {
		return false;
	}
	if (client->X <= view_bound.Width + 360) {
		if (client->Y < -180) {
			return false;
		}
		return client->Y <= view_bound.Height + 180;
	}
	return false;
}

// gamemd 0x6D2070 TacticalClass::ApplyMatrix_Pixel(Point2D * result, Point2D const * offset) const
void TacticalClass::ApplyMatrix_Pixel(Point2D * result, Point2D const * offset) const
{
	Vector3D<float> vector;
	vector.X = static_cast<float>(offset->X);
	vector.Y = static_cast<float>(offset->Y);
	vector.Z = 0.0f;
	Vector3D<float> transformed;
	Matrix3D_MatrixApply(&transformed, &IsoTransformMatrix, &vector);
	result->X = static_cast<int>(transformed.X);
	result->Y = static_cast<int>(transformed.Y);
}

// gamemd 0x6D2280 TacticalClass::ClientToCoords(CoordStruct * result, Point2D const & client) const
CoordStruct * TacticalClass::ClientToCoords(CoordStruct * result, Point2D const & client) const
{
	// Quirk: the left and top edges are not checked, and the bottom test
	// adds the view's Y to its height while the right test does not add X.
	if (client.X < view_bound.Width && client.Y < view_bound.Y + view_bound.Height) {
		Vector3D<float> vector;
		vector.X = static_cast<float>(client.X + TacticalPos.X);
		vector.Y = static_cast<float>(client.Y + TacticalPos.Y);
		vector.Z = 0.0f;
		Vector3D<float> transformed;
		Matrix3D_MatrixApply(&transformed, &IsoTransformMatrix, &vector);
		result->X = static_cast<int>(transformed.X);
		result->Y = static_cast<int>(transformed.Y);
		result->Z = 0;
		return result;
	}
	*result = OffViewCoords;
	return result;
}

// gamemd 0x6D1FE0 TacticalClass::AdjustForZShapeMove(Point2D*, Point2D*)
Point2D * TacticalClass::AdjustForZShapeMove(Point2D * result, Point2D const * offset) const
{
	int const x = (offset->X * 0x3C) / 2 + (offset->Y * -0x3C) / 2;
	int const y = (offset->X * 0x1E) / 2 + (offset->Y * 0x1E) / 2;
	// Division by 256 toward zero: a negative sum gets 255 added before the
	// arithmetic shift.
	result->X = (x + ((x >> 31) & 0xFF)) >> 8;
	result->Y = (y + ((y >> 31) & 0xFF)) >> 8;
	return result;
}

// gamemd 0x6D2360 TacticalClass::PixelToCoords(CoordStruct*, Point2D const&) (?)
CoordStruct * TacticalClass::PixelToCoords(CoordStruct * result, Point2D const & pixel) const
{
	// As ClientToCoords, but the camera position is not added and the
	// bottom test does not add the view's Y either. The left and top edges
	// are not checked.
	if (pixel.X < view_bound.Width && pixel.Y < view_bound.Height) {
		Vector3D<float> vector;
		vector.X = static_cast<float>(pixel.X);
		vector.Y = static_cast<float>(pixel.Y);
		vector.Z = 0.0f;
		Vector3D<float> transformed;
		Matrix3D_MatrixApply(&transformed, &IsoTransformMatrix, &vector);
		result->X = static_cast<int>(transformed.X);
		result->Y = static_cast<int>(transformed.Y);
		result->Z = 0;
		return result;
	}
	*result = OffViewCoords;
	return result;
}

// gamemd 0x6D2790 TacticalClass::RegisterDirtyArea(RectangleStruct, bool)
void TacticalClass::RegisterDirtyArea(RectangleStruct rect, bool alpha)
{
	DynamicVectorClass<DirtyAreaStruct> & areas = Drawing::DirtyAreas;
	int bestIndex = -1;
	int bestArea = 0x7FFFFFFF;
	// The count is read again on every pass: areas leave the list on the way.
	for (int i = 0; i < areas.Count; ++i) {
		RectangleStruct const entry = areas.Items[i].Rect;
		RectangleStruct overlap;
		Drawing::Intersect(&overlap, entry, rect, nullptr, nullptr);
		// The rectangle enclosing both, computed in place by the original
		// exactly as Drawing::Union does (its one-pixel quirk included).
		RectangleStruct enclosing;
		Drawing::Union(&enclosing, entry, rect);
		if (overlap.Width <= 0 || overlap.Height <= 0) {
			continue;
		}
		if (overlap.X == rect.X && overlap.Y == rect.Y && overlap.Width == rect.Width && overlap.Height == rect.Height) {
			// The new rect lies within this area: nothing to add, unless
			// it wants alpha and the area has none (then the walk goes on).
			if (!alpha) {
				return;
			}
			if (areas.Items[i].alphabool10) {
				return;
			}
		} else if (overlap.X == entry.X && overlap.Y == entry.Y && overlap.Width == entry.Width
			&& overlap.Height == entry.Height) {
			// This area lies within the new rect: it leaves the list,
			// unless it has alpha and the rect does not.
			if (alpha || !areas.Items[i].alphabool10) {
				areas.RemoveItem(i);
				--i;
			}
		} else {
			// Partial overlap: a candidate to merge with when the union is
			// smaller than the two areas added up. Quirk: the first of two
			// equally small unions wins (a strict comparison).
			int const area = enclosing.Width * enclosing.Height;
			if (area < rect.Height * rect.Width + entry.Height * entry.Width && area < bestArea) {
				bestIndex = i;
				bestArea = area;
			}
		}
	}
	if (bestIndex != -1) {
		bool const merged = alpha || areas.Items[bestIndex].alphabool10;
		// Here the rect is Union's first argument and the listed area its
		// second (the other way round from the measuring above), so the
		// extra pixel of Union's quirk can differ from the measured one.
		RectangleStruct grown;
		Drawing::Union(&grown, rect, areas.Items[bestIndex].Rect);
		areas.Items[bestIndex] = DirtyAreaStruct{grown, merged};
		return;
	}
	// An AddItem in place; a vector that cannot grow drops the rect.
	areas.AddItem(DirtyAreaStruct{rect, alpha});
}

// gamemd 0x6DA560 TacticalClass::PointerExpired(AbstractClass*, bool)
void TacticalClass::PointerExpired(AbstractClass * object, bool removed)
{
	(void)removed; // not read
	if constexpr (Library::Points) {
		// LIBRARY Performance UnitLimit= (YR OS): the entries in use, or
		// the original's 500, of the larger list (those past them are not
		// read before they are filled again).
		int const swept = SelectableCount > 500 ? SelectableCount : 500;
		for (int i = 0; i < swept; ++i) {
			if (static_cast<AbstractClass *>(TacticalSelectables[i].Object) == object) {
				TacticalSelectables[i].Object = nullptr;
			}
		}
	} else {
		for (TacticalSelectableStruct & entry : TacticalSelectables) {
			if (static_cast<AbstractClass *>(entry.Object) == object) {
				entry.Object = nullptr;
			}
		}
	}
	DisplayClass & display = DisplayClass::Instance;
	// Quirk: a null `object` matches an empty copy and resets it again.
	if (object == static_cast<AbstractClass *>(display.CurrentBuildingCopy)) {
		display.SetActiveFoundationCopy(nullptr);
		display.CurrentBuildingCopy = nullptr;
		display.CurrentBuildingTypeCopy = nullptr;
		display.CurrentBuildingOwnerArrayIndexCopy = -1;
	}
}

// gamemd 0x6DBCE0 TacticalClass::GetClassID(ClassID*) const
long OPENYR_SYSTEM_CALL TacticalClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords 0xCF56B38A, 0x11D2240D, 0x60007C81, 0xB55B0508.
	*id = ClassIds::Tactical;
	return 0;
}

// gamemd 0x6DBE00 TacticalClass::Save(IStream*, BOOL)
long OPENYR_SYSTEM_CALL TacticalClass::Save(IStream * stream, int clearDirty)
{
	long const result = Internal_Save(stream, clearDirty); // 0x410320
	return result < 0 ? result : 0;
}

// gamemd 0x6D1E30 TacticalClass::TacticalClass(NoInitClass const &) (?)
void TacticalClass::ConstructNoInit()
{
	// AbstractClass(NoInit) (0x4101C0) and the four vtables are the
	// compiler's part here.
	StartTime.StartTime = static_cast<int>(SystemTimer::GetTime()); // +0xDA4; 0x6C8C40 on +0xDA8
	StartTime.TimeLeft = 0; // +0xDAC
}

// gamemd 0x6D1E80 TacticalClass::~TacticalClass()
// gamemd 0x6DC470 TacticalClass::~TacticalClass() (deleting)
TacticalClass::~TacticalClass()
{
	// The vtables put back, then the global cleared whichever view it
	// named; AbstractClass's destructor (0x4101F0) and the free (under the
	// flag) are the compiler's.
	Instance = nullptr; // 0x887324
}

// gamemd 0x6DBD20 TacticalClass::Load(IStream*)
long OPENYR_SYSTEM_CALL TacticalClass::Load(IStream * stream)
{
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	ConstructNoInit(); // 0x6D1E30, on `this` under a null test that cannot fail
	SelectableCount = 0; // +0xDB0
	for (int i = 0; i < VisibleCellCount; ++i) { // +0xE0
		SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&VisibleCells[i])); // +0xE4; 0xB0C110, 0x6CF240
	}
	Point2D target = TacticalCoord1; // +0xD64
	Point2D clamped = TacticalCoord1;
	if (ClampTacticalPos(&clamped) && !Unsorted::ArmageddonMode) { // 0x6D8640; 0xA8ED6B
		target = clamped;
	}
	TacticalCoord1 = target;
	TacticalCoord2 = target; // +0xD74
	UpdateViewOrigin(); // 0x6D8B30
	Redrawing = true; // +0xD7D
	return 0;
}

void TacticalClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractClass::Pack_Image(image);
	auto const putFloat = [image](int offset, float value) {
		Put32(image, offset, std::bit_cast<std::uint32_t>(value));
	};
	auto const putPoint = [image](int offset, Point2D const & point) {
		Put32(image, offset, static_cast<unsigned>(point.X));
		Put32(image, offset + 4, static_cast<unsigned>(point.Y));
	};
	auto const putMatrix = [&putFloat](int offset, Matrix3D const & matrix) {
		for (int row = 0; row < 3; ++row) {
			for (int column = 0; column < 4; ++column) {
				putFloat(offset + (row * 4 + column) * 4, matrix.row[row][column]);
			}
		}
	};
	for (int i = 0; i < 64; ++i) {
		Put16(image, 0x24 + i * 2, static_cast<unsigned>(ScreenText[i]));
	}
	Put32(image, 0xA4, static_cast<unsigned>(EndGameGraphicsFrame));
	Put32(image, 0xA8, static_cast<unsigned>(LastAIFrame));
	image[0xAC] = field_AC ? 1 : 0;
	image[0xAD] = field_AD ? 1 : 0;
	putPoint(0xB0, TacticalPos);
	putPoint(0xB8, LastTacticalPos);
	std::uint64_t const zoom = std::bit_cast<std::uint64_t>(ZoomInFactor);
	Put32(image, 0xC0, static_cast<unsigned>(zoom));
	Put32(image, 0xC4, static_cast<unsigned>(zoom >> 32));
	putPoint(0xC8, Point_C8);
	putPoint(0xD0, Point_D0);
	putFloat(0xD8, field_D8);
	putFloat(0xDC, field_DC);
	Put32(image, 0xE0, static_cast<unsigned>(VisibleCellCount));
	for (int i = 0; i < 800; ++i) {
		Put32(image, 0xE4 + i * 4, IdOf(VisibleCells[i]));
	}
	putPoint(0xD64, TacticalCoord1);
	Put32(image, 0xD6C, static_cast<unsigned>(field_D6C));
	Put32(image, 0xD70, static_cast<unsigned>(field_D70));
	putPoint(0xD74, TacticalCoord2);
	image[0xD7C] = field_D7C ? 1 : 0;
	image[0xD7D] = Redrawing ? 1 : 0;
	Put32(image, 0xD80, static_cast<unsigned>(ContainingMapCoords.X));
	Put32(image, 0xD84, static_cast<unsigned>(ContainingMapCoords.Y));
	Put32(image, 0xD88, static_cast<unsigned>(ContainingMapCoords.Width));
	Put32(image, 0xD8C, static_cast<unsigned>(ContainingMapCoords.Height));
	Put32(image, 0xD90, static_cast<unsigned>(Band.Left));
	Put32(image, 0xD94, static_cast<unsigned>(Band.Top));
	Put32(image, 0xD98, static_cast<unsigned>(Band.Right));
	Put32(image, 0xD9C, static_cast<unsigned>(Band.Bottom));
	Put32(image, 0xDA0, static_cast<unsigned>(MouseFrameIndex));
	Put32(image, 0xDA4, static_cast<unsigned>(StartTime.StartTime));
	Put32(image, 0xDA8, static_cast<unsigned>(StartTime.Clock));
	Put32(image, 0xDAC, static_cast<unsigned>(StartTime.TimeLeft));
	Put32(image, 0xDB0, static_cast<unsigned>(SelectableCount));
	putMatrix(0xDB4, Unused_Matrix3D);
	putMatrix(0xDE4, IsoTransformMatrix);
	Put32(image, 0xE14, static_cast<unsigned>(field_E14));
}

void TacticalClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractClass::Unpack_Image(image);
	auto const getFloat = [image](int offset) {
		return std::bit_cast<float>(static_cast<std::uint32_t>(Get32(image, offset)));
	};
	auto const getPoint = [image](int offset) {
		return Point2D{static_cast<int>(Get32(image, offset)), static_cast<int>(Get32(image, offset + 4))};
	};
	auto const getMatrix = [&getFloat](int offset, Matrix3D & matrix) {
		for (int row = 0; row < 3; ++row) {
			for (int column = 0; column < 4; ++column) {
				matrix.row[row][column] = getFloat(offset + (row * 4 + column) * 4);
			}
		}
	};
	for (int i = 0; i < 64; ++i) {
		ScreenText[i] = static_cast<WideChar>(Get16(image, 0x24 + i * 2));
	}
	EndGameGraphicsFrame = static_cast<int>(Get32(image, 0xA4));
	LastAIFrame = static_cast<int>(Get32(image, 0xA8));
	field_AC = image[0xAC] != 0;
	field_AD = image[0xAD] != 0;
	TacticalPos = getPoint(0xB0);
	LastTacticalPos = getPoint(0xB8);
	ZoomInFactor = std::bit_cast<double>(static_cast<std::uint64_t>(Get32(image, 0xC0))
		| static_cast<std::uint64_t>(Get32(image, 0xC4)) << 32);
	Point_C8 = getPoint(0xC8);
	Point_D0 = getPoint(0xD0);
	field_D8 = getFloat(0xD8);
	field_DC = getFloat(0xDC);
	VisibleCellCount = static_cast<int>(Get32(image, 0xE0));
	for (int i = 0; i < 800; ++i) {
		VisibleCells[i] = FromId<CellClass>(Get32(image, 0xE4 + i * 4)); // ids until swizzled
	}
	TacticalCoord1 = getPoint(0xD64);
	field_D6C = static_cast<int>(Get32(image, 0xD6C));
	field_D70 = static_cast<int>(Get32(image, 0xD70));
	TacticalCoord2 = getPoint(0xD74);
	field_D7C = image[0xD7C] != 0;
	Redrawing = image[0xD7D] != 0;
	ContainingMapCoords = RectangleStruct{static_cast<int>(Get32(image, 0xD80)), static_cast<int>(Get32(image, 0xD84)),
		static_cast<int>(Get32(image, 0xD88)), static_cast<int>(Get32(image, 0xD8C))};
	Band = LTRBStruct{static_cast<int>(Get32(image, 0xD90)), static_cast<int>(Get32(image, 0xD94)),
		static_cast<int>(Get32(image, 0xD98)), static_cast<int>(Get32(image, 0xD9C))};
	MouseFrameIndex = static_cast<int>(Get32(image, 0xDA0));
	StartTime.StartTime = static_cast<int>(Get32(image, 0xDA4));
	StartTime.Clock = static_cast<int>(Get32(image, 0xDA8));
	StartTime.TimeLeft = static_cast<int>(Get32(image, 0xDAC));
	SelectableCount = static_cast<int>(Get32(image, 0xDB0));
	getMatrix(0xDB4, Unused_Matrix3D);
	getMatrix(0xDE4, IsoTransformMatrix);
	field_E14 = static_cast<int>(Get32(image, 0xE14));
}

// gamemd 0x6DBB60 TacticalClass::DrawLineAZ(CoordStruct const *, CoordStruct const *, unsigned, bool) (?)
bool TacticalClass::DrawLineAZ(CoordStruct const * from, CoordStruct const * to, unsigned color, bool writeDepth)
{
	Point2D projected;
	ProjectLeptons(&projected, from->X, from->Y); // 0x6D1EB0
	Point2D const start{Div256TowardZero(projected.X) - TacticalPos.X,
		Div256TowardZero(projected.Y) - AdjustForZ(from->Z) - TacticalPos.Y}; // 0x6D20E0; +0xB0, +0xB4
	ProjectLeptons(&projected, to->X, to->Y);
	Point2D const end{Div256TowardZero(projected.X) - TacticalPos.X,
		Div256TowardZero(projected.Y) - AdjustForZ(to->Z) - TacticalPos.Y};
	// The two depths repeat AdjustForZ in line.
	DSurface::Temp->DrawLineColor_AZ(&DSurface::ViewBounds, &start, &end, color, 14 - AdjustForZ(from->Z),
		14 - AdjustForZ(to->Z), writeDepth); // 0x887314, slot 13; 0x886FA0
	return true;
}

namespace {

// The edge picture for each pattern of hidden neighbours (the 256 signed
// bytes at 0x7F4194). Bit 0x40 is the neighbour at (-1, -1), 0x80 (0, -1),
// 0x01 (+1, -1), 0x20 (-1, 0), 0x02 (+1, 0), 0x10 (-1, +1), 0x08 (0, +1),
// 0x04 (+1, +1).
signed char const OcclusionFrames[256] = {
	-1, 33, 2, 2, 34, 37, 2, 2, 4, 26, 6, 6, 4, 26, 6, 6,
	35, 45, 17, 17, 38, 41, 17, 17, 4, 26, 6, 6, 4, 26, 6, 6,
	8, 21, 10, 10, 27, 31, 10, 10, 12, 23, 14, 14, 12, 23, 14, 14,
	8, 21, 10, 10, 27, 31, 10, 10, 12, 23, 14, 14, 12, 23, 14, 14,
	32, 36, 25, 25, 44, 40, 25, 25, 19, 30, 20, 20, 19, 30, 20, 20,
	39, 43, 29, 29, 42, 46, 29, 29, 19, 30, 20, 20, 19, 30, 20, 20,
	8, 21, 10, 10, 27, 31, 10, 10, 12, 23, 14, 14, 12, 23, 14, 14,
	8, 21, 10, 10, 27, 31, 10, 10, 12, 23, 14, 14, 12, 23, 14, 14,
	1, 1, 3, 3, 16, 16, 3, 3, 5, 5, 7, 7, 5, 5, 7, 7,
	24, 24, 18, 18, 28, 28, 18, 18, 5, 5, 7, 7, 5, 5, 7, 7,
	9, 9, 11, 11, 22, 22, 11, 11, 13, 13, -2, -2, 13, 13, -2, -2,
	9, 9, 11, 11, 22, 22, 11, 11, 13, 13, -2, -2, 13, 13, -2, -2,
	1, 1, 3, 3, 16, 16, 3, 3, 5, 5, 7, 7, 5, 5, 7, 7,
	24, 24, 18, 18, 28, 28, 18, 18, 5, 5, 7, 7, 5, 5, 7, 7,
	9, 9, 11, 11, 22, 22, 11, 11, 13, 13, -2, -2, 13, 13, -2, -2,
	9, 9, 11, 11, 22, 22, 11, 11, 13, 13, -2, -2, 13, 13, -2, -2,
};

// The neighbours in the order the executable asks them, with the bit each
// contributes when it is hidden.
struct OcclusionNeighbour
{
	short X;
	short Y;
	unsigned Bit;
};

OcclusionNeighbour const OcclusionNeighbours[8] = {
	{-1, -1, 0x40}, {0, -1, 0x80}, {1, -1, 0x01}, {-1, 0, 0x20},
	{1, 0, 0x02}, {-1, 1, 0x10}, {0, 1, 0x08}, {1, 1, 0x04},
};

} // namespace

// gamemd 0x6DA7D0 TacticalClass::RegisterCellAsVisible(CellClass *)
void TacticalClass::RegisterCellAsVisible(CellClass * cell)
{
	// 0x87F7F4 is the map object's +0x0C.
	if (MapClass::Instance.RedrawBitfield != 0) {
		return;
	}
	if (cell->VisibleFrame == Unsorted::CurrentFrame) {
		return;
	}
	if ((cell->AltFlags & static_cast<unsigned>(AltCellFlag::Mapped)) == 0 && !cell->VisibilityChanged) {
		return;
	}
	cell->VisibleFrame = Unsorted::CurrentFrame;
	CoordStruct temporary;
	CoordStruct const centre = *cell->GetCellCoords(&temporary);
	// The original has the projection twice, in two identical branches
	// (one for a cell both Mapped and NoFog, one for the others). The
	// centre's height is copied to the stack and never used: AdjustForZ is
	// called with 0, so a raised cell is tested where its foot would be.
	int const x = (centre.X * 60) / 2 + (centre.Y * -60) / 2;
	int const y = (centre.X * 30) / 2 + (centre.Y * 30) / 2;
	int const column = Div256TowardZero(x) - TacticalPos.X;
	int const row = Div256TowardZero(y) - AdjustForZ(0) - TacticalPos.Y;
	RectangleStruct const & view = DSurface::ViewBounds;
	if (column < view.X - 30 || row < -30 || column > view.Width + 30 + view.X || row > view.Height + 15 + view.Y) {
		return;
	}
	// 799, not 800: the last entry is never used.
	if (VisibleCellCount < 799) {
		VisibleCells[VisibleCellCount] = cell;
		++VisibleCellCount;
	}
	cell->VisibilityChanged = false;
	Redrawing = true;
}

// gamemd 0x6D8700 TacticalClass::GetOcclusion(CellStruct const &, bool) const
char TacticalClass::GetOcclusion(CellStruct const & cell, bool fog) const
{
	// The two halves of the original differ only in the word they read
	// (AltFlags for the shroud, Flags for the fog) and its bits. The map
	// asked is the global one.
	unsigned CellClass::* const word = fog ? &CellClass::Flags : &CellClass::AltFlags;
	unsigned const anyBits = fog ? 0x3u : 0x18u;  // shroud: Mapped | NoFog
	unsigned const seenBit = fog ? 0x2u : 0x8u;   // shroud: Mapped

	CellClass const * const centre = MapClass::Instance.GetCellAt(cell);
	char result = -1;
	if ((centre->*word & anyBits) == 0) {
		result = -2;
	}
	if ((centre->*word & seenBit) == 0) {
		return result;
	}
	unsigned pattern = 0;
	for (OcclusionNeighbour const & neighbour : OcclusionNeighbours) {
		// The coordinates wrap as 16-bit values, as the original's do.
		CellStruct const at{static_cast<short>(cell.X + neighbour.X), static_cast<short>(cell.Y + neighbour.Y)};
		if ((MapClass::Instance.GetCellAt(at)->*word & seenBit) == 0) {
			pattern |= neighbour.Bit;
		}
	}
	return static_cast<char>(OcclusionFrames[pattern]);
}

// gamemd 0x6D2120 TacticalClass::HeightFromPixels(int) (?)
int TacticalClass::HeightFromPixels(int pixels)
{
	// fild pixels; fsub 0.5 (0x7E1738); fmul factor; _ftol.
	return FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(static_cast<double>(pixels), 0.5), PixelToHeightFactor));
}

// gamemd 0x6D62E0 TacticalClass::LeptonsToPixels(int, int, int *, int *) const (?)
void TacticalClass::LeptonsToPixels(int x, int y, int * px, int * py) const
{
	// Each term is halved toward zero on its own, then the sums are
	// divided by 256 toward zero (the original adds 255 to a negative sum
	// before the arithmetic shift).
	*px = (x * 60) / 2;
	*py = (x * 30) / 2;
	*px += (y * -60) / 2;
	*py += (y * 30) / 2;
	*px /= 256;
	*py /= 256;
	*px += 0x3C00;
}

// gamemd 0x6D1EB0 TacticalClass::ProjectLeptons(Point2D *, int, int) (?)
Point2D * TacticalClass::ProjectLeptons(Point2D * result, int x, int y)
{
	result->X = (x * 60) / 2 + (y * -60) / 2;
	result->Y = (x * 30) / 2 + (y * 30) / 2;
	return result;
}

// gamemd 0x6D6410 TacticalClass::GetCoveringCell(CellStruct *, CoordStruct const *) const (?)
CellStruct * TacticalClass::GetCoveringCell(CellStruct * result, CoordStruct const * coords) const
{
	// Leptons to cells the way the executable divides: by 256 toward zero,
	// kept as 16 bits.
	auto const toCell = [](int leptons) {
		return static_cast<short>((leptons + ((leptons >> 31) & 0xFF)) >> 8);
	};
	CellStruct const start{toCell(coords->X), toCell(coords->Y)};
	unsigned const startFlags = MapClass::Instance.GetCellAt(start)->Flags;
	int const startLevel = MapClass::Instance.GetCellAt(start)->Level;
	int x = start.X * 0x100 + 0x680;
	int y = start.Y * 0x100 + 0x680;
	for (;;) {
		x -= 8;
		y -= 8;
		CellStruct const step{toCell(x), toCell(y)};
		CellClass const * const cell = MapClass::Instance.GetCellAt(step);
		int rise = cell->Level - startLevel;
		if ((startFlags >> 12 & 1) != 0) {
			rise += static_cast<int>(cell->Flags >> 8 & 1) * 4;
		}
		int const shownX = x + rise * -0x80;
		int const shownY = y + rise * -0x80;
		if (toCell(shownX) <= start.X && toCell(shownY) <= start.Y) {
			*result = step;
			return result;
		}
		if (step.X == start.X && step.Y == start.Y) {
			*result = start;
			return result;
		}
	}
}

// gamemd 0x6D4DB0 TacticalClass::SetScreenText(WideChar const *, int) (?)
void TacticalClass::SetScreenText(WideChar const * text, int frame)
{
	if (text == nullptr) {
		// The original stores -1 as the frame here and `frame` right
		// after it.
		ScreenText[0] = 0;
		EndGameGraphicsFrame = -1;
		EndGameGraphicsFrame = frame;
		return;
	}
	// wcscpy (0x7CA489) in the original, which writes past the 64
	// characters for a longer text (into the frame and the view's
	// position); the copy is cut at 63 characters here.
	int i = 0;
	for (; i < 63 && text[i] != 0; ++i) {
		ScreenText[i] = text[i];
	}
	ScreenText[i] = 0;
	EndGameGraphicsFrame = frame;
}

#include "abstract/abstractclass.h"
#include "house/houseclass.h"
#include "techno/technoclass.h"
#include "terraintype/terraintypeclass.h"

namespace
{

// Leptons to a cell coordinate the way the executable divides: by 256
// toward zero, kept as 16 bits.
short LeptonsToCell(int leptons)
{
	return static_cast<short>((leptons + ((leptons >> 31) & 0xFF)) >> 8);
}

} // namespace

// gamemd 0x6D6590 TacticalClass::CoordsToCell(CellStruct*, CoordStruct*)
CellStruct * TacticalClass::CoordsToCell(CellStruct * result, Point2D const * client) const
{
	RectangleStruct const & view = DSurface::ViewBounds;
	unsigned const BridgeHead = 0x100;
	unsigned const BridgeDirection = 0x800;

	// The flat answer.
	Vector3D<float> vector;
	vector.X = static_cast<float>(client->X + TacticalPos.X - view.X);
	vector.Y = static_cast<float>(TacticalPos.Y + client->Y - view.Y);
	vector.Z = 0.0f;
	Vector3D<float> transformed;
	Matrix3D_MatrixApply(&transformed, &IsoTransformMatrix, &vector);
	int const flatX = FPU::Ftol(transformed.X);
	int const flatY = FPU::Ftol(transformed.Y);
	CellStruct const flat{LeptonsToCell(flatX), LeptonsToCell(flatY)};
	{
		// The executable projects the position inside the cell back to the
		// screen here and never reads the answer.
		CoordStruct const inCell{flatX & 0xFF, flatY & 0xFF, 0};
		Point2D unused;
		CoordsToScreen(&unused, &inCell);
	}

	int const relX = client->X - view.X;
	int const relY = client->Y - view.Y;
	int scanY = relY + 180;
	for (int tries = 0; tries < 180; ++tries, --scanY) {
		vector.X = static_cast<float>(TacticalPos.X + relX);
		vector.Y = static_cast<float>(TacticalPos.Y + scanY);
		vector.Z = 0.0f;
		Matrix3D_MatrixApply(&transformed, &IsoTransformMatrix, &vector);
		int const x = FPU::Ftol(transformed.X);
		int const y = FPU::Ftol(transformed.Y);
		CellStruct const at{LeptonsToCell(x), LeptonsToCell(y)};
		CellClass const * const cell = MapClass::Instance.GetCellAt(at);
		int lifted = scanY - cell->Level * 15;
		if ((cell->Flags & BridgeHead) != 0) {
			CellClass const * const east = cell->GetNeighbourCell(FacingType::East);
			CellClass const * const south = cell->GetNeighbourCell(FacingType::South);
			bool const along = (cell->Flags & BridgeDirection) != 0;
			// The far end of the bridge: the cell before it (north, or west
			// for the other direction) is no bridge head.
			bool endNorth = false;
			if (along) {
				endNorth = (cell->GetNeighbourCell(FacingType::North)->Flags & BridgeHead) == 0;
			}
			bool endWest = false;
			if (!along) {
				endWest = (cell->GetNeighbourCell(FacingType::West)->Flags & BridgeHead) == 0;
			}
			// The near end: the cell after it is no bridge head.
			bool const endSouth = along && (south->Flags & BridgeHead) == 0;
			bool const endEast = !along && (east->Flags & BridgeHead) == 0;
			// The cell beside the bridge, within a level of it, is none.
			int levelToEast = cell->Level - east->Level;
			if (levelToEast < 0) {
				levelToEast = -levelToEast;
			}
			bool const besideEast = along && levelToEast <= 1 && (east->Flags & BridgeHead) == 0;
			int levelToSouth = cell->Level - south->Level;
			if (levelToSouth < 0) {
				levelToSouth = -levelToSouth;
			}
			bool const besideSouth = !along && levelToSouth <= 1 && (south->Flags & BridgeHead) == 0;

			// The cell's top corner on the screen, lifted by its level.
			CoordStruct const corner{cell->MapCoords.X * 0x100, cell->MapCoords.Y * 0x100, 0};
			Point2D screen;
			CoordsToScreen(&screen, &corner);
			int const cornerX = screen.X - TacticalPos.X;
			int const cornerY = screen.Y - TacticalPos.Y + (cell->Level * -30) / 2;
			if (cornerY <= relY) {
				if (endSouth || besideSouth) {
					result->X = at.X;
					result->Y = static_cast<short>(at.Y + 1);
					return result;
				}
				if (endEast || besideEast) {
					result->X = static_cast<short>(at.X + 1);
					result->Y = at.Y;
					return result;
				}
			}
			if (endNorth || endWest) {
				int const dx = relX - cornerX;
				int const dy = relY - cornerY;
				if ((endNorth && dy - dx / 2 > 15) || (endWest && dx / 2 + dy > 15)) {
					lifted -= 60;
				}
			} else {
				lifted -= 60;
			}
		}
		if (lifted <= relY) {
			*result = at;
			return result;
		}
	}
	*result = flat;
	return result;
}

// gamemd 0x6DA380 TacticalClass::GetObjectAt(Point2D const *) const (?)
ObjectClass * TacticalClass::GetObjectAt(Point2D const * client) const
{
	int const atX = TacticalPos.X + client->X;
	int const atY = TacticalPos.Y + client->Y;
	ObjectClass * nearest = nullptr;
	unsigned nearestDistance = 0xFFFFFFFFu;
	for (int i = 0; i < SelectableCount; ++i) {
		TacticalSelectableStruct const & entry = TacticalSelectables[i];
		ObjectClass * const object = entry.Object;
		if (object == nullptr) {
			continue;
		}
		// The executable asks its second copy of AsTechno (0x40DD20, the
		// same body as 0x40DD70).
		TechnoClass * const techno = AbstractClass::AsTechno(object);
		bool counts = false;
		if (techno == nullptr) {
			if (object->GetType() != nullptr && object->GetType()->WhatAmI() == AbstractType::TerrainType
				&& static_cast<TerrainTypeClass const *>(object->GetType())->IsVeinhole) {
				counts = true;
			}
		} else if (object->IsAlive && !techno->InLimbo) {
			counts = true;
			if (!techno->IsOwnedByCurrentPlayer && techno->CloakState == 2) {
				// The player is not checked for null, as in the original.
				int const player = HouseClass::CurrentPlayer->ArrayIndex;
				CoordStruct coords;
				techno->GetCoords(&coords);
				Point2D const leptons{coords.X, coords.Y};
				if (!MapClass::Instance.GetTargetCell(leptons)->IsSensedByHouse(player)) {
					counts = false;
				}
			}
		}
		if (!counts) {
			continue;
		}
		int const dy = entry.Y - atY;
		int const dx = entry.X - atX;
		// fild dy * dy; fmul 0.5 (the double at 0x7E1738); fild dx * dx;
		// faddp; _ftol. The half is exact; the sum is of two integers.
		unsigned const distance = static_cast<unsigned>(
			FPU::Ftol(FPU::Chop_Add(static_cast<double>(dy * dy) * 0.5, static_cast<double>(dx * dx))));
		if (distance < nearestDistance && distance < 200) {
			nearestDistance = distance;
			nearest = object;
		}
	}
	if (nearest != nullptr) {
		return nearest;
	}
	Point2D const screen{client->X + DSurface::ViewBounds.X, client->Y + DSurface::ViewBounds.Y};
	CellStruct cell;
	CoordsToCell(&cell, &screen);
	return MapClass::Instance.GetCellAt(cell)->FirstObject;
}

// gamemd 0x6D2420 TacticalClass::FocusOn(CoordStruct*, int)
void TacticalClass::FocusOn(CoordStruct const * coords, int speed)
{
	// The five floats at 0x8428EC.
	static float const Speeds[5] = {0.0015f, 0.003f, 0.0075f, 0.03f, 0.06f};
	field_DC = 0.0f;
	// The index is not checked in the original (the table is followed by
	// other data); an index outside it gives no speed here.
	field_D8 = speed >= 0 && speed < 5 ? Speeds[speed] : 0.0f;
	// CoordsToScreen inlined; the camera position is subtracted and added
	// back.
	Point2D target;
	CoordsToScreen(&target, coords);
	Point_D0 = target;
	Point_C8 = TacticalCoord1;
}

#include "game/typeselecting.h"

// gamemd 0x6DC420 TacticalClass::GetSelectableCount() const (?)
int TacticalClass::GetSelectableCount() const
{
	return SelectableCount;
}

// gamemd 0x6DC430 TacticalClass::GetSelectable(int) (?)
ObjectClass * TacticalClass::GetSelectable(int index)
{
	return TacticalSelectables[index].Object;
}

// gamemd 0x6D9EF0 TacticalClass::AddSelectable(ObjectClass *, int, int)
bool TacticalClass::AddSelectable(ObjectClass * object, int x, int y)
{
	// LIBRARY Performance UnitLimit= (YR OS): as many as the plugin allows.
	if (Library::Points ? SelectableCount >= Library::Performance::Selectable_Limit() : SelectableCount == 500) { // +0xDB0
		return false;
	}
	if (x < -32 || x > DSurface::ViewBounds.Width + 32 || y < -32 || y > DSurface::ViewBounds.Height + 32) { // 0x886FA8, 0x886FAC
		return false;
	}
	TacticalSelectableStruct & entry = TacticalSelectables[SelectableCount]; // 0xB0CEC8
	entry.Object = object;
	entry.X = x + TacticalPos.X; // +0xB0
	entry.Y = y + TacticalPos.Y; // +0xB4
	++SelectableCount;
	return true;
}

// gamemd 0x6D6170 TacticalClass::GetTacticalCoord1(Point2D *) const (?)
void TacticalClass::GetTacticalCoord1(Point2D * result) const
{
	result->X = TacticalCoord1.X;
	result->Y = TacticalCoord1.Y;
}

// gamemd 0x6D6190 TacticalClass::GetTacticalCoord1InView(Point2D *) const (?)
void TacticalClass::GetTacticalCoord1InView(Point2D * result) const
{
	int const cameraY = TacticalPos.Y;
	int const y = TacticalCoord1.Y;
	result->X = TacticalCoord1.X - TacticalPos.X;
	result->Y = y - cameraY;
}

// gamemd 0x6D6AD0 TacticalClass::GetSlopeIndexAt(CoordStruct const *) const (?)
unsigned char TacticalClass::GetSlopeIndexAt(CoordStruct const * coords) const
{
	Point2D const leptons{coords->X, coords->Y};
	return MapClass::Instance.GetTargetCell(leptons)->SlopeIndex;
}

// gamemd 0x6DA740 TacticalClass::UnselectAll() (?)
void TacticalClass::UnselectAll()
{
	// The first selected object is asked to deselect itself until the
	// list is empty: one that stays listed would hang here, as in the
	// original.
	while (ObjectClass::CurrentObjects.Count != 0) {
		ObjectClass::CurrentObjects.Items[0]->Deselect();
	}
	Game::SetLastSelectionCommand(0);
}

// gamemd 0x6DA160 TacticalClass::ClearBand() (?)
void TacticalClass::ClearBand()
{
	Band.Left = 0;
	Band.Right = 0;
	Band.Top = 0;
	Band.Bottom = 0;
}

// gamemd 0x6D9FC0 TacticalClass::SetBandEnd(Point2D const *) (?)
void TacticalClass::SetBandEnd(Point2D const * point)
{
	if (Band.Left != 0 || Band.Top != 0) {
		Band.Right = point->X;
		Band.Bottom = point->Y;
	}
}

// gamemd 0x72AD20 TacticalClass::ViewBounds(RectangleStruct*) (?)
RectangleStruct * TacticalClass::ViewBounds(RectangleStruct * result)
{
	int left = 0;
	if (!GameOptionsClass::Instance.SidebarMode && !Unsorted::ArmageddonMode) { // 0xA8EB7C (+0x1C); 0xA8ED6B
		left = 0xA8;
	}
	result->X = left;
	result->Y = 0;
	result->Width = DSurface::WindowBounds.Width - 0xA8; // 0x886FB8
	result->Height = DSurface::WindowBounds.Height - 0x20; // 0x886FBC
	return result;
}

// gamemd 0x72AD90 TacticalClass::ScreenViewBounds(RectangleStruct *) (?)
RectangleStruct * TacticalClass::ScreenViewBounds(RectangleStruct * result)
{
	int left = 0;
	if (!GameOptionsClass::Instance.SidebarMode && !Unsorted::ArmageddonMode) { // 0xA8EB7C (+0x1C); 0xA8ED6B
		left = 0xA8;
	}
	result->X = left;
	result->Y = 0;
	result->Width = GameOptionsClass::Instance.ScreenWidth - 0xA8;   // 0xA8EB84 (+0x24)
	result->Height = GameOptionsClass::Instance.ScreenHeight - 0x20; // 0xA8EB88 (+0x28)
	return result;
}

// gamemd 0x6DA360 TacticalClass::GetPlacementCell(CellStruct *, CellStruct const *, CellStruct const *) const (?)
CellStruct * TacticalClass::GetPlacementCell(CellStruct * result, CellStruct const * cell,
	CellStruct const * foundation) const
{
	(void)foundation;
	*result = *cell;
	return result;
}

// TacticalClass::Render (0x6D3D10) and its passes: tactical/tacticalrender.cpp.
