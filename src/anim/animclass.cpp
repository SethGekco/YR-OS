#include "anim/animclass.h"

#include "animtype/animtypeclass.h"
#include "bullet/bulletclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma11.h"
#include "library/gamma4.h"
#include "library/gamma5.h"
#include "library/gamma8.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "object/pointerexpirednotification.h"
#include "saveload/classids.h"
#include "types/technotypeclass.h"  // ClassID
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "tactical/tacticalclass.h"

#include <cstdlib>

// gamemd 0x422BE0 AnimClass::GetCoords(CoordStruct *) const
// (Ghidra's FUN_00422BE0; the name is slot 18's in YRpp's AbstractClass.h)
CoordStruct * AnimClass::GetCoords(CoordStruct * result) const
{
	if (OwnerObject != nullptr) {
		CoordStruct own;
		ObjectClass::GetCoords(&own);
		CoordStruct owner;
		OwnerObject->GetCoords(&owner); // slot 18
		result->X = owner.X + own.X;
		result->Y = owner.Y + own.Y;
		result->Z = owner.Z + own.Z;
		if constexpr (Library::Points) {
			// LIBRARY Delta6 AttachedAnimPosition=ground (Phobos 0.5).
			if (Library::Delta3::Ground_Attached(Type)) {
				result->Z = MapClass::Instance.GetZPos(*result);
			}
		}
		return result;
	}
	CoordStruct own;
	ObjectClass::GetCoords(&own);
	*result = own;
	return result;
}

// gamemd 0x425520 AnimClass::GetType() const
ObjectTypeClass * AnimClass::GetType() const
{
	return Type;
}

// gamemd 0x422BC0 AnimClass::GetYSort() const
// (Ghidra's FUN_00422BC0; the name is slot 46's in YRpp's ObjectClass.h)
int AnimClass::GetYSort() const
{
	return ObjectClass::GetYSort() + YSortAdjust;
}

// gamemd 0x425510 AnimClass::GetEnd() const
int AnimClass::GetEnd() const
{
	// The type is read without a null check.
	return Type->End;
}

// gamemd 0x424CB0 AnimClass::InWhichLayer() const
Layer AnimClass::InWhichLayer() const
{
	if (OwnerObject != nullptr) {
		// LIBRARY Delta3 Layer.UseObjectLayer= (Phobos 0.3).
		return Library::Points ? static_cast<Layer>(Library::Delta3::Attached_Layer(this)) : Layer::Ground;
	}
	if (Type != nullptr) {
		return Type->Layer;
	}
	return Layer::Air;
}

// gamemd 0x4238D0 AnimClass::GetFoundationData(bool) const
CellStruct * AnimClass::GetFoundationData(bool includeBib) const
{
	(void)includeBib;
	// A function-local static of the executable at 0x89A160, set to the
	// terminator on the first call.
	// gamemd 0x423920 AnimClass::GetFoundationData terminator exit routine (?)
	// (the destructor the static registers with atexit is a lone `ret`)
	static CellStruct terminator[1] = {{0x7FFF, 0x7FFF}};
	return terminator;
}

#include "cell/cellclass.h"
#include "game/globals.h"
#include "map/mapclass.h"

// gamemd 0x4238B0 AnimClass::Mark(MarkType)
bool AnimClass::Mark(MarkType mark)
{
	return ObjectClass::Mark(mark);
}

// gamemd 0x426270 AnimClass::MarkAllOccupationBits(CoordStruct const &)
void AnimClass::MarkAllOccupationBits(CoordStruct const & coords)
{
	int const bit = CellClass::OccupationBitOfPosition(coords); // 0x4810A0
	CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y}); // 0x565730
	int const ground = MapClass::Instance.GetZPos(coords); // 0x578080
	// `shl cl, al` on a byte of 1: the count taken modulo 32, a bit of 8
	// or more shifts out.
	unsigned char const mask = static_cast<unsigned char>(1u << (bit & 31));
	if (ground + Unsorted::BridgeHeight <= coords.Z // 0x89A1B4
		&& (cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0) { // +0x140
		cell->AltOccupationFlags = (cell->AltOccupationFlags & ~0xFFu)
			| static_cast<unsigned char>(cell->AltOccupationFlags | mask); // +0x128, its low byte
		cell->AltInfantryOwnerIndex = GetOwningHouseIndex(); // slot 14; +0x58
		return;
	}
	cell->OccupationFlags = (cell->OccupationFlags & ~0xFFu)
		| static_cast<unsigned char>(cell->OccupationFlags | mask); // +0x124
	cell->InfantryOwnerIndex = GetOwningHouseIndex(); // +0x54
}

// gamemd 0x423930 AnimClass::AnimExtras()
int AnimClass::AnimExtras()
{
	int const status = Bounce.Update(); // +0x128; 0x439B00
	if (Type->IsMeteor) { // +0xC8; +0x356
		// flds, faddl, fstps: the float speed plus the double gravity,
		// stored as a float.
		Bounce.Velocity.Z = FPU::Chop_To_Float(FPU::Chop_Add(static_cast<double>(Bounce.Velocity.Z),
			Bounce.Gravity)); // +0x154; +0x130
	}
	if (status == BounceClass::StatusBounce) {
		if (Type->BounceAnim != nullptr) { // +0x300
			CoordStruct buffer;
			GameNew<AnimClass>(Type->BounceAnim, *GetCoords(&buffer), 0, 1, 0x600u, 0, false); // slot 18; 0x421EA0
		}
		CoordStruct where;
		Bounce.GetCoords(&where); // 0x4399A0
		CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{where.X, where.Y});
		for (ObjectClass * object = cell->FirstObject; object != nullptr; object = object->NextObject) { // +0xE4; +0x30
			CoordStruct objectBuffer;
			CoordStruct const * const at = object->GetCoords(&objectBuffer); // slot 18
			CoordStruct tumble;
			Bounce.GetCoords(&tumble);
			int const distance = std::abs(tumble.X - at->X) + std::abs(tumble.Y - at->Y);
			AnimTypeClass * const type = Type;
			if (distance <= type->DamageRadius) { // +0x334
				int damage = FPU::Ftol(type->Damage); // +0x2A8
				object->ReceiveDamage(&damage, TacticalClass::AdjustForZ(distance), type->Warhead, nullptr, false,
					false, nullptr); // slot 91; 0x6D20E0; +0x330
			}
		}
	} else if (status == BounceClass::StatusImpact) {
		UnInit(); // slot 62
	}
	CoordStruct buffer;
	SetLocation(*Bounce.GetCoords(&buffer)); // slot 109
	return status;
}

// gamemd 0x426300 AnimClass::UnmarkAllOccupationBits(CoordStruct const &)
void AnimClass::UnmarkAllOccupationBits(CoordStruct const & coords)
{
	int const bit = CellClass::OccupationBitOfPosition(coords);
	CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y});
	int const ground = MapClass::Instance.GetZPos(coords);
	// The animation code's own copy of the bridge height (0x89A1B4), one
	// variable here.
	if (coords.Z < Unsorted::BridgeHeight + ground) {
		unsigned const low = (cell->OccupationFlags & 0xFFu) & ~(1u << (bit & 31)) & 0xFFu;
		cell->OccupationFlags = (cell->OccupationFlags & ~0xFFu) | low;
		if ((low & 0x1C) == 0) {
			cell->InfantryOwnerIndex = -1;
		}
	} else {
		unsigned const low = (cell->AltOccupationFlags & 0xFFu) & ~(1u << (bit & 31)) & 0xFFu;
		cell->AltOccupationFlags = (cell->AltOccupationFlags & ~0xFFu) | low;
		if ((low & 0x1C) == 0) {
			cell->AltInfantryOwnerIndex = -1;
		}
	}
}

// The removals are DynamicVectorClass::RemoveItem inlined after the search
// (slot 4). The original then runs the two sound controllers' destructors
// (0x405C00, the start sound's first) before clearing the two pointers and
// leaving its list; here the members' destructors follow the body.
// gamemd 0x4228E0 AnimClass::~AnimClass()
// gamemd 0x426590 AnimClass::~AnimClass() (deleting)
AnimClass::~AnimClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 (Ares 0.1): forgotten as a DestroyAnim.
		Library::Gamma1::Forget_Anim(this);
		// LIBRARY Gamma4 AttachEffect (Ares 0.4): an effect's animation.
		Library::Gamma4::Forget_Anim(this);
		// LIBRARY Delta4 attached effects (Phobos 0.4).
		Library::Delta4::Forget_Attached_Anim(this);
		// LIBRARY Gamma11 Damage.Delay= (Ares 2.0).
		Library::Gamma11::Forget_Anim(this);
		// LIBRARY Delta3 (Phobos 0.3): its invoker, damage clock, facings.
		Library::Delta3::Forget_Anim(this);
		// LIBRARY Delta4 (Phobos 0.4): a Trailer='s aircraft; the
		// AttachedSystem= ends.
		Library::Delta4::Forget_Anim_Visibility(this);
		Library::Delta4::Forget_Anim_System(this);
		// LIBRARY Delta6 Anim.Update= (Phobos 0.5).
		Library::Delta6::Forget_Firing_Anim(this);
	}
	if (Game::IsActive) { // 0xA8E9A0
		if (OwnerObject != nullptr) { // +0xCC
			// Whether another animation follows the same owner; the count
			// is read once.
			bool shared = false;
			int const count = Array.Count;
			for (int i = 0; i < count; ++i) {
				AnimClass const * const other = Array.Items[i];
				if (other != this && other->OwnerObject == OwnerObject) {
					shared = true;
					break;
				}
			}
			if (!shared) {
				OwnerObject->Extinguish();         // slot 95
				OwnerObject->HasParachute = false; // +0x84
			}
			OwnerObject = nullptr;
		}
		if (Type != nullptr && Type->IsVeins) { // +0xC8, +0x355
			CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y}); // 0x565730
			cell->Flags &= ~static_cast<unsigned>(CellFlag::AnimAttached); // +0x140
		}
		if (ObjectClass::Limbo()) { // 0x5F4D30, called directly
			DisplayClass::Instance.Remove(this); // 0x4A9770
		}
	}
	{
		DynamicVectorClass<AbstractClass *> & listeners = PointerExpiredNotification::NotifyInvalidType.Array; // 0xB0F670
		AbstractClass * const self = this;
		int const index = listeners.FindItemIndex(self);
		if (index != -1 && index < listeners.Count) {
			listeners.RemoveItem(index);
		}
	}
	if (Type != nullptr) {
		Type->FreeLoadedImage(); // 0x428DE0
	}
	StartSoundAudioController.EndLooping(); // +0x1A0; 0x406060
	StopSoundAudioController.EndLooping();  // +0x1B4
	OwnerObject = nullptr;
	Type = nullptr;
	// The unique id through the interface at +0x04 (0x410220).
	AnimClass * const self = this;
	if (Fetch_ID() == -2) {
		DynamicVectorClass<AnimClass *> & other = InitialValues::g_a83e00; // 0xA83E00
		int const index = other.FindItemIndex(self);
		if (index != -1 && index < other.Count) {
			other.RemoveItem(index);
		}
	} else {
		int const index = Array.FindItemIndex(self); // 0xA8E9A8
		if (index != -1 && index < Array.Count) {
			Array.RemoveItem(index);
		}
	}
	// ObjectClass::~ObjectClass (0x5F3B80) follows.
}

// gamemd 0x426540 AnimClass::GetClassID(ClassID *) const
long OPENYR_SYSTEM_CALL AnimClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x0E272DC3, 0x11D19C0F, 0xA00009B7, 0xD1AFDD24.
	*id = ClassIds::Anim;
	return 0;
}

#include "display/displayclass.h"
#include "game/initialvalues.h"

DynamicVectorClass<AnimClass *> & AnimClass::Array = InitialValues::AnimClass_Array;

// gamemd 0x424B50 AnimClass::SetOwnerObject(ObjectClass*)
void AnimClass::SetOwnerObject(ObjectClass * owner)
{
	// From the disassembly.
	if (OwnerObject != nullptr) {
		bool const onMap = IsOnMap;
		if (onMap) {
			DisplayClass::Instance.Remove(this);
		}
		// Whether another animation follows the same owner. The count is
		// read once.
		bool shared = false;
		int const count = Array.Count;
		for (int i = 0; i < count; ++i) {
			AnimClass const * const other = Array.Items[i];
			if (other != this && other->OwnerObject == OwnerObject) {
				shared = true;
				break;
			}
		}
		if (!shared) {
			OwnerObject->Extinguish();
			OwnerObject->HasParachute = false;
		}
		// The position on the map, asked for while still attached (slot
		// 18 adds the owner's), stored once detached.
		CoordStruct absolute;
		GetCoords(&absolute);
		OwnerObject = nullptr;
		SetLocation(absolute);
		if (onMap) {
			DisplayClass::Instance.Submit(this);
		}
	}
	if (owner != nullptr) {
		CoordStruct mine;
		GetCoords(&mine);
		// Taken out and put back whether on the map or not, unlike above.
		DisplayClass::Instance.Remove(this);
		owner->HasParachute = true;
		OwnerObject = owner;
		CoordStruct theirs;
		owner->GetCoords(&theirs);
		if constexpr (Library::Points) {
			// LIBRARY Delta3 UseCenterCoordsIfAttached= (Phobos 0.3): at the
			// object's centre.
			SetLocation(Library::Delta3::Center_Attached(Type) ? CoordStruct{0, 0, 0}
				: CoordStruct{mine.X - theirs.X, mine.Y - theirs.Y, mine.Z - theirs.Z});
		} else {
			SetLocation(CoordStruct{mine.X - theirs.X, mine.Y - theirs.Y, mine.Z - theirs.Z});
		}
		DisplayClass::Instance.Submit(this);
	}
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for AnimClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F0070 VectorClass<AnimClass *>::~VectorClass() (deleting)
// gamemd 0x4F00C0 DynamicVectorClass<AnimClass *>::~DynamicVectorClass() (deleting)
template VectorClass<AnimClass *>::~VectorClass();
// gamemd 0x4EBE40 VectorClass<AnimClass *>::operator==(VectorClass<AnimClass *> const &) const
template bool VectorClass<AnimClass *>::operator==(VectorClass<AnimClass *> const &) const;
// gamemd 0x4EBE80 VectorClass<AnimClass *>::SetCapacity(int, AnimClass * *)
template bool VectorClass<AnimClass *>::SetCapacity(int, AnimClass * *);
// gamemd 0x4EBFC0 DynamicVectorClass<AnimClass *>::SetCapacity(int, AnimClass * *)
template bool DynamicVectorClass<AnimClass *>::SetCapacity(int, AnimClass * *);
// gamemd 0x4EBF30 VectorClass<AnimClass *>::Clear()
template void VectorClass<AnimClass *>::Clear();
// gamemd 0x4E8960 DynamicVectorClass<AnimClass *>::Clear()
template void DynamicVectorClass<AnimClass *>::Clear();
// gamemd 0x4EBF60 VectorClass<AnimClass *>::FindItemIndex(AnimClass * const &) const
template int VectorClass<AnimClass *>::FindItemIndex(AnimClass * const &) const;
// gamemd 0x4EC070 DynamicVectorClass<AnimClass *>::FindItemIndex(AnimClass * const &) const
template int DynamicVectorClass<AnimClass *>::FindItemIndex(AnimClass * const &) const;
// gamemd 0x4EBFA0 VectorClass<AnimClass *>::GetItemIndex(AnimClass * const *) const
// gamemd 0x4E8990 VectorClass<AnimClass *>::GetItemIndex(AnimClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<AnimClass *>::GetItemIndex(AnimClass * const *) const;
// gamemd 0x4E89B0 VectorClass<AnimClass *>::GetItem(int) const
template AnimClass * VectorClass<AnimClass *>::GetItem(int) const;

// The vector functions the executable holds for AnimClass const *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x53C780 VectorClass<AnimClass const *>::~VectorClass() (deleting)
// gamemd 0x53C7D0 DynamicVectorClass<AnimClass const *>::~DynamicVectorClass() (deleting)
template VectorClass<AnimClass const *>::~VectorClass();
// gamemd 0x53C520 VectorClass<AnimClass const *>::operator==(VectorClass<AnimClass const *> const &) const
template bool VectorClass<AnimClass const *>::operator==(VectorClass<AnimClass const *> const &) const;
// gamemd 0x53C560 VectorClass<AnimClass const *>::SetCapacity(int, AnimClass const * *)
template bool VectorClass<AnimClass const *>::SetCapacity(int, AnimClass const * *);
// gamemd 0x53C6A0 DynamicVectorClass<AnimClass const *>::SetCapacity(int, AnimClass const * *)
template bool DynamicVectorClass<AnimClass const *>::SetCapacity(int, AnimClass const * *);
// gamemd 0x53C610 VectorClass<AnimClass const *>::Clear()
template void VectorClass<AnimClass const *>::Clear();
// gamemd 0x53C4C0 DynamicVectorClass<AnimClass const *>::Clear()
template void DynamicVectorClass<AnimClass const *>::Clear();
// gamemd 0x53C640 VectorClass<AnimClass const *>::FindItemIndex(AnimClass const * const &) const
template int VectorClass<AnimClass const *>::FindItemIndex(AnimClass const * const &) const;
// gamemd 0x53C750 DynamicVectorClass<AnimClass const *>::FindItemIndex(AnimClass const * const &) const
template int DynamicVectorClass<AnimClass const *>::FindItemIndex(AnimClass const * const &) const;
// gamemd 0x53C680 VectorClass<AnimClass const *>::GetItemIndex(AnimClass const * const *) const
// gamemd 0x53C4F0 VectorClass<AnimClass const *>::GetItemIndex(AnimClass const * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<AnimClass const *>::GetItemIndex(AnimClass const * const *) const;
// gamemd 0x53C510 VectorClass<AnimClass const *>::GetItem(int) const
template AnimClass const * VectorClass<AnimClass const *>::GetItem(int) const;

// gamemd 0x424C90 AnimClass::SetAttachedBullet(BulletClass *) (?)
void AnimClass::SetAttachedBullet(BulletClass * bullet)
{
	AttachedBullet = bullet;
}

// gamemd 0x424CA0 AnimClass::SetOwnerHouse(HouseClass *) (?)
void AnimClass::SetOwnerHouse(HouseClass * house)
{
	Owner = house;
}

#include "audio/vocclass.h"
#include "cell/cellclass.h"
#include "convert/colorscheme.h"
#include "display/displayclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/shpstruct.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "particle/particlesystemclass.h"
#include "particle/particletypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "smudge/smudgetypeclass.h"
#include "types/tiberiumclass.h"

#include <bit>

namespace {

// cdq / xor / sub: the absolute value of a draw (the most negative number
// stays as it is).
int Abs_Draw(int draw)
{
	int const sign = draw >> 31;
	return static_cast<int>((static_cast<unsigned>(draw) ^ static_cast<unsigned>(sign)) - static_cast<unsigned>(sign));
}

// `value % divisor` as idiv gives it (defined after the constructor, the
// function its fix is listed under).
int Remainder(int value, int divisor);

// The gravity both tumbles are started with: the double 0x3FF6666660000000
// (the float 1.4 widened).
double const TumbleGravity = std::bit_cast<double>(0x3FF6666660000000ull);

} // namespace

// gamemd 0x421EA0 AnimClass::AnimClass(AnimTypeClass *, CoordStruct const &, int, int, unsigned, int, bool)
AnimClass::AnimClass(AnimTypeClass * type, CoordStruct const & coords, int loopDelay, int loopCount, unsigned flags,
	int zAdjust, bool reverse)
{
	// ObjectClass's constructor (0x5F3900) has run. The members, in the
	// executable's words:
	Animation.Value = 0;                              // +0xAC
	Animation.HasChanged = false;                     // +0xB0
	Animation.Timer.StartTime = Unsorted::CurrentFrame; // +0xB4
	Animation.Timer.TimeLeft = 0;                     // +0xBC
	Animation.Rate = 0;                               // +0xC0
	Animation.Step = 1;                               // +0xC4
	Type = type;                                      // +0xC8
	OwnerObject = nullptr;                            // +0xCC
	unknown_D0 = -1;                                  // +0xD0
	LightConvert = nullptr;                           // +0xD4
	LightConvertIndex = -1;                           // +0xD8
	TintColor = 1000;                                 // +0xFC
	ZAdjust = 0;                                      // +0x100
	YSortAdjust = 0;                                  // +0x104
	FlamingGuyCoords = CoordStruct{0, 0, 0};          // +0x108  the zero coordinates at 0x89A178
	FlamingGuyRetries = 0;                            // +0x114
	IsBuildingAnim = false;                           // +0x118
	UnderTemporal = false;                            // +0x119
	Paused = false;                                   // +0x11A
	Unpaused = false;                                 // +0x11B
	PausedAnimFrame = 0;                              // +0x11C
	Reverse = false;                                  // +0x120
	// BounceClass's construction, inlined: three zero doubles and two
	// identity quaternions (0x645C30 with 0, 0, 0, 1.0); the position and
	// velocity are not written.
	Bounce.Elasticity = 0.0;                          // +0x128
	Bounce.Gravity = 0.0;
	Bounce.MaxVelocity = 0.0;
	Bounce.CurrentAngle = Quaternion{0.0f, 0.0f, 0.0f, 1.0f};    // +0x158
	Bounce.AngularVelocity = Quaternion{0.0f, 0.0f, 0.0f, 1.0f}; // +0x168
	Accum = 1.0;                                      // +0x188
	TranslucencyLevel = 0;                            // +0x178
	TimeToDie = false;                                // +0x179
	AttachedBullet = nullptr;                         // +0x17C
	Owner = nullptr;                                  // +0x180
	LoopDelay = loopDelay;                            // +0x184
	AnimFlags = flags;                                // +0x190
	HasExtras = false;                                // +0x194
	RemainingIterations = 1;                          // +0x195
	UseCellLightConvert = false;                      // +0x196
	DeleteOnMapCleanup = false;                       // +0x197
	IsInert = false;                                  // +0x198
	IsFogged = false;                                 // +0x199
	FlamingGuyExpire = false;                         // +0x19A
	UnableToContinue = false;                         // +0x19B
	SkipProcessOnce = true;                           // +0x19C
	Invisible = false;                                // +0x19D
	PowerOff = false;                                 // +0x19E
	PaletteName[0] = '\0';                            // +0xDC
	Create_ID();
	// The two sound handles' constructors (0x405BE0) have run as members.
	Array.AddItem(this); // 0xA8E9A8: the vector's own growth rule, inlined
	IsAlive = true;      // +0x90

	if (Type == nullptr) {
		// AnimClass::UnInit (0x4255B0), inlined: without a type the sound
		// part does nothing.
		if (OwnerObject != nullptr) {
			OwnerObject->AnimPointerExpired(this); // slot 24
		}
		SetOwnerObject(nullptr);
		StartSoundAudioController.EndLooping(); // +0x1A0
		if (!IsInert && Type != nullptr && Type->StopSound != -1) {
			CoordStruct at;
			GetCoords(&at); // slot 18
			VocClass::PlayAt(Type->StopSound, at, &StopSoundAudioController);
		}
		ObjectClass::UnInit();
		return;
	}

	YSortAdjust = Type->YSortAdjust; // +0x340
	if (Type->End == -1) { // +0x2C0
		// The picture's frame count (the word at +6). Without a picture
		// the original reads through a null pointer; End stays -1 here.
		if (SHPStruct const * const image = Type->GetImage()) { // slot 39
			Type->End = image->Frames;
			if (Type->Shadow) { // +0x372: half the frames are shadows
				Type->End /= 2;
			}
		}
	}
	if (Type->LoopEnd == -1) { // +0x2BC
		Type->LoopEnd = Type->End;
	}
	ZAdjust = zAdjust != 0 ? zAdjust : Type->ZAdjust; // +0x348

	int rate = Type->Rate; // +0x2B0
	if ((Type->RandomRateMin != 0 || Type->RandomRateMax != 0) && Type->RandomRateMin <= Type->RandomRateMax) { // +0x2E4, +0x2E8
		rate = ScenarioClass::Instance->Random.RandomRanged(Type->RandomRateMin, Type->RandomRateMax);
	}
	if (Type->Normalized) { // +0x362
		rate = GameOptionsClass::Instance.GetAnimSpeed(rate);
	}
	// The stage timer starts now. (The timer's clock word, +0xB8, takes
	// an uninitialized stack word in the original; it is left alone.)
	Animation.Timer.StartTime = Unsorted::CurrentFrame;
	Animation.Timer.TimeLeft = rate;
	Animation.Rate = rate;
	Animation.Value = 0;

	if (Type->Layer == Layer::Air || Type->Layer == Layer::Top) { // +0x364: 3 or 4
		SetZ(RulesClass::Instance->FlightLevel); // +0x7B4
	} else {
		ObjectClass::SetHeight(0);
	}

	if (reverse) {
		Reverse = true;
	}
	if (Type->Reverse || Reverse) { // +0x371
		Animation.Value = Type->LoopEnd - 1;
		Animation.Step = -Animation.Step;
	}

	Randomizer & random = ScenarioClass::Instance->Random; // +0x218
	if (!Type->Bouncer && !Type->IsMeteor) { // +0x35A, +0x356
		ObjectClass::Unlimbo(coords, DirType::North);
	} else {
		HasExtras = true;
		CoordStruct start;
		Vector3D<float> velocity;
		if (Type->IsMeteor) {
			int const first = random.Random();
			int const second = random.Random();
			// 2 * MaxXYVel, truncated: the range of each sideways speed.
			int const range = FPU::Ftol(FPU::Chop_Add(Type->MaxXYVel, Type->MaxXYVel)); // +0x328
			float y = FPU::Chop_To_Float(FPU::Chop_Subtract(static_cast<double>(Remainder(Abs_Draw(first), range)), Type->MaxXYVel));
			float x = FPU::Chop_To_Float(FPU::Chop_Subtract(static_cast<double>(Remainder(Abs_Draw(second), range)), Type->MaxXYVel));
			float const z = FPU::Chop_To_Float(Type->MinZVel); // +0x318
			// fcomp with C0 tested: X below -Y (or not a number) turns
			// both sideways speeds around.
			if (!(x >= -y)) {
				x = -x;
				y = -y;
			}
			velocity.X = x;
			velocity.Y = y;
			velocity.Z = z;
			// It starts 51 to 70 steps back along that velocity.
			int const steps = 70 - Abs_Draw(random.Random() % 20);
			start.X = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(coords.X),
				FPU::Chop_Multiply(static_cast<double>(steps), static_cast<double>(x))));
			start.Y = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(coords.Y),
				FPU::Chop_Multiply(static_cast<double>(steps), static_cast<double>(y))));
			start.Z = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(coords.Z),
				FPU::Chop_Multiply(static_cast<double>(steps), static_cast<double>(z))));
			ObjectClass::Unlimbo(start, DirType::North);
			// Where it is now (AnimClass::GetCoords, inlined).
			CoordStruct own;
			ObjectClass::GetCoords(&own);
			if (OwnerObject != nullptr) {
				CoordStruct owner;
				OwnerObject->GetCoords(&owner); // slot 18
				start = CoordStruct{own.X + owner.X, own.Y + owner.Y, own.Z + owner.Z};
			} else {
				start = own;
			}
		} else {
			ObjectClass::Unlimbo(coords, DirType::North);
			CoordStruct own;
			ObjectClass::GetCoords(&own);
			if (OwnerObject != nullptr) {
				CoordStruct owner;
				OwnerObject->GetCoords(&owner); // slot 18
				start = CoordStruct{owner.X + own.X, owner.Y + own.Y, owner.Z + own.Z};
			} else {
				start = own;
			}
			start.Z += 10;
			int const first = random.Random();
			int const second = random.Random();
			int const third = random.Random();
			int const range = FPU::Ftol(FPU::Chop_Add(Type->MaxXYVel, Type->MaxXYVel));
			double const sideY = FPU::Chop_Subtract(static_cast<double>(Remainder(Abs_Draw(second), range)), Type->MaxXYVel);
			// The upward speed: MinZVel plus a whole number below
			// (+0x320) - MinZVel + 1.
			int const rise = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Subtract(Type->unknown_double_320, Type->MinZVel), 1.0)); // 0x7E1718
			velocity.Z = FPU::Chop_To_Float(FPU::Chop_Add(static_cast<double>(Remainder(Abs_Draw(first), rise)), Type->MinZVel));
			velocity.X = FPU::Chop_To_Float(FPU::Chop_Subtract(static_cast<double>(Remainder(Abs_Draw(third), range)), Type->MaxXYVel));
			velocity.Y = FPU::Chop_To_Float(sideY);
		}
		Bounce.Initialize(start, Type->Elasticity, TumbleGravity, 0.0, velocity, 0.0); // +0x128; type +0x310
	}

	if (Type == RulesClass::Instance->DropZoneAnim) { // +0x147C
		// cdq / and 0xFF / add / sar 8: the radius in cells, toward zero.
		// (Read again for the second call.)
		MapClass::Instance.RevealArea2(&coords, RulesClass::Instance->DropZoneRadius / 256, HouseClass::CurrentPlayer, // +0x14BC; 0xA83D4C
			false, false, false, true, false);
		MapClass::Instance.RevealArea2(&coords, RulesClass::Instance->DropZoneRadius / 256, HouseClass::CurrentPlayer,
			false, false, false, true, true);
	}

	// imul cl on the low bytes: the product is kept as a byte.
	int const loops = loopCount > 1 ? loopCount : 1;
	unsigned char iterations = static_cast<unsigned char>(
		static_cast<signed char>(static_cast<unsigned char>(Type->LoopCount)) * static_cast<signed char>(static_cast<unsigned char>(loops))); // +0x2C4
	if (iterations <= 1) {
		iterations = 1;
	}
	RemainingIterations = iterations; // +0x195

	if (LoopDelay == 0) {
		Start();
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 AttachedSystem= (Phobos 0.4): its particle system.
		Library::Delta4::Anim_System(this);
	}
}

namespace {

// `value % divisor` as idiv gives it: a divisor of 0 (a velocity range
// below one half) stops the executable with a division fault, and so does
// the most negative draw by -1.
int Remainder(int value, int divisor)
{
	if constexpr (Fixes::Enabled) {
		// FIX AnimVelocityRangeZero: the executable divides by a velocity
		// range of 0 (idiv, a division fault), or the most negative draw by
		// -1; this answers 0 for both.
		if (divisor == 0 || divisor == -1) {
			return 0;
		}
	}
	return value % divisor;
}

} // namespace

// gamemd 0x425530 AnimClass::Limbo()
bool AnimClass::Limbo()
{
	if (Type != nullptr && Type->IsVeins) { // +0x355
		// The position's X and Y are handed over as the lepton pair.
		Point2D const where{Location.X, Location.Y}; // +0x9C
		MapClass::Instance.GetTargetCell(where)->Flags &= ~static_cast<unsigned>(CellFlag::AnimAttached);
	}
	if (ObjectClass::Limbo()) {
		DisplayClass::Instance.Remove(this);
		return true;
	}
	return false;
}

// gamemd 0x4255B0 AnimClass::UnInit()
void AnimClass::UnInit()
{
	if (OwnerObject != nullptr) { // +0xCC
		OwnerObject->AnimPointerExpired(this); // slot 24
	}
	SetOwnerObject(nullptr);
	StartSoundAudioController.EndLooping(); // +0x1A0
	if (!IsInert && Type != nullptr && Type->StopSound != -1) { // +0x198; +0x2FC
		CoordStruct at;
		GetCoords(&at); // slot 18
		VocClass::PlayAt(Type->StopSound, at, &StopSoundAudioController); // +0x1B4
	}
	ObjectClass::UnInit();
}

// gamemd 0x424CE0 AnimClass::Start()
void AnimClass::Start()
{
	Mark(MarkType::Change); // slot 73
	if (!IsInert && Type->Report != -1) { // +0x198; +0x2F8
		CoordStruct at;
		GetCoords(&at); // slot 18
		VocClass::PlayAt(Type->Report, at, &StartSoundAudioController); // +0x1A0
	} else {
		StartSoundAudioController.Stop();
	}
	StopSoundAudioController.Stop(); // +0x1B4
	if constexpr (Library::Points) {
		// LIBRARY Delta4 DetachedReport= (Phobos 0.4).
		Library::Delta4::Detached_Report(this);
	}

	if (Type->MiddleFrameIndex == 0) { // +0x298
		Middle();
	}

	if (IsInert || !Type->TiberiumChainReaction) { // +0x357
		return;
	}
	CoordStruct at;
	GetCoords(&at);
	CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{at.X, at.Y});
	int const tiberium = cell->GetContainedTiberiumIndex();
	if (tiberium == -1) {
		return;
	}
	TiberiumClass const * const ore = TiberiumClass::Array.Items[tiberium];
	cell->ReduceTiberium(cell->OverlayData + 1); // +0x11E
	if (ore->Debris.Count > 0) { // +0xD4
		Randomizer & random = ScenarioClass::Instance->Random;
		// LIBRARY Gamma5 [Tiberium] Debris.Chance= (Ares 0.5): a percent
		// draw in the series.
		if (Library::Points && Library::Gamma5::In_Series() ? Library::Gamma5::Debris_Rolls(ore)
		                                                    : Abs_Draw(random.Random()) % 3 == 0) {
			// One of the ore's debris animations, 10 leptons up. (The
			// position is asked for and the pick drawn after the block
			// was had; a failed allocation skips both and the original
			// then writes the two fields through a null pointer. Nothing
			// is written here without an animation.)
			CoordStruct up;
			GetCoords(&up);
			up.Z += 10;
			int const pick = random.RandomRanged(0, ore->Debris.Count - 1);
			AnimClass * const debris = GameNew<AnimClass>(ore->Debris.Items[pick], up, 0, 1, 0x600u, 0, false); // +0xC8
			if (debris != nullptr) {
				debris->LightConvert = ColorScheme::Array.Items[ore->Color]->LightConvert; // +0xD4; ore +0xC0, scheme +0x30C (items 0xB054D4)
				debris->TintColor = static_cast<short>(cell->Intensity_Normal);           // +0xFC; cell +0x10A, sign-extended
			}
		}
	}
	CoordStruct const here = Location; // +0x9C
	// LIBRARY Gamma5 [Tiberium] ExplosionDamage=, ExplosionWarhead= (Ares 0.5).
	MapClass::DamageArea(here,
		Library::Points ? Library::Gamma5::Explosion_Damage(ore) : RulesClass::Instance->TiberiumExplosionDamage, nullptr,
		Library::Points ? Library::Gamma5::Explosion_Warhead(ore) : RulesClass::Instance->C4Warhead, // +0x568, +0xFA8
		false, nullptr);
	cell->RecalcAttributes(-1);
	MapClass::Instance.ResetZones(cell->MapCoords);
	MapClass::Instance.RecalculateSubZones(cell->MapCoords);
}

// gamemd 0x424F00 AnimClass::Middle()
void AnimClass::Middle()
{
	CoordStruct at;
	GetCoords(&at); // slot 18
	// cdq / and 0xFF / add / sar 8: each coordinate over 256 toward zero.
	CellStruct const position{static_cast<short>(at.X / 256), static_cast<short>(at.Y / 256)};
	CellClass * const cell = MapClass::Instance.GetCellAt(position);
	if constexpr (Library::Points) {
		// LIBRARY Delta4 VeinDamage=, VeinholeWarhead= (Phobos 0.4).
		Library::Delta4::Vein_Attack(this);
	}

	int width = 30;
	int height = 30;
	if (SHPStruct * const image = GetImage()) { // slot 27
		if (Type->MiddleFrameWidth == -1) { // +0x29C
			RectangleStruct bounds;
			Type->MiddleFrameWidth = image->GetFrameBounds(&bounds, Type->MiddleFrameIndex)->Width; // +0x298
		}
		if (Type->MiddleFrameHeight == -1) { // +0x2A0
			RectangleStruct bounds;
			Type->MiddleFrameHeight = image->GetFrameBounds(&bounds, Type->MiddleFrameIndex)->Height;
		}
		width = Type->MiddleFrameWidth;
		height = Type->MiddleFrameHeight;
	}

	if (Type->SpawnsParticle != -1) { // +0x2CC
		// The count is read again each time round.
		for (int i = 0; i < Type->NumParticles; ++i) { // +0x2D0
			CoordStruct here = Location; // +0x9C
			if constexpr (Library::Points) {
				// LIBRARY Gamma8 SpawnsParticle.RangeMinimum=, .RangeMaximum=
				// (Ares 0.C): a section of the circle each.
				here = Library::Gamma8::Particle_Spawn_Place(Type, i, here);
			}
			static_cast<ParticleSystemClass *>(Game::ScenarioParticleSystem) // 0xA8ED78
				->SpawnParticle(ParticleTypeClass::Array.Items[Type->SpawnsParticle], &here);
		}
	}

	if (GetHeight() >= 30) { // slot 114
		return;
	}
	bool burn = false;
	if (Type->Scorch) { // +0x36B
		if (!Type->Crater) { // +0x36D
			burn = true;
		} else {
			// A draw from 0 to 0x7FFFFFFE times the double at 0x7E3570
			// (one over 0x7FFFFFFE), compared with one half.
			int const draw = ScenarioClass::Instance->Random.RandomRanged(0, 0x7FFFFFFE);
			burn = FPU::Chop_Multiply(static_cast<double>(draw), 4.656612877414201e-10) < 0.5;
		}
	}
	if (burn) {
		CoordStruct where;
		GetCoords(&where);
		SmudgeTypeClass::CreateRandomBurn(where, width, height, false);
		return;
	}
	if (Type->Crater) {
		// LIBRARY Delta6 Crater.DestroyTiberium= (Phobos 0.5).
		if (!(Library::Points && !Library::Delta6::Crater_Destroys(Type))) {
			cell->ReduceTiberium(6);
		}
		CoordStruct where;
		GetCoords(&where);
		if (Type->ForceBigCraters) { // +0x36E
			SmudgeTypeClass::CreateRandomCrater(where, 300, 300, true);
		} else {
			SmudgeTypeClass::CreateRandomCrater(where, width, height, false);
		}
	}
}

// gamemd 0x422C70 AnimClass::DrawIfVisible(RectangleStruct *, bool, DWORD)
// (Ghidra's FUN_00422C70; slot 65 of AnimClass's vtable.)
bool AnimClass::DrawIfVisible(RectangleStruct * bounds, bool force, unsigned unknown)
{
	if (LoopDelay != 0) { // +0x184
		return false;
	}
	return ObjectClass::DrawIfVisible(bounds, force, unknown);
}

#include "runtime/crc.h"

// gamemd 0x4253B0 AnimClass::Save(IStream *, int)
long OPENYR_SYSTEM_CALL AnimClass::Save(IStream * stream, int clearDirty)
{
	LightConvertIndex = -1; // +0xD8
	if (LightConvert != nullptr) { // +0xD4
		for (int i = ColorScheme::Array.Count - 1; i >= 0; --i) { // 0xB054D0
			if (LightConvert == ColorScheme::Array.Items[i]->LightConvert) { // +0x30C
				LightConvertIndex = i;
				break;
			}
		}
	}
	return Internal_Save(stream, clearDirty); // 0x410320
}

// gamemd 0x425150 AnimClass::PointerExpired(AbstractClass *, bool)
void AnimClass::PointerExpired(AbstractClass * object, bool removed)
{
	ObjectClass::PointerExpired(object, removed); // 0x5F5230
	// LIBRARY Delta4 DetachOnCloak=no (Phobos 0.4): kept on a techno that
	// cloaks.
	if (OwnerObject == object && object != nullptr
		&& !(Library::Points && Library::Delta4::Stays_On_Cloak(this, object, removed))) { // +0xCC
		DisplayClass::Instance.Remove(this); // 0x4A9770 on 0x87F7E8
		OwnerObject->AnimPointerExpired(this); // slot 24
		OwnerObject = nullptr;
		UnableToContinue = true; // +0x19B
		Mark(MarkType::Up);      // slot 73
	}
	if (Type == object) { // +0xC8
		Type = nullptr;
	}
	if (AttachedBullet == object) { // +0x17C
		AttachedBullet = nullptr;
		UnInit(); // slot 62
	}
	if (Owner == object) { // +0x180
		AttachedBullet = nullptr; // quirk kept: the bullet, not the house, is cleared
		UnInit();
	}
}

// gamemd 0x425410 AnimClass::ComputeCRC(CRCEngine &) const
void AnimClass::ComputeCRC(CRCEngine & crc) const
{
	ObjectClass::ComputeCRC(crc); // 0x5F6250
	if (OwnerObject != nullptr) {
		crc(OwnerObject->Fetch_ID()); // IRTTITypeInfo slot 4
	}
	crc(unknown_D0);  // +0xD0
	crc(TintColor);   // +0xFC
	crc(ZAdjust);     // +0x100
	crc(YSortAdjust); // +0x104
	crc(LoopDelay);   // +0x184
	crc(Accum);       // +0x188
	crc(static_cast<int>(AnimFlags)); // +0x190
	crc(HasExtras);   // +0x194
	crc(static_cast<int>(RemainingIterations)); // +0x195, as an int (see the header)
	crc(UseCellLightConvert); // +0x196
	crc(DeleteOnMapCleanup);  // +0x197
	crc(UnableToContinue);    // +0x19B
	crc(SkipProcessOnce);     // +0x19C
	crc(PowerOff);            // +0x19E
}

#include "types/tiberiumclass.h"

// gamemd 0x4261D0 AnimClass::Reset_Tiberium_LightConvert() (?)
void AnimClass::Reset_Tiberium_LightConvert()
{
	for (int i = 0; i < Array.Count; ++i) { // 0xA8E9B8, read anew each time
		AnimClass * const anim = Array.Items[i]; // 0xA8E9AC
		if (!anim->Type->IsAnimatedTiberium) {   // +0xC8, +0x360
			continue;
		}
		// The location copied; GetTargetCell reads its X and Y.
		CoordStruct const location = anim->Location; // +0x9C
		Point2D const leptons{location.X, location.Y};
		CellClass * const cell = MapClass::Instance.GetTargetCell(leptons); // 0x565730 on 0x87F7E8
		int const index = cell->GetContainedTiberiumIndex();                  // 0x485010
		if (index == -1) {
			continue;
		}
		TiberiumClass * const tiberium = TiberiumClass::Array.Items[index]; // 0xB0F4EC
		if (tiberium == nullptr) {
			continue;
		}
		anim->LightConvert = ColorScheme::Array.Items[tiberium->Color]->LightConvert; // 0xB054D4; +0xC0; +0x30C; +0xD4
	}
}
