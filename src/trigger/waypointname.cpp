#include "trigger/waypointname.h"

#include "library/delta2.h"
#include "library/library.h"

#include <cctype>
#include <cstdio>

namespace {

// The buffer at 0xB72654 (three bytes are all a name needs).
char NameBuffer[3];

} // namespace

// gamemd 0x763610 Waypoint::Name(int) (?)
char const * Waypoint::Name(int index)
{
	if (index == -1) {
		NameBuffer[0] = '\0';
		return NameBuffer;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta2 waypoints past 701 (Phobos 0.2): AAA on.
		if (char const * const far = Library::Delta2::Far_Waypoint_Name(index)) {
			return far;
		}
	}
	if (index < 26) {
		std::snprintf(NameBuffer, sizeof(NameBuffer), "%c", index + 'A'); // 0x847F44, wsprintfA
		return NameBuffer;
	}
	std::snprintf(NameBuffer, sizeof(NameBuffer), "%c%c", index / 26 + '@', index % 26 + 'A'); // 0x847F3C
	return NameBuffer;
}

// gamemd 0x763690 Waypoint::Index(char const *) (?)
int Waypoint::Index(char const * name)
{
	// The original hands the CRT sign-extended chars, so a byte above 0x7F
	// is read before its character table; here such a byte is no letter
	// (as the "C" locale has it).
	if constexpr (Library::Points) {
		// LIBRARY Delta2 waypoints past 701 (Phobos 0.2): three letters
		// or more.
		int const far = Library::Delta2::Far_Waypoint_Index(name);
		if (far >= 0) {
			return far;
		}
	}
	int index = -1;
	if (std::isalpha(static_cast<unsigned char>(name[0])) != 0) { // 0x7C990E
		index = std::toupper(static_cast<unsigned char>(name[0])) - 'A'; // 0x7C97D3
		if (std::isalpha(static_cast<unsigned char>(name[1])) != 0) {
			return std::toupper(static_cast<unsigned char>(name[1])) - 0x27 + index * 26;
		}
	}
	return index;
}
