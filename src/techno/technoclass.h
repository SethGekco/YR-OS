#pragma once

class AbstractClass;
class PlanningTokenClass;

// A unit, building, aircraft or infantry. Names from YRpp's TechnoClass.h
// (sizeof 0x520 there; PlanningToken is the third field from the end).
// MERGE: the base classes belong to the 0x401000-0x5fffff conversion; only
// the two fields the converted methods touch are declared.
class TechnoClass
{
public:
	void SetArchiveTarget(AbstractClass * target);

	// (?) Accessors for PlanningToken, named by behavior; YRpp names only the
	// field. Used by the waypoint-planning code at 0x6385C0 / 0x6386E0.
	PlanningTokenClass * GetPlanningToken() const;
	void SetPlanningToken(PlanningTokenClass * token);

	AbstractClass * ArchiveTarget;        // +0x218
	PlanningTokenClass * PlanningToken;   // +0x514
};
