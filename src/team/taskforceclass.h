#pragma once

// The units a team is made of ([TaskForces] of a map or the AI INI). Only
// the field TeamTypeClass::GetGroup reads is declared; names from YRpp's
// TaskForceClass.h. MERGE: the AbstractTypeClass base (0x98 bytes) belongs
// to the 0x401000-0x5fffff conversion.
class TaskForceClass
{
public:
	int Group;  // +0x98
};
