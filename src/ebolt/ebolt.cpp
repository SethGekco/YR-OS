#include "ebolt/ebolt.h"

// gamemd 0x4C1E10 EBolt::EBolt()
EBolt::EBolt()
	: Point1(0, 0, 0)
	, Point2(0, 0, 0)
	, unknown_18(0)
	, Random(0)
	, Owner(nullptr)
	, WeaponSlot(0)
	, Lifetime(0x10000)
	, AlternateColor(false)
{
}

#include "game/initialvalues.h"
#include "library/delta2.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma11.h"
#include "particle/particlesystemclass.h"
#include "library/alpha5.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "runtime/gamenew.h"
#include "runtime/randomizer.h"
#include "unit/unitclass.h"

// gamemd 0x4C2A60 EBolt::Fire(CoordStruct, CoordStruct, DWORD)
void EBolt::Fire(CoordStruct from, CoordStruct to, int zAdjust)
{
	Point1 = from;          // +0x00
	Point2 = to;            // +0x0C
	unknown_18 = zAdjust;   // +0x18
	Random = Randomizer::Global.RandomRanged(0, 0x100); // +0x1C; 0x65C7E0
	InitialValues::EBolt_Array.AddItem(this); // 0x8A0E88, inlined
	if constexpr (Library::Points) {
		// LIBRARY Gamma11 Bolt.ParticleSystem= (Ares 2.0): the weapon's
		// own sparks, or none.
		if (Library::Gamma11::Bolt_Sparks(this, to)) {
			return;
		}
	}
	// The spark system at the far end; the system is not kept. The zero
	// target coordinates are the CoordStruct at 0x8A0E50.
	GameNew<ParticleSystemClass>(RulesClass::Instance->DefaultSparkSystem, to, nullptr, nullptr, // +0x1020; 0x62DC50
		CoordStruct{0, 0, 0}, nullptr);
}

// gamemd 0x4C2BD0 EBolt::SetOwner(UnitClass*, int)
void EBolt::SetOwner(UnitClass * unit, int weaponSlot)
{
	// Only a live vehicle on the map (kind Unit through the vtable, IsAlive
	// set, not InLimbo) is taken as the owner.
	if (unit != nullptr) {
		if (unit->WhatAmI() == AbstractType::Unit && unit->IsAlive && !unit->InLimbo) {
			Owner = unit;
			WeaponSlot = weaponSlot;
		}
	}
}

// gamemd 0x4C1E50 EBolt::ClearOwner()
void EBolt::ClearOwner()
{
	if (Owner != nullptr) {
		Owner->ElectricBolt = nullptr;
		Owner = nullptr;
	}
}

// gamemd 0x4C2C10 EBolt::~EBolt()
EBolt::~EBolt()
{
	if constexpr (Library::Points) {
		// LIBRARY Alpha5 EBoltColor (1.08): its colours go with it.
		Library::Alpha5::Forget_Bolt(this);
		// LIBRARY Delta2 Bolt.Disable1= to 3= (Phobos 0.2).
		Library::Delta2::Forget_Bolt(this);
		// LIBRARY Delta4 Bolt.Arcs= (Phobos 0.4).
		Library::Delta4::Forget_Bolt_Arcs(this);
		// LIBRARY Delta4 (Phobos 0.4): a vehicle's second bolt lets go of
		// it alone.
		Library::Delta4::Bolt_Gone(this);
		// LIBRARY Delta6 Bolt.FollowFLH= (Phobos 0.5).
		Library::Delta6::Bolt_Gone(this);
	}
	if (Owner != nullptr) {
		Owner->ElectricBolt = nullptr;
		Owner = nullptr;
	}
}

// gamemd 0x4C2B40 EBolt::GetSourceCoords(CoordStruct*)
CoordStruct * EBolt::GetSourceCoords(CoordStruct * result) const
{
	if (Owner != nullptr) {
		// GetFLH through the vtable (slot 44), over a zero base.
		CoordStruct flh;
		Owner->GetFLH(&flh, WeaponSlot, CoordStruct{0, 0, 0});
		*result = flh;
		return result;
	}
	// The CoordStruct at 0x8A0E50, storage only compared against, so zero.
	*result = CoordStruct{0, 0, 0};
	return result;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for EBolt *: each is a template
// body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4C2F00 VectorClass<EBolt *>::~VectorClass() (deleting)
// gamemd 0x4C2F50 DynamicVectorClass<EBolt *>::~DynamicVectorClass() (deleting)
template VectorClass<EBolt *>::~VectorClass();
// gamemd 0x4C2CA0 VectorClass<EBolt *>::operator==(VectorClass<EBolt *> const &) const
template bool VectorClass<EBolt *>::operator==(VectorClass<EBolt *> const &) const;
// gamemd 0x4C2CE0 VectorClass<EBolt *>::SetCapacity(int, EBolt * *)
template bool VectorClass<EBolt *>::SetCapacity(int, EBolt * *);
// gamemd 0x4C2E20 DynamicVectorClass<EBolt *>::SetCapacity(int, EBolt * *)
template bool DynamicVectorClass<EBolt *>::SetCapacity(int, EBolt * *);
// gamemd 0x4C2D90 VectorClass<EBolt *>::Clear()
template void VectorClass<EBolt *>::Clear();
// gamemd 0x4C2C40 DynamicVectorClass<EBolt *>::Clear()
template void DynamicVectorClass<EBolt *>::Clear();
// gamemd 0x4C2DC0 VectorClass<EBolt *>::FindItemIndex(EBolt * const &) const
template int VectorClass<EBolt *>::FindItemIndex(EBolt * const &) const;
// gamemd 0x4C2ED0 DynamicVectorClass<EBolt *>::FindItemIndex(EBolt * const &) const
template int DynamicVectorClass<EBolt *>::FindItemIndex(EBolt * const &) const;
// gamemd 0x4C2E00 VectorClass<EBolt *>::GetItemIndex(EBolt * const *) const
// gamemd 0x4C2C70 VectorClass<EBolt *>::GetItemIndex(EBolt * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<EBolt *>::GetItemIndex(EBolt * const *) const;
// gamemd 0x4C2C90 VectorClass<EBolt *>::GetItem(int) const
template EBolt * VectorClass<EBolt *>::GetItem(int) const;

#include "convert/convertclass.h"
#include "drawing/clip.h"
#include "graphics/surface.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "tactical/tacticalclass.h"
#include "ui/shapebuttonclass.h"

namespace {

// One part of the bolt left to draw: its two ends, each three points (the
// bolt's middle line, then its two side lines), the end toward the source
// first, with the length, the spread and the depth lift of each end. The
// executable keeps eight on the stack, 0x58 bytes each (built with
// 0x4068F0).
struct BoltPart
{
	CoordStruct Back[3];  // +0x00
	CoordStruct Front[3]; // +0x24
	int Length;           // +0x48
	int Spread;           // +0x4C
	int BackLift;         // +0x50
	int FrontLift;        // +0x54
};

// The display palette's colour `index` (PALETTE_PAL, 0x87F6C4): a byte of
// PaletteData on an 8-bit palette (BytesPerPixel 1), else a word.
unsigned PaletteColor(int index)
{
	ConvertClass const * const palette = ShapeButtonClass::PalettePal;
	if (palette->BytesPerPixel == 1) { // +0x04
		return static_cast<unsigned char const *>(palette->PaletteData)[index]; // +0x174
	}
	return static_cast<unsigned short const *>(palette->PaletteData)[index];
}

// A line of the bolt: EBolt::Draw_Line (0x4C1E70), which Draw has in line.
void DrawBoltLine(CoordStruct const & back, CoordStruct const & front, int backLift, int frontLift, int colorIndex)
{
	EBolt::Draw_Line(back, front, colorIndex, backLift, frontLift);
}

} // namespace

// gamemd 0x4C1E70 EBolt::Draw_Line(CoordStruct, CoordStruct, int, int, int) (?)
void EBolt::Draw_Line(CoordStruct from, CoordStruct to, int colorIndex, int fromLift, int toLift)
{
	Point2D fromPoint{};
	Point2D toPoint{};
	TacticalClass::Instance->CoordsToClient(&from, &fromPoint); // 0x887324; 0x6D2140
	TacticalClass::Instance->CoordsToClient(&to, &toPoint);
	int const fromDepth = fromLift - TacticalClass::AdjustForZ(from.Z) - 2; // 0x6D20E0
	int const toDepth = toLift - TacticalClass::AdjustForZ(to.Z) - 2;
	unsigned const color = PaletteColor(colorIndex); // 0x87F6C4
	DSurface::Composite->DrawLineColor_AZ(&DSurface::ViewBounds, &fromPoint, &toPoint, color, // 0x88731C, slot 13; 0x886FA0
		static_cast<unsigned>(fromDepth), static_cast<unsigned>(toDepth), false);
}

namespace {

// LIBRARY Alpha5 EBoltColor (1.08): a line of `bolt` (0 the first side
// line, 1 the middle, 2 the second side line) in its weapon's colour for
// it, as Draw_Line draws; else Draw_Line in `colorIndex`.
void DrawBoltLineOf(EBolt const * bolt, int line, CoordStruct const & back, CoordStruct const & front, int backLift,
	int frontLift, int colorIndex)
{
	if constexpr (Library::Points) {
		// LIBRARY Delta2 Bolt.Disable1= to 3= (Phobos 0.2): a line not drawn.
		if (Library::Delta2::Bolt_Line_Off(bolt, line)) {
			return;
		}
		unsigned color = 0;
		if (Library::Alpha5::Bolt_Color(bolt, line, &color)) {
			CoordStruct from = back;
			CoordStruct to = front;
			Point2D fromPoint{};
			Point2D toPoint{};
			TacticalClass::Instance->CoordsToClient(&from, &fromPoint);
			TacticalClass::Instance->CoordsToClient(&to, &toPoint);
			int const fromDepth = backLift - TacticalClass::AdjustForZ(from.Z) - 2;
			int const toDepth = frontLift - TacticalClass::AdjustForZ(to.Z) - 2;
			DSurface::Composite->DrawLineColor_AZ(&DSurface::ViewBounds, &fromPoint, &toPoint, color,
				static_cast<unsigned>(fromDepth), static_cast<unsigned>(toDepth), false);
			return;
		}
	}
	EBolt::Draw_Line(back, front, colorIndex, backLift, frontLift);
}

} // namespace

// gamemd 0x4C1F20 EBolt::Draw(CoordStruct, CoordStruct, int) (?)
void EBolt::Draw(CoordStruct from, CoordStruct to, int colorIndex)
{
	// The length of the bolt (0x41C230 makes the difference), the table
	// root (0x4CAC40) truncated (0x7C5F00); the squares and their sum are
	// exact for any distance on a map.
	CoordStruct const span{from.X - to.X, from.Y - to.Y, from.Z - to.Z};
	double const spanX = span.X;
	double const spanY = span.Y;
	double const spanZ = span.Z;
	int length = FPU::Ftol(Math::sqrt(FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(spanX, spanX),
		FPU::Chop_Multiply(spanZ, spanZ)), FPU::Chop_Multiply(spanY, spanY))));
	if (length == 0) {
		return;
	}
	// Past `bend` (102/256 of the length) the side lines start near the
	// middle line's new point; the spread is 23/256 of the length.
	int const bend = length * 102 >> 8;
	int spread = length * 23 >> 8;

	// The front starts at `to` (lift 0), the back at `from` (lift
	// unknown_18). Each step puts a point halfway, moves it, keeps the half
	// toward `to` for later and goes on toward `from`, until the part is
	// 64 leptons or shorter or eight halves are kept; the part is drawn,
	// and the last half kept is taken up again.
	CoordStruct front[3] = {to, to, to};
	CoordStruct back[3] = {from, from, from};
	int frontLift = 0;
	int backLift = unknown_18; // +0x18
	// LIBRARY Delta4 Bolt.Arcs= (Phobos 0.4): up to 32 parts.
	BoltPart kept[Library::Points ? 32 : 8];
	int keptCount = 0;
	bool firstStep = true;
	for (;;) {
		while (length > 0x40 && keptCount < (Library::Points ? Library::Delta4::Bolt_Arcs(this) : 8)) {
			CoordStruct middle[3];
			for (int i = 0; i < 3; ++i) {
				middle[i].X = (front[i].X + back[i].X) >> 1;
				middle[i].Y = (front[i].Y + back[i].Y) >> 1;
				middle[i].Z = (front[i].Z + back[i].Z) >> 1;
			}
			// The first point only: six waves, the sine (0x4CACB0) of
			// Random * pi / (7 + i) times the spread, truncated, move all
			// three points; their height also rises by the spread.
			if (firstStep) {
				firstStep = false;
				double const reach = spread;
				int wave[6];
				for (int i = 0; i < 6; ++i) {
					double const angle = FPU::Chop_Divide(FPU::Chop_Multiply(static_cast<double>(Random), // +0x1C
						0x1.921fb54442d18p+1), static_cast<double>(i + 7)); // pi, 0x7E44D0
					wave[i] = FPU::Ftol(FPU::Chop_Multiply(Math::sin(angle), reach)); // 0x7C5F00
				}
				int const rise = (wave[4] + spread * 2 + wave[2]) >> 1;
				for (CoordStruct & point : middle) {
					point.X += wave[3] + wave[0];
					point.Y += wave[5] + wave[1];
					point.Z += rise;
				}
			}
			// The middle line's point moves by up to the spread (on a part
			// of 128 leptons or less, by -2, 0 or 2 times it), X, Y, then Z
			// (Randomizer::Global, 0x886B88; 0x65C7E0).
			Randomizer & random = Randomizer::Global;
			if (length <= 0x80) {
				middle[0].X += random.RandomRanged(-1, 1) * spread * 2;
				middle[0].Y += random.RandomRanged(-1, 1) * spread * 2;
				middle[0].Z += random.RandomRanged(-1, 1) * spread * 2;
			} else {
				middle[0].X += random.RandomRanged(-spread, spread);
				middle[0].Y += random.RandomRanged(-spread, spread);
				middle[0].Z += random.RandomRanged(-spread, spread);
			}
			// The side lines' points: past the bend, the middle line's point
			// moved by half a draw each (shifted, so toward minus infinity);
			// otherwise their own points moved by a draw.
			for (int side = 1; side < 3; ++side) {
				if (length > bend) {
					middle[side].X = middle[0].X + (random.RandomRanged(-spread, spread) >> 1);
					middle[side].Y = middle[0].Y + (random.RandomRanged(-spread, spread) >> 1);
					middle[side].Z = middle[0].Z + (random.RandomRanged(-spread, spread) >> 1);
				} else {
					middle[side].X += random.RandomRanged(-spread, spread);
					middle[side].Y += random.RandomRanged(-spread, spread);
					middle[side].Z += random.RandomRanged(-spread, spread);
				}
			}
			int const middleLift = (frontLift + backLift) >> 1;
			length >>= 1;
			spread >>= 1;
			BoltPart & part = kept[keptCount];
			for (int i = 0; i < 3; ++i) {
				part.Back[i] = middle[i];
				part.Front[i] = front[i];
			}
			part.Length = length;
			part.Spread = spread;
			part.BackLift = middleLift;
			part.FrontLift = frontLift;
			++keptCount;
			for (int i = 0; i < 3; ++i) {
				front[i] = middle[i];
			}
			frontLift = middleLift;
		}

		// The two side lines in the colour asked for, then the middle line
		// in colour 15.
		if constexpr (Library::Points) {
			// LIBRARY Alpha5 EBoltColor (1.08): the weapon's own colours.
			DrawBoltLineOf(this, 0, back[1], front[1], backLift, frontLift, colorIndex);
			DrawBoltLineOf(this, 2, back[2], front[2], backLift, frontLift, colorIndex);
			DrawBoltLineOf(this, 1, back[0], front[0], backLift, frontLift, 15);
		} else {
			DrawBoltLine(back[1], front[1], backLift, frontLift, colorIndex);
			DrawBoltLine(back[2], front[2], backLift, frontLift, colorIndex);
			DrawBoltLine(back[0], front[0], backLift, frontLift, 15);
		}

		if (--keptCount < 0) {
			return;
		}
		BoltPart const & part = kept[keptCount];
		for (int i = 0; i < 3; ++i) {
			front[i] = part.Front[i];
			back[i] = part.Back[i];
		}
		length = part.Length;
		spread = part.Spread;
		backLift = part.BackLift;
		frontLift = part.FrontLift;
	}
}

// gamemd 0x4C2790 EBolt::Draw_And_Fade() (?)
void EBolt::Draw_And_Fade()
{
	if (Lifetime != 0) { // +0x28
		Point2D start{};
		Point2D end{};
		TacticalClass::Instance->CoordsToClient(&Point1, &start); // 0x887324; 0x6D2140
		TacticalClass::Instance->CoordsToClient(&Point2, &end);
		if (Line_In_Bounds(&start, &end, &DSurface::ViewBounds)) { // 0x7BC2B0; 0x886FA0
			Draw(Point1, Point2, AlternateColor ? 5 : 10); // 0x4C1F20; +0x2C
		}
		++Random; // +0x1C
	}
	Lifetime >>= 1;
}

// gamemd 0x4C2830 EBolt::DrawAll()
void EBolt::DrawAll()
{
	DynamicVectorClass<EBolt *> & bolts = InitialValues::EBolt_Array; // 0x8A0E88
	for (int i = bolts.Count - 1; i >= 0; --i) { // +0x10
		EBolt * bolt = bolts.Items[i];
		if (bolt->Owner != nullptr) { // +0x20
			CoordStruct flh;
			CoordStruct const & where = *bolt->Owner->GetFLH(&flh, bolt->WeaponSlot, CoordStruct{0, 0, 0}); // slot 44 (+0xB0); +0x24
			// Compared with the CoordStruct at 0x8A0E50 (zero).
			if (where.X != 0 || where.Y != 0 || where.Z != 0) {
				bolt->Point1 = where;
			}
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta6 Bolt.FollowFLH= (Phobos 0.5): a firer that is
			// not a vehicle.
			CoordStruct where;
			if (bolt->Owner == nullptr && Library::Delta6::Bolt_Source(bolt, &where)) {
				bolt->Point1 = where;
			}
		}
		bolt->Draw_And_Fade(); // 0x4C2790, in line
		if (bolt->Lifetime == 0) {
			// RemoveItem in line after FindItemIndex (slot 4), then the
			// destructor in line (ClearOwner) and the free.
			int const index = bolts.FindItemIndex(bolt);
			if (index != -1 && index < bolts.Count) {
				bolts.RemoveItem(index);
			}
			delete bolt;
		}
	}
}

// gamemd 0x4C29E0 EBolt::DeleteAll()
void EBolt::DeleteAll()
{
	DynamicVectorClass<EBolt *> & bolts = InitialValues::EBolt_Array; // 0x8A0E88
	for (int i = 0; i < bolts.Count; ++i) {
		delete bolts.Items[i]; // the destructor (ClearOwner) in line; a null entry is passed over
	}
	bolts.DynamicVectorClass<EBolt *>::Clear(); // in line: Count 0, the storage freed when owned
}
