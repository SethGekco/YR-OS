// VERIFIES 0x5172F0 (LocomotionClass::~LocomotionClass, deleting)
// VERIFIES 0x55A9B0 (LocomotionClass::QueryInterface)
// VERIFIES 0x4D0510 (LocomotionClass::QueryInterface, ILocomotion side)
// VERIFIES 0x4D0520 (LocomotionClass::AddRef, ILocomotion side)
// VERIFIES 0x4D0530 (LocomotionClass::Release, ILocomotion side)
// VERIFIES 0x4B4C30 (LocomotionClass::IsDirty)
// VERIFIES 0x55AB40 (LocomotionClass::GetSizeMax)
// VERIFIES 0x41C250 (LocomotionClass::CreateInstance)
// VERIFIES 0x45AF20 (LocomotionClass::TryPiggyback)
// VERIFIES 0x45A170 (LocomotionClass::AddRef1)
// VERIFIES 0x4B6610 (LocomotionClass::Is_Moving_Now)
// VERIFIES 0x4B4C60 (LocomotionClass::Get_Status)
// VERIFIES 0x4B4C70 (LocomotionClass::Acquire_Hunter_Seeker_Target)
// VERIFIES 0x4B4C80 (LocomotionClass::Is_Surfacing)
// VERIFIES 0x4B6620 (LocomotionClass::Mark_All_Occupation_Bits)
// VERIFIES 0x4B6630 (LocomotionClass::Is_Moving_Here)
// VERIFIES 0x4B6640 (LocomotionClass::Will_Jump_Tracks)
// VERIFIES 0x4B4C50 (LocomotionClass::Is_Really_Moving_Now)
// VERIFIES 0x4B4C90 (LocomotionClass::Stop_Movement_Animation)
// VERIFIES 0x4B4CA0 (LocomotionClass::Limbo)
// VERIFIES 0x4B6650 (LocomotionClass::Lock)
// VERIFIES 0x4B6660 (LocomotionClass::Unlock)
// VERIFIES 0x4B6670 (LocomotionClass::Get_Track_Number)
// VERIFIES 0x4B6680 (LocomotionClass::Get_Track_Index)
// VERIFIES 0x4B6690 (LocomotionClass::Get_Speed_Accum)
// Expected values by hand: the HRESULTs and constants of the pseudocode,
// and the reference counts followed step by step. The class registry is
// the platform shim (src/platform/com.h).
#include "fakes.h"
#include "locomotion/locomotionclass.h"
#include "object/objectclass.h"
#include "platform/com.h"
#include "runtime/fixes.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

int destroyed = 0;

// A locomotor that counts its destruction and can be told what slot 4
// answers.
class Loco : public FakeLocomotion
{
public:
	~Loco() override { ++destroyed; }
	int Size() const override { return 0x70; }
	bool OPENYR_SYSTEM_CALL Is_Moving() override { return Moving; }
	bool Moving = false;
};

// One whose slot 32 answers for itself.
class NowLoco : public Loco
{
public:
	bool OPENYR_SYSTEM_CALL Is_Moving_Now() override { return Now; }
	bool Now = false;
};

// A locomotor with the piggyback interface.
class PiggyLoco : public Loco, public IPiggyback
{
public:
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) override
	{
		if (out != nullptr && Platform_SameId(interfaceId, IID_IPiggyback)) {
			*out = static_cast<IPiggyback *>(this);
			AddRef();
			return 0;
		}
		return LocomotionClass::QueryInterface(interfaceId, out);
	}
	unsigned long OPENYR_SYSTEM_CALL AddRef() override { return LocomotionClass::AddRef(); }
	unsigned long OPENYR_SYSTEM_CALL Release() override { return LocomotionClass::Release(); }
	long OPENYR_SYSTEM_CALL Begin_Piggyback(ILocomotion *) override { return 0; }
	long OPENYR_SYSTEM_CALL End_Piggyback(ILocomotion **) override { return 0; }
	bool OPENYR_SYSTEM_CALL Is_Ok_To_End() override { return false; }
	long OPENYR_SYSTEM_CALL Piggyback_CLSID(ClassID *) override { return 0; }
	bool OPENYR_SYSTEM_CALL Is_Piggybacking() override { return false; }
};

// A piggyback interface that only counts its releases.
struct CountedPiggy : IPiggyback
{
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const &, void **) override { return 0; }
	unsigned long OPENYR_SYSTEM_CALL AddRef() override { return 1; }
	unsigned long OPENYR_SYSTEM_CALL Release() override { return static_cast<unsigned long>(++Releases); }
	long OPENYR_SYSTEM_CALL Begin_Piggyback(ILocomotion *) override { return 0; }
	long OPENYR_SYSTEM_CALL End_Piggyback(ILocomotion **) override { return 0; }
	bool OPENYR_SYSTEM_CALL Is_Ok_To_End() override { return false; }
	long OPENYR_SYSTEM_CALL Piggyback_CLSID(ClassID *) override { return 0; }
	bool OPENYR_SYSTEM_CALL Is_Piggybacking() override { return false; }
	int Releases = 0;
};

int created = 0;

long MakeLoco(ClassID const & interfaceId, void ** out)
{
	Loco * const loco = new Loco;
	++created;
	long const result = loco->QueryInterface(interfaceId, out);
	if (static_cast<int>(result) < 0) {
		delete loco;
	}
	return result;
}

// An object that refuses every interface.
long MakeNothing(ClassID const &, void ** out)
{
	*out = nullptr;
	return static_cast<long>(0x80004002u);
}

bool Is(long result, unsigned expected)
{
	return static_cast<unsigned>(result) == expected;
}

ClassID const Other{0x12345678u, 0x1111, 0x2222, {1, 2, 3, 4, 5, 6, 7, 8}};
ClassID const LocoClass{0x4A582741u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
ClassID const NothingClass{0x4A582742u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};

void Unknown()
{
	int const live = LocomotionClass::LocomotorCount;
	Loco * const loco = new Loco;
	Check("a new locomotor has no reference", loco->RefCount == 0 && loco->Powered && loco->Dirty);

	void * out = loco;
	Check("no place for the answer", Is(loco->QueryInterface(LocomotionClass::IID_IUnknown, nullptr), 0x80004003u));
	Check("no reference was taken", loco->RefCount == 0);
	Check("IUnknown: the ILocomotion pointer", Is(loco->QueryInterface(LocomotionClass::IID_IUnknown, &out), 0)
		&& out == static_cast<ILocomotion *>(loco) && out != static_cast<void *>(loco)
		&& loco->RefCount == 1);
	out = nullptr;
	Check("IPersistStream: the object", Is(loco->QueryInterface(LocomotionClass::IID_IPersistStream, &out), 0)
		&& out == static_cast<COM::IPersistStream *>(loco) && out == static_cast<void *>(loco)
		&& loco->RefCount == 2);
	out = nullptr;
	Check("ILocomotion", Is(loco->QueryInterface(LocomotionClass::IID_ILocomotion, &out), 0)
		&& out == static_cast<ILocomotion *>(loco)
		&& loco->RefCount == 3);
	out = nullptr;
	Check("IPersist: the object", Is(loco->QueryInterface(LocomotionClass::IID_IPersist, &out), 0)
		&& out == static_cast<COM::IPersist *>(loco)
		&& loco->RefCount == 4);
	out = loco;
	Check("IPiggyback is not the base's", Is(loco->QueryInterface(LocomotionClass::IID_IPiggyback, &out), 0x80004002u)
		&& out == nullptr && loco->RefCount == 4);
	out = loco;
	Check("any other id", Is(loco->QueryInterface(Other, &out), 0x80004002u) && out == nullptr && loco->RefCount == 4);
	Check("the live count follows", LocomotionClass::LocomotorCount == live + 4);

	Check("AddRef answers the count", loco->AddRef() == 5 && loco->RefCount == 5
		&& LocomotionClass::LocomotorCount == live + 5);
	destroyed = 0;
	Check("Release answers the count", loco->Release() == 4 && loco->RefCount == 4 && destroyed == 0);
	loco->Release();
	loco->Release();
	Check("one reference left", loco->Release() == 1 && destroyed == 0);
	Check("the last reference deletes", loco->Release() == 0 && destroyed == 1);
	Check("the live count is back", LocomotionClass::LocomotorCount == live);

	// IsDirty and GetSizeMax.
	FakeLocomotion plain;
	Check("dirty is S_OK", plain.IsDirty() == 0);
	plain.Dirty = false;
	Check("clean is S_FALSE", plain.IsDirty() == 1);
	unsigned long long size = 0xFFFFFFFFFFFFFFFFull;
	Check("the base's size is the prefix alone", Is(plain.GetSizeMax(&size), 0) && size == 4);
	Check("no place for the size", Is(plain.GetSizeMax(nullptr), 0x80004003u));
	Loco sized;
	size = 0xFFFFFFFFFFFFFFFFull;
	Check("a derived size plus four, the high half clear", Is(sized.GetSizeMax(&size), 0) && size == 0x74);
}

void Creation()
{
	Platform_ClearComClasses();
	Platform_RegisterComClass(LocoClass, MakeLoco);
	Platform_RegisterComClass(NothingClass, MakeNothing);
	int const live = LocomotionClass::LocomotorCount;
	created = 0;
	destroyed = 0;

	ILocomotion * holder = nullptr;
	Check("in-process creation", Is(LocomotionClass::CreateInstance(&holder, &LocoClass, nullptr, 1), 0)
		&& holder != nullptr && created == 1);
	Check("one reference, held by the holder", LocomotionClass::Of(holder)->RefCount == 1 && LocomotionClass::LocomotorCount == live + 1);
	ILocomotion * const first = holder;

	// The holder's locomotor is released first.
	Check("a second creation", Is(LocomotionClass::CreateInstance(&holder, &LocoClass, nullptr, 1), 0)
		&& created == 2 && destroyed == 1);
	Check("the holder has the new one", holder != nullptr && LocomotionClass::Of(holder)->RefCount == 1
		&& LocomotionClass::LocomotorCount == live + 1);
	(void)first;

	// A class nobody registered: the old one is released, the holder null.
	Check("unregistered", Is(LocomotionClass::CreateInstance(&holder, &Other, nullptr, 1), 0x80040154u)
		&& holder == nullptr && destroyed == 2 && created == 2);
	Check("nothing is alive", LocomotionClass::LocomotorCount == live);

	// Aggregation is refused.
	int outer = 0;
	Check("with an outer object", Is(LocomotionClass::CreateInstance(&holder, &LocoClass, &outer, 1), 0x80040110u)
		&& holder == nullptr && created == 2);

	// A server context: IUnknown first, run, then ILocomotion; the first
	// reference is dropped again.
	Check("local server", Is(LocomotionClass::CreateInstance(&holder, &LocoClass, nullptr, 4), 0) && holder != nullptr
		&& created == 3);
	Check("one reference after the exchange", LocomotionClass::Of(holder)->RefCount == 1 && LocomotionClass::LocomotorCount == live + 1);
	Check("remote server", Is(LocomotionClass::CreateInstance(&holder, &LocoClass, nullptr, 0x10), 0)
		&& holder != nullptr && created == 4 && destroyed == 3 && LocomotionClass::Of(holder)->RefCount == 1);
	// The holder keeps the released pointer (stale) in the executable; FIX
	// LocomotorCreateStaleHolder empties it.
	ILocomotion * const released = holder;
	bool const failed = Is(LocomotionClass::CreateInstance(&holder, &Other, nullptr, 0x14), 0x80040154u) && destroyed == 4;
	if constexpr (Fixes::Enabled) {
		Check("server context, unregistered: the holder emptied (fix)", failed && holder == nullptr);
	} else {
		Check("server context, unregistered: the released pointer kept", failed && holder == released);
		holder = nullptr; // not to be released again
	}
	Check("a creator that fails", Is(LocomotionClass::CreateInstance(&holder, &NothingClass, nullptr, 1), 0x80004002u)
		&& holder == nullptr);
	Check("all gone", LocomotionClass::LocomotorCount == live && created == 4 && destroyed == 4);
	Platform_ClearComClasses();
	Check("the registry is empty again", Is(LocomotionClass::CreateInstance(&holder, &LocoClass, nullptr, 1),
		0x80040154u) && holder == nullptr);
}

void Piggyback()
{
	int const live = LocomotionClass::LocomotorCount;
	destroyed = 0;

	// No locomotor: the holder is emptied.
	CountedPiggy old;
	IPiggyback * piggy = &old;
	ILocomotion * locomotor = nullptr;
	Check("no locomotor", Is(LocomotionClass::TryPiggyback(&piggy, &locomotor), 0x80004002u) && piggy == nullptr
		&& old.Releases == 1);
	Check("no locomotor, empty holder", Is(LocomotionClass::TryPiggyback(&piggy, &locomotor), 0x80004002u)
		&& piggy == nullptr && old.Releases == 1);

	// A locomotor without the interface: the holder's old one is released
	// and the holder is null.
	Loco * const plain = new Loco;
	plain->AddRef();
	locomotor = plain;
	piggy = &old;
	Check("no such interface", Is(LocomotionClass::TryPiggyback(&piggy, &locomotor), 0x80004002u) && piggy == nullptr
		&& old.Releases == 2 && plain->RefCount == 1);

	// One with it: the holder gets it, with a reference.
	PiggyLoco * const carrier = new PiggyLoco;
	carrier->AddRef();
	locomotor = carrier;
	piggy = &old;
	Check("the interface is found", Is(LocomotionClass::TryPiggyback(&piggy, &locomotor), 0)
		&& piggy == static_cast<IPiggyback *>(carrier) && old.Releases == 3 && carrier->RefCount == 2);
	Check("the locomotor holder is not written", locomotor == carrier);
	// Asked again with the holder holding it: one more reference, the old
	// one released.
	Check("again", Is(LocomotionClass::TryPiggyback(&piggy, &locomotor), 0) && piggy == static_cast<IPiggyback *>(carrier)
		&& carrier->RefCount == 2);

	// AddRef1: the copy of a holder.
	ILocomotion * empty = nullptr;
	LocomotionClass::AddRef1(&empty);
	Check("an empty holder", empty == nullptr && LocomotionClass::LocomotorCount == live + 3);
	LocomotionClass::AddRef1(&locomotor);
	Check("one more reference", carrier->RefCount == 3 && locomotor == carrier);

	piggy->Release();
	carrier->Release();
	Check("not yet", destroyed == 0);
	carrier->Release();
	plain->Release();
	Check("both deleted", destroyed == 2 && LocomotionClass::LocomotorCount == live);
}

void SmallSlots()
{
	Loco loco;
	LocomotionClass & base = loco;

	Check("slot 32 is slot 4 through the vtable", !base.Is_Moving_Now());
	loco.Moving = true;
	Check("slot 32 follows an override of slot 4", base.Is_Moving_Now());
	Check("slot 42 is slot 32 through the vtable", base.Is_Really_Moving_Now());
	loco.Moving = false;
	Check("slot 42 false", !base.Is_Really_Moving_Now());

	NowLoco now;
	LocomotionClass & nowBase = now;
	now.Moving = true;
	Check("slot 42 follows an override of slot 32", !nowBase.Is_Really_Moving_Now());
	now.Moving = false;
	now.Now = true;
	Check("and not slot 4", nowBase.Is_Really_Moving_Now());

	Check("status 0", base.Get_Status() == 0);
	Check("not surfacing", !base.Is_Surfacing());
	Check("not moving here", !base.Is_Moving_Here(CoordStruct{1, 2, 3}) && !base.Is_Moving_Here(CoordStruct{0, 0, 0}));
	Check("no track jump", !base.Will_Jump_Tracks());
	Check("track number -1", base.Get_Track_Number() == -1);
	Check("track index -1", base.Get_Track_Index() == -1);
	Check("speed accumulator -1", base.Get_Speed_Accum() == -1);

	// The empty slots leave the object as it is.
	loco.Owner = nullptr;
	loco.LinkedTo = nullptr;
	loco.Powered = false;
	loco.Dirty = false;
	loco.RefCount = 7;
	base.Acquire_Hunter_Seeker_Target();
	base.Mark_All_Occupation_Bits(static_cast<MarkType>(0));
	base.Mark_All_Occupation_Bits(static_cast<MarkType>(1));
	base.Stop_Movement_Animation();
	base.Limbo();
	base.Lock();
	base.Unlock();
	Check("the empty slots write nothing", loco.Owner == nullptr && loco.LinkedTo == nullptr && !loco.Powered
		&& !loco.Dirty && loco.RefCount == 7);
	loco.RefCount = 0;
}

} // namespace

int main()
{
#ifdef _WIN32
	// The game has OLE running before any of this (WinMain's OleInitialize);
	// without it the system's CoCreateInstance answers CO_E_NOTINITIALIZED
	// for a class the game does not register.
	Platform_OleInitialize(nullptr);
#endif
	Unknown();
	Creation();
	Piggyback();
	SmallSlots();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
