#pragma once

// Library Delta 6: Phobos 0.5 (2026, the release branch until its stable
// is published), series P6 (docs/LIBRARIES.md "Delta 6"). Delta 5's keys
// and fixes go on in it; where 0.5 changed one of them (a renamed or
// redefined key, a new default), the earlier series keeps its own and
// this one asks for the new. Read by gamemd's own files: forward
// declarations only (VC6).

namespace Library {
namespace Delta6 {

// Delta_Series() is 6 or more.
bool In_Series();

} // namespace Delta6
} // namespace Library
