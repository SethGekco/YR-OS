#include "techno/technoclass.h"

// gamemd 0x70C610 TechnoClass::SetArchiveTarget(AbstractClass * target)
void TechnoClass::SetArchiveTarget(AbstractClass * target)
{
	ArchiveTarget = target;
}

// gamemd 0x705D20 TechnoClass::GetPlanningToken() const
// (?) named by behavior, see the header
PlanningTokenClass * TechnoClass::GetPlanningToken() const
{
	return PlanningToken;
}

// gamemd 0x705D10 TechnoClass::SetPlanningToken(PlanningTokenClass * token)
// (?) named by behavior, see the header
void TechnoClass::SetPlanningToken(PlanningTokenClass * token)
{
	PlanningToken = token;
}
