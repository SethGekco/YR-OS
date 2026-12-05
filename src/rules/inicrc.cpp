#include "rules/inicrc.h"

#include "file/ccfileclass.h"
#include "ini/cciniclass.h"
#include "mpgamemode/mpgamemodeclass.h"

// gamemd 0x679EC0 Art_INI_CRC() (?)
unsigned Art_INI_CRC()
{
	return CCINIClass::INI_Art.GetCRC(); // 0x887180; 0x476D80
}

// gamemd 0x679ED0 AI_INI_CRC() (?)
unsigned AI_INI_CRC()
{
	return CCINIClass::INI_AI.GetCRC(); // 0x887128; 0x476D80
}

unsigned CoopCampaignCRC = 0;      // 0xB053B4
bool CoopCampaignCRCRead = false;  // 0xB053B8

// gamemd 0x679D90 Rules_INI_CRC() (?)
unsigned Rules_INI_CRC()
{
	unsigned crc = CCINIClass::INI_Rules->GetCRC(); // 0x887048; 0x476D80
	int const modes = MPGameModeClass::ModeCount(); // 0x5D5ED0, read once
	for (int i = 1; i <= modes; ++i) {
		MPGameModeClass * const mode = MPGameModeClass::Get(i); // 0x5D5F30
		if (mode != nullptr) {
			crc += mode->GetINI()->GetCRC(); // 0x5D67B0
		}
	}
	return CoopCampaign_INI_CRC() + crc; // in line in the executable
}

// gamemd 0x679CC0 CoopCampaign_INI_CRC() (?)
unsigned CoopCampaign_INI_CRC()
{
	if (!CoopCampaignCRCRead) { // 0xB053B8
		CCINIClass ini; // in line: 0x52ACE0 and the vtables 0x7E1AFC / 0x7E1AF4
		CCFileClass file("CoopCampMD.ini"); // 0x81F3C0; 0x4739F0
		if (ini.ReadCCFile(&file, false, false) != 0) { // 0x4741F0
			CoopCampaignCRC = ini.GetCRC(); // 0x476D80
		}
		CoopCampaignCRCRead = true;
		// The file (0x43AE50, 0x431B80) and the INI (0x5256F0) go.
	}
	return CoopCampaignCRC; // 0xB053B4
}

// gamemd 0x679EE0 Read_Art_INI() (?)
void Read_Art_INI()
{
	CCINIClass::INI_Art.Clear(nullptr, nullptr); // 0x887180; 0x5257C0
	CCFileClass file("ARTMD.INI"); // 0x826254; 0x4739F0
	CCINIClass::INI_Art.ReadCCFile(&file, false, false); // 0x4741F0
}
