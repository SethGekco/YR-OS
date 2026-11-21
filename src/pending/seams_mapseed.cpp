// The random-map generator's forwarding seams (pending/seams_mapseed.h).

#include "pending/seams_mapseed.h"

#include "runtime/pending.h"

// pending 0x71DD80 TerrainTypeClass::FindIndex(char const *) (?)
int Seam::TerrainTypeClass_FindIndex(char const * name)
{
	return Pending::Call<int>(0x71DD80, name);
}

// pending 0x5E7EB0 PreviewClass::SendPreview() (?)
void Seam::PreviewClass_SendPreview(PreviewClass * preview)
{
	Pending::Call<void>(0x5E7EB0, preview);
}

// pending 0x6686C0 RulesClass::Init(CCINIClass *)
void Seam::RulesClass_Init(RulesClass * rules, CCINIClass * ini)
{
	Pending::Call<void>(0x6686C0, rules, ini);
}

// pending 0x686B20 ScenarioClass::ReadScenarioINI(CCINIClass &, bool) (?)
bool Seam::ScenarioClass_ReadScenarioINI(CCINIClass * ini, bool random)
{
	return Pending::Call<bool>(0x686B20, ini, random);
}
