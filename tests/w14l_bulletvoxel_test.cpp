// VERIFIES 0x46B0C0
// BulletClass::DrawVoxel (wave 14b, lower range), on the wave 10a world:
// the body lit from Unsorted::VoxelLightSource, each section queued with
// its motion transform of the frame (modulo the frame count) under the
// given matrix and Drawing::VoxelTransformMatrix, drawn into the voxel
// buffer and blitted onto DSurface::Temp at the location moved by the
// buffer's offset through the plain blitter of the type's colour scheme.
//
// Expected values by hand from the disassembly. The queued section, the
// shades and the drawn area are compared with what the converted voxel
// library (separately verified, tests/w14u_voxeldraw_test.cpp) gives for
// the matrices worked out by hand: every product here is exact in floats.
// The blit is read back with the shape spy (tests/w12u_shapespy.h): its
// palette's blitters record the entry the flags picked, the depth, the
// brightness and the screen pixel of each row.
#include "w12n_common.h"
#include "w12u_shapespy.h"
#include "w14l_voxelbody.h"

#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "graphics/voxeldraw.h"

#include <cstring>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

bool Same(Vector3D<float> const & a, Vector3D<float> const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

bool SameCorners(VoxelDraw::SectionEntry const & a, VoxelDraw::SectionEntry const & b)
{
	for (int c = 0; c < 8; ++c) {
		if (!Same(a.Corners[c], b.Corners[c])) {
			return false;
		}
	}
	return Same(a.Min, b.Min) && Same(a.Max, b.Max) && a.NearCorner == b.NearCorner;
}

bool SameRect(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

Matrix3D Identity()
{
	Matrix3D m;
	Matrix3D_MakeIdentity(&m);
	return m;
}

// What the voxel library gives for one section drawn by `viewed`: the
// queued entry and the area drawn.
struct Expected
{
	VoxelDraw::SectionEntry Entry;
	VoxelDraw::DrawnArea Area;
};

Expected Expect(W14l::VoxelBody & body, Matrix3D const & viewed)
{
	VoxelDraw::Begin();
	VoxelDraw::AddSection(&body.lib, 0, 0, &viewed);
	Expected expected;
	expected.Entry = VoxelDraw::Sections[0];
	expected.Area = VoxelDraw::Draw();
	return expected;
}

void TestDrawVoxel()
{
	world->Reset();
	Matrix3D const savedTransform = Drawing::VoxelTransformMatrix;
	Vector3D<float> const savedLight = Unsorted::VoxelLightSource;
	{
		ShapeSpy::Spy spy;
		ShapeSpy::Palette palette;
		ColorScheme * const scheme = new ColorScheme; // stays in Array, never freed
		scheme->LightConvert = palette.Get();
		BulletTypeClass & type = *new BulletTypeClass;
		type.Color = ColorScheme::Array.Count - 1;
		TypedFakeBullet bullet;
		bullet.Type = &type;

		// The view transform: twice the size, moved by (5, -3, 1). The
		// matrix: a quarter turn about X, rows (1, 0, 0), (0, 0, 1),
		// (0, -1, 0). Motion frame 1: moved 4 up.
		W14l::VoxelBody body(2);
		body.transforms[1].row[2][3] = 4.0f;
		Matrix3D transform = Identity();
		transform.row[0][0] = 2.0f;
		transform.row[1][1] = 2.0f;
		transform.row[2][2] = 2.0f;
		transform.row[0][3] = 5.0f;
		transform.row[1][3] = -3.0f;
		transform.row[2][3] = 1.0f;
		Drawing::VoxelTransformMatrix = transform;
		Matrix3D matrix = Identity();
		matrix.row[1][1] = 0.0f;
		matrix.row[1][2] = 1.0f;
		matrix.row[2][1] = -1.0f;
		matrix.row[2][2] = 0.0f;
		Vector3D<float> const light{0.6f, 0.8f, 0.0f};
		Unsorted::VoxelLightSource = light;
		Point2D const where{300, 200};
		RectangleStruct const bounds{0, 0, ShapeSpy::Spy::Width, ShapeSpy::Spy::Height};

		// Frame 3 of 2: frame 1. Flags 0x810: ZRemap taken off.
		bullet.DrawVoxel(body.Get(), &matrix, &where, &bounds, 3, 0x810, 900);
		VoxelDraw::SectionEntry const queued = VoxelDraw::Sections[0];
		int const queuedCount = VoxelDraw::SectionCount;
		RectangleStruct const dirty = VoxelDraw::DirtyRect;
		unsigned char shades[256];
		std::memcpy(shades, VoxelDraw::Shades, sizeof shades);
		std::vector<ShapeSpy::Drawn> draws = spy.Draws();

		Matrix3D placed;
		Matrix3D_MatrixMultiply(&placed, &matrix, &body.transforms[1]);
		Matrix3D viewed;
		Matrix3D_MatrixMultiply(&viewed, &transform, &placed);
		Expected const expected = Expect(body, viewed);
		Check("one section queued", queuedCount == 1 && queued.Voxel == &body.lib && queued.HeaderIndex == 0
			&& queued.TailerOffset == 0);
		Check("queued by the view, the matrix and frame 1", SameCorners(queued, expected.Entry));
		Matrix3D placed0;
		Matrix3D_MatrixMultiply(&placed0, &matrix, &body.transforms[0]);
		Matrix3D viewed0;
		Matrix3D_MatrixMultiply(&viewed0, &transform, &placed0);
		Check("not by frame 0", !SameCorners(queued, Expect(body, viewed0).Entry));
		Check("drawn: the area", SameRect(dirty, expected.Area.Rect) && expected.Area.Rect.Width > 0
			&& expected.Area.Rect.Height > 0);

		Drawing::SetupVoxelSingleLighting(&body.lib, 0, 0, &matrix, &light);
		Check("lit from the light source under the matrix", std::memcmp(shades, VoxelDraw::Shades, sizeof shades) == 0);

		int const rows = expected.Area.Rect.Height;
		Point2D const corner{where.X + expected.Area.Offset.X, where.Y + expected.Area.Offset.Y};
		CheckIs("blit: one run a row", static_cast<long long>(draws.size()), rows);
		if (!draws.empty()) {
			ShapeSpy::Drawn const & first = draws[0];
			Check("blit: onto DSurface::Temp through the scheme's light", first.Target == &spy.Screen
				&& first.Convert == palette.Get());
			Check("blit: at the location moved by the offset", first.Pixel.X == corner.X && first.Pixel.Y == corner.Y
				&& first.Length == expected.Area.Rect.Width);
			CheckIs("blit: ZRemap off (the 0x800 entry)", first.Entry, palette.EntryFor(0x800));
			Check("blit: no remap, the brightness, no tint", first.Remap == nullptr && first.Brightness == 900
				&& first.Tint == 0);
			CheckIs("blit: depth gradient 2, no adjust", first.Depth, ShapeSpy::Spy::DepthAt(corner.Y, 0, 2, rows));
		}

		// A Flat type: BlitterFlags::Flat, the adjust -65 and no gradient.
		spy.Clear();
		type.Flat = true;
		bullet.DrawVoxel(body.Get(), &matrix, &where, &bounds, 1, 0x800, 1000);
		draws = spy.Draws();
		CheckIs("flat: a run a row", static_cast<long long>(draws.size()), rows);
		if (!draws.empty()) {
			CheckIs("flat: the 0x2800 entry", draws[0].Entry, palette.EntryFor(0x2800));
			CheckIs("flat: depth -65, no gradient", draws[0].Depth, ShapeSpy::Spy::DepthAt(corner.Y, -65, 0, rows));
			Check("flat: brightness 1000", draws[0].Brightness == 1000);
		}
		CheckIs("flat: the adjust is -65", BulletClass::FlatZAdjust, -65);
		type.Flat = false;

		// Without motion data: the section matrix is all zeros, so every
		// corner is the view's translation (Y turned).
		spy.Clear();
		bullet.DrawVoxel(body.Get(false), &matrix, &where, &bounds, 0, 0, 1000);
		Matrix3D zero{};
		Matrix3D zeroViewed;
		Matrix3D_MatrixMultiply(&zeroViewed, &transform, &zero);
		VoxelDraw::SectionEntry const collapsed = VoxelDraw::Sections[0];
		Check("no motion: a zero section matrix", VoxelDraw::SectionCount == 1
			&& SameCorners(collapsed, Expect(body, zeroViewed).Entry)
			&& Same(collapsed.Corners[0], collapsed.Corners[7]));

		bullet.Type = nullptr;
		scheme->LightConvert = nullptr;
	}
	Drawing::VoxelTransformMatrix = savedTransform;
	Unsorted::VoxelLightSource = savedLight;
}

} // namespace

int main()
{
	static World theWorld;
	world = &theWorld;
	TestDrawVoxel();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
