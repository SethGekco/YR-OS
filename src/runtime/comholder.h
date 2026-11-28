#pragma once

// (?) Three bodies of the COM support templates' interface holders
// (_com_ptr_t, YRpp's ILocomotionPtr and its kin: a holder is one pointer
// to the interface held) that the executable keeps as functions of their
// own, each a __thiscall on the holder. LocomotionClass stands for the
// interfaces, as in locomotion/locomotionclass.h, whose ReleaseHolder
// (0x4B4D50) and AssignPersist (0x45AEA0) are copies of the same templates.
// Named by behavior.

class LocomotionClass;

namespace ComHolder {

// (?) The holder's operator->: what it holds. An empty holder raises
// E_POINTER (0x80004003) through the COM error handler (0x7DC720,
// ComSupport::Issue_Error in runtime/comerror.h); its callers call through
// the answer at once.
LocomotionClass * Get(LocomotionClass * const * holder);

// (?) What the holder holds is released (slot 2); the pointer itself is
// left as it is (the body of 0x4B4D50 again).
void Release(LocomotionClass ** holder);

// (?) A holder made from another holder by QueryInterface: `holder` is
// emptied first (not released: it is being constructed); then, when
// `source` holds something, that is asked for IPersist ({0000010C-0000-
// 0000-C000-000000000046}, the id at 0x818858). A failure leaves the
// holder empty; a success puts the answer in it. Answers `holder`.
// A failure other than E_NOINTERFACE (0x80004002) is then raised through
// the COM error handler (0x7DC720), the holder left empty; FIX
// ComPersistQueryRaise in the body carries on with the empty holder.
LocomotionClass ** Construct_Persist(LocomotionClass ** holder, LocomotionClass * const * source);

// (?) The holder's assignment of an interface (the body of
// _com_ptr_t<IPiggyback>::operator=, 0x5233A0, for the locomotor's
// holder): when `value` is not what the holder holds it is stored, gets a
// reference (slot 1), and the old one, if any, is released (slot 2).
// Answers `holder`.
LocomotionClass ** Assign(LocomotionClass ** holder, LocomotionClass * value);

// (?) The holder compared with a null pointer constant
// (_com_ptr_t<IStream>::operator==(int), 0x4A31F0, CStreamClass's
// destructor's test of its stream): true when it holds nothing.
// A `null` other than 0 raises E_POINTER (0x80004003) through the COM
// support's error handler (0x7DC720, a C++ _com_error exception) before
// the compare; the one caller passes 0 (the compiler's `== NULL`).
bool Is_Null(void * const * holder, int null);

} // namespace ComHolder
