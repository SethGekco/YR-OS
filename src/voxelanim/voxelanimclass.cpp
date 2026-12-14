#include "voxelanim/voxelanimclass.h"

#include "game/globals.h"
#include "house/houseclass.h"
#include "library/delta3.h"
#include "library/library.h"
#include "object/pointerexpirednotification.h"
#include "particle/particlesystemclass.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"
#include "saveload/classids.h"
#include "swizzle/swizzlemanagerclass.h"
#include "voxelanim/voxelanimtypeclass.h"

#include <new>

// gamemd 0x40EE40 VoxelAnimClass::Array initializer (?)
// gamemd 0x40EE80 VoxelAnimClass::Array exit routine (?)
DynamicVectorClass<VoxelAnimClass *> VoxelAnimClass::Array; // 0x887388

// gamemd 0x7499F0 VoxelAnimClass::~VoxelAnimClass()
// gamemd 0x74AB50 VoxelAnimClass::~VoxelAnimClass() (deleting)
VoxelAnimClass::~VoxelAnimClass()
{
	if constexpr (Library::Points) {
		// LIBRARY Delta3 LaserTrail.Types= (Phobos 0.3): the trails go.
		Library::Delta3::Forget_Trails(this);
	}
	AbstractClass::AnnounceExpiredPointer(this, true);
	// DynamicVectorClass::RemoveItem inlined after the search (slot 4).
	VoxelAnimClass * const self = this;
	int index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	if (AttachedSystem != nullptr) { // +0x108
		AttachedSystem->UnInit(); // slot 62
		AttachedSystem = nullptr;
	}
	if (Game::IsActive) { // 0xA8E9A0
		ObjectClass::Limbo(); // a direct call of 0x5F4D30
	}
	Audio3.EndLooping(); // +0x114; 0x406060
	Audio4.EndLooping(); // +0x128
	// (The two controllers' destructors, 0x405C00, run here in the
	// original; the members' destructors run after this body.)
	AbstractClass * const listener = this;
	DynamicVectorClass<AbstractClass *> & listeners = PointerExpiredNotification::NotifyInvalidType.Array; // 0xB0F670
	index = listeners.FindItemIndex(listener);
	if (index != -1 && index < listeners.Count) {
		listeners.RemoveItem(index);
	}
	Type = nullptr;
	// ObjectClass::~ObjectClass (0x5F3B80) follows.
}

// gamemd 0x74AAD0 VoxelAnimClass::GetClassID(CLSID *) const
long OPENYR_SYSTEM_CALL VoxelAnimClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 0E272DC1, 11D19C0F, A00009B7, D1AFDD24.
	*id = ClassIds::VoxelAnim;
	return 0;
}

// gamemd 0x74AA10 VoxelAnimClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL VoxelAnimClass::Save(IStream * stream, int clearDirty)
{
	return Internal_Save(stream, clearDirty); // 0x410320
}

// gamemd 0x74A970 VoxelAnimClass::Load(IStream *)
long OPENYR_SYSTEM_CALL VoxelAnimClass::Load(IStream * stream)
{
	long const result = ObjectClass::Load(stream); // 0x5F5E80
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructor (ObjectClass 0x5F3B50) and the four vtable
	// words come first in the original: nothing to do here. Then the
	// constructor 0x405BE0 over each sound handle, nothing stopped or
	// freed first (the image held the saved game's words there); it does
	// not write the last word, which is kept (as TechnoClass::Load does).
	auto fresh = [](AudioController & handle) {
		unsigned const unused = handle.Unused;
		new (&handle) AudioController();
		handle.Unused = unused;
	};
	fresh(Audio3); // +0x114
	fresh(Audio4); // +0x128
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Type));           // 0x6CF240 on 0xB0C110; +0x104
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&AttachedSystem)); // +0x108
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&OwnerHouse));     // +0x10C
	// ObjectClass's answer, positive or 0, is passed on.
	return result;
}

// gamemd 0x74AB30 VoxelAnimClass::GetType() const
ObjectTypeClass * VoxelAnimClass::GetType() const
{
	return Type;
}

// gamemd 0x74AA30 VoxelAnimClass::ComputeCRC(CRCEngine &) const
void VoxelAnimClass::ComputeCRC(CRCEngine & crc) const
{
	ObjectClass::ComputeCRC(crc); // 0x5F6250
	crc(unknown_int_100); // +0x100
	// The ids come through the IRTTITypeInfo interface at +0x04 of the
	// other object (its slot 4), which is Fetch_ID here.
	// FIX VoxelAnimCRCNoTypeOrHouse: the executable reads the type's and
	// the owner house's id unchecked, so a voxel animation without either
	// reads through null (a fault); this leaves a missing one out.
	if (!Fixes::Enabled || Type != nullptr) { // +0x104
		crc(Type->Fetch_ID());
	}
	if (AttachedSystem != nullptr) { // +0x108
		crc(AttachedSystem->Fetch_ID());
	}
	if (!Fixes::Enabled || OwnerHouse != nullptr) { // +0x10C
		crc(OwnerHouse->Fetch_ID());
	}
	crc(TimeToDie); // +0x110
	crc(Invisible); // +0x13C
	crc(Duration);  // +0x140
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for VoxelAnimClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x40F180 VectorClass<VoxelAnimClass *>::~VectorClass() (deleting)
// gamemd 0x40F1D0 DynamicVectorClass<VoxelAnimClass *>::~DynamicVectorClass() (deleting)
template VectorClass<VoxelAnimClass *>::~VectorClass();
// gamemd 0x40EF20 VectorClass<VoxelAnimClass *>::operator==(VectorClass<VoxelAnimClass *> const &) const
template bool VectorClass<VoxelAnimClass *>::operator==(VectorClass<VoxelAnimClass *> const &) const;
// gamemd 0x40EF60 VectorClass<VoxelAnimClass *>::SetCapacity(int, VoxelAnimClass * *)
template bool VectorClass<VoxelAnimClass *>::SetCapacity(int, VoxelAnimClass * *);
// gamemd 0x40F0A0 DynamicVectorClass<VoxelAnimClass *>::SetCapacity(int, VoxelAnimClass * *)
template bool DynamicVectorClass<VoxelAnimClass *>::SetCapacity(int, VoxelAnimClass * *);
// gamemd 0x40F010 VectorClass<VoxelAnimClass *>::Clear()
template void VectorClass<VoxelAnimClass *>::Clear();
// gamemd 0x40EEC0 DynamicVectorClass<VoxelAnimClass *>::Clear()
template void DynamicVectorClass<VoxelAnimClass *>::Clear();
// gamemd 0x40F040 VectorClass<VoxelAnimClass *>::FindItemIndex(VoxelAnimClass * const &) const
template int VectorClass<VoxelAnimClass *>::FindItemIndex(VoxelAnimClass * const &) const;
// gamemd 0x40F150 DynamicVectorClass<VoxelAnimClass *>::FindItemIndex(VoxelAnimClass * const &) const
template int DynamicVectorClass<VoxelAnimClass *>::FindItemIndex(VoxelAnimClass * const &) const;
// gamemd 0x40F080 VectorClass<VoxelAnimClass *>::GetItemIndex(VoxelAnimClass * const *) const
// gamemd 0x40EEF0 VectorClass<VoxelAnimClass *>::GetItemIndex(VoxelAnimClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<VoxelAnimClass *>::GetItemIndex(VoxelAnimClass * const *) const;
// gamemd 0x40EF10 VectorClass<VoxelAnimClass *>::GetItem(int) const
template VoxelAnimClass * VectorClass<VoxelAnimClass *>::GetItem(int) const;

#include "cell/cellclass.h"
#include "map/mapclass.h"

// gamemd 0x749B20 VoxelAnimClass::DrawIfVisible(RectangleStruct *, bool, DWORD)
// (Ghidra's FUN_00749B20; slot 65 of VoxelAnimClass's vtable.)
bool VoxelAnimClass::DrawIfVisible(RectangleStruct * bounds, bool force, unsigned unknown)
{
	(void)unknown; // 0 is handed on in its place
	CoordStruct where;
	GetCoords(&where); // slot 18
	if ((MapClass::Instance.GetTargetCell(Point2D{where.X, where.Y})->AltFlags & static_cast<unsigned>(AltCellFlag::NoFog)) != 0) { // +0x12C, 0x10
		NeedsRedraw = true; // +0x80
	}
	return ObjectClass::DrawIfVisible(bounds, force, 0);
}

#include "audio/vocclass.h"
#include "game/initialvalues.h"
#include "map/mapclass.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"

namespace {

// |value| as the executable computes it ((v ^ sign) - sign: the most
// negative number stays as it is), then the remainder by `divisor`. A
// divisor of 0 (and the one overflowing division) is a fault in the
// executable; 0 here.
int AbsRemainder(int value, int divisor)
{
	unsigned const sign = value < 0 ? ~0u : 0u;
	int const magnitude = static_cast<int>((static_cast<unsigned>(value) ^ sign) - sign);
	if (divisor == 0 || (divisor == -1 && magnitude < 0)) {
		return 0;
	}
	return magnitude % divisor;
}

// The zero coordinates at 0xB1D188 (initializer 0x749350).
CoordStruct const ZeroCoords{InitialValues::g_b1d188, InitialValues::g_b1d18c, InitialValues::g_b1d190};

} // namespace

// gamemd 0x7498D0 VoxelAnimClass::VoxelAnimClass()
void VoxelAnimClass::ConstructNoInit()
{
	// ObjectClass's constructor (0x5F3900) ran when the C++ object was
	// made. The BounceClass part: the three parameters zeroed, the two
	// quaternions the identity (0x645C30); position and velocity are not
	// written.
	Bounce.Elasticity = 0.0;                                   // +0xB0
	Bounce.Gravity = 0.0;                                      // +0xB8
	Bounce.MaxVelocity = 0.0;                                  // +0xC0
	Bounce.CurrentAngle = Quaternion(0.0f, 0.0f, 0.0f, 1.0f);    // +0xE0
	Bounce.AngularVelocity = Quaternion(0.0f, 0.0f, 0.0f, 1.0f); // +0xF0
	unknown_int_100 = -1;                                      // +0x100
	Type = nullptr;                                            // +0x104
	AttachedSystem = nullptr;                                  // +0x108
	OwnerHouse = nullptr;                                      // +0x10C
	TimeToDie = false;                                         // +0x110
	Invisible = false;                                         // +0x13C
	Duration = 0;                                              // +0x140
	// The four vtable words (0x7F6318, 0x7F62FC, 0x7F62F4, 0x7F62EC) are
	// the language's part. Unlike the other loading constructors this one
	// makes an id.
	Create_ID(); // 0x410230
	// (Audio3 and Audio4 are constructed here, 0x405BE0: the C++
	// object's.) DynamicVectorClass::AddItem inlined.
	Array.AddItem(this); // 0x887388
}

// gamemd 0x7493B0 VoxelAnimClass::VoxelAnimClass(VoxelAnimTypeClass*, CoordStruct*, HouseClass*)
VoxelAnimClass::VoxelAnimClass(VoxelAnimTypeClass * type, CoordStruct const * coords, HouseClass * owner)
{
	// ObjectClass::ObjectClass() (0x5F3900) has run. The BounceClass part:
	// the three parameters zeroed, the two quaternions the identity
	// (0x645C30); position and velocity are left as they are.
	Bounce.Elasticity = 0.0;                                   // +0xB0
	Bounce.Gravity = 0.0;                                      // +0xB8
	Bounce.MaxVelocity = 0.0;                                  // +0xC0
	Bounce.CurrentAngle = Quaternion(0.0f, 0.0f, 0.0f, 1.0f);    // +0xE0
	Bounce.AngularVelocity = Quaternion(0.0f, 0.0f, 0.0f, 1.0f); // +0xF0
	Type = type;                                               // +0x104
	unknown_int_100 = -1;                                      // +0x100
	AttachedSystem = nullptr;                                  // +0x108
	OwnerHouse = owner;                                        // +0x10C
	TimeToDie = false;                                         // +0x110
	Invisible = false;                                         // +0x13C
	Duration = 0;                                              // +0x140
	Create_ID(); // 0x410230
	// (Audio3 and Audio4 are constructed here, 0x405BE0.)
	Duration = Type->Duration; // type +0x29C
	// DynamicVectorClass::AddItem inlined on the vector at 0x887388.
	Array.AddItem(this);

	Randomizer & random = ScenarioClass::Instance->Random; // scenario +0x218
	Vector3D<float> velocity{};
	double spin;
	if (!Type->IsMeteor) { // type +0x2D0
		ObjectClass::Unlimbo(*coords, DirType::North); // a direct call of 0x5F4EC0
		CoordStruct start;
		ObjectClass::GetCoords(&start); // 0x5F65A0
		start.Z += 10;
		int const r0 = random.Random();
		int const r1 = random.Random();
		int const r2 = random.Random();
		int const r3 = random.Random();
		VoxelAnimTypeClass const * const t = Type;
		int const xyRange = FPU::Ftol(FPU::Chop_Add(t->MaxXYVel, t->MaxXYVel)); // type +0x2C8
		double const y = FPU::Chop_Subtract(static_cast<double>(AbsRemainder(r2, xyRange)), t->MaxXYVel);
		int const zRange = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Subtract(t->MaxZVel, t->MinZVel), 1.0)); // +0x2C0, +0x2B8
		velocity.Z = FPU::Chop_To_Float(FPU::Chop_Add(static_cast<double>(AbsRemainder(r1, zRange)), t->MinZVel));
		velocity.X = FPU::Chop_To_Float(FPU::Chop_Subtract(static_cast<double>(AbsRemainder(r3, xyRange)), t->MaxXYVel));
		velocity.Y = FPU::Chop_To_Float(y);
		int const spinRange = FPU::Ftol(
			FPU::Chop_Add(FPU::Chop_Subtract(t->MaxAngularVelocity, t->MinAngularVelocity), 1.0)); // +0x2B0, +0x2A8
		spin = FPU::Chop_Add(static_cast<double>(AbsRemainder(r0, spinRange)), t->MinAngularVelocity);
		// The gravity is the float 1.4 widened (0x3FF6666660000000).
		Bounce.Initialize(start, t->Elasticity, static_cast<double>(1.4f), 0.0, velocity, spin); // 0x4397E0; type +0x2A0
	} else {
		int const r0 = random.Random();
		int const r1 = random.Random();
		VoxelAnimTypeClass const * t = Type;
		int const xyRange = FPU::Ftol(FPU::Chop_Add(t->MaxXYVel, t->MaxXYVel));
		velocity.Y = FPU::Chop_To_Float(FPU::Chop_Subtract(static_cast<double>(AbsRemainder(r0, xyRange)), t->MaxXYVel));
		velocity.X = FPU::Chop_To_Float(FPU::Chop_Subtract(static_cast<double>(AbsRemainder(r1, xyRange)), t->MaxXYVel));
		velocity.Z = FPU::Chop_To_Float(t->MinZVel);
		// fcomp of X against -Y, C0 tested: "below" and "unordered" both
		// turn the two around.
		if (!(velocity.X >= -velocity.Y)) {
			velocity.X = -velocity.X;
			velocity.Y = -velocity.Y;
		}
		int const r2 = random.Random();
		int const cut = r2 % 20;
		Duration -= cut < 0 ? -cut : cut; // +0x140
		double const frames = static_cast<double>(Duration);
		CoordStruct start;
		start.X = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(coords->X),
			FPU::Chop_Multiply(frames, static_cast<double>(velocity.X))));
		start.Y = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(coords->Y),
			FPU::Chop_Multiply(frames, static_cast<double>(velocity.Y))));
		start.Z = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(coords->Z),
			FPU::Chop_Multiply(frames, static_cast<double>(velocity.Z))));
		ObjectClass::Unlimbo(start, DirType::North); // 0x5F4EC0
		int const r3 = random.Random();
		t = Type;
		int const spinRange = FPU::Ftol(
			FPU::Chop_Add(FPU::Chop_Subtract(t->MaxAngularVelocity, t->MinAngularVelocity), 1.0));
		spin = FPU::Chop_Add(static_cast<double>(AbsRemainder(r3, spinRange)), t->MinAngularVelocity);
		CoordStruct at;
		ObjectClass::GetCoords(&at); // 0x5F65A0
		Bounce.Initialize(at, t->Elasticity, static_cast<double>(1.4f), 0.0, velocity, spin);
	}
	if (Type->StartSound != -1) { // type +0x2DC
		VocClass::PlayAt(Type->StartSound, *coords, &Audio3); // +0x114
	} else {
		Audio3.EndLooping(); // 0x406060
	}
	Audio4.End(); // +0x128; 0x405FD0
	if (Type->AttachedSystem != nullptr) { // type +0x2FC
		// operator new(0x100) and the constructor 0x62DC50; a failed
		// allocation leaves no system.
		Point2D const leptons{coords->X, coords->Y};
		AttachedSystem = GameNew<ParticleSystemClass>(Type->AttachedSystem, *coords,
			static_cast<AbstractClass *>(MapClass::Instance.GetTargetCell(leptons)), // 0x565730
			static_cast<ObjectClass *>(this), ZeroCoords, static_cast<HouseClass *>(nullptr)); // +0x108
	}
}

#include "trigger/triggerimage.h"

#include <cstring>

namespace {

static_assert(sizeof(double) == 8 && sizeof(Vector3D<float>) == 12 && sizeof(Quaternion) == 16);

// The tumble (BounceClass), 0x50 bytes of numbers.
void PackBounce(unsigned char * image, int at, BounceClass const & bounce)
{
	std::memcpy(image + at, &bounce.Elasticity, 8);
	std::memcpy(image + at + 0x08, &bounce.Gravity, 8);
	std::memcpy(image + at + 0x10, &bounce.MaxVelocity, 8);
	std::memcpy(image + at + 0x18, &bounce.Coords, 12);
	std::memcpy(image + at + 0x24, &bounce.Velocity, 12);
	std::memcpy(image + at + 0x30, &bounce.CurrentAngle, 16);
	std::memcpy(image + at + 0x40, &bounce.AngularVelocity, 16);
}

void UnpackBounce(unsigned char const * image, int at, BounceClass & bounce)
{
	std::memcpy(&bounce.Elasticity, image + at, 8);
	std::memcpy(&bounce.Gravity, image + at + 0x08, 8);
	std::memcpy(&bounce.MaxVelocity, image + at + 0x10, 8);
	std::memcpy(&bounce.Coords, image + at + 0x18, 12);
	std::memcpy(&bounce.Velocity, image + at + 0x24, 12);
	std::memcpy(&bounce.CurrentAngle, image + at + 0x30, 16);
	std::memcpy(&bounce.AngularVelocity, image + at + 0x40, 16);
}

// A sound handle's five words, 0x14 bytes: the event, its stamp, the
// event's type, the index pointer, Unused.
void PackHandle(unsigned char * image, int at, AudioController const & handle)
{
	using namespace TriggerImage;
	Put32(image, at, IdOf(handle.Event));
	Put32(image, at + 0x04, handle.Stamp);
	Put32(image, at + 0x08, IdOf(handle.EventType));
	Put32(image, at + 0x0C, IdOf(handle.AudioIndex));
	Put32(image, at + 0x10, handle.Unused);
}

} // namespace

void VoxelAnimClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	ObjectClass::Pack_Image(image);
	PackBounce(image, 0xB0, Bounce);
	Put32(image, 0x100, static_cast<unsigned>(unknown_int_100));
	Put32(image, 0x104, IdOf(Type));
	Put32(image, 0x108, IdOf(AttachedSystem));
	Put32(image, 0x10C, IdOf(OwnerHouse));
	image[0x110] = TimeToDie ? 1 : 0;
	PackHandle(image, 0x114, Audio3);
	PackHandle(image, 0x128, Audio4);
	image[0x13C] = Invisible ? 1 : 0;
	Put32(image, 0x140, static_cast<unsigned>(Duration));
}

void VoxelAnimClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	ObjectClass::Unpack_Image(image);
	UnpackBounce(image, 0xB0, Bounce);
	unknown_int_100 = static_cast<int>(Get32(image, 0x100));
	Type = FromId<VoxelAnimTypeClass>(Get32(image, 0x104));             // swizzled by Load
	AttachedSystem = FromId<ParticleSystemClass>(Get32(image, 0x108));  // swizzled by Load
	OwnerHouse = FromId<HouseClass>(Get32(image, 0x10C));               // swizzled by Load
	TimeToDie = image[0x110] != 0;
	// The sound handles' first four words (+0x114, +0x128): Load makes
	// each handle again over them, keeping only Unused.
	Audio3.Unused = Get32(image, 0x114 + 0x10);
	Audio4.Unused = Get32(image, 0x128 + 0x10);
	Invisible = image[0x13C] != 0;
	Duration = static_cast<int>(Get32(image, 0x140));
}
