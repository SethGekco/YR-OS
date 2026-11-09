#include "tactical/tacticalclass.h"

#include "graphics/matrix3dmath.h"

RectangleStruct TacticalClass::view_bound = {0, 0, 0, 0};
TacticalClass * TacticalClass::Instance = nullptr;
double TacticalClass::HeightToPixelFactor = 0.0;
CoordStruct TacticalClass::OffViewCoords = {0, 0, 0};

namespace {

// product / 256 rounded toward zero: the original adds 0xFF to a negative
// product before the arithmetic shift.
int Div256TowardZero(int product)
{
	return (product + ((product >> 31) & 0xFF)) >> 8;
}

} // namespace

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
