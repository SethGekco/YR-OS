#pragma once

#include "locomotion/locomotionclass.h"
#include "object/objectclass.h"

// The locomotor of drop pods (YRpp DropPodLocomotionClass.h; class id
// {4A582745-9839-11D1-B709-00A024DDAFD1}, vtables 0x7E8344
// (IPersistStream), 0x7E8278 (ILocomotion) and 0x7E8254 (IPiggyback, at
// +0x18), 0x30 bytes). One object stands for all three interface
// pointers, as in LocomotionClass; the field offsets are the executable's,
// from the start of the object.
class DropPodLocomotionClass : public LocomotionClass, public IPiggyback
{
public:
	// The base's part; inside the map, no destination (the zero coordinate
	// at 0x8A0820), nothing underneath.
	DropPodLocomotionClass();

	// IPersistStream slot 8 (0x4B66F0, the deleting destructor; 0x4B5B00 is
	// the same without the free): the locomotor underneath is released,
	// then the base's part (0x55A6F0).
	~DropPodLocomotionClass() override;

	// IUnknown slot 0: the base's answer; an id the base does not know
	// answers this object's IPiggyback part for IPiggyback, with one more
	// reference, and 0x80004002 (E_NOINTERFACE) otherwise.
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) override;
	// Slots 1 and 2: the base's count.
	unsigned long OPENYR_SYSTEM_CALL AddRef() override;
	unsigned long OPENYR_SYSTEM_CALL Release() override;

	// IPersist slot 3: the class id; 0x80004003 (E_POINTER) without `id`.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;
	// IPersistStream slot 5: the base's worker (Load_Image), then, after a
	// load that succeeded, the locomotor underneath: none is held, one
	// byte is read, and when it is not 0 the locomotor saved after it is
	// made and loaded (Platform_OleLoadFromStream), whose HRESULT is the
	// answer then.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;
	// IPersistStream slot 6: the base's Save, one byte saying whether a
	// locomotor is underneath, and that locomotor
	// (LocomotionClass::Save_With_Piggybackee).
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;
	// IPersistStream slot 9.
	// gamemd 0x4B66E0 DropPodLocomotionClass::Size()
	int Size() const override { return 0x30; }

	// Slot 4: always moving.
	// gamemd 0x4B5B30 DropPodLocomotionClass::Is_Moving()
	bool OPENYR_SYSTEM_CALL Is_Moving() override { return true; }
	// Slot 5: DestinationCoords.
	CoordStruct OPENYR_SYSTEM_CALL Destination() override;
	// Slot 16: the fall, a frame of it. Falling (the object's height over
	// 0): the object moves down along DropPodAngle (toward the destination
	// along X) by a tenth of its height plus 2 leptons, at least
	// DropPodSpeed; with a DropPodWeapon, smoke (SMOKEY) is left behind every
	// sixth frame, and every third frame, unless the object nearest the
	// destination's cell is a friend, a random spot within 85 leptons of
	// the destination takes twice the weapon's damage (one of its Report
	// sounds played at the pod). Down: the locomotor underneath becomes the
	// object's (End_Piggyback), and the object is put on the map there
	// with DropPodPuff and the DropPod animation (the second when it came
	// from outside the map), marked down, idle and scattering; with no room
	// it blows up instead (100 of C4Warhead). Always true.
	bool OPENYR_SYSTEM_CALL Process() override;
	// Slot 17: the first destination only: the pod starts DropPodHeight
	// over the ground there, back along DropPodAngle (east, or west when
	// east is outside the usable area: OutOfMap), facing south-east, with
	// an AtmosphereEntry animation.
	void OPENYR_SYSTEM_CALL Move_To(CoordStruct to) override;
	// Slot 18: nothing.
	// gamemd 0x4B63A0 DropPodLocomotionClass::Stop_Moving()
	void OPENYR_SYSTEM_CALL Stop_Moving() override {}
	// Slot 29: 3 (Layer::Air).
	// gamemd 0x4B64D0 DropPodLocomotionClass::In_Which_Layer()
	Layer OPENYR_SYSTEM_CALL In_Which_Layer() override { return Layer::Air; }
	// Slot 34: 1 while OutOfMap, else 0.
	int OPENYR_SYSTEM_CALL Drawing_Code() override;

	// IPiggyback slot 3: 0x80004003 without `pointer`; 0x80004005 (E_FAIL)
	// when a locomotor is already underneath; else that locomotor is kept,
	// with one more reference, answering 0.
	long OPENYR_SYSTEM_CALL Begin_Piggyback(ILocomotion * pointer) override;
	// IPiggyback slot 4: 0x80004003 without `pointer`; the locomotor
	// underneath is handed over in `*pointer` (its reference with it)
	// answering 0, or 1 (S_FALSE) when there is none.
	long OPENYR_SYSTEM_CALL End_Piggyback(ILocomotion ** pointer) override;
	// IPiggyback slot 5: at rest (slot 4, which never is) and riding on a
	// locomotor.
	bool OPENYR_SYSTEM_CALL Is_Ok_To_End() override;
	// IPiggyback slot 6: the class id of the locomotor underneath, or this
	// one's own without one (LocomotionClass::Piggyback_CLSID_Of).
	long OPENYR_SYSTEM_CALL Piggyback_CLSID(ClassID * classId) override;
	// IPiggyback slot 7.
	bool OPENYR_SYSTEM_CALL Is_Piggybacking() override;

	// YRpp's names.
	bool OutOfMap = false;                   // +0x1C
	CoordStruct DestinationCoords{0, 0, 0};  // +0x20
	ILocomotion * Piggybackee = nullptr; // +0x2C the locomotor underneath (an ILocomotion pointer)

	// The memory image (see LocomotionClass): the base's part, the
	// IPiggyback vtable at +0x18 and the fields above.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;
};
