#include "library/beta1.h"

#include "ini/cciniclass.h"
#include "library/library.h"
#include "types/technotypeclass.h"

// Not game functions: library Beta 1 (NPatch 1.00); beta1.h.

namespace Library {
namespace Beta1 {

namespace {

bool SpecialThirdUI = false;
int DetonateProximity = 0;
int DescendProximity = 0;
int AscentSpeed = 0;

} // namespace

bool In_Series()
{
	return Beta_Series() >= 1;
}

void Read_General(CCINIClass * ini)
{
	SpecialThirdUI = ini->ReadBool("UISettings", "UseSpecialThirdUI", SpecialThirdUI);
	DetonateProximity = ini->ReadInteger("General", "HunterSeekerDetonateProximity", DetonateProximity);
	DescendProximity = ini->ReadInteger("General", "HunterSeekerDescendProximity", DescendProximity);
	AscentSpeed = ini->ReadInteger("General", "HunterSeekerAscentSpeed", AscentSpeed);
}

bool Use_Special_Third_UI()
{
	return In_Series() && SpecialThirdUI;
}

int Detonate_Proximity()
{
	return In_Series() ? DetonateProximity : 0;
}

int Descend_Proximity()
{
	return In_Series() ? DescendProximity : 0;
}

int Ascent_Speed()
{
	return In_Series() ? AscentSpeed : 0;
}

bool Is_Hunter(TechnoTypeClass const * type)
{
	return In_Series() && type != nullptr && type->HunterSeeker;
}

bool Detonates(int distance)
{
	int const proximity = Detonate_Proximity();
	return proximity > 0 && distance <= proximity;
}

void Reset()
{
	SpecialThirdUI = false;
	DetonateProximity = 0;
	DescendProximity = 0;
	AscentSpeed = 0;
	Reset_Supers();
}

} // namespace Beta1
} // namespace Library
