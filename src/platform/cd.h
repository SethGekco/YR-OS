#pragma once

// Platform shim, not a conversion: stands in for the executable's CD
// prompt, CD::ForceAvailable (0x4790E0, vtable 0x7E4C30) and the drive
// search behind it (0x4A8270: GetVolumeInformationA over the CD drives,
// then the "insert CD" dialog 0x479110). The original answers true at once
// for CD -2 and when the game runs without CDs (the byte at 0x89E3A0);
// there is no CD here, so the answer is always that the data is at hand.
namespace Platform {

bool CD_ForceAvailable(int cd);

// What the shim was asked, for the tests: how often, and for which CD last.
extern int CD_Requests;
extern int CD_LastRequested;

} // namespace Platform
