#include "locomotion/droppodlocomotionclass.h"

#include "game/initialvalues.h"
#include "platform/com.h"

#include <cstdint>

namespace {

// The zero coordinate at 0x8A0820 (three constant zeros).
const CoordStruct ZeroCoord{InitialValues::g_8a0820, InitialValues::g_8a0824, InitialValues::g_8a0828};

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
long DropPodLocomotionClass::QueryInterface(ClassID const & interfaceId, void ** out)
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
unsigned long DropPodLocomotionClass::AddRef()
{
	return LocomotionClass::AddRef(); // 0x55A950
}

// gamemd 0x4B66B0 DropPodLocomotionClass::Release()
// gamemd 0x4B6760 DropPodLocomotionClass::Release()
// gamemd 0x4B6790 DropPodLocomotionClass::Release()
unsigned long DropPodLocomotionClass::Release()
{
	return LocomotionClass::Release(); // 0x55A970
}

// gamemd 0x4B6200 DropPodLocomotionClass::GetClassID(CLSID *)
long DropPodLocomotionClass::GetClassID(ClassID * id)
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 4A582745, 11D19839, A00009B7, D1AFDD24.
	*id = ClassID{0x4A582745u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	return 0;
}

// gamemd 0x4B5B40 DropPodLocomotionClass::Destination()
CoordStruct DropPodLocomotionClass::Destination()
{
	return DestinationCoords; // +0x20
}

// gamemd 0x4B65F0 DropPodLocomotionClass::Drawing_Code()
int DropPodLocomotionClass::Drawing_Code()
{
	return OutOfMap ? 1 : 0; // +0x1C
}

// gamemd 0x4B63B0 DropPodLocomotionClass::Begin_Piggyback(ILocomotion *)
long DropPodLocomotionClass::Begin_Piggyback(LocomotionClass * pointer)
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
long DropPodLocomotionClass::End_Piggyback(LocomotionClass ** pointer)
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
bool DropPodLocomotionClass::Is_Ok_To_End()
{
	return !Is_Moving() && Piggybackee != nullptr; // slot 4
}

// gamemd 0x4B66C0 DropPodLocomotionClass::Is_Piggybacking()
bool DropPodLocomotionClass::Is_Piggybacking()
{
	return Piggybackee != nullptr;
}

// gamemd 0x4B6240 DropPodLocomotionClass::Load(IStream *)
long DropPodLocomotionClass::Load(IStream * stream)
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
		Piggybackee = static_cast<LocomotionClass *>(loaded);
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
	Piggybackee = reinterpret_cast<LocomotionClass *>(static_cast<std::uintptr_t>(Get32(image, 0x2C)));
}

// gamemd 0x4B62C0 DropPodLocomotionClass::Save(IStream *, BOOL)
long DropPodLocomotionClass::Save(IStream * stream, int clearDirty)
{
	return Save_With_Piggybackee(stream, clearDirty, Piggybackee); // +0x2C
}

// gamemd 0x4B64E0 DropPodLocomotionClass::Piggyback_CLSID(CLSID *)
long DropPodLocomotionClass::Piggyback_CLSID(ClassID * classId)
{
	return Piggyback_CLSID_Of(classId, &Piggybackee); // +0x2C
}
