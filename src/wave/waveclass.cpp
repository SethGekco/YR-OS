#include "wave/waveclass.h"

#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "game/globals.h"
#include "layer/logicclass.h"
#include "library/beta2.h"
#include "library/delta4.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "platform/com.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "saveload/classids.h"
#include "swizzle/swizzlemanagerclass.h"
#include "tactical/screendirection.h"
#include "techno/technoclass.h"
#include "trigger/triggerimage.h"
#include "types/savedlists.h"

#include <cstdint>
#include <new>

// gamemd 0x4E67E0 WaveClass::Array initializer (?)
// gamemd 0x4E6820 WaveClass::Array exit routine (?)
DynamicVectorClass<WaveClass *> WaveClass::Array; // 0xA8EC38

bool WaveClass::TablesMade = false;               // 0xB725CC
short WaveClass::DistanceTable[300][300] = {};    // 0xB4669C
short WaveClass::SineTable[500] = {};             // 0xB46254
short WaveClass::SlowSineTable[496] = {};         // 0xB45E68
int WaveClass::RadiusTable[13] = {};              // 0xB46648

namespace {

// sin(i * step) * 12 + 0.49 on the x87 (0x7ED8D8, 0x7EDB10), truncated
// to a short (_ftol, mov %ax).
short Wobble(int i, double step)
{
	double const angle = FPU::Chop_Multiply(static_cast<double>(i), step);
	return static_cast<short>(FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::sin(angle), 12.0), 0.49)));
}

} // namespace

// gamemd 0x75F020 WaveClass::MakeTables() (?)
void WaveClass::MakeTables()
{
	TablesMade = true;
	for (int y = 0; y < 300; ++y) {
		for (int x = 0; x < 300; ++x) {
			// imul / add in 32 bits, then fild: exact.
			DistanceTable[y][x] = static_cast<short>(FPU::Ftol(Math::sqrt(static_cast<double>(x * x + y * y)))); // 0x4CAC40
		}
	}
	for (int i = 0; i < 500; ++i) {
		SineTable[i] = Wobble(i, 0.125); // 0x7F6DE0
	}
	for (int i = 0; i < 496; ++i) {
		SlowSineTable[i] = Wobble(i, 0.1); // 0x7E3860
	}
	for (int i = 0; i < 13; ++i) {
		RadiusTable[i] = 110 + 8 * i; // 0x6E, step 8, below 0xD6
	}
}

namespace {

// The cell list's construction as both constructors have it inlined: five
// raw slots of the game's allocator (operator new(0x14), no element
// constructors), owned, growing by ten, none used.
void ReserveCells(DynamicVectorClass<CellClass *> & cells)
{
	cells.Items = static_cast<CellClass **>(::operator new(5 * sizeof(CellClass *), std::nothrow));
	cells.Capacity = 5;
	cells.IsAllocated = true;
	cells.CapacityIncrement = 10;
	cells.Count = 0;
}

} // namespace

// gamemd 0x75EBE0 WaveClass::WaveClass()
WaveClass::WaveClass()
{
	// ObjectClass::ObjectClass (0x5F3900), then the fields (their
	// initializers), the facing (0x4C91C0) and the cell list.
	ReserveCells(Cells);
	WaveClass * const self = this;
	Array.AddItem(self); // inlined; a full array that cannot grow leaves it out
	if (!TablesMade) {   // 0xB725CC
		MakeTables();    // 0x75F020
	}
}

// gamemd 0x75E950 WaveClass::WaveClass(CoordStruct const &, CoordStruct const &, TechnoClass *, WaveType, AbstractClass *)
WaveClass::WaveClass(CoordStruct const & from, CoordStruct const & to, TechnoClass * owner, WaveType type,
	AbstractClass * target)
	: Target(target)  // +0xAC
	, Type(type)      // +0xB0
	, Owner(owner)    // +0x1D4
{
	ReserveCells(Cells);
	// imul / add in 32 bits (wrapping), fild, then the root (0x4CAC40)
	// against 240.0 (0x7E5F78).
	unsigned const dx = static_cast<unsigned>(from.X) - static_cast<unsigned>(to.X);
	unsigned const dy = static_cast<unsigned>(from.Y) - static_cast<unsigned>(to.Y);
	int const squared = static_cast<int>(dy * dy + dx * dx);
	if (Math::sqrt(static_cast<double>(squared)) < 240.0) {
		ObjectClass::UnInit(); // 0x5F65F0, called directly
		return;
	}
	Create_ID(); // 0x410230
	WaveClass * const self = this;
	Array.AddItem(self); // inlined
	if (!TablesMade) {
		MakeTables();
	}
	if (Type == WaveType::Magnetron) {
		Draw_Magnetic(from, to);    // 0x762070
	} else {
		Draw_NonMagnetic(from, to); // 0x761640
	}
	PointData2_Pointer = nullptr; // +0x1A8
	FacingIndex = ScreenDirection8(&WaveStartMiddle, &WaveEndSide2); // 0x75F230; +0x1CC, +0xCC, +0xE4
	WaveClass::Unlimbo(LimboCoords, static_cast<DirType>(0)); // 0x75F8B0, called directly; +0xB4
	if (Type == WaveType::BigLaser || Type == WaveType::Laser) {
		MatrixScale1 = 1.0; // +0x138
		LaserEC = 160;      // +0x1D0
		PointData_Pointer[0] = WaveEndSide1;  // +0x14C; +0xDC
		PointData_Pointer[1] = WaveEndMiddle; // +0xD4
		PointData_Pointer[2] = WaveEndSide2;  // +0xE4
	}
	Update_Wave(); // 0x762AF0
}


// gamemd 0x75ED30 WaveClass::~WaveClass()
// gamemd 0x763200 WaveClass::~WaveClass() (deleting)
WaveClass::~WaveClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true);
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 (Ares 0.1): its weapon forgotten.
		Library::Gamma1::Forget_Wave(this);
	}
	// DynamicVectorClass::RemoveItem inlined after the search (slot 4).
	WaveClass * const self = this;
	int const index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	Cells.Clear(); // slot 3
	// Cells' destructor (inlined in the original), then
	// ObjectClass::~ObjectClass (0x5F3B80).
}

// gamemd 0x75F840 WaveClass::GetClassID(CLSID *) const
long OPENYR_SYSTEM_CALL WaveClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 0E272DCD, 11D19C0F, A00009B7, D1AFDD24.
	*id = ClassIds::Wave;
	return 0;
}

// The cell list's constructor Load calls (objdump compared with the
// reference: only the vtables and jump targets differ).
// gamemd 0x7632D0 DynamicVectorClass<CellClass *>::DynamicVectorClass(int, CellClass * *) (as 0x477DB0)
template DynamicVectorClass<CellClass *>::DynamicVectorClass(int, CellClass * *);

// gamemd 0x75F650 WaveClass::Load(IStream *)
long OPENYR_SYSTEM_CALL WaveClass::Load(IStream * stream)
{
	long result = ObjectClass::Load(stream); // 0x5F5E80
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructor over the loaded image: ObjectClass's
	// (0x5F3B50: nothing to do here), the two point pointers cleared, the
	// facing made again (FacingClass(), 0x4C91C0, which does not write the
	// timer's clock word: kept), Cells made again (DynamicVectorClass(0,
	// null), 0x7632D0: no storage, growth 10; storage it held before the
	// load is lost, see FIX SavedListLoadLeak in SavedLists::Reset), then
	// the four vtable words.
	PointData_Pointer = nullptr;  // +0x14C
	PointData2_Pointer = nullptr; // +0x1A8
	int const clock = Facing.RotationTimer.Clock;
	new (&Facing) FacingClass(); // +0x1D8
	Facing.RotationTimer.Clock = clock;
	SavedLists::Reset(Cells); // +0x1F0; 0x7632D0 with 0 and null
	// The points a magnetron's beam is drawn from, else the sonic ones.
	PointData_Pointer = Type == WaveType::Magnetron ? MagPoints : SonicPoints; // +0xB0; +0x180, +0x150
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Target)); // 0x6CF240 on 0xB0C110; +0xAC
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Owner));  // +0x1D4
	// The count, then that many cell pointers (their 32-bit ids), each
	// appended (AddItem, in line); a failed read is the answer at once.
	unsigned char word[4] = {};
	result = stream->Read(word, 4, nullptr); // slot +0x0C
	if (static_cast<int>(result) < 0) {
		return result;
	}
	int const count = static_cast<int>(TriggerImage::Get32(word, 0));
	for (int i = 0; i < count; ++i) {
		unsigned char item[4] = {};
		result = stream->Read(item, 4, nullptr);
		if (static_cast<int>(result) < 0) {
			return result;
		}
		Cells.AddItem(TriggerImage::FromId<CellClass>(TriggerImage::Get32(item, 0)));
	}
	// Each of the `count` slots to the swizzle manager, whether the list
	// took that many or not (it takes all of them unless it cannot grow).
	for (int i = 0; i < count; ++i) {
		if constexpr (Fixes::Enabled) {
			// FIX WaveLoadCellBound: the executable swizzles `count` slots
			// even when the list could not grow to hold them (past its
			// storage); only the cells it took here.
			if (i >= Cells.Count) {
				break;
			}
		}
		SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Cells.Items[i])); // +0x1F4
	}
	return result;
}

// gamemd 0x75F7D0 WaveClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL WaveClass::Save(IStream * stream, int clearDirty)
{
	Internal_Save(stream, clearDirty); // 0x410320; the answer is dropped
	// The count, then every cell pointer: four bytes each (a pointer
	// travels as the low 32 bits of the host address). The stream is not
	// checked for null in the original; without one nothing is written
	// here and the answer is E_POINTER.
	if (stream == nullptr) {
		return static_cast<long>(static_cast<int>(0x80004003u));
	}
	int const count = Cells.Count; // +0x200
	long result = stream->Write(&count, 4, nullptr);
	if (static_cast<int>(result) >= 0) {
		for (int i = 0; i < count; ++i) {
			unsigned const id = static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(Cells.Items[i])); // +0x1F4
			result = stream->Write(&id, 4, nullptr);
			if (static_cast<int>(result) < 0) {
				break;
			}
		}
	}
	return result;
}

// gamemd 0x75F610 WaveClass::PointerExpired(AbstractClass *, bool)
void WaveClass::PointerExpired(AbstractClass * object, bool removed)
{
	ObjectClass::PointerExpired(object, removed); // 0x5F5230
	if (static_cast<AbstractClass *>(Owner) == object) { // +0x1D4
		Owner = nullptr;
	}
	if (Target == object) { // +0xAC
		Target = nullptr;
	}
}

// gamemd 0x75F980 WaveClass::Limbo()
bool WaveClass::Limbo()
{
	if (!Game::IsActive || InLimbo) { // 0xA8E9A0; +0x81
		return false;
	}
	Disappear(true);                        // slot 55
	Mark(MarkType::Up);                     // slot 73
	DisplayClass::Instance.Remove(this);    // 0x4A9770
	LogicClass::Instance.RemoveObject(this); // 0x55BAE0
	Undiscover();                           // slot 71
	InLimbo = true;
	NeedsRedraw = false; // +0x80
	return true;
}

// gamemd 0x75F8B0 WaveClass::Unlimbo(CoordStruct const &, DirType)
bool WaveClass::Unlimbo(CoordStruct const & coords, DirType facing)
{
	(void)facing;
	if (!Game::IsActive || !InLimbo || IsOnMap) { // +0x74
		return false;
	}
	if (Unsorted::ScenarioInit == 0) { // 0xA8E7AC
		CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y});
		if (IsCellOccupied(cell, static_cast<FacingType>(-1), coords.Z, nullptr, true) != 0) { // slot 107
			return false;
		}
	}
	InLimbo = false;
	NeedsRedraw = false;
	SetLocation(coords); // slot 109
	if (!Mark(MarkType::Down)) { // slot 73
		return false;
	}
	if (IsAlive) { // +0x90
		if (InWhichLayer() != Layer::None) { // slot 30
			DisplayClass::Instance.Submit(this); // 0x4A9720
		}
		LogicClass::Instance.AddObject(this, false); // 0x55BAA0
	}
	return true;
}

#include "drawing/drawing.h"
#include "graphics/surface.h"

namespace {

// One component of a 16-bit pixel as 8 bits, as the shaders take it apart:
// a 16-bit shift right by the component's left shift, then an 8-bit shift
// left by its right shift (the bits that pass 8 are lost). x86 shifts
// mask their count to five bits.
int Unpack8(unsigned short pixel, int shiftLeft, int shiftRight)
{
	unsigned const word = static_cast<unsigned>(pixel) >> (shiftLeft & 31);
	return static_cast<int>(static_cast<unsigned char>((word & 0xFFFFu) << (shiftRight & 31)));
}

// A component back into place: sar by its right shift, shl by its left.
int Pack8(int value, int shiftLeft, int shiftRight)
{
	return static_cast<int>(static_cast<unsigned>(value >> (shiftRight & 31)) << (shiftLeft & 31));
}

// The ripple's size at (x, y) of row `row`: `sine` at the distance plus
// the phase, made positive (cltd, xor, sub). DistanceTable is read as an
// unsigned word, row by row: an x past 299 reads on into the next row, as
// in the original.
int RippleSize(WaveClass const & wave, short const * sine, int x, int y, int row)
{
	int const offset = x - wave.WaveStartMiddle.X - y; // +0xCC
	int const across = offset < 0 ? -offset : offset;
	short const * const distances = &WaveClass::DistanceTable[0][0];
	unsigned const distance = static_cast<unsigned short>(distances[row * 300 + across]);
	int const size = sine[distance + static_cast<unsigned>(wave.WaveEC)]; // +0x130
	return size < 0 ? -size : size;
}

int Cut255(int value)
{
	return value > 0xFF ? 0xFF : value;
}

} // namespace

// gamemd 0x75EDF0 WaveClass::ShadeSonicPixel(int, int, int, unsigned short*) (?)
void WaveClass::ShadeSonicPixel(int x, int y, int row, unsigned short * pixel)
{
	// LIBRARY Delta4 (Phobos 0.4): inside the tables however long the
	// wave.
	int const size = (Library::Points && Library::Delta4::Sonic_Checked()) ? Library::Delta4::Sonic_Size(this, x, y, row)
		: RippleSize(*this, SineTable, x, y, row);
	int const raise = RadiusTable[size];
	unsigned short const source = pixel[ColorData[size]]; // +0x208
	int const red = Unpack8(source, Drawing::RedShiftLeft, Drawing::RedShiftRight);
	int const green = Unpack8(source, Drawing::GreenShiftLeft, Drawing::GreenShiftRight);
	int const blue = Unpack8(source, Drawing::BlueShiftLeft, Drawing::BlueShiftRight);
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 Wave.Color=, Wave.IsHouseColor= (Ares 0.1).
		if (Library::Gamma1::Wave_Tint() != nullptr) {
			int r = red;
			int g = green;
			int b = blue;
			Library::Gamma1::Tint_Ripple(raise, r, g, b);
			*pixel = static_cast<unsigned short>(Pack8(r, Drawing::RedShiftLeft, Drawing::RedShiftRight)
				| Pack8(g, Drawing::GreenShiftLeft, Drawing::GreenShiftRight)
				| Pack8(b, Drawing::BlueShiftLeft, Drawing::BlueShiftRight));
			return;
		}
	}
	int const greener = Cut255(green + ((green * raise) >> 8));
	int const bluer = Cut255(blue + ((blue * raise) >> 8));
	*pixel = static_cast<unsigned short>(Pack8(greener, Drawing::GreenShiftLeft, Drawing::GreenShiftRight)
		| Pack8(bluer, Drawing::BlueShiftLeft, Drawing::BlueShiftRight)
		| Pack8(red, Drawing::RedShiftLeft, Drawing::RedShiftRight));
}

// Not a game function: library Beta 2's custom beams (waveclass.h).
void WaveClass::ShadeBeamPixel(int x, int y, int row, unsigned short * pixel)
{
	int const size = RippleSize(*this, SineTable, x, y, row);
	int const raise = RadiusTable[size];
	unsigned short const source = pixel[ColorData[size]];
	int red = Unpack8(source, Drawing::RedShiftLeft, Drawing::RedShiftRight);
	int green = Unpack8(source, Drawing::GreenShiftLeft, Drawing::GreenShiftRight);
	int blue = Unpack8(source, Drawing::BlueShiftLeft, Drawing::BlueShiftRight);
	if constexpr (Library::Points) {
		int const value = Library::Beta2::Drawn_Beam();
		red = Library::Beta2::Beam_Channel(value, 0, red, raise);
		green = Library::Beta2::Beam_Channel(value, 1, green, raise);
		blue = Library::Beta2::Beam_Channel(value, 2, blue, raise);
	}
	*pixel = static_cast<unsigned short>(Pack8(red, Drawing::RedShiftLeft, Drawing::RedShiftRight)
		| Pack8(green, Drawing::GreenShiftLeft, Drawing::GreenShiftRight)
		| Pack8(blue, Drawing::BlueShiftLeft, Drawing::BlueShiftRight));
}

// gamemd 0x75EF30 WaveClass::TintPixel(unsigned short *, int) (?)
void WaveClass::TintPixel(unsigned short * pixel, int amount)
{
	unsigned short const source = *pixel;
	int const red = Unpack8(source, Drawing::RedShiftLeft, Drawing::RedShiftRight);       // 0x8A0DD0, 0x8A0DD4
	int const green = Unpack8(source, Drawing::GreenShiftLeft, Drawing::GreenShiftRight); // 0x8A0DE0, 0x8A0DE4
	int const blue = Unpack8(source, Drawing::BlueShiftLeft, Drawing::BlueShiftRight);    // 0x8A0DD8, 0x8A0DDC
	// shl 6 / sar 8 and lea, shl 5 / sar 8, wrapping as the registers do.
	int const redder = Cut255((static_cast<int>(static_cast<unsigned>(amount) << 6) >> 8) + red);
	int const bluer = Cut255((static_cast<int>(static_cast<unsigned>(amount) * 96u) >> 8) + blue);
	*pixel = static_cast<unsigned short>(Pack8(redder, Drawing::RedShiftLeft, Drawing::RedShiftRight)
		| Pack8(Cut255(green), Drawing::GreenShiftLeft, Drawing::GreenShiftRight)
		| Pack8(bluer, Drawing::BlueShiftLeft, Drawing::BlueShiftRight));
}

// gamemd 0x760190 WaveClass::ShadeMagneticPixel(int, int, int, unsigned short*) (?)
void WaveClass::ShadeMagneticPixel(int x, int y, int row, unsigned short * pixel)
{
	int size = RippleSize(*this, SlowSineTable, x, y, row);
	if (size >= 9) {
		size = 9;
	}
	int const raise = RadiusTable[size];
	unsigned short const source = pixel[ColorData[size]]; // +0x208
	int const red = Unpack8(source, Drawing::RedShiftLeft, Drawing::RedShiftRight);
	int const green = Unpack8(source, Drawing::GreenShiftLeft, Drawing::GreenShiftRight);
	int const blue = Unpack8(source, Drawing::BlueShiftLeft, Drawing::BlueShiftRight);
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 Wave.Color=, Wave.IsHouseColor= (Ares 0.1).
		if (Library::Gamma1::Wave_Tint() != nullptr) {
			int r = red;
			int g = green;
			int b = blue;
			Library::Gamma1::Tint_Ripple(raise, r, g, b);
			*pixel = static_cast<unsigned short>(Pack8(r, Drawing::RedShiftLeft, Drawing::RedShiftRight)
				| Pack8(g, Drawing::GreenShiftLeft, Drawing::GreenShiftRight)
				| Pack8(b, Drawing::BlueShiftLeft, Drawing::BlueShiftRight));
			return;
		}
	}
	int const bluer = Cut255(blue + ((blue * raise * 4) >> 8));
	int const redder = Cut255(red + (((raise / 2) * red) >> 8));
	*pixel = static_cast<unsigned short>(Pack8(redder, Drawing::RedShiftLeft, Drawing::RedShiftRight)
		| Pack8(bluer, Drawing::BlueShiftLeft, Drawing::BlueShiftRight)
		| Pack8(green, Drawing::GreenShiftLeft, Drawing::GreenShiftRight));
}

// gamemd 0x75F140 WaveClass::SetPixelOffsets() (?)
void WaveClass::SetPixelOffsets()
{
	int const pitch = DSurface::Temp->GetPitch() >> 1; // 0x887314; slot 29, sar
	PitchData[0] = -pitch;     // +0x1AC
	PitchData[1] = 1 - pitch;
	PitchData[3] = pitch + 1;
	PitchData[4] = pitch;
	PitchData[5] = pitch - 1;
	ColorData[0] = 0; // +0x208
	ColorData[1] = 0;
	PitchData[2] = 1;
	PitchData[6] = -1;
	PitchData[7] = -1 - pitch;
	int const step = PitchData[FacingIndex]; // +0x1CC
	for (int i = 2; i <= 6; ++i) {
		ColorData[i] = step;
	}
	for (int i = 7; i <= 9; ++i) {
		ColorData[i] = step * 2;
	}
	for (int i = 10; i <= 12; ++i) {
		ColorData[i] = step * 3;
	}
}

// gamemd 0x75F4C0 WaveClass::AddCell(CellStruct const&) (?)
void WaveClass::AddCell(CellStruct const & cell)
{
	CellClass * const found = MapClass::Instance.GetCellAt(cell); // 0x87F7E8; 0x5657A0
	if (Cells.FindItemIndex(found) != -1) { // slot 4
		return;
	}
	Cells.AddItem(found); // inlined in the original
}

// gamemd 0x75F5C0 LerpPoint(Point2D*, Point2D const*, Point2D const*, float) (?)
Point2D * LerpPoint(Point2D * result, Point2D const * from, Point2D const * to, float t)
{
	double const rest = FPU::Chop_Subtract(1.0, static_cast<double>(t)); // 0x7E1718, fsubr
	int const x = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(static_cast<double>(to->X), static_cast<double>(t)),
		FPU::Chop_Multiply(static_cast<double>(from->X), rest)));
	int const y = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(static_cast<double>(to->Y), static_cast<double>(t)),
		FPU::Chop_Multiply(static_cast<double>(from->Y), rest)));
	result->X = x;
	result->Y = y;
	return result;
}

#include "runtime/vectorclass.h"

// gamemd 0x763330 DynamicVectorClass<CellClass *>::AddItem(CellClass * const &)
template bool DynamicVectorClass<CellClass *>::AddItem(CellClass * const &);

// The vector functions the executable holds for WaveClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4EFC10 VectorClass<WaveClass *>::~VectorClass() (deleting)
// gamemd 0x4EFC60 DynamicVectorClass<WaveClass *>::~DynamicVectorClass() (deleting)
template VectorClass<WaveClass *>::~VectorClass();
// gamemd 0x4EADA0 VectorClass<WaveClass *>::operator==(VectorClass<WaveClass *> const &) const
template bool VectorClass<WaveClass *>::operator==(VectorClass<WaveClass *> const &) const;
// gamemd 0x4EADE0 VectorClass<WaveClass *>::SetCapacity(int, WaveClass * *)
template bool VectorClass<WaveClass *>::SetCapacity(int, WaveClass * *);
// gamemd 0x4EAF20 DynamicVectorClass<WaveClass *>::SetCapacity(int, WaveClass * *)
template bool DynamicVectorClass<WaveClass *>::SetCapacity(int, WaveClass * *);
// gamemd 0x4EAE90 VectorClass<WaveClass *>::Clear()
template void VectorClass<WaveClass *>::Clear();
// gamemd 0x4E86C0 DynamicVectorClass<WaveClass *>::Clear()
template void DynamicVectorClass<WaveClass *>::Clear();
// gamemd 0x4EAEC0 VectorClass<WaveClass *>::FindItemIndex(WaveClass * const &) const
template int VectorClass<WaveClass *>::FindItemIndex(WaveClass * const &) const;
// gamemd 0x4EAFD0 DynamicVectorClass<WaveClass *>::FindItemIndex(WaveClass * const &) const
template int DynamicVectorClass<WaveClass *>::FindItemIndex(WaveClass * const &) const;
// gamemd 0x4EAF00 VectorClass<WaveClass *>::GetItemIndex(WaveClass * const *) const
// gamemd 0x4E86F0 VectorClass<WaveClass *>::GetItemIndex(WaveClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<WaveClass *>::GetItemIndex(WaveClass * const *) const;
// gamemd 0x4E8710 VectorClass<WaveClass *>::GetItem(int) const
template WaveClass * VectorClass<WaveClass *>::GetItem(int) const;

#include <cstring>

namespace {

static_assert(sizeof(CoordStruct) == 12 && sizeof(Point2D) == 8 && sizeof(double) == 8);

} // namespace

void WaveClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	ObjectClass::Pack_Image(image);
	Put32(image, 0xAC, IdOf(Target));
	Put32(image, 0xB0, static_cast<unsigned>(Type));
	std::memcpy(image + 0xB4, &LimboCoords, sizeof LimboCoords);
	std::memcpy(image + 0xC0, &Pos0, sizeof Pos0);
	std::memcpy(image + 0xCC, &WaveStartMiddle, sizeof WaveStartMiddle);
	std::memcpy(image + 0xD4, &WaveEndMiddle, sizeof WaveEndMiddle);
	std::memcpy(image + 0xDC, &WaveEndSide1, sizeof WaveEndSide1);
	std::memcpy(image + 0xE4, &WaveEndSide2, sizeof WaveEndSide2);
	std::memcpy(image + 0xEC, &WaveStartSide1, sizeof WaveStartSide1);
	std::memcpy(image + 0xF4, &WaveStartSide2, sizeof WaveStartSide2);
	std::memcpy(image + 0xFC, &WaveEndSide1Coord, sizeof WaveEndSide1Coord);
	std::memcpy(image + 0x108, &WaveEndSide2Coord, sizeof WaveEndSide2Coord);
	std::memcpy(image + 0x114, &WaveStartSide1Coord, sizeof WaveStartSide1Coord);
	std::memcpy(image + 0x120, &WaveStartSide2Coord, sizeof WaveStartSide2Coord);
	image[0x12C] = IsTraveling ? 1 : 0;
	image[0x12D] = ShouldEnd ? 1 : 0;
	image[0x12E] = field_12E;
	image[0x12F] = field_12F;
	Put32(image, 0x130, static_cast<unsigned>(WaveEC));
	Put32(image, 0x134, static_cast<unsigned>(WaveCount));
	std::memcpy(image + 0x138, &MatrixScale1, sizeof MatrixScale1);
	std::memcpy(image + 0x140, &MatrixScale2, sizeof MatrixScale2);
	Put32(image, 0x148, static_cast<unsigned>(PointData_Counter));
	Put32(image, 0x14C, IdOf(PointData_Pointer));
	std::memcpy(image + 0x150, SonicPoints, sizeof SonicPoints);
	std::memcpy(image + 0x180, MagPoints, sizeof MagPoints);
	Put32(image, 0x1A0, static_cast<unsigned>(PointData2_X));
	Put32(image, 0x1A4, static_cast<unsigned>(PointData2_Y));
	Put32(image, 0x1A8, IdOf(PointData2_Pointer));
	for (int i = 0; i < 8; ++i) {
		Put32(image, 0x1AC + 4 * i, static_cast<unsigned>(PitchData[i]));
	}
	Put32(image, 0x1CC, static_cast<unsigned>(FacingIndex));
	Put32(image, 0x1D0, static_cast<unsigned>(LaserEC));
	Put32(image, 0x1D4, IdOf(Owner));
	Put16(image, 0x1D8, Facing.DesiredFacing.Raw);
	Put16(image, 0x1DA, Facing.DesiredFacing.Padding);
	Put16(image, 0x1DC, Facing.StartFacing.Raw);
	Put16(image, 0x1DE, Facing.StartFacing.Padding);
	Put32(image, 0x1E0, static_cast<unsigned>(Facing.RotationTimer.StartTime));
	Put32(image, 0x1E4, static_cast<unsigned>(Facing.RotationTimer.Clock));
	Put32(image, 0x1E8, static_cast<unsigned>(Facing.RotationTimer.TimeLeft));
	Put16(image, 0x1EC, Facing.ROT.Raw);
	Put16(image, 0x1EE, Facing.ROT.Padding);
	// The cell list's words (its vtable at +0x1F0 stays zero); Load makes
	// the list anew, so they are never read back.
	Put32(image, 0x1F4, IdOf(Cells.Items));
	Put32(image, 0x1F8, static_cast<unsigned>(Cells.Capacity));
	image[0x1FC] = Cells.IsInitialized ? 1 : 0;
	image[0x1FD] = Cells.IsAllocated ? 1 : 0;
	Put32(image, 0x200, static_cast<unsigned>(Cells.Count));
	Put32(image, 0x204, static_cast<unsigned>(Cells.CapacityIncrement));
	for (int i = 0; i < 14; ++i) {
		Put32(image, 0x208 + 4 * i, static_cast<unsigned>(ColorData[i]));
	}
}

void WaveClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	ObjectClass::Unpack_Image(image);
	Target = FromId<AbstractClass>(Get32(image, 0xAC)); // swizzled by Load
	Type = static_cast<WaveType>(static_cast<int>(Get32(image, 0xB0)));
	std::memcpy(&LimboCoords, image + 0xB4, sizeof LimboCoords);
	std::memcpy(&Pos0, image + 0xC0, sizeof Pos0);
	std::memcpy(&WaveStartMiddle, image + 0xCC, sizeof WaveStartMiddle);
	std::memcpy(&WaveEndMiddle, image + 0xD4, sizeof WaveEndMiddle);
	std::memcpy(&WaveEndSide1, image + 0xDC, sizeof WaveEndSide1);
	std::memcpy(&WaveEndSide2, image + 0xE4, sizeof WaveEndSide2);
	std::memcpy(&WaveStartSide1, image + 0xEC, sizeof WaveStartSide1);
	std::memcpy(&WaveStartSide2, image + 0xF4, sizeof WaveStartSide2);
	std::memcpy(&WaveEndSide1Coord, image + 0xFC, sizeof WaveEndSide1Coord);
	std::memcpy(&WaveEndSide2Coord, image + 0x108, sizeof WaveEndSide2Coord);
	std::memcpy(&WaveStartSide1Coord, image + 0x114, sizeof WaveStartSide1Coord);
	std::memcpy(&WaveStartSide2Coord, image + 0x120, sizeof WaveStartSide2Coord);
	IsTraveling = image[0x12C] != 0;
	ShouldEnd = image[0x12D] != 0;
	field_12E = image[0x12E];
	field_12F = image[0x12F];
	WaveEC = static_cast<int>(Get32(image, 0x130));
	WaveCount = static_cast<int>(Get32(image, 0x134));
	std::memcpy(&MatrixScale1, image + 0x138, sizeof MatrixScale1);
	std::memcpy(&MatrixScale2, image + 0x140, sizeof MatrixScale2);
	PointData_Counter = static_cast<int>(Get32(image, 0x148));
	// PointData_Pointer (+0x14C) and PointData2_Pointer (+0x1A8): cleared
	// by Load, the first set again to SonicPoints or MagPoints.
	std::memcpy(SonicPoints, image + 0x150, sizeof SonicPoints);
	std::memcpy(MagPoints, image + 0x180, sizeof MagPoints);
	PointData2_X = static_cast<int>(Get32(image, 0x1A0));
	PointData2_Y = static_cast<int>(Get32(image, 0x1A4));
	for (int i = 0; i < 8; ++i) {
		PitchData[i] = static_cast<int>(Get32(image, 0x1AC + 4 * i));
	}
	FacingIndex = static_cast<int>(Get32(image, 0x1CC));
	LaserEC = static_cast<int>(Get32(image, 0x1D0));
	Owner = FromId<TechnoClass>(Get32(image, 0x1D4)); // swizzled by Load
	// The facing: Load makes it again over the image, keeping the timer's
	// clock word.
	Facing.DesiredFacing.Raw = static_cast<unsigned short>(Get16(image, 0x1D8));
	Facing.DesiredFacing.Padding = static_cast<unsigned short>(Get16(image, 0x1DA));
	Facing.StartFacing.Raw = static_cast<unsigned short>(Get16(image, 0x1DC));
	Facing.StartFacing.Padding = static_cast<unsigned short>(Get16(image, 0x1DE));
	Facing.RotationTimer.StartTime = static_cast<int>(Get32(image, 0x1E0));
	Facing.RotationTimer.Clock = static_cast<int>(Get32(image, 0x1E4));
	Facing.RotationTimer.TimeLeft = static_cast<int>(Get32(image, 0x1E8));
	Facing.ROT.Raw = static_cast<unsigned short>(Get16(image, 0x1EC));
	Facing.ROT.Padding = static_cast<unsigned short>(Get16(image, 0x1EE));
	// Cells (+0x1F0 .. +0x207): made anew by Load.
	for (int i = 0; i < 14; ++i) {
		ColorData[i] = static_cast<int>(Get32(image, 0x208 + 4 * i));
	}
}
