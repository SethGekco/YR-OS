#include "particle/particleclass.h"

// gamemd 0x62D930 ParticleClass::GetClassID(CLSID *) const
long OPENYR_SYSTEM_CALL ParticleClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords at 0x7E9700: 0E272DCC, 11D19C0F, A00009B7, D1AFDD24.
	*id = ClassID{0x0E272DCCu, 0x9C0F, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	return 0;
}

// gamemd 0x62D6F0 ParticleClass::Mark(MarkType)
bool ParticleClass::Mark(MarkType mark)
{
	return ObjectClass::Mark(mark) != false; // 0x5F5850; test al, al; setne al
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for ParticleClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4EF800 VectorClass<ParticleClass *>::~VectorClass() (deleting)
// gamemd 0x4EF850 DynamicVectorClass<ParticleClass *>::~DynamicVectorClass() (deleting)
template VectorClass<ParticleClass *>::~VectorClass();
// gamemd 0x4E9DE0 VectorClass<ParticleClass *>::operator==(VectorClass<ParticleClass *> const &) const
template bool VectorClass<ParticleClass *>::operator==(VectorClass<ParticleClass *> const &) const;
// gamemd 0x4E9E20 VectorClass<ParticleClass *>::SetCapacity(int, ParticleClass * *)
template bool VectorClass<ParticleClass *>::SetCapacity(int, ParticleClass * *);
// gamemd 0x4E9F60 DynamicVectorClass<ParticleClass *>::SetCapacity(int, ParticleClass * *)
template bool DynamicVectorClass<ParticleClass *>::SetCapacity(int, ParticleClass * *);
// gamemd 0x4E9ED0 VectorClass<ParticleClass *>::Clear()
template void VectorClass<ParticleClass *>::Clear();
// gamemd 0x4E8470 DynamicVectorClass<ParticleClass *>::Clear()
template void DynamicVectorClass<ParticleClass *>::Clear();
// gamemd 0x4E9F00 VectorClass<ParticleClass *>::FindItemIndex(ParticleClass * const &) const
template int VectorClass<ParticleClass *>::FindItemIndex(ParticleClass * const &) const;
// gamemd 0x4EA010 DynamicVectorClass<ParticleClass *>::FindItemIndex(ParticleClass * const &) const
template int DynamicVectorClass<ParticleClass *>::FindItemIndex(ParticleClass * const &) const;
// gamemd 0x4E9F40 VectorClass<ParticleClass *>::GetItemIndex(ParticleClass * const *) const
// gamemd 0x4E84A0 VectorClass<ParticleClass *>::GetItemIndex(ParticleClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<ParticleClass *>::GetItemIndex(ParticleClass * const *) const;
// gamemd 0x4E84C0 VectorClass<ParticleClass *>::GetItem(int) const
template ParticleClass * VectorClass<ParticleClass *>::GetItem(int) const;
// gamemd 0x630250 DynamicVectorClass<ParticleClass *>::AddItem(ParticleClass * const &)
template bool DynamicVectorClass<ParticleClass *>::AddItem(ParticleClass * const &);
// ParticleSystemClass::Load's constructor of the vector (objdump compared
// by hand with 0x42FCB0: the allocation's result is stored before the
// test, IsAllocated set either way, as the template does).
// gamemd 0x6302A0 VectorClass<ParticleClass *>::VectorClass(int, ParticleClass * *) (as 0x42FCB0)
template VectorClass<ParticleClass *>::VectorClass(int, ParticleClass * *);

#include "color/colorstruct.h"
#include "game/initialvalues.h"
#include "map/mapclass.h"
#include "particle/particletypeclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "scenario/scenarioclass.h"

DynamicVectorClass<ParticleClass *> & ParticleClass::Array = InitialValues::VeinholeMonsterClass_IsCurrentPosAffected; // 0xA83DC8

namespace {

// cdq / xor / sub: the absolute value in 32 bits (the most negative
// number stays as it is).
int Abs32(int value)
{
	int const sign = value >> 31;
	return static_cast<int>((static_cast<unsigned>(value) ^ static_cast<unsigned>(sign)) - static_cast<unsigned>(sign));
}

} // namespace

// gamemd 0x62B5E0 ParticleClass::ParticleClass(ParticleTypeClass *, CoordStruct *, CoordStruct *, ParticleSystemClass *)
// The float work is read from the disassembly and done through fpu.h.
ParticleClass::ParticleClass(ParticleTypeClass * type, CoordStruct const * coords, CoordStruct const * target,
	ParticleSystemClass * system)
{
	Type = type;
	Color = ColorStruct{0, 0, 0};
	ColorIndex = 0;
	ColorFactor = 0.0; // two dword zeros
	Velocity = CoordStruct{0, 0, 0};
	Drift[0] = 0.0f; // two dword zeros
	Drift[1] = 0.0f;
	Drift[2] = -1.0f; // 0xBF800000
	unknown_D8 = 0;
	unknown_DC = 0;
	unknown_E0 = 0;
	Speed = type->Velocity; // +0x2FC
	TargetCoords = *target;
	StartCoords = *coords;
	unknown_coords_100 = CoordStruct{InitialValues::g_ac49d8, InitialValues::g_ac49dc, InitialValues::g_ac49e0}; // the zero coordinates at 0xAC49D8
	// Integer differences, then to float (fild / fstp: exact below 2^24).
	Direction[0] = FPU::Chop_To_Float(static_cast<double>(target->X - coords->X));
	Direction[1] = FPU::Chop_To_Float(static_cast<double>(target->Y - coords->Y));
	Direction[2] = FPU::Chop_To_Float(static_cast<double>(target->Z - coords->Z));
	Position[0] = FPU::Chop_To_Float(static_cast<double>(coords->X));
	Position[1] = FPU::Chop_To_Float(static_cast<double>(coords->Y));
	Position[2] = FPU::Chop_To_Float(static_cast<double>(coords->Z));
	ParticleSystem = system;
	StateAIAdvance = type->StateAIAdvance;                           // +0x30B
	unknown_12D = 0;
	StartStateAI = type->StartStateAI;                               // +0x30A
	Translucency = static_cast<unsigned char>(type->Translucency);   // +0x2F4, its low byte
	unknown_130 = 0;
	unknown_131 = 0;
	Create_ID();
	Array.AddItem(this);

	Randomizer & random = ScenarioClass::Instance->Random; // +0x218
	if (type->BehavesLike == 1) { // +0x314: smoke
		// and 0x80000001 with the sign fix-up: the remainder by 2 with
		// the dividend's sign.
		int const drift = random.Random() % 2;
		Speed = FPU::Chop_To_Float(FPU::Chop_Add(static_cast<double>(drift), static_cast<double>(Speed)));
	}
	RemainingDC = static_cast<short>(type->MaxDC); // +0x2DC, its low word
	if (type->BehavesLike == 4) { // railgun
		RemainingEC = static_cast<short>(Abs32(random.Random() % 10) + type->MaxEC); // 16-bit sum
	} else {
		int const draw = random.Random();
		// idiv by MaxEC (+0x2E0): a MaxEC of 0 faults in the original; the
		// remainder is 0 here then.
		int const remainder = type->MaxEC != 0 ? draw % type->MaxEC : 0;
		RemainingEC = static_cast<short>(Abs32(remainder) + type->MaxEC);
	}

	// Not below the ground: the height is asked for twice.
	CoordStruct place = *coords;
	if (place.Z <= MapClass::Instance.GetZPos(*coords)) {
		place.Z = MapClass::Instance.GetZPos(*coords);
	}
	ObjectClass::SetLocation(place); // a direct call of 0x5F6940

	// The direction as a unit vector: x * x + y * y + z * z in that order.
	double const x = Direction[0];
	double const y = Direction[1];
	double const z = Direction[2];
	double const length = Math::sqrt(
		FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(x, x), FPU::Chop_Multiply(y, y)), FPU::Chop_Multiply(z, z)));
	// fcom against 0.0 with C3 tested: a length of 0 (or an unordered
	// compare) leaves the vector as it is.
	if (length < 0.0 || length > 0.0) {
		Direction[0] = FPU::Chop_To_Float(FPU::Chop_Divide(x, length));
		Direction[1] = FPU::Chop_To_Float(FPU::Chop_Divide(y, length));
		Direction[2] = FPU::Chop_To_Float(FPU::Chop_Divide(z, length));
	}

	if (type->Normalized) { // +0x30F
		int const dx = coords->X - target->X;
		int const dy = coords->Y - target->Y;
		// The distance covered per frame along each axis, truncated to a
		// whole number, as a float.
		float const perFrameX = FPU::Chop_To_Float(static_cast<double>(
			Abs32(FPU::Ftol(FPU::Chop_Multiply(Direction[0], Speed)))));
		float const perFrameY = FPU::Chop_To_Float(static_cast<double>(
			Abs32(FPU::Ftol(FPU::Chop_Multiply(Direction[1], Speed)))));
		double frames = 9999.0; // the float at 0x7EF920
		if (static_cast<double>(perFrameX) > 0.000001) { // the double at 0x7EF918
			frames = FPU::Chop_Divide(static_cast<double>(Abs32(dx)), perFrameX);
		}
		if (static_cast<double>(perFrameY) > 0.000001) {
			float const alongY = FPU::Chop_To_Float(FPU::Chop_Divide(static_cast<double>(Abs32(dy)), perFrameY));
			// fcom with C0 tested: replaced unless the frames so far are
			// fewer.
			if (!(frames < static_cast<double>(alongY))) {
				frames = alongY;
			}
		}
		int const states = static_cast<signed char>(type->FinalDamageState) + 1; // +0x30C, sign-extended
		StateAIAdvance = static_cast<unsigned char>(
			FPU::Ftol(FPU::Chop_Add(FPU::Chop_Divide(frames, static_cast<double>(states)), 1.0)));
	}

	if (type->ColorList.Count > 0) { // +0x2C8
		ColorStruct const & first = type->StartColor1;  // +0x2D4
		ColorStruct const & second = type->StartColor2; // +0x2D7
		if (first.R == 0 && first.G == 0 && first.B == 0 && second.R == 0 && second.G == 0 && second.B == 0) {
			Color = type->ColorList.Items[0]; // the three bytes at Items
		} else {
			int const draw = random.RandomRanged(0, 0x7FFFFFFE);
			float const amount = FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(draw), 4.656612877414201e-10)); // 0x7E3570
			ColorStruct blended;
			BlendColors(&blended, &type->StartColor1, &type->StartColor2, amount); // 0x661020
			Color = blended;
		}
	}
	ObjectClass::Unlimbo(place, DirType::North); // a direct call of 0x5F4EC0; the answer is dropped
}

// gamemd 0x62D9A0 ParticleClass::~ParticleClass() (deleting)
// gamemd 0x62BCC0 ParticleClass::~ParticleClass()
ParticleClass::~ParticleClass()
{
	ObjectClass::Limbo(); // a direct call of 0x5F4D30
	AbstractClass::AnnounceExpiredPointer(this, true);
	Type = nullptr;
	// DynamicVectorClass::RemoveItem inlined after the search (slot 4).
	ParticleClass * const self = this;
	int const index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// ObjectClass::~ObjectClass (0x5F3B80) follows.
}

// gamemd 0x62D710 ParticleClass::GetFoundationData(bool) const
CellStruct * ParticleClass::GetFoundationData(bool includeBib) const
{
	(void)includeBib;
	// A function-local static of the executable at 0xAC49D0, made on the
	// first call: the terminator alone.
	// Its exit routine (0x62D760, registered by the first call) is a lone
	// ret: the cells have no destructor.
	// gamemd 0x62D760 ParticleClass::GetFoundationData terminator exit routine (?)
	static CellStruct terminator[1] = {{0x7FFF, 0x7FFF}};
	return terminator;
}

// gamemd 0x62D780 Half_Manhattan(Point2D const &) (?)
// (?) no caller in the executable.
int Half_Manhattan(Point2D const & point)
{
	// cdq/xor/sub on each, then the sum shifted right (arithmetic) by one.
	unsigned const y = point.Y < 0 ? 0u - static_cast<unsigned>(point.Y) : static_cast<unsigned>(point.Y);
	unsigned const x = point.X < 0 ? 0u - static_cast<unsigned>(point.X) : static_cast<unsigned>(point.X);
	return static_cast<int>(y + x) >> 1;
}

// gamemd 0x62D810 ParticleClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL ParticleClass::Save(IStream * stream, int clearDirty)
{
	long const result = Internal_Save(stream, clearDirty); // 0x410320
	unknown_130 = 1; // +0x130
	return result;
}
