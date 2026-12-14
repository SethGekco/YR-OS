#include "ionblast/ionblastclass.h"

#include "anim/animclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/gameoptionsclass.h"
#include "game/initialvalues.h"
#include "graphics/cliplock.h"
#include "graphics/surface.h"
#include "graphics/voxlib.h"
#include "graphics/zbuffer.h"
#include "library/gamma1.h"
#include "library/gamma11.h"
#include "library/gamma5.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/math.h"
#include "tactical/tacticalclass.h"
#include "types/technotypeclass.h"

#include <cmath>

// gamemd 0x53CA70 IonBlastClass::Array initializer (?)
// gamemd 0x53CAB0 IonBlastClass::Array exit routine (?)
DynamicVectorClass<IonBlastClass *> IonBlastClass::Array; // 0xAA0118
BSurface * IonBlastClass::Ripples[80] = {};
bool IonBlastClass::RipplesMade = false;
int IonBlastClass::PixelOffsets[289] = {};
int IonBlastClass::PixelOffsetsPitch = 0;

namespace {

// The constants the ripple's wave is made of (0x7EC0A0, 0x7EC030,
// 0x7EC098, 0x7E3D90, 0x7EC038): its height at distance d on frame f is
// sin(((d - f * g_a9ffa8) + 38) * 0.11) * 3.5 + 3 (then times 51, or over
// d / 51 + 1).
double const RippleShift = 38.0;
double const RippleFrequency = 0.11;
double const RippleAmplitude = 3.5;
double const RippleBase = 3.0;
double const RippleScale = 51.0;

// The wave's phase at distance `distance` on frame `frame`.
double Ripple_Phase(double distance, int frame)
{
	double const travelled = FPU::Chop_Multiply(static_cast<double>(frame), InitialValues::g_a9ffa8);
	return FPU::Chop_Multiply(FPU::Chop_Add(FPU::Chop_Subtract(distance, travelled), RippleShift), RippleFrequency);
}

// The first frame of a blast: its animations, its damage and its flash.
void Strike(CoordStruct const & location)
{
	RulesClass const * const rules = RulesClass::Instance; // 0x8871E0
	CoordStruct const raised{location.X, location.Y, location.Z + 5};
	MapClass & map = MapClass::Instance; // 0x87F7E8
	CellClass const * const cell = map.GetTargetCell(Point2D{location.X, location.Y}); // 0x565730
	if (cell->Land == LandType::Water) { // +0xEC
		// The last of rules' SplashList (+0xBC0).
		bool splash = true;
		if constexpr (Fixes::Enabled) {
			// FIX IonSplashEmptyList: the executable reads the entry
			// before the first of an empty list; this makes no splash.
			splash = rules->SplashList.Count > 0;
		}
		if (splash) {
			GameNew<AnimClass>(rules->SplashList.Items[rules->SplashList.Count - 1], raised, 0, 1, 0x600u, 0, false);
		}
	} else {
		GameNew<AnimClass>(rules->IonBlast, raised, 0, 1, 0x600u, 0, false); // +0x298
	}
	GameNew<AnimClass>(rules->IonBeam, raised, 0, 1, 0x600u, 0, false); // +0x29C
	if ((map.GetTargetCell(Point2D{location.X, location.Y})->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0) {
		CoordStruct const deck{location.X, location.Y, location.Z + InitialValues::g_aa013c}; // 0xAA013C
		MapClass::DamageArea(deck, rules->IonCannonDamage, nullptr, rules->IonCannonWarhead, true, nullptr); // +0x490, +0xFF0
	}
	MapClass::DamageArea(location, rules->IonCannonDamage, nullptr, rules->IonCannonWarhead, true, nullptr);
	MapClass::FlashbangWarheadAt(rules->IonCannonDamage, rules->IonCannonWarhead, location, false, 0);
}

// The tilt the wave gives `unit`, standing `lengthF` leptons (the length
// of `away`, stored as a float) from the impact; `away` is the impact
// less the unit in X and Z and the unit less the impact in Y. Everything
// in the game's rounding, floats where the original stores floats.
void Tilt(FootClass & unit, float const away[3], float lengthF, int frame)
{
	// The facing turned a quarter back, in radians (0x7E2810 is -2 pi /
	// 65535; the raw facing is taken as signed).
	int const raw = static_cast<short>(unit.PrimaryFacing.Current().Raw); // +0x388
	double const angle = FPU::Chop_Multiply(static_cast<double>(raw - 0x3FFF), -0x1.9222d989f5e57p-14);
	float const s = FPU::Chop_To_Float(Math::sin(angle));
	float const c = FPU::Chop_To_Float(Math::cos(angle));

	// The direction on the ground (the height dropped).
	float const fx = away[0];
	float const fy = away[1];
	double const across = Math::sqrt(FPU::Chop_Add(FPU::Chop_Multiply(fy, fy), FPU::Chop_Multiply(fx, fx)));
	float nx = fx;
	float ny = fy;
	float nz = 0.0f;
	if (across != 0.0) {
		nx = FPU::Chop_To_Float(FPU::Chop_Divide(fx, across));
		ny = FPU::Chop_To_Float(FPU::Chop_Divide(fy, across));
		nz = FPU::Chop_To_Float(FPU::Chop_Divide(0.0, across));
	}

	// That direction turned into the unit's frame: `ahead` along its
	// facing, `side` across it (its sign chosen so that turning back
	// gives the direction again).
	float const ahead = FPU::Chop_To_Float(FPU::Chop_Add(FPU::Chop_Multiply(nx, c), FPU::Chop_Multiply(ny, s)));
	double const up = -FPU::Chop_Multiply(nz, s);
	float const e = FPU::Chop_To_Float(FPU::Chop_Multiply(nz, c));
	double const f = FPU::Chop_Subtract(FPU::Chop_Multiply(nx, s), FPU::Chop_Multiply(ny, c));
	double const sum = FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(e, e), FPU::Chop_Multiply(f, f)), FPU::Chop_Multiply(up, up));
	float side = FPU::Chop_To_Float(Math::sqrt(sum));
	double const backX = FPU::Chop_Subtract(FPU::Chop_Subtract(FPU::Chop_Multiply(c, ahead), FPU::Chop_Multiply(s, side)), nx);
	bool flip = std::fabs(backX) > 0.0002; // 0x7EC0A8
	if (!flip) {
		double const backY = FPU::Chop_Subtract(FPU::Chop_Add(FPU::Chop_Multiply(c, side), FPU::Chop_Multiply(s, ahead)), ny);
		flip = std::fabs(backY) > 0.0002;
	}
	if (flip) {
		side = -side;
	}

	// The wave's slope there: (cos(phase) * 0.11 * 51 * 3.5 * r - W) / r^2
	// with r the distance plus 51 and W the wave's height times 51.
	double const reach = FPU::Chop_Add(lengthF, RippleScale);
	double const phase = Ripple_Phase(lengthF, frame);
	double const height = FPU::Chop_Multiply(
		FPU::Chop_Add(FPU::Chop_Multiply(Math::sin(phase), RippleAmplitude), RippleBase), RippleScale);
	double rise = FPU::Chop_Multiply(Math::cos(phase), RippleFrequency);
	rise = FPU::Chop_Multiply(FPU::Chop_Multiply(FPU::Chop_Multiply(rise, RippleScale), RippleAmplitude), reach);
	double const slope = FPU::Chop_Divide(FPU::Chop_Subtract(rise, height), FPU::Chop_Multiply(reach, reach));
	double const turn = 6.2831853071795862; // 0x7EC040
	unit.AngleRotatedSideways = FPU::Chop_To_Float(FPU::Chop_Multiply(FPU::Chop_Multiply(side, slope), turn)); // +0x328
	unit.AngleRotatedForwards = FPU::Chop_To_Float(-FPU::Chop_Multiply(FPU::Chop_Multiply(ahead, slope), turn)); // +0x32C
}

// What the ripple of `frame` does to the infantry and vehicles in the
// 7 x 7 cells around the blast, whose screen point is `blast`.
void Shove(IonBlastClass const & blast, Point2D const & blastClient)
{
	CoordStruct const & location = blast.Location;
	// The cell of the impact (division toward zero).
	short const cellX = static_cast<short>(location.X / 256);
	short const cellY = static_cast<short>(location.Y / 256);
	for (int dx = -3; dx < 4; ++dx) {
		for (int dy = -3; dy < 4; ++dy) {
			CellStruct const where{static_cast<short>(cellX + dx), static_cast<short>(cellY + dy)};
			CellClass const * const cell = MapClass::Instance.GetCellAt(where); // 0x5657A0
			for (ObjectClass * object = cell->FirstObject; object != nullptr; object = object->NextObject) { // +0xE4, +0x30
				AbstractType const kind = object->WhatAmI(); // slot 11
				if (kind != AbstractType::Infantry && kind != AbstractType::Unit) {
					continue;
				}
				auto & unit = static_cast<FootClass &>(*object);
				CoordStruct const there = unit.Location; // +0x9C
				Point2D client{};
				TacticalClass::Instance->CoordsToClient(&there, &client); // 0x6D2140
				int const across = client.X - blastClient.X;
				int const down = client.Y - blastClient.Y;
				double const squared = FPU::Chop_Add(FPU::Chop_Multiply(down, down), FPU::Chop_Multiply(across, across));
				int const distance = FPU::Ftol(Math::sqrt(squared)) + 8;
				if (distance >= 0x100) {
					continue;
				}
				BSurface * const ripple = IonBlastClass::Ripples[blast.Lifetime];
				if constexpr (Fixes::Enabled) {
					// FIX IonUpdateNoRipples: without the ripple frames
					// (never made, or freed) the executable reads through
					// a null surface; this reads nothing.
					if (ripple == nullptr) {
						continue;
					}
				}
				// Quirk: the frame is locked (slot 23) and never unlocked.
				auto const * const ring = static_cast<signed char const *>(ripple->Lock(distance + 0x100, 0x80));
				if (*ring > 0) {
					unit.SetSpeedPercentage(0.0); // slot 337
					Point2D point;
					IonBlastClass::RingOffset(&point, *ring);
					// The low byte of twice the Y: the pixels the drawing
					// raises the unit by.
					unit.IonRippleBump = static_cast<signed char>(point.Y << 1); // +0x6B4
				}
				// A vehicle or soldier with a voxel that was read (VoxLib's
				// Initialized clear).
				TechnoTypeClass const * const type = unit.GetTechnoType(); // slot 33
				if constexpr (Fixes::Enabled) {
					// FIX IonUpdateNoType: the executable reads a missing
					// type's voxel through the null pointer; this skips it.
					if (type == nullptr) {
						continue;
					}
				}
				if (type->MainVoxel.VXL == nullptr || type->MainVoxel.VXL->Initialized) { // +0xB0
					continue;
				}
				if (*ring < 0) {
					continue;
				}
				float const away[3] = {
					FPU::Chop_To_Float(static_cast<double>(location.X - there.X)),
					FPU::Chop_To_Float(static_cast<double>(there.Y - location.Y)),
					FPU::Chop_To_Float(static_cast<double>(location.Z - there.Z)),
				};
				double const length = Math::sqrt(FPU::Chop_Add(
					FPU::Chop_Add(FPU::Chop_Multiply(away[0], away[0]), FPU::Chop_Multiply(away[1], away[1])),
					FPU::Chop_Multiply(away[2], away[2])));
				float const lengthF = FPU::Chop_To_Float(length);
				if (!(std::fabs(length) > 2e-5)) { // 0x7EC0B0
					continue;
				}
				if constexpr (Library::Points) {
					// LIBRARY Gamma5 (Ares 0.5): hover units do not rock;
					// Gamma11 IonCannon.Rock= (Ares 2.0).
					if (Library::Gamma5::Ripple_Spares(unit) || !Library::Gamma11::Ion_Rocks(&blast)) {
						continue;
					}
				}
				Tilt(unit, away, lengthF, blast.Lifetime);
			}
		}
	}
}

} // namespace

// gamemd 0x53CB10 IonBlastClass::IonBlastClass(CoordStruct)
IonBlastClass::IonBlastClass(CoordStruct location)
{
	Location = location;
	Lifetime = 0;
	DisableIonBeam = 0;
	Array.AddItem(this); // inlined in the original
}

// gamemd 0x53CB90 IonBlastClass::~IonBlastClass()
IonBlastClass::~IonBlastClass()
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 Ripple.Radius= (Ares 0.1): its radius forgotten.
		Library::Gamma1::Forget_Ripple(this);
		// LIBRARY Gamma11 IonCannon= (Ares 2.0): its warhead forgotten.
		Library::Gamma11::Forget_Blast(this);
	}
	// The removal is inlined (FindItemIndex through the vtable).
	int const index = Array.FindItemIndex(this);
	if (index != -1 && index < Array.Count) {
		--Array.Count;
		for (int k = index; k < Array.Count; ++k) {
			Array.Items[k] = Array.Items[k + 1];
		}
	}
}

// gamemd 0x53CBE0 IonBlastClass::Update()
void IonBlastClass::Update()
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 Ripple.Radius= (Ares 0.1), Gamma11
		// IonCannon.Ripple= (Ares 2.0): a warhead's ripple ends at its
		// radius.
		if (Library::Gamma1::Ripple_Done(this) || Library::Gamma11::Ripple_Done(this)) {
			Lifetime = 0x4F;
		}
	}
	if (Lifetime >= 0x4F) {
		// The original takes the blast out of Array (FindItemIndex through
		// the vtable, RemoveItem 0x53DDA0) and frees the block (0x7C8B3D)
		// without the destructor, whose own removal would find nothing.
		int const index = Array.FindItemIndex(this);
		if (index != -1) {
			Array.RemoveItem(index);
		}
		delete this;
		return;
	}
	if (DisableIonBeam != 1) {
		Point2D blastClient{};
		TacticalClass::Instance->CoordsToClient(&Location, &blastClient); // 0x887324; 0x6D2140
		if (Lifetime == 0) {
			// LIBRARY Gamma11 IonCannon= (Ares 2.0): a warhead's own strike.
			if (Library::Points ? !Library::Gamma11::Ion_Strike(this) : true) {
				Strike(Location);
			}
		}
		Shove(*this, blastClient);
	}
	++Lifetime;
}

// gamemd 0x53D310 IonBlastClass::UpdateAll()
void IonBlastClass::UpdateAll()
{
	// The count is read once; a blast that leaves takes only its own slot.
	for (int index = Array.Count - 1; index >= 0; --index) {
		Array.Items[index]->Update();
	}
}

// gamemd 0x53D330 IonBlastClass::Init_Ripples() (?)
void IonBlastClass::Init_Ripples()
{
	if (RipplesMade) {
		return;
	}
	// The band of the picture that has a wave: [inner, outer] in pixels,
	// widening by g_a9ff80 a frame on the outside (until 256 less a step)
	// and 1.2 times that on the inside (0x7E5190), never past the outside.
	double outer = 0.0;          // 0x7EC020
	double inner = 0.0 - 57.0;   // 0x7EC028
	for (int frame = 0; frame < 80; ++frame) {
		// operator new(0x20) and the inline constructor: 512 x 256 pixels
		// of one byte, a block of its own (Buffer 0x43AD00 with 0x20000
		// bytes).
		BSurface * const picture = new (std::nothrow) BSurface(0x200, 0x100, 1, nullptr);
		Ripples[frame] = picture;
		if constexpr (Fixes::Enabled) {
			// FIX IonRipplesNoMemory: the executable goes on through the
			// null surface of a failed allocation; this stops here.
			if (picture == nullptr) {
				return;
			}
		}
		picture->Fill(0xFFFFFFFFu);                                                // slot 6
		auto * const centre = static_cast<unsigned char *>(picture->Lock(0, 0)) + 0x10100; // slot 23; pixel (256, 128)
		// One quarter is worked out, from the far corner in; vertical
		// distances count twice (the ground is drawn at half height).
		for (int y = 0x7F; y >= 0; --y) {
			for (int x = 0xFF; x >= 0; --x) {
				double const distance = Math::sqrt(static_cast<double>(x * x + y * y * 4));
				if (distance < inner || distance > outer) {
					continue;
				}
				double const wave = FPU::Chop_Add(
					FPU::Chop_Multiply(Math::sin(Ripple_Phase(distance, frame)), RippleAmplitude), RippleBase);
				double const falloff = FPU::Chop_Add(FPU::Chop_Divide(distance, RippleScale), 1.0); // 0x7E1718
				int const height = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Divide(wave, falloff), 0.5)); // 0x7E1738
				auto const number = static_cast<unsigned char>(RingIndex(0, height));
				centre[y * 0x200 + x] = number;
				centre[y * 0x200 - x] = number;
				centre[-y * 0x200 + x] = number;
				centre[-y * 0x200 - x] = number;
			}
		}
		// Quirk: the frame stays locked.
		if (FPU::Chop_Subtract(256.0, InitialValues::g_a9ff80) > outer) { // 0x7E1710
			outer = FPU::Chop_Add(InitialValues::g_a9ff80, outer);
		}
		inner = FPU::Chop_Add(FPU::Chop_Multiply(InitialValues::g_a9ff80, 1.2), inner);
		if (inner > outer) {
			inner = outer;
		}
	}
	RipplesMade = true;
}

// gamemd 0x53D550 IonBlastClass::Free_Ripples() (?)
void IonBlastClass::Free_Ripples()
{
	for (BSurface *& picture : Ripples) {
		delete picture; // slot 0 (deleting)
		picture = nullptr;
	}
}

// gamemd 0x53D580 IonBlastClass::Draw() (?)
void IonBlastClass::Draw()
{
	if (GameOptionsClass::Instance.DetailLevel != 2) { // 0xA8EB78
		return;
	}
	Point2D client{};
	if (!TacticalClass::Instance->CoordsToClient(&Location, &client)) {
		return;
	}
	if constexpr (Fixes::Enabled) {
		// FIX IonDrawNoRipple: the executable reads past the table for a
		// frame past the 80, or through a null surface without its
		// picture; this draws nothing then.
		if (Lifetime < 0 || Lifetime >= 80 || Ripples[Lifetime] == nullptr) {
			return;
		}
	}
	Surface * const target = DSurface::Temp; // 0x887314
	BSurface * const ripple = Ripples[Lifetime];
	RectangleStruct const view = DSurface::ViewBounds; // 0x886FA0
	RectangleStruct const clip{view.X, view.Y, view.Width, view.Height - 7};
	int const pitch = target->GetPitch(); // slot 29
	RectangleStruct destRect{client.X - 0x100, client.Y - 0x80, 0x200, 0x100};
	RectangleStruct const sourceBounds{0, 0, 0x200, 0x100};
	RectangleStruct sourceRect{0, 0, 0x200, 0x100};
	bool overlap = false;
	void * destPixels = nullptr;
	void * sourcePixels = nullptr;
	if (!Drawing::ClipAndLock(target, &clip, &destRect, ripple, &sourceBounds, &sourceRect, &overlap, &destPixels,
			&sourcePixels)) { // 0x7BC040
		return;
	}
	auto * destRow = static_cast<char *>(destPixels);
	auto const * sourceRow = static_cast<signed char const *>(sourcePixels);
	ZBuffer & depthBuffer = *ZBuffer::Instance; // 0x887644
	// The ripple's depth: the buffer's base word less the impact's height
	// and the top row, less 3; one less each row down (16 bits).
	auto depth = static_cast<unsigned short>(
		static_cast<unsigned short>(depthBuffer.Unknown24 - TacticalClass::AdjustForZ(Location.Z)) - destRect.Y - 3);
	auto * depthRow = static_cast<unsigned short *>(depthBuffer.GetBuffer(0, destRect.Y)); // 0x7BD130
	int const width = sourceRect.Width;
	int const height = sourceRect.Height;
	// A pixel takes the colour at its ring point, wherever that lies.
	// FIX IonDrawOutsideSurface: the executable reads whatever is there
	// when the point lies outside the surface; this keeps the pixel's
	// colour then. The surface starts at the clip's corner plus the
	// rectangle's, less its rows and pixels.
	char const * const surfaceStart = static_cast<char *>(destPixels)
		- static_cast<std::ptrdiff_t>(view.Y + destRect.Y) * pitch - static_cast<std::ptrdiff_t>(view.X + destRect.X) * 2;
	char const * const surfaceEnd = Fixes::Enabled
		? surfaceStart + static_cast<std::ptrdiff_t>(pitch) * target->GetHeight()
		: nullptr;
	auto const bend = [&](char * pixel, int number) {
		char const * const from = pixel + static_cast<std::ptrdiff_t>(PixelOffsets[number]) * 2;
		if (!Fixes::Enabled || (from >= surfaceStart && from + 2 <= surfaceEnd)) {
			*reinterpret_cast<unsigned short *>(pixel) = *reinterpret_cast<unsigned short const *>(from);
		}
	};
	// Each depth word is read in a run when the rectangle's rows (one
	// more, and a surface's width) end before the buffer's tail; else each
	// one is asked for (the buffer wraps).
	auto const * const runEnd = reinterpret_cast<char const *>(depthRow)
		+ (static_cast<std::ptrdiff_t>(depthBuffer.Width) * (height + 1) + target->GetWidth()) * 2; // +0x28; slot 31
	if (runEnd < static_cast<char const *>(depthBuffer.BufferTail)) { // +0x1C
		unsigned short const * depthAt = depthRow + destRect.X;
		for (int row = 0; row < height; ++row) {
			char * pixel = destRow;
			signed char const * number = sourceRow;
			int column = 0;
			for (; column < width; ++column, pixel += 2, ++depthAt) {
				int const ring = *number++;
				if (ring > 0 && *depthAt > depth) {
					bend(pixel, ring);
				}
			}
			destRow += pitch;
			sourceRow += 0x200;
			--depth;
			depthAt += depthBuffer.Width - column;
		}
	} else {
		for (int row = 0; row < height; ++row) {
			char * pixel = destRow;
			signed char const * number = sourceRow;
			for (int column = 0; column < width; ++column, pixel += 2) {
				int const ring = *number++;
				if (ring > 0
					&& *static_cast<unsigned short *>(depthBuffer.GetBuffer(destRect.X + column, destRect.Y + row)) > depth) {
					bend(pixel, ring);
				}
			}
			destRow += pitch;
			sourceRow += 0x200;
			--depth;
		}
	}
	target->Unlock(); // slot 24
	ripple->Unlock();
}

// gamemd 0x53D9F0 IonBlastClass::Init_Pixel_Offsets(int) (?)
void IonBlastClass::Init_Pixel_Offsets(int pitch)
{
	PixelOffsets[0] = 0;       // 0xA9FAE8
	PixelOffsetsPitch = pitch; // 0xAA0150
	for (int number = 1; number < 289; ++number) { // to 0xA9FF6C
		Point2D point;
		RingOffset(&point, number); // 0x53D8E0
		PixelOffsets[number] = point.Y * pitch + point.X;
	}
}

// gamemd 0x53D850 IonBlastClass::DrawAll()
void IonBlastClass::DrawAll()
{
	int const pitch = DSurface::Temp->GetPitch(); // 0x887314; slot 29
	if (pitch != PixelOffsetsPitch) {
		PixelOffsets[0] = 0;
		PixelOffsetsPitch = pitch;
		for (int number = 1; number < 289; ++number) {
			Point2D point;
			RingOffset(&point, number);
			PixelOffsets[number] = point.Y * pitch + point.X;
		}
	}
	for (int index = Array.Count - 1; index >= 0; --index) {
		Array.Items[index]->Draw();
	}
}

// gamemd 0x53D8E0 IonBlastClass::RingOffset(Point2D *, int) (?)
Point2D * IonBlastClass::RingOffset(Point2D * result, int index)
{
	int n = index - 1;
	int ring = 1;
	if (n >= 8) {
		int size = 8;
		do {
			n -= size;
			size += 8;
			++ring;
		} while (n >= size);
	}
	if (n < ring * 2 + 1) {
		result->X = ring;
		result->Y = n - ring;
	} else if (n < ring * 4 + 1) {
		result->X = ring * 3 - n;
		result->Y = ring;
	} else if (n < ring * 6 + 1) {
		result->X = -ring;
		result->Y = ring * 5 - n;
	} else {
		result->X = n - ring * 7;
		result->Y = -ring;
	}
	return result;
}

// gamemd 0x53D960 IonBlastClass::RingIndex(int, int) (?)
int IonBlastClass::RingIndex(int x, int y)
{
	if (x == 0 && y == 0) {
		return 0;
	}
	// cdq / xor / sub: the absolute values (INT_MIN stays itself).
	auto const magnitude = [](int value) {
		return static_cast<int>(value < 0 ? 0u - static_cast<unsigned>(value) : static_cast<unsigned>(value));
	};
	int ring = magnitude(y);
	if (magnitude(x) > ring) {
		ring = magnitude(x);
	}
	// The sums wrap in 32 bits, as the original's lea and add do.
	unsigned base = 1;
	for (int k = 1; k < ring; ++k) {
		base += static_cast<unsigned>(k) * 8u;
	}
	unsigned const r = static_cast<unsigned>(ring);
	if (x == ring) {
		return static_cast<int>(base + static_cast<unsigned>(y) + r);
	}
	if (y == ring) {
		return static_cast<int>(base + (r * 3u - static_cast<unsigned>(x)));
	}
	if (x == static_cast<int>(0u - r)) { // neg
		return static_cast<int>(base + (r * 5u - static_cast<unsigned>(y)));
	}
	return static_cast<int>(base + r * 7u + static_cast<unsigned>(x));
}

// w7b vector instantiations. The executable holds these members of the
// vector templates as functions of their own next to IonBlastClass; each
// is, instruction for instruction after renaming, the template body
// converted in runtime/vectorclass.h (SetCapacity 0x40B9A0 / 0x477E10,
// Clear 0x477D20 / 0x40B640, FindItemIndex 0x40BB90, the constructor
// 0x477BE0), compared mechanically on the pseudocode.
// gamemd 0x53DAE0 VectorClass<IonBlastClass *>::SetCapacity(int, IonBlastClass * *)
template bool VectorClass<IonBlastClass *>::SetCapacity(int, IonBlastClass * *);
// gamemd 0x53DB90 VectorClass<IonBlastClass *>::Clear()
template void VectorClass<IonBlastClass *>::Clear();
// gamemd 0x53DC20 DynamicVectorClass<IonBlastClass *>::SetCapacity(int, IonBlastClass * *)
template bool DynamicVectorClass<IonBlastClass *>::SetCapacity(int, IonBlastClass * *);
// gamemd 0x53DA40 DynamicVectorClass<IonBlastClass *>::Clear()
template void DynamicVectorClass<IonBlastClass *>::Clear();
// gamemd 0x53DCD0 DynamicVectorClass<IonBlastClass *>::FindItemIndex(IonBlastClass * const &) const
template int DynamicVectorClass<IonBlastClass *>::FindItemIndex(IonBlastClass * const &) const;
// The same for RemoveItem 0x45ADD0 (wave 16b; compared on the disassembly).
// gamemd 0x53DDA0 DynamicVectorClass<IonBlastClass *>::RemoveItem(int)
template bool DynamicVectorClass<IonBlastClass *>::RemoveItem(int);

#include "runtime/vectorclass.h"

// The vector functions the executable holds for IonBlastClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x53DD00 VectorClass<IonBlastClass *>::~VectorClass() (deleting)
// gamemd 0x53DD50 DynamicVectorClass<IonBlastClass *>::~DynamicVectorClass() (deleting)
template VectorClass<IonBlastClass *>::~VectorClass();
// gamemd 0x53DAA0 VectorClass<IonBlastClass *>::operator==(VectorClass<IonBlastClass *> const &) const
template bool VectorClass<IonBlastClass *>::operator==(VectorClass<IonBlastClass *> const &) const;
// gamemd 0x53DBC0 VectorClass<IonBlastClass *>::FindItemIndex(IonBlastClass * const &) const
template int VectorClass<IonBlastClass *>::FindItemIndex(IonBlastClass * const &) const;
// gamemd 0x53DC00 VectorClass<IonBlastClass *>::GetItemIndex(IonBlastClass * const *) const
// gamemd 0x53DA70 VectorClass<IonBlastClass *>::GetItemIndex(IonBlastClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<IonBlastClass *>::GetItemIndex(IonBlastClass * const *) const;
// gamemd 0x53DA90 VectorClass<IonBlastClass *>::GetItem(int) const
template IonBlastClass * VectorClass<IonBlastClass *>::GetItem(int) const;
