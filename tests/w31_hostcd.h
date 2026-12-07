#pragma once

// Not a test: the CD drives the host has, walked as CDDriveManagerClass's
// constructor (0x4E6070) walks them (c: to z:, else a: and b:, each asked
// for its drive type with no handler installed). None natively; under Wine
// the system's GetDriveTypeA answers, so a host with an optical drive has
// one. The static instance, made before main, found these.
#include "platform/windowops.h"

#include <vector>

inline std::vector<int> W31HostCDDrives()
{
	std::vector<int> found;
	char root[4] = {'a', ':', '\\', '\0'};
	for (char letter = 'c'; letter < '{'; ++letter) {
		root[0] = letter;
		if (Platform::Get_Drive_Type(root) == 5) {
			found.push_back(letter - 'a');
		}
	}
	if (found.empty()) {
		for (char letter = 'a'; letter < 'c'; ++letter) {
			root[0] = letter;
			if (Platform::Get_Drive_Type(root) == 5) {
				found.push_back(letter - 'a');
			}
		}
	}
	return found;
}

// The instance holds exactly those drives, the rest of its first 26 bytes
// -1 (Drives[6]'s low word) and Drives[7] untouched (0).
template<class Manager>
bool W31HoldsHostCDDrives(Manager const & drives)
{
	std::vector<int> const host = W31HostCDDrives();
	if (drives.Count != static_cast<int>(host.size()) || host.size() > 6) {
		return false;
	}
	for (int i = 0; i < 6; ++i) {
		int const expected = i < drives.Count ? host[static_cast<std::size_t>(i)] : -1;
		if (drives.Drives[i] != expected) {
			return false;
		}
	}
	return drives.Drives[6] == 0xFFFF && drives.Drives[7] == 0;
}
