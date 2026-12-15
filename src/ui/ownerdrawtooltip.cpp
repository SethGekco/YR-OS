#include "library/gamma2campaign.h"
#include "ui/ownerdraw.h"
#include "library/alpha5.h"
#include "library/delta4.h"
#include "library/library.h"

#include "platform/dialogcontrol.h"
#include "session/sessionclass.h"

#include <cstring>

// The start-up constructor: 128 buckets and HashWindow; its atexit
// destructor is the Dictionary destructor inline, each node's element
// destructor inline in it (the text buffer freed and nulled, the list
// emptied through RemoveListNode 0x623460, the edit text deleted
// through 0x624480).
// gamemd 0x600A50 OwnerDraw::Dialogs initializer (?)
// gamemd 0x600AF0 OwnerDraw::Dialogs exit routine (?)
Dictionary<void *, OwnerDrawDialogElement> OwnerDraw::Dialogs(0x80, &OwnerDraw::HashWindow); // 0xAC1B00

// The dialogs' dictionary's out-of-line members (wave 15a).
// gamemd 0x625070 Dictionary<HWND, OwnerDrawDialogElement>::KeyHash(HWND const &) const
template unsigned Dictionary<void *, OwnerDrawDialogElement>::KeyHash(void * const &) const;
// gamemd 0x624760 Dictionary<HWND, OwnerDrawDialogElement>::FindValue(HWND const &, OwnerDrawDialogElement * *) (?)
template bool Dictionary<void *, OwnerDrawDialogElement>::FindValue(void * const &, OwnerDrawDialogElement **);
// gamemd 0x624530 Dictionary<HWND, OwnerDrawDialogElement>::Insert(HWND const &, OwnerDrawDialogElement const &) (?)
template bool Dictionary<void *, OwnerDrawDialogElement>::Insert(void * const &, OwnerDrawDialogElement const &);
// gamemd 0x624FC0 Dictionary<HWND, OwnerDrawDialogElement>::Expand() (?)
template void Dictionary<void *, OwnerDrawDialogElement>::Expand();
// The executable's Remove copies the value with the element's operator=
// and frees the node with its destructor in line, and calls the
// out-of-line shrink (0x625830) once its load test passes: the template's
// Remove does the same with its conditions in line.
// gamemd 0x624CA0 Dictionary<HWND, OwnerDrawDialogElement>::Remove(HWND const &, OwnerDrawDialogElement *) (?)
template bool Dictionary<void *, OwnerDrawDialogElement>::Remove(void * const &, OwnerDrawDialogElement *);

// gamemd 0x625830 Dictionary<HWND, OwnerDrawDialogElement>::Shrink() (?)
void OwnerDraw::Shrink_Dialogs(Dictionary<void *, OwnerDrawDialogElement> & table)
{
	if (static_cast<unsigned>(table.MinTableSize) < table.TableSize && !table.KeepSize) { // +0x30, +0x08; cmp byte 1 at +0x14
		table.Shrink();
	}
}

int Game::ObserverMode = 0; // 0xAC10C8

int OwnerDrawDialogElement::TooltipVariant() const
{
	int variant;
	std::memcpy(&variant, &Unknown_094[0xC0 - 0x94], sizeof(variant));
	return variant;
}

void OwnerDrawDialogElement::SetTooltipVariant(int variant)
{
	std::memcpy(&Unknown_094[0xC0 - 0x94], &variant, sizeof(variant));
}

namespace {

// The pairs that depend on more than the two ids.
enum class Kind
{
	Plain,
	ExitLeave,   // dialog 0xB6, control 0x6C9
	ExitObserve, // dialog 0xB6, control 0x712
	Observe,     // dialogs 0xBB (0x6CD) and 0x113 (0x62D)
	MatchBack    // dialog 0x117, control 0x5C0
};

struct Label
{
	int Control;
	char const * Text;
	Kind Special = Kind::Plain;
};

struct DialogLabels
{
	int Dialog;
	Label const * Labels;
	int Count;
	char const * Otherwise; // any other control's label
};

// 0x6040B0 is chains of compares, the dialog's id first, then the
// control's, each an equality; they are read out of the disassembly into
// one list per dialog (a pair not listed gets the dialog's Otherwise, a
// dialog not listed null). The labels are the executable's strings.
constexpr Label Dialog6B[] = {
	{0x468, "STT:ScenarioMapThumbnail"},
	{0x553, "STT:ScenarioListMaps"},
	{0x583, "STT:ScenarioButtonRandom"},
	{0x5C0, "STT:ScenarioButtonCancel"},
	{0x6C5, "STT:ScenarioButtonUseMap"},
	{0x6EB, "STT:ScenarioListGameType"},
};
constexpr Label Dialog73[] = {
	{0x411, "STT:DiplomacyLabelPlayer"},
	{0x412, "STT:DiplomacyLabelPlayer"},
	{0x413, "STT:DiplomacyLabelPlayer"},
	{0x414, "STT:DiplomacyLabelPlayer"},
	{0x415, "STT:DiplomacyLabelPlayer"},
	{0x416, "STT:DiplomacyLabelPlayer"},
	{0x417, "STT:DiplomacyLabelPlayer"},
	{0x418, "STT:DiplomacyLabelPlayer"},
	{0x419, "STT:DiplomacyCBoxKills"},
	{0x41A, "STT:DiplomacyCBoxKills"},
	{0x41B, "STT:DiplomacyCBoxKills"},
	{0x41C, "STT:DiplomacyCBoxKills"},
	{0x41D, "STT:DiplomacyCBoxKills"},
	{0x41E, "STT:DiplomacyCBoxKills"},
	{0x41F, "STT:DiplomacyCBoxKills"},
	{0x420, "STT:DiplomacyCBoxKills"},
	{0x423, "STT:DiplomacyButtonReturn"},
	{0x6CF, "STT:DiplomacyCBoxAllies"},
	{0x6D0, "STT:DiplomacyCBoxAllies"},
	{0x6D1, "STT:DiplomacyCBoxAllies"},
	{0x6D2, "STT:DiplomacyCBoxAllies"},
	{0x6D3, "STT:DiplomacyCBoxAllies"},
	{0x6D4, "STT:DiplomacyCBoxAllies"},
	{0x6D5, "STT:DiplomacyCBoxAllies"},
	{0x6D6, "STT:DiplomacyCBoxListeners"},
	{0x6D7, "STT:DiplomacyCBoxListeners"},
	{0x6D8, "STT:DiplomacyCBoxListeners"},
	{0x6D9, "STT:DiplomacyCBoxListeners"},
	{0x6E2, "STT:DiplomacyCBoxListeners"},
	{0x6E3, "STT:DiplomacyCBoxListeners"},
	{0x6E4, "STT:DiplomacyCBoxListeners"},
	{0x730, "STT:TauntsOn"},
};
constexpr Label Dialog94[] = {
	{0x40E, "STT:CampaignButtonLoad"},
	{0x455, "STT:CampaignList"},
	{0x50F, "STT:CampaignSliderDifficulty"},
	{0x686, "STT:CampaignButtonBack"},
	{0x6EA, "STT:AlliedCampaignIcon"},
	{0x6EB, "STT:CampaignAnimTutorial"},
	{0x6EC, "STT:SovietCampaignIcon"},
};
constexpr Label DialogA3[] = {
	{0x4C7, "STT:KeyboardComboCategory"},
	{0x4C8, "STT:KeyboardListCommands"},
	{0x4CD, "STT:KeyboardEditEntry"},
	{0x4CF, "STT:KeyboardButtonAssign"},
	{0x4D0, "STT:KeyboardButtonResetAll"},
	{0x63B, "STT:KeyboardLabelAssigned"},
	{0x63C, "STT:KeyboardLabelShortcut"},
	{0x63D, "STT:KeyboardLabelError"},
	{0x686, "STT:KeyboardButtonBack"},
	{0x6E9, "STT:KeyboardGroupDescription"},
};
constexpr Label DialogB5[] = {
	{0x51E, "STT:IGSingleOptButtonLoad"},
	{0x51F, "STT:IGSingleOptButtonSave"},
	{0x520, "STT:IGSingleOptButtonDelete"},
	{0x521, "STT:IGSingleOptButtonControls"},
	{0x522, "STT:IGSingleOptButtonAbort"},
	{0x686, "STT:IGSingleOptButtonBack"},
};
constexpr Label DialogB6[] = {
	{0x686, "STT:ConfirmExitButtonResume"},
	{0x6C9, nullptr, Kind::ExitLeave},
	{0x712, nullptr, Kind::ExitObserve},
};
constexpr Label DialogB7[] = {
	{0x40F, "STT:LoadButtonLoad"},
	{0x525, "STT:LoadList"},
	{0x686, "STT:LoadButtonBack"},
};
constexpr Label DialogB8[] = {
	{0x52F, "STT:SoundOptSliderMusic"},
	{0x530, "STT:SoundOptListScore"},
	{0x531, "STT:SoundOptButtonPlay"},
	{0x532, "STT:SoundOptSliderSound"},
	{0x533, "STT:SoundOptCBoxShuffle"},
	{0x534, "STT:SoundOptCBoxRepeat"},
	{0x535, "STT:SoundOptButtonStop"},
	{0x536, "STT:SoundOptSliderVoice"},
	{0x686, "STT:SoundOptButtonBack"},
};
constexpr Label DialogBB[] = {
	{0x53E, "STT:LobbyListUsers"},
	{0x53F, "STT:LobbyEditOutput"},
	{0x540, "STT:LobbyEditInput"},
	{0x541, "STT:LobbyEditYourName"},
	{0x549, "STT:LobbyListGames"},
	{0x5C0, "STT:LobbyButtonBack"},
	{0x6CC, "STT:LobbyButtonNew"},
	{0x6CD, nullptr, Kind::Observe},
	{0x6CE, "STT:LobbyButtonObserve"},
	{0x760, "STT:ObserverToggle"},
};
constexpr Label DialogBC[] = {
	{0x2, "STT:HostButtonBack"},
	{0x3E8, "STT:HostCBoxRedeploys"},
	{0x3ED, "STT:EmoteButton"},
	{0x402, "STT:HostSliderCredits"},
	{0x411, "STT:HostComboPlayer"},
	{0x412, "STT:HostComboPlayer"},
	{0x413, "STT:HostComboPlayer"},
	{0x414, "STT:HostComboPlayer"},
	{0x415, "STT:HostComboPlayer"},
	{0x416, "STT:HostComboPlayer"},
	{0x417, "STT:HostComboPlayer"},
	{0x418, "STT:HostComboPlayer"},
	{0x468, "STT:HostMapThumbnail"},
	{0x510, "STT:HostComboCountry"},
	{0x513, "STT:HostComboCountry"},
	{0x514, "STT:HostComboCountry"},
	{0x51E, "STT:HostComboCountry"},
	{0x51F, "STT:HostComboCountry"},
	{0x520, "STT:HostComboCountry"},
	{0x521, "STT:HostComboCountry"},
	{0x522, "STT:HostComboColor"},
	{0x523, "STT:HostComboColor"},
	{0x524, "STT:HostComboColor"},
	{0x525, "STT:HostComboColor"},
	{0x526, "STT:HostComboColor"},
	{0x527, "STT:HostComboColor"},
	{0x528, "STT:HostComboColor"},
	{0x529, "STT:HostSliderSpeed"},
	{0x53F, "STT:HostEditOutput"},
	{0x540, "STT:HostEditInput"},
	{0x54D, "STT:HostCBoxCrates"},
	{0x54E, "STT:HostCBoxShortGame"},
	{0x54F, "STT:HostSliderUnit"},
	{0x588, "STT:HostButtonGo"},
	{0x5A8, "STT:HostLabelScenario"},
	{0x5AA, "STT:HostButtonChooseMap"},
	{0x5C2, "STT:WOLPageButton"},
	{0x69A, "STT:HostCBoxSWAllowed"},
	{0x69D, "STT:HostCBoxBuildOffAlly"},
	{0x6A1, "STT:HostComboCountry"},
	{0x6A2, "STT:HostComboColor"},
	{0x6A3, "STT:HostComboStart"},
	{0x6A4, "STT:HostComboStart"},
	{0x6A5, "STT:HostComboStart"},
	{0x6A6, "STT:HostComboStart"},
	{0x6A7, "STT:HostComboStart"},
	{0x6A8, "STT:HostComboStart"},
	{0x6AA, "STT:HostComboStart"},
	{0x6AB, "STT:HostComboStart"},
	{0x6D2, "STT:HostPictureAcceptance"},
	{0x6D3, "STT:HostPictureAcceptance"},
	{0x6D4, "STT:HostPictureAcceptance"},
	{0x6D5, "STT:HostPictureAcceptance"},
	{0x6D6, "STT:HostPictureAcceptance"},
	{0x6D7, "STT:HostPictureAcceptance"},
	{0x6D8, "STT:HostPictureAcceptance"},
	{0x6D9, "STT:HostPictureAcceptance"},
	{0x6DA, "STT:HostPictureFlag"},
	{0x6DB, "STT:HostPictureFlag"},
	{0x6DC, "STT:HostPictureFlag"},
	{0x6DD, "STT:HostPictureFlag"},
	{0x6DE, "STT:HostPictureFlag"},
	{0x6DF, "STT:HostPictureFlag"},
	{0x6E0, "STT:HostPictureFlag"},
	{0x6E1, "STT:HostPictureFlag"},
	{0x76D, "STT:HostComboTeam"},
	{0x76E, "STT:HostComboTeam"},
	{0x76F, "STT:HostComboTeam"},
	{0x770, "STT:HostComboTeam"},
	{0x771, "STT:HostComboTeam"},
	{0x772, "STT:HostComboTeam"},
	{0x773, "STT:HostComboTeam"},
	{0x774, "STT:HostComboTeam"},
};
constexpr Label DialogBD[] = {
	{0x2, "STT:GuestButtonBack"},
	{0x3E8, "STT:GuestCBoxRedeploys"},
	{0x3ED, "STT:EmoteButton"},
	{0x402, "STT:GuestSliderCredits"},
	{0x411, "STT:GuestComboPlayer"},
	{0x412, "STT:GuestComboPlayer"},
	{0x413, "STT:GuestComboPlayer"},
	{0x414, "STT:GuestComboPlayer"},
	{0x415, "STT:GuestComboPlayer"},
	{0x416, "STT:GuestComboPlayer"},
	{0x417, "STT:GuestComboPlayer"},
	{0x418, "STT:GuestComboPlayer"},
	{0x468, "STT:GuestMapThumbnail"},
	{0x510, "STT:GuestComboCountry"},
	{0x513, "STT:GuestComboCountry"},
	{0x514, "STT:GuestComboCountry"},
	{0x51E, "STT:GuestComboCountry"},
	{0x51F, "STT:GuestComboCountry"},
	{0x520, "STT:GuestComboCountry"},
	{0x521, "STT:GuestComboCountry"},
	{0x522, "STT:GuestComboColor"},
	{0x523, "STT:GuestComboColor"},
	{0x524, "STT:GuestComboColor"},
	{0x525, "STT:GuestComboColor"},
	{0x526, "STT:GuestComboColor"},
	{0x527, "STT:GuestComboColor"},
	{0x528, "STT:GuestComboColor"},
	{0x529, "STT:GuestSliderSpeed"},
	{0x53F, "STT:GuestEditOutput"},
	{0x540, "STT:GuestEditInput"},
	{0x54D, "STT:GuestCBoxCrates"},
	{0x54E, "STT:GuestCBoxShortGame"},
	{0x54F, "STT:GuestSliderUnit"},
	{0x59F, "STT:GuestButtonAccept"},
	{0x5A8, "STT:GuestLabelScenario"},
	{0x5C2, "STT:WOLPageButton"},
	{0x69A, "STT:GuestCBoxSWAllowed"},
	{0x69D, "STT:GuestCBoxBuildOffAlly"},
	{0x6A1, "STT:GuestComboCountry"},
	{0x6A2, "STT:GuestComboColor"},
	{0x6A3, "STT:GuestComboStart"},
	{0x6A4, "STT:GuestComboStart"},
	{0x6A5, "STT:GuestComboStart"},
	{0x6A6, "STT:GuestComboStart"},
	{0x6A7, "STT:GuestComboStart"},
	{0x6A8, "STT:GuestComboStart"},
	{0x6AA, "STT:GuestComboStart"},
	{0x6AB, "STT:GuestComboStart"},
	{0x6D2, "STT:GuestPictureAcceptance"},
	{0x6D3, "STT:GuestPictureAcceptance"},
	{0x6D4, "STT:GuestPictureAcceptance"},
	{0x6D5, "STT:GuestPictureAcceptance"},
	{0x6D6, "STT:GuestPictureAcceptance"},
	{0x6D7, "STT:GuestPictureAcceptance"},
	{0x6D8, "STT:GuestPictureAcceptance"},
	{0x6D9, "STT:GuestPictureAcceptance"},
	{0x6DA, "STT:GuestPictureFlag"},
	{0x6DB, "STT:GuestPictureFlag"},
	{0x6DC, "STT:GuestPictureFlag"},
	{0x6DD, "STT:GuestPictureFlag"},
	{0x6DE, "STT:GuestPictureFlag"},
	{0x6DF, "STT:GuestPictureFlag"},
	{0x6E0, "STT:GuestPictureFlag"},
	{0x6E1, "STT:GuestPictureFlag"},
	{0x76D, "STT:GuestComboTeam"},
	{0x76E, "STT:GuestComboTeam"},
	{0x76F, "STT:GuestComboTeam"},
	{0x770, "STT:GuestComboTeam"},
	{0x771, "STT:GuestComboTeam"},
	{0x772, "STT:GuestComboTeam"},
	{0x773, "STT:GuestComboTeam"},
	{0x774, "STT:GuestComboTeam"},
};
constexpr Label DialogC2[] = {
	{0x2, "STT:WOLNewGameCancel"},
	{0x3E8, "STT:HostCBoxRedeploys"},
	{0x3ED, "STT:EmoteButton"},
	{0x402, "STT:HostSliderCredits"},
	{0x411, "STT:HostComboPlayer"},
	{0x412, "STT:HostComboPlayer"},
	{0x413, "STT:HostComboPlayer"},
	{0x414, "STT:HostComboPlayer"},
	{0x415, "STT:HostComboPlayer"},
	{0x416, "STT:HostComboPlayer"},
	{0x417, "STT:HostComboPlayer"},
	{0x418, "STT:HostComboPlayer"},
	{0x468, "STT:HostMapThumbnail"},
	{0x510, "STT:HostComboCountry"},
	{0x513, "STT:HostComboCountry"},
	{0x514, "STT:HostComboCountry"},
	{0x51E, "STT:HostComboCountry"},
	{0x51F, "STT:HostComboCountry"},
	{0x520, "STT:HostComboCountry"},
	{0x521, "STT:HostComboCountry"},
	{0x522, "STT:HostComboColor"},
	{0x523, "STT:HostComboColor"},
	{0x524, "STT:HostComboColor"},
	{0x525, "STT:HostComboColor"},
	{0x526, "STT:HostComboColor"},
	{0x527, "STT:HostComboColor"},
	{0x528, "STT:HostComboColor"},
	{0x529, "STT:HostSliderSpeed"},
	{0x53F, "STT:HostEditOutput"},
	{0x540, "STT:HostEditInput"},
	{0x54D, "STT:HostCBoxCrates"},
	{0x54E, "STT:HostCBoxShortGame"},
	{0x54F, "STT:HostSliderUnit"},
	{0x588, "STT:HostButtonGo"},
	{0x5A8, "STT:HostLabelScenario"},
	{0x5AA, "STT:HostButtonChooseMap"},
	{0x5C2, "STT:WOLPageButton"},
	{0x69A, "STT:HostCBoxSWAllowed"},
	{0x69D, "STT:HostCBoxBuildOffAlly"},
	{0x6A1, "STT:HostComboCountry"},
	{0x6A2, "STT:HostComboColor"},
	{0x6A3, "STT:HostComboStart"},
	{0x6A4, "STT:HostComboStart"},
	{0x6A5, "STT:HostComboStart"},
	{0x6A6, "STT:HostComboStart"},
	{0x6A7, "STT:HostComboStart"},
	{0x6A8, "STT:HostComboStart"},
	{0x6AA, "STT:HostComboStart"},
	{0x6AB, "STT:HostComboStart"},
	{0x6D2, "STT:HostPictureAcceptance"},
	{0x6D3, "STT:HostPictureAcceptance"},
	{0x6D4, "STT:HostPictureAcceptance"},
	{0x6D5, "STT:HostPictureAcceptance"},
	{0x6D6, "STT:HostPictureAcceptance"},
	{0x6D7, "STT:HostPictureAcceptance"},
	{0x6D8, "STT:HostPictureAcceptance"},
	{0x6D9, "STT:HostPictureAcceptance"},
	{0x6DA, "STT:HostPictureFlag"},
	{0x6DB, "STT:HostPictureFlag"},
	{0x6DC, "STT:HostPictureFlag"},
	{0x6DD, "STT:HostPictureFlag"},
	{0x6DE, "STT:HostPictureFlag"},
	{0x6DF, "STT:HostPictureFlag"},
	{0x6E0, "STT:HostPictureFlag"},
	{0x6E1, "STT:HostPictureFlag"},
	{0x76D, "STT:HostComboTeam"},
	{0x76E, "STT:HostComboTeam"},
	{0x76F, "STT:HostComboTeam"},
	{0x770, "STT:HostComboTeam"},
	{0x771, "STT:HostComboTeam"},
	{0x772, "STT:HostComboTeam"},
	{0x773, "STT:HostComboTeam"},
	{0x774, "STT:HostComboTeam"},
};
constexpr Label DialogC3[] = {
	{0x1, "STT:WOLNewGameOK"},
	{0x2, "STT:WOLNewGameCancel"},
	{0x548, "STT:WOLNewGameMaxPlayers"},
	{0x629, "STT:WOLNewGameTournament"},
	{0x66C, "STT:WOLNewGameClanTournament"},
	{0x71E, "STT:WOLLimitScreenResolution"},
	{0x72C, "STT:WOLNewGamePassword"},
};
constexpr Label DialogC9[] = {
	{0x2, "STT:WOLNewGameCancel"},
	{0x3E8, "STT:GuestCBoxRedeploys"},
	{0x3ED, "STT:EmoteButton"},
	{0x402, "STT:GuestSliderCredits"},
	{0x411, "STT:GuestComboPlayer"},
	{0x412, "STT:GuestComboPlayer"},
	{0x413, "STT:GuestComboPlayer"},
	{0x414, "STT:GuestComboPlayer"},
	{0x415, "STT:GuestComboPlayer"},
	{0x416, "STT:GuestComboPlayer"},
	{0x417, "STT:GuestComboPlayer"},
	{0x418, "STT:GuestComboPlayer"},
	{0x468, "STT:GuestMapThumbnail"},
	{0x510, "STT:GuestComboCountry"},
	{0x513, "STT:GuestComboCountry"},
	{0x514, "STT:GuestComboCountry"},
	{0x51E, "STT:GuestComboCountry"},
	{0x51F, "STT:GuestComboCountry"},
	{0x520, "STT:GuestComboCountry"},
	{0x521, "STT:GuestComboCountry"},
	{0x522, "STT:GuestComboColor"},
	{0x523, "STT:GuestComboColor"},
	{0x524, "STT:GuestComboColor"},
	{0x525, "STT:GuestComboColor"},
	{0x526, "STT:GuestComboColor"},
	{0x527, "STT:GuestComboColor"},
	{0x528, "STT:GuestComboColor"},
	{0x529, "STT:GuestSliderSpeed"},
	{0x53F, "STT:GuestEditOutput"},
	{0x540, "STT:GuestEditInput"},
	{0x54D, "STT:GuestCBoxCrates"},
	{0x54E, "STT:GuestCBoxShortGame"},
	{0x54F, "STT:GuestSliderUnit"},
	{0x59F, "STT:GuestButtonAccept"},
	{0x5A8, "STT:GuestLabelScenario"},
	{0x5C2, "STT:WOLPageButton"},
	{0x69A, "STT:GuestCBoxSWAllowed"},
	{0x69D, "STT:GuestCBoxBuildOffAlly"},
	{0x6A1, "STT:GuestComboCountry"},
	{0x6A2, "STT:GuestComboColor"},
	{0x6A3, "STT:GuestComboStart"},
	{0x6A4, "STT:GuestComboStart"},
	{0x6A5, "STT:GuestComboStart"},
	{0x6A6, "STT:GuestComboStart"},
	{0x6A7, "STT:GuestComboStart"},
	{0x6A8, "STT:GuestComboStart"},
	{0x6AA, "STT:GuestComboStart"},
	{0x6AB, "STT:GuestComboStart"},
	{0x6D2, "STT:GuestPictureAcceptance"},
	{0x6D3, "STT:GuestPictureAcceptance"},
	{0x6D4, "STT:GuestPictureAcceptance"},
	{0x6D5, "STT:GuestPictureAcceptance"},
	{0x6D6, "STT:GuestPictureAcceptance"},
	{0x6D7, "STT:GuestPictureAcceptance"},
	{0x6D8, "STT:GuestPictureAcceptance"},
	{0x6D9, "STT:GuestPictureAcceptance"},
	{0x6DA, "STT:GuestPictureFlag"},
	{0x6DB, "STT:GuestPictureFlag"},
	{0x6DC, "STT:GuestPictureFlag"},
	{0x6DD, "STT:GuestPictureFlag"},
	{0x6DE, "STT:GuestPictureFlag"},
	{0x6DF, "STT:GuestPictureFlag"},
	{0x6E0, "STT:GuestPictureFlag"},
	{0x6E1, "STT:GuestPictureFlag"},
	{0x76D, "STT:GuestComboTeam"},
	{0x76E, "STT:GuestComboTeam"},
	{0x76F, "STT:GuestComboTeam"},
	{0x770, "STT:GuestComboTeam"},
	{0x771, "STT:GuestComboTeam"},
	{0x772, "STT:GuestComboTeam"},
	{0x773, "STT:GuestComboTeam"},
	{0x774, "STT:GuestComboTeam"},
};
constexpr Label DialogD5[] = {
	{0x50F, "STT:MainOptSliderDifficulty"},
	{0x51A, "STT:MainOptCBoxScrollCoasting"},
	{0x529, "STT:MainOptSliderSpeed"},
	{0x52A, "STT:MainOptSliderScroll"},
	{0x52B, "STT:MainOptSliderVisual"},
	{0x52F, "STT:MainOptSliderMusic"},
	{0x532, "STT:MainOptSliderSound"},
	{0x536, "STT:MainOptSliderVoice"},
	{0x5CD, "STT:MainOptButtonNetwork"},
	{0x5CE, "STT:MainOptButtonKeyboard"},
	{0x601, "STT:MainOptCBoxTargetLines"},
	{0x602, "STT:MainOptCBoxTooltips"},
	{0x604, "STT:MainOptCBoxHidden"},
	{0x674, "STT:MainOptCBoxStretch"},
	{0x686, "STT:MainOptButtonBack"},
	{0x6ED, "STT:MainOptComboModes"},
};
constexpr Label DialogD7[] = {
	{0x1, "STT:MultiOptButtonOk"},
	{0x2, "STT:MultiOptButtonCancel"},
	{0x5D1, "STT:MultiOptEditSocketNum"},
	{0x5D3, "STT:MultiOptEditDestAddr"},
	{0x5D4, "STT:MultiOptComboCard"},
	{0x5D7, "STT:MultiOptPortNumber"},
	{0x762, "STT:MultiOptSendDelay"},
};
constexpr Label DialogD9[] = {
	{0x5C1, "STT:ConfirmModeButtonOk"},
	{0x6CA, "STT:ConfirmModeButtonCancel"},
};
constexpr Label DialogE2[] = {
	{0x3EE, "STT:MainButtonExitGamemd"},
	{0x55C, "STT:MainButtonOptions"},
	{0x55F, "STT:MainButtonYuriWebSite"},
	{0x578, "STT:MainButtonNetwork"},
	{0x683, "STT:MainButtonSinglePlayer"},
	{0x684, "STT:MainButtonWWOnline"},
	{0x686, "STT:MainButtonMovies"},
};
constexpr Label DialogE6[] = {
	{0x1, "STT:WOLNewNickOk"},
	{0x2, "STT:WOLNewNickCancel"},
	{0x5E5, "STT:WOLNewNickParentEMail"},
	{0x627, "STT:WOLNewNickVerify"},
	{0x628, "STT:WOLNewNickNickname"},
	{0x66B, "STT:WOLNewNickSellInfo"},
	{0x70B, "STT:WOLNewNickSellInfo"},
	{0x72C, "STT:WOLNewNickPassword"},
};
constexpr Label DialogE7[] = {
	{0x1, "STT:WOLBeginNickContinue"},
	{0x2, "STT:WOLBeginNickCancel"},
	{0x576, "STT:WOLBeginNickViewPrivacy"},
	{0x626, "STT:WOLBeginNickEmail"},
	{0x62E, "STT:WOLBeginNickMonth"},
	{0x62F, "STT:WOLBeginNickDay"},
	{0x630, "STT:WOLBeginNickYear"},
	{0x631, "STT:WOLBeginNickNewsletter"},
	{0x70A, "STT:WOLBeginNickNewsletter"},
};
constexpr Label DialogEA[] = {
	{0x2, "STT:ReconnectButtonLeaveGame"},
	{0x640, "STT:ReconnectButtonPlayer"},
	{0x641, "STT:ReconnectButtonPlayer"},
	{0x642, "STT:ReconnectButtonPlayer"},
	{0x643, "STT:ReconnectButtonPlayer"},
	{0x644, "STT:ReconnectButtonPlayer"},
	{0x645, "STT:ReconnectButtonPlayer"},
	{0x646, "STT:ReconnectButtonPlayer"},
	{0x647, "STT:ReconnectButtonPlayer"},
	{0x648, "STT:ReconnectProgressPlayer"},
	{0x649, "STT:ReconnectProgressPlayer"},
	{0x64A, "STT:ReconnectProgressPlayer"},
	{0x64B, "STT:ReconnectProgressPlayer"},
	{0x64C, "STT:ReconnectProgressPlayer"},
	{0x64D, "STT:ReconnectProgressPlayer"},
	{0x64E, "STT:ReconnectProgressPlayer"},
	{0x64F, "STT:ReconnectProgressPlayer"},
	{0x650, "STT:ReconnectLabelTime"},
	{0x651, "STT:ReconnectEditInfo"},
};
constexpr Label DialogF3[] = {
	{0x1, "STT:WOLNewNickOk"},
	{0x2, "STT:WOLNewNickCancel"},
	{0x5E5, "STT:WOLNewNickParentEMail"},
	{0x627, "STT:WOLNewNickVerify"},
	{0x628, "STT:WOLNewNickNickname"},
	{0x66B, "STT:WOLNewNickSellInfo"},
	{0x70B, "STT:WOLNewNickSellInfo"},
	{0x72C, "STT:WOLNewNickPassword"},
};
constexpr Label DialogF4[] = {
	{0x1, "STT:WOLNewNickOk"},
	{0x2, "STT:WOLNewNickCancel"},
	{0x5E5, "STT:WOLNewNickParentEMail"},
	{0x627, "STT:WOLNewNickVerify"},
	{0x628, "STT:WOLNewNickNickname"},
	{0x66B, "STT:WOLNewNickSellInfo"},
	{0x70B, "STT:WOLNewNickSellInfo"},
	{0x72C, "STT:WOLNewNickPassword"},
};
constexpr Label DialogFE[] = {
	{0x1, "STT:WOLLocaleOK"},
	{0x2, "STT:WOLLocaleCancel"},
	{0x3F0, "STT:WOLMyInformationLocale"},
};
constexpr Label DialogFF[] = {
	{0x3EF, "STT:OptionInternetLatency"},
	{0x521, "STT:OptionInternetGameControls"},
	{0x522, "STT:OptionInternetAbortMission"},
	{0x529, "STT:OptionInternetSpeedSlider"},
	{0x675, "STT:IGMultiOptButtonResume"},
};
constexpr Label Dialog100[] = {
	{0x579, "STT:SingleButtonSkirmish"},
	{0x686, "STT:SingleButtonBack"},
	{0x688, "STT:SingleButtonNewCampaign"},
	{0x689, "STT:SingleButtonLoadSavedGame"},
};
constexpr Label Dialog101[] = {
	{0x686, "STT:OptionsButtonBack"},
	{0x68D, "STT:OptionsButtonSneak"},
	{0x68E, "STT:OptionsButtonMovies"},
	{0x68F, "STT:OptionsButtonCredits"},
};
constexpr Label Dialog102[] = {
	{0x468, "STT:SkirmishMapThumbnail"},
	{0x50B, "STT:SkirmishComboAIPlayer"},
	{0x50C, "STT:SkirmishSliderUnit"},
	{0x50E, "STT:SkirmishComboAIPlayer"},
	{0x510, "STT:SkirmishComboCountry"},
	{0x511, "STT:SkirmishSliderCredits"},
	{0x513, "STT:SkirmishComboCountry"},
	{0x514, "STT:SkirmishComboCountry"},
	{0x516, "STT:SkirmishComboAIPlayer"},
	{0x51A, "STT:SkirmishComboAIPlayer"},
	{0x51B, "STT:SkirmishComboAIPlayer"},
	{0x51C, "STT:SkirmishComboAIPlayer"},
	{0x51D, "STT:SkirmishComboAIPlayer"},
	{0x51E, "STT:SkirmishComboCountry"},
	{0x51F, "STT:SkirmishComboCountry"},
	{0x520, "STT:SkirmishComboCountry"},
	{0x521, "STT:SkirmishComboCountry"},
	{0x522, "STT:SkirmishComboColor"},
	{0x523, "STT:SkirmishComboColor"},
	{0x524, "STT:SkirmishComboColor"},
	{0x525, "STT:SkirmishComboColor"},
	{0x526, "STT:SkirmishComboColor"},
	{0x527, "STT:SkirmishComboColor"},
	{0x528, "STT:SkirmishComboColor"},
	{0x529, "STT:SkirmishSliderSpeed"},
	{0x54E, "STT:SkirmishCBoxShortGame"},
	{0x5A8, "STT:SkirmishLabelScenario"},
	{0x5AA, "STT:SkirmishButtonChooseMap"},
	{0x5C0, "STT:SkirmishButtonBack"},
	{0x617, "STT:SkirmishButtonStartGame"},
	{0x693, "STT:SkirmishCBoxRedeploys"},
	{0x696, "STT:SkirmishCBoxCrates"},
	{0x69A, "STT:SkirmishCBoxSWAllowed"},
	{0x69D, "STT:SkirmishCBoxBuildOffAlly"},
	{0x6A0, "STT:SkirmishEditPlayer"},
	{0x6A1, "STT:SkirmishComboCountry"},
	{0x6A2, "STT:SkirmishComboColor"},
	{0x6A3, "STT:HostComboStart"},
	{0x6A4, "STT:HostComboStart"},
	{0x6A5, "STT:HostComboStart"},
	{0x6A6, "STT:HostComboStart"},
	{0x6A7, "STT:HostComboStart"},
	{0x6A8, "STT:HostComboStart"},
	{0x6AA, "STT:HostComboStart"},
	{0x6AB, "STT:HostComboStart"},
	{0x6DA, "STT:SkirmishPictureFlag"},
	{0x6DB, "STT:SkirmishPictureFlag"},
	{0x6DC, "STT:SkirmishPictureFlag"},
	{0x6DD, "STT:SkirmishPictureFlag"},
	{0x6DE, "STT:SkirmishPictureFlag"},
	{0x6DF, "STT:SkirmishPictureFlag"},
	{0x6E0, "STT:SkirmishPictureFlag"},
	{0x6E1, "STT:SkirmishPictureFlag"},
	{0x6EC, "STT:SkirmishLabelGameType"},
	{0x76D, "STT:HostComboTeam"},
	{0x76E, "STT:HostComboTeam"},
	{0x76F, "STT:HostComboTeam"},
	{0x770, "STT:HostComboTeam"},
	{0x771, "STT:HostComboTeam"},
	{0x772, "STT:HostComboTeam"},
	{0x773, "STT:HostComboTeam"},
	{0x774, "STT:HostComboTeam"},
};
constexpr Label Dialog103[] = {
	{0x423, "STT:StandScoreButtonReturn"},
	{0x6F1, "STT:StandScoreParTime"},
	{0x6F2, "STT:StandScoreYourTime"},
	{0x6F3, "STT:StandScoreTitle"},
	{0x6F4, "STT:StandScoreMessage"},
	{0x6F6, "STT:StandScoreKills"},
};
constexpr Label Dialog105[] = {
	{0x3EA, "STT:GenerateCBoxTime"},
	{0x3EB, "STT:GenerateSliderNumPlayers"},
	{0x405, "STT:GenerateCBoxEnvironment"},
	{0x406, "STT:GenerateCBoxMapSize"},
	{0x407, "STT:GenerateCBoxTheater"},
	{0x408, "STT:GenerateCBoxResources"},
	{0x5C0, "STT:GenerateButtonCancel"},
	{0x620, "STT:GenerateButtonPreview"},
	{0x621, "STT:GenerateButtonSurprise"},
	{0x6C2, "STT:GenerateButtonLoadMap"},
	{0x6C3, "STT:GenerateButtonSaveMap"},
	{0x6C4, "STT:GenerateButtonDeleteMap"},
	{0x6C5, "STT:GenerateButtonUseMap"},
};
constexpr Label Dialog108[] = {
	{0x3EA, "STT:MPScoreLabelTime"},
	{0x411, "STT:MPScoreLabelPlayer"},
	{0x412, "STT:MPScoreLabelPlayer"},
	{0x413, "STT:MPScoreLabelPlayer"},
	{0x414, "STT:MPScoreLabelPlayer"},
	{0x415, "STT:MPScoreLabelPlayer"},
	{0x416, "STT:MPScoreLabelPlayer"},
	{0x417, "STT:MPScoreLabelPlayer"},
	{0x418, "STT:MPScoreLabelPlayer"},
	{0x419, "STT:MPScoreLabelKills"},
	{0x41A, "STT:MPScoreLabelKills"},
	{0x41B, "STT:MPScoreLabelKills"},
	{0x41C, "STT:MPScoreLabelKills"},
	{0x41D, "STT:MPScoreLabelKills"},
	{0x41E, "STT:MPScoreLabelKills"},
	{0x41F, "STT:MPScoreLabelKills"},
	{0x420, "STT:MPScoreLabelKills"},
	{0x6A3, "STT:MPScoreLabelLosses"},
	{0x6A4, "STT:MPScoreLabelLosses"},
	{0x6A5, "STT:MPScoreLabelBuilt"},
	{0x6A6, "STT:MPScoreLabelScore"},
	{0x6A7, "STT:MPScoreLabelBuilt"},
	{0x6A8, "STT:MPScoreLabelScore"},
	{0x6A9, "STT:MPScoreLabelLosses"},
	{0x6AA, "STT:MPScoreLabelBuilt"},
	{0x6AB, "STT:MPScoreLabelScore"},
	{0x6AC, "STT:MPScoreLabelLosses"},
	{0x6AD, "STT:MPScoreLabelBuilt"},
	{0x6AE, "STT:MPScoreLabelScore"},
	{0x6AF, "STT:MPScoreLabelLosses"},
	{0x6B0, "STT:MPScoreLabelBuilt"},
	{0x6B1, "STT:MPScoreLabelScore"},
	{0x6B2, "STT:MPScoreLabelLosses"},
	{0x6B3, "STT:MPScoreLabelBuilt"},
	{0x6B4, "STT:MPScoreLabelScore"},
	{0x6B5, "STT:MPScoreLabelLosses"},
	{0x6B6, "STT:MPScoreLabelBuilt"},
	{0x6B7, "STT:MPScoreLabelScore"},
	{0x6B8, "STT:MPScoreLabelLosses"},
	{0x6B9, "STT:MPScoreLabelBuilt"},
	{0x6BA, "STT:MPScoreLabelScore"},
	{0x6D1, "STT:MPScoreButtonContinue"},
	{0x6D2, "STT:MPScoreLabelGame"},
};
constexpr Label Dialog10C[] = {
	{0x423, "STT:BriefingButtonReturn"},
	{0x6E7, "STT:BriefingLabelContent"},
};
constexpr Label Dialog10E[] = {
	{0x55F, "STT:MainButtonYuriWebSite"},
	{0x686, "STT:WOLWelcomeBack"},
	{0x6E0, "STT:WOLWelcomeQuickMatch"},
	{0x6E1, "STT:WOLWelcomeCustomMatch"},
	{0x6E2, "STT:WOLBuddy"},
	{0x6E3, "STT:WOLWelcomeWDT"},
	{0x6E4, "STT:WOLWelcomeMyInformation"},
	{0x6F0, "STT:WOLMyInformationWins"},
	{0x6F1, "STT:WOLMyInformationLosses"},
	{0x6F4, "STT:WOLMyInformationRank"},
	{0x6F5, "STT:WOLMyInformationPoints"},
	{0x701, "STT:WOLMyInformationDisconnects"},
	{0x771, "STT:QuickCoop"},
	{0x797, "STT:WelcomeUpdate"},
};
constexpr Label Dialog10F[] = {
	{0x539, "STT:WOLLoginLogin"},
	{0x628, "STT:WOLLoginNickname"},
	{0x686, "STT:WOLLoginBack"},
	{0x6EA, "STT:WOLNewAccount"},
	{0x6EB, "STT:WOLLoginForget"},
	{0x6EC, "STT:WOLManageAccount"},
	{0x72C, "STT:WOLLoginPassword"},
	{0x72D, "STT:WOLLoginRemember"},
};
constexpr Label Dialog112[] = {
	{0x1, "STT:WOLAutoLoginYes"},
	{0x2, "STT:WOLAutoLoginNo"},
	{0x6F9, "STT:WOLAutoLoginDoNotAsk"},
};
constexpr Label Dialog113[] = {
	{0x3ED, "STT:EmoteButton"},
	{0x53D, "STT:WOLLobbyChannelList"},
	{0x53F, "STT:LobbyEditOutput"},
	{0x540, "STT:LobbyEditInput"},
	{0x55D, "STT:WOLLobbyRefreshChannels"},
	{0x5C2, "STT:WOLPageButton"},
	{0x61F, "STT:WOLLobbyOptions"},
	{0x62B, "STT:LobbyButtonNew"},
	{0x62D, nullptr, Kind::Observe},
	{0x686, "STT:WOLLobbyBack"},
	{0x688, "STT:WOLClan"},
	{0x689, "STT:WOLBuddy"},
	{0x760, "STT:ObserverToggle"},
	{0x765, "STT:WOLGamesortAlpha"},
	{0x766, "STT:WOLGamesortPing"},
	{0x767, "STT:WOLGamesortReslock"},
	{0x768, "STT:WOLGamesortPassword"},
	{0x769, "STT:WOLGamesortGametype"},
	{0x76A, "STT:WOLPlayersortAlpha"},
	{0x76B, "STT:WOLPlayersortRank"},
	{0x76C, "STT:WOLPlayersortClan"},
	{0x7A3, "STT:WOLTournament"},
	{0x7A6, "STT:WOLNews"},
};
constexpr Label Dialog114[] = {
	{0x628, "STT:WOLMyInformationName"},
	{0x629, "STT:WOLMyInformationServer"},
	{0x62A, "STT:WOLMyInformationLocale"},
	{0x686, "STT:WOLMyInformationBack"},
	{0x687, "STT:WOLBuddy"},
	{0x688, "STT:WOLClan"},
	{0x6A1, "STT:WOLMyInformationCountry"},
	{0x6A2, "STT:WOLMyInformationColor"},
	{0x6EA, "STT:WOLNewAccount"},
	{0x6EB, "STT:WOLLoginForget"},
	{0x6EC, "STT:WOLManageAccount"},
	{0x6F0, "STT:WOLMyInformationWins"},
	{0x6F1, "STT:WOLMyInformationLosses"},
	{0x6F4, "STT:WOLMyInformationRank"},
	{0x6F5, "STT:WOLMyInformationPoints"},
	{0x6FF, "STT:WOLMyInformationAutoLogin"},
	{0x701, "STT:WOLMyInformationDisconnects"},
	{0x773, "STT:MatchSameRes"},
	{0x7A3, "STT:WOLTournament"},
};
constexpr Label Dialog116[] = {
	{0x5C2, "STT:WOLBuddyPage"},
	{0x62B, "STT:WOLBuddyCreateGame"},
	{0x62D, "STT:WOLBuddyJoin"},
	{0x686, "STT:WOLBuddyBack"},
	{0x689, "STT:WOLBuddyBuddyList"},
	{0x6F0, "STT:WOLBuddyWins"},
	{0x6F1, "STT:WOLBuddyLosses"},
	{0x6F4, "STT:WOLBuddyRank"},
	{0x6F5, "STT:WOLBuddyPoints"},
	{0x701, "STT:WOLBuddyDisconnects"},
	{0x702, "STT:WOLBuddyAdd"},
	{0x703, "STT:WOLBuddyRemove"},
	{0x704, "STT:WOLBuddyRefresh"},
	{0x760, "STT:ObserverToggle"},
};
constexpr Label Dialog117[] = {
	{0x53F, "STT:WOLMatchOutput"},
	{0x5C0, nullptr, Kind::MatchBack},
};
constexpr Label Dialog11C[] = {
	{0x55F, "STT:MainButtonYuriWebSite"},
	{0x686, "STT:WOLWelcomeBack"},
	{0x6E0, "STT:WOLWelcomeQuickMatch"},
	{0x6E1, "STT:WOLWelcomeCustomMatch"},
	{0x6E2, "STT:WOLBuddy"},
	{0x6E3, "STT:WOLWelcomeWDT"},
	{0x771, "STT:QuickCoop"},
};
constexpr Label Dialog11D[] = {
	{0x539, "STT:WOLLoginLogin"},
	{0x628, "STT:IGRLogin"},
	{0x629, "STT:WOLMyInformationServer"},
	{0x62A, "STT:WOLMyInformationLocale"},
	{0x686, "STT:WOLLoginBack"},
	{0x6A1, "STT:WOLMyInformationCountry"},
	{0x6A2, "STT:WOLMyInformationColor"},
	{0x6EA, "STT:WOLNewAccount"},
	{0x6EC, "STT:WOLManageAccount"},
	{0x72C, "STT:WOLLoginPassword"},
};
constexpr Label Dialog122[] = {
	{0x1, "STT:WOLAddBuddyQueryYes"},
	{0x2, "STT:WOLAddBuddyQueryNo"},
	{0x6F9, "STT:WOLAddBuddyQueryDoNotAsk"},
};
constexpr Label Dialog125[] = {
	{0x686, "WOL:WDTFactionBack"},
};
constexpr Label Dialog129[] = {
	{0x686, "STT:MsnDltButtonBack"},
	{0x744, "GUI:SelectMovie"},
	{0x745, "GUI:PlayMovie"},
};
constexpr Label Dialog2B4[] = {
	{0x526, "STT:MsnSaveEditName"},
	{0x527, "STT:MsnSaveListMission"},
	{0x686, "STT:MsnSaveButtonBack"},
	{0x6C7, "STT:MsnSaveButtonSave"},
};
constexpr Label Dialog2B5[] = {
	{0x528, "STT:MsnDltListMission"},
	{0x686, "STT:MsnDltButtonBack"},
	{0x6C8, "STT:MsnDltButtonDelete"},
};
constexpr Label Dialog2BC[] = {
	{0x1, "STT:WOLOptionsOk"},
	{0x2, "STT:WOLOptionsCancel"},
	{0x5F5, "STT:WOLOptionsPage"},
	{0x5F6, "STT:WOLOptionsLanguageFilter"},
	{0x5F7, "STT:WOLOptionsFind"},
	{0x5F8, "STT:WOLOptionsMusic"},
	{0x5F9, "STT:WOLOptionsShowAllInLobby"},
	{0x5FA, "STT:WOLOptionFilterAsian"},
	{0x5FB, "STT:WOLOptionFilterNonAsian"},
	{0x63A, "STT:WOLOptionsSoundOptions"},
	{0x6ED, "STT:MainOptComboModes"},
	{0x774, "STT:WOLOptionFilterBuddies"},
	{0x775, "STT:WOLOptionFilterClan"},
};
constexpr Label DialogBBA[] = {
	{0x521, "STT:IGMultiOptButtonControls"},
	{0x522, "STT:IGMultiOptButtonAbort"},
	{0x686, "STT:IGMultiOptButtonResume"},
};
constexpr Label DialogBBB[] = {
	{0x51A, "STT:IGGameOptCBoxScrollCoast"},
	{0x529, "STT:IGGameOptSliderSpeed"},
	{0x52A, "STT:IGGameOptSliderScroll"},
	{0x52B, "STT:IGGameOptSliderVisual"},
	{0x52C, "STT:IGGameOptButtonKeyboard"},
	{0x52D, "STT:IGGameOptButtonSound"},
	{0x601, "STT:IGGameOptCBoxTargetLines"},
	{0x602, "STT:IGGameOptCBoxTooltips"},
	{0x604, "STT:IGGameOptCBoxHidden"},
	{0x686, "STT:IGGameOptButtonBack"},
};
constexpr Label DialogBC6[] = {
	{0x3EA, "STT:MPScoreLabelTime"},
	{0x411, "STT:MPScoreLabelPlayer"},
	{0x412, "STT:MPScoreLabelPlayer"},
	{0x510, "STT:HostComboCountry"},
	{0x522, "STT:HostComboColor"},
	{0x53F, "STT:HostEditOutput"},
	{0x540, "STT:HostEditInput"},
	{0x5C0, "STT:MPCampScoreQuit"},
	{0x6A1, "STT:HostComboCountry"},
	{0x6A2, "STT:HostComboColor"},
	{0x6D1, "STT:MPCampScoreContinue"},
	{0x6DA, "STT:HostPictureFlag"},
	{0x6DB, "STT:HostPictureFlag"},
	{0x71B, "STT:MPScoreLabelMapName"},
	{0x732, "STT:MPScoreLabelDifficulty"},
	{0x733, "STT:MPScoreLabelCampaignName"},
	{0x781, "STT:MPScoreLabelPlayer"},
	{0x782, "STT:MPScoreLabelPlayer"},
	{0x783, "STT:MPScoreLabelKills"},
	{0x784, "STT:MPScoreLabelKills"},
	{0x785, "STT:MPScoreLabelLosses"},
	{0x786, "STT:MPScoreLabelLosses"},
	{0x787, "STT:MPScoreLabelBuilt"},
	{0x788, "STT:MPScoreLabelBuilt"},
	{0x789, "STT:MPScoreLabelScore"},
	{0x78A, "STT:MPScoreLabelScore"},
};
constexpr Label DialogBC7[] = {
	{0x3EA, "STT:MPCampEndTime"},
	{0x411, "STT:MPScoreLabelPlayer"},
	{0x412, "STT:MPScoreLabelPlayer"},
	{0x419, "STT:MPScoreLabelKills"},
	{0x41A, "STT:MPScoreLabelKills"},
	{0x6A3, "STT:MPScoreLabelLosses"},
	{0x6A4, "STT:MPScoreLabelLosses"},
	{0x6A5, "STT:MPScoreLabelBuilt"},
	{0x6A6, "STT:MPScoreLabelScore"},
	{0x6A7, "STT:MPScoreLabelBuilt"},
	{0x6A8, "STT:MPScoreLabelScore"},
	{0x6D1, "STT:MPScoreButtonContinue"},
	{0x732, "STT:MPScoreLabelDifficulty"},
	{0x733, "STT:MPScoreLabelCampaignName"},
	{0x735, "STT:MPCampEndCampaignNumber"},
	{0x738, "STT:MPScoreLabelScore"},
	{0x739, "STT:MPScoreLabelPlayer"},
	{0x73A, "STT:MPScoreLabelPlayer"},
	{0x73B, "STT:MPScoreLabelScore"},
};

constexpr DialogLabels LabelTables[] = {
	{0x6B, Dialog6B, 6, nullptr},
	{0x73, Dialog73, 32, nullptr},
	{0x94, Dialog94, 7, nullptr},
	{0xA3, DialogA3, 10, nullptr},
	{0xB5, DialogB5, 6, nullptr},
	{0xB6, DialogB6, 3, nullptr},
	{0xB7, DialogB7, 3, nullptr},
	{0xB8, DialogB8, 9, nullptr},
	{0xBB, DialogBB, 10, nullptr},
	{0xBC, DialogBC, 73, nullptr},
	{0xBD, DialogBD, 72, nullptr},
	{0xC2, DialogC2, 73, nullptr},
	{0xC3, DialogC3, 7, nullptr},
	{0xC9, DialogC9, 72, nullptr},
	{0xD5, DialogD5, 16, nullptr},
	{0xD7, DialogD7, 7, nullptr},
	{0xD9, DialogD9, 2, nullptr},
	{0xE2, DialogE2, 7, nullptr},
	{0xE6, DialogE6, 8, nullptr},
	{0xE7, DialogE7, 9, nullptr},
	{0xEA, DialogEA, 19, nullptr},
	{0xF3, DialogF3, 8, nullptr},
	{0xF4, DialogF4, 8, nullptr},
	{0xFE, DialogFE, 3, nullptr},
	{0xFF, DialogFF, 5, nullptr},
	{0x100, Dialog100, 4, nullptr},
	{0x101, Dialog101, 4, nullptr},
	{0x102, Dialog102, 62, nullptr},
	{0x103, Dialog103, 6, nullptr},
	{0x105, Dialog105, 13, nullptr},
	{0x108, Dialog108, 43, nullptr},
	{0x10C, Dialog10C, 2, nullptr},
	{0x10E, Dialog10E, 14, nullptr},
	{0x10F, Dialog10F, 8, nullptr},
	{0x112, Dialog112, 3, nullptr},
	{0x113, Dialog113, 23, nullptr},
	{0x114, Dialog114, 19, nullptr},
	{0x116, Dialog116, 14, nullptr},
	{0x117, Dialog117, 2, nullptr},
	{0x11C, Dialog11C, 7, nullptr},
	{0x11D, Dialog11D, 10, nullptr},
	{0x122, Dialog122, 3, nullptr},
	{0x125, Dialog125, 1, "WDT:FactionSelectToolTip"},
	{0x129, Dialog129, 3, nullptr},
	{0x2B4, Dialog2B4, 4, nullptr},
	{0x2B5, Dialog2B5, 3, nullptr},
	{0x2BC, Dialog2BC, 13, nullptr},
	{0xBBA, DialogBBA, 3, nullptr},
	{0xBBB, DialogBBB, 10, nullptr},
	{0xBC6, DialogBC6, 26, nullptr},
	{0xBC7, DialogBC7, 19, nullptr},
};

char const * const Empty = "STT:Empty"; // 0x834EEC

// The TooltipVariant of control `control`'s own entry, -1 for none (no
// variant the callers test).
int VariantOf(void * control)
{
	OwnerDrawDialogElement const * const element = OwnerDraw::Dialogs.Find(control);
	return element != nullptr ? element->TooltipVariant() : -1;
}

char const * Resolve(Label const & label, void * control)
{
	switch (label.Special) {
	case Kind::ExitLeave:
		switch (VariantOf(control)) { // +0xC0
		case 3:
			return "STT:ConfirmExitButtonLeaveEx"; // 0x834ECC
		case 2:
			return "STT:ConfirmExitButtonLeave";   // 0x834EB0
		default:
			return Empty;
		}
	case Kind::ExitObserve:
		switch (VariantOf(control)) {
		case 4:
			return "STT:ConfirmExitButtonObserve"; // 0x834E90
		case 5:
			return "STT:ConfirmExitButtonRestart"; // 0x834E70
		default:
			return Empty;
		}
	case Kind::Observe:
		return Game::ObserverMode != 0 ? "STT:LobbyButtonObserve" // 0xAC10C8; 0x83533C
		                               : "STT:LobbyButtonJoin";   // 0x83444C
	case Kind::MatchBack:
		if (SessionClass::Instance.GameMode == 4 && SessionClass::Instance.unknown_0C == 3) { // 0xA8B238, 0xA8B244
			return "WOL:WDTMatchBack"; // 0x83419C
		}
		return "STT:WOLMatchCancel"; // 0x834188
	case Kind::Plain:
		break;
	}
	return label.Text;
}

} // namespace

// gamemd 0x6040B0 OwnerDraw::GetTooltipStringLabel(HWND, HWND)
char const * OwnerDraw::GetTooltipStringLabel(void * dialog, void * control)
{
	OwnerDrawDialogElement const * const element = Dialogs.Find(dialog); // 0xAC1B00, inline
	int const dialogId = element != nullptr ? element->DialogID : 0;      // +0x6C
	int const controlId = Platform::Get_Dialog_Control_Id(control);       // GetDlgCtrlID
	if (controlId == 0 || controlId == -1) {
		return nullptr;
	}
	if constexpr (Library::Points) {
		// LIBRARY Alpha5 ShowTechLevelSlider (1.08): the tech level
		// slider's.
		if (char const * const own = Library::Alpha5::Tooltip_Label(dialogId, controlId)) {
			return own;
		}
		// Gamma2 CampaignX.Tooltip= (0.2): the campaign buttons'.
		if (char const * const own = Library::Gamma2::Campaign_Tooltip(dialogId, controlId)) {
			return own;
		}
		// Delta4 ShowBriefingResumeButtonStatusLabel= (Phobos 0.4).
		if (char const * const own = Library::Delta4::Briefing_Tooltip(dialogId, controlId)) {
			return own;
		}
	}
	for (DialogLabels const & labels : LabelTables) {
		if (labels.Dialog != dialogId) {
			continue;
		}
		for (int i = 0; i < labels.Count; ++i) {
			if (labels.Labels[i].Control == controlId) {
				return Resolve(labels.Labels[i], control);
			}
		}
		return labels.Otherwise;
	}
	return nullptr;
}
