#include "library/gamma6.h"

#include "library/library.h"

// Not game functions: library Gamma 6, Ares 0.6 to 0.8; gamma6.h.

namespace Library {
namespace Gamma6 {

bool In_Series()
{
	return Gamma_Series() >= 6;
}

void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini)
{
	Read_Tag_Keys(type, ini);
	Read_Return_Keys(type, ini);
	Read_Factory_Keys(type, ini);
	Read_Civil_Keys(type, ini);
	Read_Voice_Keys(type, ini);
	Read_Particle_Keys(type, ini);
	Read_Combat_Keys(type, ini);
	Read_Designator_Keys(type, ini);
	Read_Academy_Keys(type, ini);
	Read_Hunter_Keys(type, ini);
	Read_Passable_Keys(type, ini);
}

void Read_General(CCINIClass * ini)
{
	Read_Return_General(ini);
	Read_Civil_General(ini);
	Read_Voice_General(ini);
	Read_Dim_General(ini);
	Read_Combat_General(ini);
	Read_Country_Themes(ini);
	Read_Side_Dialogs(ini);
	Read_Side_Scores(ini);
	Read_Drop_Pod(ini);
	Read_Hunter_General(ini);
	Read_Power_General(ini);
}

void Reset()
{
	Reset_Tags();
	Reset_Return();
	Reset_Factory();
	Reset_Projectiles();
	Reset_Splits();
	Reset_Civil();
	Reset_Voices();
	Reset_Dim();
	Reset_Particles();
	Reset_Combat();
	Reset_Range();
	Reset_Academy();
	Reset_Version();
	Reset_Theme();
	Reset_Dialog();
	Reset_Score();
	Reset_Drop_Pod();
	Reset_Hunter();
	Reset_Pulse();
	Reset_Power();
	Reset_Passable();
	Reset_Defaults();
}

} // namespace Gamma6
} // namespace Library
