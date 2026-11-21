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

// (?) The holder's operator->: what it holds. Deliberate change: an empty
// holder answers null; the executable raises E_POINTER (0x80004003)
// through its COM error handler (0x7DC720) first.
LocomotionClass * Get(LocomotionClass * const * holder);

// (?) What the holder holds is released (slot 2); the pointer itself is
// left as it is (the body of 0x4B4D50 again).
void Release(LocomotionClass ** holder);

// (?) A holder made from another holder by QueryInterface: `holder` is
// emptied first (not released: it is being constructed); then, when
// `source` holds something, that is asked for IPersist ({0000010C-0000-
// 0000-C000-000000000046}, the id at 0x818858). A failure leaves the
// holder empty; a success puts the answer in it. Answers `holder`.
// Deliberate change: a failure other than E_NOINTERFACE (0x80004002) is
// raised by the executable through its COM error handler (0x7DC720); here
// the holder just stays empty.
LocomotionClass ** Construct_Persist(LocomotionClass ** holder, LocomotionClass * const * source);

// (?) The holder's assignment of an interface (the body of
// _com_ptr_t<IPiggyback>::operator=, 0x5233A0, for the locomotor's
// holder): when `value` is not what the holder holds it is stored, gets a
// reference (slot 1), and the old one, if any, is released (slot 2).
// Answers `holder`.
LocomotionClass ** Assign(LocomotionClass ** holder, LocomotionClass * value);

} // namespace ComHolder
