// VERIFIES 0x69BBE0
// VERIFIES 0x696F10
// VERIFIES 0x696F20
// VERIFIES 0x696F50
// VERIFIES 0x696F70
// VERIFIES 0x696F90
// VERIFIES 0x696FC0
// VERIFIES 0x696FF0
// VERIFIES 0x697020
// VERIFIES 0x69BBE0 (SessionClass::IsInGameFrameActive) and 0x696F10,
// 0x696F20, 0x696F50, 0x696F70, 0x696F90, 0x696FC0, 0x696FF0, 0x697020
// (NodeNameType accessors). Expected values worked out by hand from the
// pseudocode.
#include "session/nodenametype.h"
#include "session/sessionclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	{
		SessionClass session{};
		session.InGameFrameActive = false;
		Check("frame inactive", !session.IsInGameFrameActive());
		session.InGameFrameActive = true;
		Check("frame active", session.IsInGameFrameActive());
	}

	Check("NodeNameType is packed to 0x85", sizeof(NodeNameType) == 0x85 && offsetof(NodeNameType, SpectatorFlag) == 0x6B);

	NodeNameType node{};

	// Country: random stores 0 / -2, reads back -2; explicit stores v / -1.
	node.SetCountry(-2);
	Check("random country stored", node.Country == 0 && node.InitialCountry == -2);
	Check("random country read", node.GetCountry() == -2);
	node.SetCountry(4);
	Check("country stored", node.Country == 4 && node.InitialCountry == -1);
	Check("country read", node.GetCountry() == 4);
	node.Country = 7;  // a later pick while the pair says random
	node.InitialCountry = -2;
	Check("country pair marked random hides the value", node.GetCountry() == -2);

	// Color: random stores -1 / -2.
	node.SetColor(-2);
	Check("random color stored", node.Color == -1 && node.InitialColor == -2);
	Check("random color read", node.GetColor() == -2);
	node.SetColor(3);
	Check("color stored", node.Color == 3 && node.InitialColor == -1);
	Check("color read", node.GetColor() == 3);
	node.Color = 5;
	node.InitialColor = -2;
	Check("color pair marked random hides the value", node.GetColor() == -2);

	// Start point: a random pair reports -2 only while the value is still -1.
	node.SetStartPoint(-2);
	Check("random start stored", node.StartPoint == -1 && node.InitialStartPoint == -2);
	Check("random start read", node.GetStartPoint() == -2);
	node.StartPoint = 6;  // the game picked one
	Check("picked start shows through", node.GetStartPoint() == 6);
	node.SetStartPoint(2);
	Check("start stored", node.StartPoint == 2 && node.InitialStartPoint == -1);
	Check("start read", node.GetStartPoint() == 2);
	node.SetStartPoint(-1);
	Check("explicit -1 start reads -1", node.GetStartPoint() == -1 && node.InitialStartPoint == -1);

	// Team: same shape as the start point.
	node.SetTeam(-2);
	Check("random team stored", node.Team == -1 && node.InitialTeam == -2);
	Check("random team read", node.GetTeam() == -2);
	node.Team = 1;
	Check("picked team shows through", node.GetTeam() == 1);
	node.SetTeam(0);
	Check("team stored", node.Team == 0 && node.InitialTeam == -1);
	Check("team read", node.GetTeam() == 0);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
