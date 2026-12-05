#pragma once

// The CRCs of two of the game's INI files, each a static wrapper that
// sets ECX to the object and jumps to CCINIClass::GetCRC (0x476D80). Their
// callers (the sync checks of the multiplayer setup and the recording)
// compare them between players. Named by behavior (YRpp has no name).

// (?) The art INI's CRC (CCINIClass::INI_Art, 0x887180).
unsigned Art_INI_CRC();

// (?) The AI INI's CRC (CCINIClass::INI_AI, 0x887128).
unsigned AI_INI_CRC();

// (?) The rules' CRC as the sync checks compare it: the rules INI's
// (CCINIClass::INI_Rules) plus each game mode's own INI's (modes 1 to
// ModeCount, by MPModeIndex; a missing mode adds nothing) plus the
// co-operative campaign INI's. That last one is read once (CoopCampMD.ini
// into a local CCINIClass) and kept in CoopCampaignCRC (when the file
// cannot be read the value kept stays, 0 at start; CoopCampaignCRCRead
// set either way).
unsigned Rules_INI_CRC();

// (?) The co-operative campaign INI's CRC alone: CoopCampMD.ini read once
// as Rules_INI_CRC does (the same body; Rules_INI_CRC has it in line),
// CoopCampaignCRC answered. Nothing calls it.
unsigned CoopCampaign_INI_CRC();

// (?) Rules_INI_CRC's kept co-operative campaign part and whether it was
// read (the function's static locals).
extern unsigned CoopCampaignCRC;   // 0xB053B4
extern bool CoopCampaignCRCRead;   // 0xB053B8

// (?) The art INI read again: CCINIClass::INI_Art emptied (Clear of every
// section) and ARTMD.INI read into it (ReadCCFile, not loading the
// digest, merging).
void Read_Art_INI();
