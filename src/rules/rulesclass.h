#pragma once

// The game rules read from rulesmd.ini. Only the field the converted
// functions read is declared; the global instance pointer is YRpp's
// RulesClass::Instance. MERGE: the AbstractTypeClass base and the hundreds of
// other keys are later conversions.
class RulesClass
{
public:
	static RulesClass * Instance;  // 0x8871E0

	// [Radiation] RadDurationMultiple: frames a radiation site lasts per
	// level. Named from the INI key; RadSiteClass::SetRadLevel (0x65B4F0)
	// reads it at this offset.
	int RadDurationMultiple;  // +0x1804
};
