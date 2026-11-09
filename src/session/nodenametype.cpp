#include "session/nodenametype.h"

DynamicVectorClass<NodeNameType *> NodeNameType::Array;

// gamemd 0x696F10 NodeNameType::GetCountry() const
// (?) named by behavior, see the header
int NodeNameType::GetCountry() const
{
	if (InitialCountry != Random) {
		return Country;
	}
	return Random;
}

// gamemd 0x696F20 NodeNameType::GetColor() const
// (?) named by behavior, see the header
int NodeNameType::GetColor() const
{
	if (InitialColor != Random) {
		return Color;
	}
	return Random;
}

// gamemd 0x696F50 NodeNameType::GetStartPoint() const
// (?) named by behavior, see the header
int NodeNameType::GetStartPoint() const
{
	// Unlike the country and color, a pair marked random but holding a real
	// value (not the -1 placeholder) reports that value.
	if (InitialStartPoint != Random || StartPoint != -1) {
		return StartPoint;
	}
	return Random;
}

// gamemd 0x696F70 NodeNameType::GetTeam() const
// (?) named by behavior, see the header
int NodeNameType::GetTeam() const
{
	if (InitialTeam != Random || Team != -1) {
		return Team;
	}
	return Random;
}

// gamemd 0x696F90 NodeNameType::SetCountry(int country)
// (?) named by behavior, see the header
void NodeNameType::SetCountry(int country)
{
	if (country == Random) {
		Country = 0;  // the country placeholder is 0, the others' is -1
		InitialCountry = Random;
		return;
	}
	Country = country;
	InitialCountry = -1;
}

// gamemd 0x696FC0 NodeNameType::SetColor(int color)
// (?) named by behavior, see the header
void NodeNameType::SetColor(int color)
{
	if (color == Random) {
		Color = -1;
		InitialColor = Random;
		return;
	}
	Color = color;
	InitialColor = -1;
}

// gamemd 0x696FF0 NodeNameType::SetStartPoint(int startPoint)
// (?) named by behavior, see the header
void NodeNameType::SetStartPoint(int startPoint)
{
	if (startPoint == Random) {
		StartPoint = -1;
		InitialStartPoint = Random;
		return;
	}
	StartPoint = startPoint;
	InitialStartPoint = -1;
}

// gamemd 0x697020 NodeNameType::SetTeam(int team)
// (?) named by behavior, see the header
void NodeNameType::SetTeam(int team)
{
	if (team == Random) {
		Team = -1;
		InitialTeam = Random;
		return;
	}
	Team = team;
	InitialTeam = -1;
}
