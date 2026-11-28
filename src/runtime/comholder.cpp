// The interface holders' own bodies (wave 20b, lower range), from the
// disassembly.

#include "runtime/comholder.h"

#include "locomotion/locomotionclass.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"

// gamemd 0x45A050 ComHolder::Get(LocomotionClass * const *) (?)
LocomotionClass * ComHolder::Get(LocomotionClass * const * holder)
{
	if (*holder == nullptr) {
		ComSupport::Issue_Error(ComSupport::PointerError); // 0x7DC720
	}
	return *holder;
}

// gamemd 0x45A160 ComHolder::Release(LocomotionClass **) (?)
// gamemd 0x4E02C0 ComHolder::Release(LocomotionClass **) (?)
void ComHolder::Release(LocomotionClass ** holder)
{
	if (*holder != nullptr) {
		(*holder)->Release(); // +0x08
	}
}

// gamemd 0x5233D0 ComHolder::Construct_Persist(LocomotionClass **, LocomotionClass * const *) (?)
LocomotionClass ** ComHolder::Construct_Persist(LocomotionClass ** holder, LocomotionClass * const * source)
{
	*holder = nullptr;
	LocomotionClass * const from = *source;
	if (from == nullptr) {
		return holder;
	}
	void * got = nullptr;
	long const result = from->QueryInterface(LocomotionClass::IID_IPersist, &got); // slot 0; 0x818858
	// The old content is released either way (null here: the holder was
	// just emptied).
	if (*holder != nullptr) {
		(*holder)->Release();
	}
	*holder = static_cast<int>(result) < 0 ? nullptr : static_cast<LocomotionClass *>(got);
	if (static_cast<int>(result) < 0 && result != static_cast<long>(0x80004002u)) { // E_NOINTERFACE
		if constexpr (Fixes::Enabled) {
			// FIX ComPersistQueryRaise: the executable raises a failure other
			// than E_NOINTERFACE through the COM error handler (0x7DC720, a
			// _com_error nothing catches); this carries on with the holder
			// empty.
			return holder;
		}
		ComSupport::Issue_Error(result); // 0x7DC720
	}
	return holder;
}

// gamemd 0x523370 ComHolder::Assign(LocomotionClass **, LocomotionClass *) (?)
LocomotionClass ** ComHolder::Assign(LocomotionClass ** holder, LocomotionClass * value)
{
	LocomotionClass * const old = *holder;
	if (old != value) {
		*holder = value;
		if (value != nullptr) {
			value->AddRef(); // slot 1
		}
		if (old != nullptr) {
			old->Release(); // slot 2
		}
	}
	return holder;
}

// gamemd 0x4A31F0 ComHolder::Is_Null(void * const *, int) (?)
bool ComHolder::Is_Null(void * const * holder, int null)
{
	if (null != 0) {
		ComSupport::Issue_Error(ComSupport::PointerError); // 0x7DC720
	}
	return *holder == nullptr;
}
