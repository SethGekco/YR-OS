#pragma once

// Library Delta 5: Phobos 0.4.0.2 (2026-01-28), series P5
// (docs/LIBRARIES.md "Delta 5"). A patch release: Delta 4's keys and fixes
// go on (Delta4::In_Series() is true in it); where 0.4.0.2 fixed one of
// 0.4.0.1's own bugs, Delta 4 keeps the bug and this series asks for the
// fix. Read by gamemd's own files: forward declarations only (VC6).

namespace Library {
namespace Delta5 {

// Delta_Series() is 5 or more.
bool In_Series();

} // namespace Delta5
} // namespace Library
