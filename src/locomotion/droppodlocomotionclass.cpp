#include "locomotion/droppodlocomotionclass.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "audio/vocclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/game.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "library/delta4.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/randomizer.h"
#include "saveload/classids.h"
#include "techno/technoclass.h"
#include "types/weapontypeclass.h"

#include <cstdint>

namespace {

// The zero coordinate at 0x8A0820 (three constant zeros).
const CoordStruct ZeroCoord{InitialValues::g_8a0820, InitialValues::g_8a0824, InitialValues::g_8a0828};

bool Same(CoordStruct const & left, CoordStruct const & right)
{
	return left.X == right.X && left.Y == right.Y && left.Z == right.Z;
}

// The name of the smoke left behind every sixth frame (0x820320).
char const SmokeName[] = "SMOKEY";

} // namespace

// gamemd 0x4B5AB0 DropPodLocomotionClass::DropPodLocomotionClass()
DropPodLocomotionClass::DropPodLocomotionClass()
	: LocomotionClass() // 0x55A6C0
{
	OutOfMap = false;              // +0x1C
	DestinationCoords = ZeroCoord; // +0x20
	Piggybackee = nullptr;         // +0x2C
}

// gamemd 0x4B5B00 DropPodLocomotionClass::~DropPodLocomotionClass()
// gamemd 0x4B66F0 DropPodLocomotionClass::~DropPodLocomotionClass() (deleting)
DropPodLocomotionClass::~DropPodLocomotionClass()
{
	if (Piggybackee != nullptr) {
		Piggybackee->Release();
	}
}

// gamemd 0x4B6470 DropPodLocomotionClass::QueryInterface(REFIID, void **)
// gamemd 0x4B6740 DropPodLocomotionClass::QueryInterface(REFIID, void **)
// gamemd 0x4B6770 DropPodLocomotionClass::QueryInterface(REFIID, void **)
// The second and third addresses are the entries on the ILocomotion and
// IPiggyback interfaces (`this` moved back 4 or 0x18 bytes, then a jump to
// the first).
long OPENYR_SYSTEM_CALL DropPodLocomotionClass::QueryInterface(ClassID const & interfaceId, void ** out)
{
	long result = LocomotionClass::QueryInterface(interfaceId, out); // 0x55A9B0
	if (static_cast<int>(result) == static_cast<int>(0x80004002u)) { // E_NOINTERFACE
		if (Platform_SameId(interfaceId, IID_IPiggyback)) { // 0x7E9B10
			*out = static_cast<IPiggyback *>(this); // +0x18
		}
		if (*out == nullptr) {
			return static_cast<long>(0x80004002u);
		}
		AddRef(); // slot 1
		result = 0;
	}
	return result;
}

// gamemd 0x4B66A0 DropPodLocomotionClass::AddRef()
// gamemd 0x4B6750 DropPodLocomotionClass::AddRef()
// gamemd 0x4B6780 DropPodLocomotionClass::AddRef()
unsigned long OPENYR_SYSTEM_CALL DropPodLocomotionClass::AddRef()
{
	return LocomotionClass::AddRef(); // 0x55A950
}

// gamemd 0x4B66B0 DropPodLocomotionClass::Release()
// gamemd 0x4B6760 DropPodLocomotionClass::Release()
// gamemd 0x4B6790 DropPodLocomotionClass::Release()
unsigned long OPENYR_SYSTEM_CALL DropPodLocomotionClass::Release()
{
	return LocomotionClass::Release(); // 0x55A970
}

// gamemd 0x4B6200 DropPodLocomotionClass::GetClassID(CLSID *)
long OPENYR_SYSTEM_CALL DropPodLocomotionClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 4A582745, 11D19839, A00009B7, D1AFDD24.
	*id = ClassIds::DropPodLocomotion;
	return 0;
}

// gamemd 0x4B5B40 DropPodLocomotionClass::Destination()
CoordStruct OPENYR_SYSTEM_CALL DropPodLocomotionClass::Destination()
{
	return DestinationCoords; // +0x20
}

// gamemd 0x4B65F0 DropPodLocomotionClass::Drawing_Code()
int OPENYR_SYSTEM_CALL DropPodLocomotionClass::Drawing_Code()
{
	return OutOfMap ? 1 : 0; // +0x1C
}

// gamemd 0x4B63B0 DropPodLocomotionClass::Begin_Piggyback(ILocomotion *)
long OPENYR_SYSTEM_CALL DropPodLocomotionClass::Begin_Piggyback(ILocomotion * pointer)
{
	if (pointer == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	if (Piggybackee != nullptr) { // +0x2C
		return static_cast<long>(0x80004005u); // E_FAIL
	}
	Piggybackee = pointer;
	pointer->AddRef();
	return 0;
}

// gamemd 0x4B6400 DropPodLocomotionClass::End_Piggyback(ILocomotion **)
long OPENYR_SYSTEM_CALL DropPodLocomotionClass::End_Piggyback(ILocomotion ** pointer)
{
	if (pointer == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	if (Piggybackee != nullptr) {
		*pointer = Piggybackee;
		Piggybackee = nullptr;
		return 0;
	}
	return 1; // S_FALSE
}

// gamemd 0x4B6440 DropPodLocomotionClass::Is_Ok_To_End()
bool OPENYR_SYSTEM_CALL DropPodLocomotionClass::Is_Ok_To_End()
{
	return !Is_Moving() && Piggybackee != nullptr; // slot 4
}

// gamemd 0x4B66C0 DropPodLocomotionClass::Is_Piggybacking()
bool OPENYR_SYSTEM_CALL DropPodLocomotionClass::Is_Piggybacking()
{
	return Piggybackee != nullptr;
}

// gamemd 0x4B6240 DropPodLocomotionClass::Load(IStream *)
long OPENYR_SYSTEM_CALL DropPodLocomotionClass::Load(IStream * stream)
{
	long const result = Load_Image(stream); // 0x55AAC0
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The image brought the saved pointer along; it is dropped without a
	// release (the vtables stored again here are the language's part).
	Piggybackee = nullptr;
	// One byte: whether a locomotor was underneath. A read that fails
	// leaves the byte as it was in the original (the low byte of the
	// stream pointer's stack slot); no locomotor here.
	unsigned char present = 0;
	stream->Read(&present, 1, nullptr);
	if (present != 0) {
		void * loaded = nullptr;
		long const loadResult = Platform_OleLoadFromStream(stream, IID_ILocomotion, &loaded); // 0x7ED358
		Piggybackee = static_cast<ILocomotion *>(loaded);
		return loadResult;
	}
	return result;
}

void DropPodLocomotionClass::Pack_Image(unsigned char * image) const
{
	Pack_Base(image, 0x7E8344u, 0x7E8278u);
	Put32(image, 0x18, 0x7E8254u);
	image[0x1C] = OutOfMap ? 1 : 0;
	PutCoord(image, 0x20, DestinationCoords);
	Put32(image, 0x2C, IdOf(Piggybackee));
}

void DropPodLocomotionClass::Unpack_Image(unsigned char const * image)
{
	LocomotionClass::Unpack_Image(image);
	OutOfMap = image[0x1C] != 0;
	DestinationCoords = GetCoord(image, 0x20);
	Piggybackee = reinterpret_cast<ILocomotion *>(static_cast<std::uintptr_t>(Get32(image, 0x2C)));
}

// gamemd 0x4B62C0 DropPodLocomotionClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL DropPodLocomotionClass::Save(IStream * stream, int clearDirty)
{
	return Save_With_Piggybackee(stream, clearDirty, Piggybackee); // +0x2C
}

// gamemd 0x4B64E0 DropPodLocomotionClass::Piggyback_CLSID(CLSID *)
long OPENYR_SYSTEM_CALL DropPodLocomotionClass::Piggyback_CLSID(ClassID * classId)
{
	return Piggyback_CLSID_Of(classId, &Piggybackee); // +0x2C
}

// gamemd 0x4B5B70 DropPodLocomotionClass::Process()
bool OPENYR_SYSTEM_CALL DropPodLocomotionClass::Process()
{
	ObjectClass * const object = LinkedTo; // +0x0C
	TechnoClass * const techno = static_cast<TechnoClass *>(object);
	RulesClass const * const rules = RulesClass::Instance; // 0x8871E0
	CoordStruct const before = object->Location; // +0x9C
	CoordStruct at = before;

	// A tenth of the height plus 2 leptons a frame, at least DropPodSpeed,
	// along DropPodAngle: down, and toward the destination along X (from
	// the east; from the west when it came from outside the map).
	int speed = object->GetHeight() / 10 + 2; // slot 114
	// LIBRARY Delta4 DropPod.Speed=, DropPod.Angle=, DropPod.Weapon= and
	// the rest by type (Phobos 0.4), here and below.
	int const least = Library::Points ? Library::Delta4::Pod_Speed(techno, rules->DropPodSpeed)
		: rules->DropPodSpeed;  // +0x5AC
	if (least > speed) {
		speed = least;
	}
	double const step = static_cast<double>(speed);
	double const angle = Library::Points ? Library::Delta4::Pod_Angle(techno, rules->DropPodAngle)
		: rules->DropPodAngle; // +0x5B0
	if (OutOfMap) { // +0x1C
		at.X = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(angle), step), static_cast<double>(at.X))); // 0x4CAD00
	} else {
		at.X = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(at.X), FPU::Chop_Multiply(Math::cos(angle), step)));
	}
	at.Z = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(at.Z), FPU::Chop_Multiply(Math::sin(angle), step))); // 0x4CACB0

	if (object->GetHeight() > 0) {
		// Still falling.
		object->SetLocation(at); // slot 109
		WeaponTypeClass * const weapon = Library::Points ? Library::Delta4::Pod_Weapon(techno, rules->DropPodWeapon)
			: rules->DropPodWeapon; // +0x5A4
		if constexpr (Library::Points) {
			// LIBRARY Gamma6 [General] DropPodTrailer= (Ares 0.7): the
			// trailer with or without the weapon, in place of the smoke
			// below; Delta4 DropPod.Trailer= and its .Attached= and
			// .SpawnDelay= (Phobos 0.4).
			Library::Delta4::Pod_Trailer(techno, before);
		}
		if (weapon == nullptr) {
			return true;
		}
		if (Unsorted::CurrentFrame % 6 == 0 && (Library::Points ? !Library::Gamma6::In_Series() : true)) { // 0xA8ED84
			// The original indexes the list with whatever FindIndex answers;
			// without a SMOKEY type no smoke is made here.
			int const smoke = AnimTypeClass::FindIndex(SmokeName); // 0x427CB0
			if (smoke >= 0) {
				new AnimClass(AnimTypeClass::ArrayItems[smoke], before, 0, 1, 0x600, 0, false); // 0x421EA0
			}
		}
		// (LIBRARY Delta4 DropPod.Weapon.HitLandOnly= (Phobos 0.4): not
		// while falling.)
		if (Unsorted::CurrentFrame % 3 == 0 && !(Library::Points && !Library::Delta4::Pod_Falls_Firing(techno))) {
			// The pod fires at the ground around its destination unless the
			// object nearest there is a friend.
			CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{DestinationCoords.X, DestinationCoords.Y}); // 0x565730
			ObjectClass * const nearest = cell->FindTechnoNearestTo(Point2D{0, 0}, false, nullptr); // 0x47C3D0
			if (!techno->Owner->IsAlliedWith(nearest)) { // +0x21C; 0x4F9A90
				CoordStruct spot{0, 0, 0};
				MapClass::GetRandomCoordsNear(spot, DestinationCoords, 85, false); // 0x49F420
				// The original divides by the sound count unchecked.
				if (weapon->Report.Count > 0) { // +0xCC
					unsigned const pick = static_cast<unsigned>(Randomizer::Global.Random()) % static_cast<unsigned>(weapon->Report.Count); // 0x886B88
					VocClass::PlayAt(weapon->Report.Items[pick], at, nullptr); // +0xC0; 0x7509E0
				}
				int const damage = weapon->Damage * 2; // +0xA4
				MapClass::DamageArea(spot, damage, techno, weapon->Warhead, true, nullptr); // +0xAC; 0x489280
				int const zAdjust = Game::GetExplosionZAdjust(spot); // 0x48ACE0
				AnimTypeClass * const type = MapClass::SelectDamageAnimation(damage, weapon->Warhead, static_cast<LandType>(0), spot); // 0x48A4F0
				new AnimClass(type, spot, 0, 1, 0x2600, zAdjust, false);
			}
		}
		return true;
	}

	// Down: the locomotor underneath takes over; the pod lives until the
	// end of this call (one more reference meanwhile).
	object->SetHeight(0); // slot 115
	CoordStruct const landed = object->Location;
	object->Limbo(); // slot 53
	if constexpr (Library::Points) {
		// LIBRARY Delta4 DropPod.Weapon.HitLandOnly= (Phobos 0.4): the one
		// shot where it came down.
		Library::Delta4::Pod_Landing_Shot(techno, landed, DestinationCoords,
			Library::Delta4::Pod_Weapon(techno, rules->DropPodWeapon));
	}
	AddRef();
	FootClass * const foot = static_cast<FootClass *>(object);
	if (foot->Locomotor != nullptr) { // +0x674
		foot->Locomotor->Release();
	}
	foot->Locomotor = nullptr;
	End_Piggyback(&foot->Locomotor); // IPiggyback slot 4
	if (!object->Unlimbo(landed, static_cast<DirType>(0))) { // slot 54
		// No room: it blows up where it came down.
		MapClass::DamageArea(landed, 100, techno, rules->C4Warhead, true, nullptr); // +0xFA8
		int const zAdjust = Game::GetExplosionZAdjust(landed);
		AnimTypeClass * const type = MapClass::SelectDamageAnimation(100, rules->C4Warhead, static_cast<LandType>(0), landed);
		new AnimClass(type, landed, 0, 1, 0x2600, zAdjust, false);
		Release();
		return true;
	}
	// LIBRARY Delta4 DropPod.Puff=, DropPod.GroundAnim= (Phobos 0.4).
	new AnimClass(Library::Points ? Library::Delta4::Pod_Puff(techno, rules->DropPodPuff) : rules->DropPodPuff,
		landed, 0, 1, 0x600, 0, false); // +0x4C
	new AnimClass(Library::Points
			? Library::Delta4::Pod_Ground(techno, OutOfMap ? 1 : 0, rules->DropPod.Items[OutOfMap ? 1 : 0])
			: rules->DropPod.Items[OutOfMap ? 1 : 0],
		landed, 0, 1, 0x600, 0, false); // +0x108
	object->Mark(MarkType::Down);                // slot 73
	object->SetHeight(0);                        // slot 115
	techno->EnterIdleMode(false, true);          // slot 289
	techno->NextMission();                       // slot 123
	object->Scatter(ZeroCoord, false, false);    // slot 93
	Release();
	return true;
}

// gamemd 0x4B6040 DropPodLocomotionClass::Move_To(CoordStruct)
void OPENYR_SYSTEM_CALL DropPodLocomotionClass::Move_To(CoordStruct to)
{
	// Only the first destination counts.
	if (!Same(DestinationCoords, ZeroCoord)) { // +0x20
		return;
	}
	DestinationCoords = to;
	DestinationCoords.Z = MapClass::Instance.GetZPos(DestinationCoords); // 0x578080
	RulesClass const * const rules = RulesClass::Instance;
	// LIBRARY Delta4 DropPod.Height=, DropPod.Angle=,
	// DropPod.AtmosphereEntry= (Phobos 0.4).
	int const height = Library::Points
		? Library::Delta4::Pod_Height(static_cast<TechnoClass const *>(LinkedTo), rules->DropPodHeight)
		: rules->DropPodHeight; // +0x5A8
	double const angle = Library::Points
		? Library::Delta4::Pod_Angle(static_cast<TechnoClass const *>(LinkedTo), rules->DropPodAngle)
		: rules->DropPodAngle; // +0x5B0
	// The pod starts DropPodHeight up, back along DropPodAngle: east of
	// the destination, or west when that is outside the map.
	CoordStruct start{DestinationCoords.X, DestinationCoords.Y, DestinationCoords.Z + height};
	start.X = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Divide(static_cast<double>(height), Math::tan(angle)), static_cast<double>(start.X))); // 0x4CAD50
	if (!MapClass::Instance.IsWithinUsableArea(start)) { // 0x5785F0
		OutOfMap = true; // +0x1C
		start.X = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(DestinationCoords.X),
			FPU::Chop_Divide(static_cast<double>(height), Math::tan(angle))));
	}
	ObjectClass * const object = LinkedTo; // +0x0C
	object->SetLocation(start); // slot 109
	if (object->Unlimbo(start, static_cast<DirType>(0x80))) { // slot 54
		object->SetLocation(start);
		DirStruct const facing{0x8000, 0};
		static_cast<TechnoClass *>(object)->PrimaryFacing.SetCurrent(facing); // +0x388; 0x4C9300
		new AnimClass(Library::Points
				? Library::Delta4::Pod_Entry(static_cast<TechnoClass const *>(object), rules->AtmosphereEntry)
				: rules->AtmosphereEntry,
			start, 0, 1, 0x600, 0, false); // +0x354
	} else {
		// Asked once more, the answer not looked at.
		object->Unlimbo(start, static_cast<DirType>(0x80));
	}
}
