#include "radsite/radsiteclass.h"

#include "types/technotypeclass.h"

#include "rules/rulesclass.h"

// gamemd 0x65B4C0 RadSiteClass::SetBaseCell(CellStruct const * cell)
void RadSiteClass::SetBaseCell(CellStruct const * cell)
{
	BaseCell = *cell;
}

// gamemd 0x65B4D0 RadSiteClass::SetSpread(int spread)
void RadSiteClass::SetSpread(int spread)
{
	Spread = spread;
	SpreadInLeptons = spread * 256 + 128;
}

// gamemd 0x65B4F0 RadSiteClass::SetRadLevel(int level)
void RadSiteClass::SetRadLevel(int level)
{
	RadLevel = level;
	int duration = RulesClass::Instance->RadDurationMultiple * level;
	RadDuration = duration;
	RadTimeLeft = duration;
}

// gamemd 0x65B510 RadSiteClass::GetRadLevel() const
int RadSiteClass::GetRadLevel() const
{
	if (RadDuration < 1) {
		return 0;
	}
	// The product can overflow for large levels and durations; kept as the
	// original's 32-bit arithmetic.
	return (RadTimeLeft * RadLevel) / RadDuration;
}

// gamemd 0x65B4B0 RadSiteClass::GetSpread()
int RadSiteClass::GetSpread() const
{
	return Spread;
}

#include "game/globals.h"

DynamicVectorClass<RadSiteClass *> RadSiteClass::Array;

// gamemd 0x65B1E0 RadSiteClass::RadSiteClass()
RadSiteClass::RadSiteClass()
	: AbstractClass()
{
	LightSource = nullptr;
	RadLevelTimer.StartTime = Unsorted::CurrentFrame;
	RadLevelTimer.TimeLeft = 0;
	RadLightTimer.TimeLeft = 0;
	RadLightTimer.StartTime = Unsorted::CurrentFrame;
	BaseCell = CellStruct{0, 0};
	Spread = 0;
	SpreadInLeptons = 0;
	RadLevel = 0;
	LevelSteps = 0;
	Intensity = 0;
	// Tint (+0x58..+0x63) is not written.
	IntensitySteps = 0;
	IntensityDecrement = 0;
	RadDuration = 0;
	RadTimeLeft = 0;
	// The original stores the four vtable pointers and appends to Array
	// with DynamicVectorClass::AddItem inlined.
	Array.AddItem(this);
}

// gamemd 0x65B470 RadSiteClass::GetClassID(ClassID *) const
long RadSiteClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x4104D740, 0x11D3D507, 0xA000388C, 0x44BE33C9.
	*id = ClassID{0x4104D740, 0xD507, 0x11D3, {0x8C, 0x38, 0x00, 0xA0, 0xC9, 0x33, 0xBE, 0x44}};
	return 0;
}

// gamemd 0x65B3B0 RadSiteClass::ComputeCRC(CRCEngine &) const
void RadSiteClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc);
}

#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"

namespace {

// The body the four functions below share (inlined in each): the share of
// the site's level that reaches the cell at `cell`. The two cells are asked
// for their coordinates (slot 18), the base cell first; the distance is
// truncated; the share is (spread - distance) / spread * level, in that
// order, each step chopped as the x87 does.
double ShareAt(RadSiteClass const & site, CellStruct const & cell)
{
	CellClass * base = MapClass::Instance.GetCellAt(site.BaseCell);
	CellClass * other = MapClass::Instance.GetCellAt(cell);
	CoordStruct from{};
	base->GetCoords(&from);
	CoordStruct to{};
	other->GetCoords(&to);
	double const dx = static_cast<double>(from.X - to.X);
	double const dy = static_cast<double>(from.Y - to.Y);
	double const dz = static_cast<double>(from.Z - to.Z);
	int const distance = FPU::Ftol(Math::sqrt(dx * dx + dz * dz + dy * dy));
	int const spread = site.SpreadInLeptons;
	if (distance > spread) {
		return 0.0;
	}
	return FPU::Chop_Multiply(
		FPU::Chop_Divide(static_cast<double>(spread - distance), static_cast<double>(spread)),
		static_cast<double>(site.RadLevel));
}

} // namespace

// gamemd 0x65B8F0 RadSiteClass::GetRadLevelAt(CellStruct*)
double RadSiteClass::GetRadLevelAt(CellStruct const * cell) const
{
	return ShareAt(*this, *cell);
}

// gamemd 0x65B9C0 RadSiteClass::Radiate()
// Rows first (y outside, x inside), from BaseCell - Spread to BaseCell +
// Spread inclusive; the counters are ints, cut to shorts for the cell.
void RadSiteClass::Radiate()
{
	int const firstX = BaseCell.X - Spread;
	int const endX = firstX + 1 + Spread * 2;
	int const firstY = BaseCell.Y - Spread;
	int const endY = firstY + 1 + Spread * 2;
	for (int y = firstY; y < endY; ++y) {
		for (int x = firstX; x < endX; ++x) {
			CellStruct const cell{static_cast<short>(x), static_cast<short>(y)};
			double const amount = ShareAt(*this, cell);
			MapClass::Instance.GetCellAt(cell)->RadLevel_Increase(amount);
		}
	}
}

// gamemd 0x65BB50 RadSiteClass::Deactivate()
// RadTimeLeft / RadLevelDelay is an integer division done once before the
// loops, also for a site without cells; a zero [Radiation] RadLevelDelay
// faults in the original (division by zero) and counts as no steps left
// here.
void RadSiteClass::Deactivate()
{
	int const delay = RulesClass::Instance->RadLevelDelay;
	double const stepsLeft = static_cast<double>((delay != 0 ? RadTimeLeft / delay : 0) + 1);
	int const firstX = BaseCell.X - Spread;
	int const endX = firstX + 1 + Spread * 2;
	int const firstY = BaseCell.Y - Spread;
	int const endY = firstY + 1 + Spread * 2;
	for (int y = firstY; y < endY; ++y) {
		for (int x = firstX; x < endX; ++x) {
			CellStruct const cell{static_cast<short>(x), static_cast<short>(y)};
			double const share = ShareAt(*this, cell);
			double const amount = FPU::Chop_Multiply(
				FPU::Chop_Divide(share, static_cast<double>(LevelSteps)), stepsLeft);
			MapClass::Instance.GetCellAt(cell)->RadLevel_Decrease(amount);
		}
	}
}

// gamemd 0x65BD00 RadSiteClass::DecreaseRadiation()
void RadSiteClass::DecreaseRadiation()
{
	int const firstX = BaseCell.X - Spread;
	int const endX = firstX + 1 + Spread * 2;
	int const firstY = BaseCell.Y - Spread;
	int const endY = firstY + 1 + Spread * 2;
	for (int y = firstY; y < endY; ++y) {
		for (int x = firstX; x < endX; ++x) {
			CellStruct const cell{static_cast<short>(x), static_cast<short>(y)};
			double const share = ShareAt(*this, cell);
			MapClass::Instance.GetCellAt(cell)->RadLevel_Decrease(
				FPU::Chop_Divide(share, static_cast<double>(LevelSteps)));
		}
	}
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for RadSiteClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x65C1B0 VectorClass<RadSiteClass *>::~VectorClass() (deleting)
// gamemd 0x65C200 DynamicVectorClass<RadSiteClass *>::~DynamicVectorClass() (deleting)
template VectorClass<RadSiteClass *>::~VectorClass();
// gamemd 0x65BF50 VectorClass<RadSiteClass *>::operator==(VectorClass<RadSiteClass *> const &) const
template bool VectorClass<RadSiteClass *>::operator==(VectorClass<RadSiteClass *> const &) const;
// gamemd 0x65BF90 VectorClass<RadSiteClass *>::SetCapacity(int, RadSiteClass * *)
template bool VectorClass<RadSiteClass *>::SetCapacity(int, RadSiteClass * *);
// gamemd 0x65C0D0 DynamicVectorClass<RadSiteClass *>::SetCapacity(int, RadSiteClass * *)
template bool DynamicVectorClass<RadSiteClass *>::SetCapacity(int, RadSiteClass * *);
// gamemd 0x65C040 VectorClass<RadSiteClass *>::Clear()
template void VectorClass<RadSiteClass *>::Clear();
// gamemd 0x65BEF0 DynamicVectorClass<RadSiteClass *>::Clear()
template void DynamicVectorClass<RadSiteClass *>::Clear();
// gamemd 0x65C070 VectorClass<RadSiteClass *>::FindItemIndex(RadSiteClass * const &) const
template int VectorClass<RadSiteClass *>::FindItemIndex(RadSiteClass * const &) const;
// gamemd 0x65C180 DynamicVectorClass<RadSiteClass *>::FindItemIndex(RadSiteClass * const &) const
template int DynamicVectorClass<RadSiteClass *>::FindItemIndex(RadSiteClass * const &) const;
// gamemd 0x65C0B0 VectorClass<RadSiteClass *>::GetItemIndex(RadSiteClass * const *) const
// gamemd 0x65BF20 VectorClass<RadSiteClass *>::GetItemIndex(RadSiteClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<RadSiteClass *>::GetItemIndex(RadSiteClass * const *) const;
// gamemd 0x65BF40 VectorClass<RadSiteClass *>::GetItem(int) const
template RadSiteClass * VectorClass<RadSiteClass *>::GetItem(int) const;

// gamemd 0x65B450 RadSiteClass::Save(IStream *, BOOL)
long RadSiteClass::Save(IStream * stream, int clearDirty)
{
	return Internal_Save(stream, clearDirty); // 0x410320
}
