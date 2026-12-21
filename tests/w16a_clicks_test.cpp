// The battlefield click helpers of wave 16a on the wave 10a world: the
// attack-move answer of an action (0x70F0B0) and the two cursor constants
// (0x731CB0, 0x731CC0), the selection command flag cleared (0x731CF0), the
// type selection's test (0x732770), select (0x7327D0) and deselect
// (0x732600), the band (0x6D9FF0) and the rectangle it selects in
// (0x6DA5C0), the planning mode's two refusals (0x639040, 0x639130) and the
// path test they share (0x639E30), and BeaconManagerClass::PlaceBeacon
// (0x430BA0) in a campaign and in a LAN game.
//
// Expected values by hand from the pseudocode and the disassembly. The
// string table is empty, so a label comes back as "MISSING:'<label>'"
// (as w13u_clickfire_test sets it up). The packets PlaceBeacon sends are
// read off a global channel whose Send_Packet (its slot 11) records them;
// the EVA lines are seen queued (VoxClass Waiting), the beacon a player
// sees by its radar event (kind 11).
// VERIFIES 0x70F0B0
// VERIFIES 0x731CB0
// VERIFIES 0x731CC0
// VERIFIES 0x731CF0
// VERIFIES 0x732770
// VERIFIES 0x7327D0
// VERIFIES 0x732600
// VERIFIES 0x6D9FF0
// VERIFIES 0x6DA5C0
// VERIFIES 0x639E30
// VERIFIES 0x639040
// VERIFIES 0x639130
// VERIFIES 0x430BA0
#include "w10a_world.h"

#include "audio/audiostream.h"
#include "audio/voxclass.h"
#include "beacon/beaconclass.h"
#include "beacon/beaconmanagerclass.h"
#include "bitfont/bitfont.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/typeselecting.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "library/library.h"
#include "messagelist/messagelistclass.h"
#include "planning/planningtokenclass.h"
#include "radar/radareventclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/textlabelclass.h"
#include "unittype/unittypeclass.h"
#include "w15a_ownedfont.h"

#include <cstring>
#include <vector>

using namespace W10a;

namespace {

bool SameText(WideChar const * left, char const * right)
{
	if (left == nullptr) {
		return false;
	}
	while (*left != 0 && *left == static_cast<WideChar>(*right)) {
		++left;
		++right;
	}
	return *left == static_cast<WideChar>(*right);
}

// What the selection code asks of an object and does to it.
template<class Base>
struct Recorder : Base
{
	using Base::Base;

	bool CanBeSelected() const override
	{
		++Asked;
		return Selectable;
	}
	bool Select() override
	{
		++Selects;
		FeedbackAtSelect = TechnoClass::MoveFeedback;
		return SelectAnswer;
	}
	void Deselect() override { ++Deselects; }

	void Forget()
	{
		Asked = Selects = Deselects = 0;
		FeedbackAtSelect = false;
	}

	bool Selectable = true;
	bool SelectAnswer = true;
	mutable int Asked = 0;
	int Selects = 0;
	int Deselects = 0;
	bool FeedbackAtSelect = false;
};

using Pick = Recorder<FakeFoot>;  // a techno (kind Unit)
using Thing = Recorder<FakeObject>; // not a techno (kind Terrain)
using Structure = Recorder<FakeBuilding>;

struct Scene
{
	Scene()
	{
		player = new HouseClass; // kept: the executable's houses live on
		player->ArrayIndex = 2;
		player->IsInPlayerControl = true;
		player->ColorSchemeIndex = 6;
		enemy = new HouseClass;
		enemy->ArrayIndex = 3;
		HouseClass::CurrentPlayer = player;
		SessionClass::Instance.GameMode = 0;

		std::strcpy(type.ID, "TESTER");
		std::strcpy(otherType.ID, "OTHER");
		std::strcpy(plainType.ID, "GAPLAIN");
		std::strcpy(packedType.ID, "GAPACK");
		packedType.UndeploysInto = &unitType;
		packedType.Shape = Foundation::_1x1;
		plainType.Shape = Foundation::_1x1;
		for (Pick * pick : {&mine, &mine2, &theirs, &dead, &far, &stranger}) {
			pick->TypePtr = &type;
			pick->Owner = player;
			pick->IsAlive = true;
			pick->InLimbo = false;
		}
		theirs.Owner = enemy;
		dead.IsAlive = false;
		stranger.TypePtr = &otherType;
		thing.TypePtr = &type;
		thing.Owner = player;
		thing.IsAlive = true;
		plain.Type = &plainType;
		plain.Owner = player;
		plain.IsAlive = true;
		packed.Type = &packedType;
		packed.Owner = player;
		packed.IsAlive = true;
	}

	~Scene()
	{
		ObjectClass::CurrentObjects.Clear();
		TacticalClass::Instance->SelectableCount = 0;
		for (TacticalSelectableStruct & entry : TacticalClass::TacticalSelectables) {
			entry = TacticalSelectableStruct{};
		}
		HouseClass::CurrentPlayer = nullptr;
		Retire(plain);
		Retire(packed);
	}

	void Fresh()
	{
		for (Pick * pick : {&mine, &mine2, &theirs, &dead, &far, &stranger}) {
			pick->Forget();
		}
		thing.Forget();
		plain.Forget();
		packed.Forget();
		ObjectClass::CurrentObjects.Clear();
		TechnoClass::MoveFeedback = true;
		Game::TypeSelecting = false;
		Game::TypeSelectWholeMap = false;
		Game::SelectionCommandFlag = false;
		SessionClass::Instance.GameMode = 0;
		player->IsInPlayerControl = true;
		player->IsHumanPlayer = false;
	}

	// The objects drawn this frame, each at its point on the map.
	static void Drawn(std::initializer_list<TacticalSelectableStruct> entries)
	{
		int count = 0;
		for (TacticalSelectableStruct const & entry : entries) {
			TacticalClass::TacticalSelectables[count++] = entry;
		}
		TacticalClass::Instance->SelectableCount = count;
	}

	HouseClass * player = nullptr;
	HouseClass * enemy = nullptr;
	InfantryTypeClass type;
	InfantryTypeClass otherType;
	BuildingTypeClass plainType;
	BuildingTypeClass packedType;
	UnitTypeClass unitType;
	Pick mine;
	Pick mine2;
	Pick theirs;
	Pick dead;
	Pick far;      // never drawn
	Pick stranger; // of another type
	Thing thing{AbstractType::Terrain};
	Structure plain;
	Structure packed;
};

Scene * scene = nullptr;

void TestAttackMove()
{
	scene->Fresh();
	CellStruct const cell{5, 5};
	// No attack-move keys and no command flag: every action is its own
	// answer.
	Check("attack move: move, not asked for", Game::AttackMoveAction(1, &cell, nullptr) == 1);
	Check("attack move: attack, not asked for", Game::AttackMoveAction(5, &cell, nullptr) == 5);
	// The selection command flag asks for it: a move and an attack turn
	// into the two attack-move actions, nothing else changes.
	Game::SelectionCommandFlag = true;
	Check("attack move: move becomes 0x3E", Game::AttackMoveAction(1, &cell, nullptr) == 0x3E);
	Check("attack move: attack becomes 0x3F", Game::AttackMoveAction(5, nullptr, &scene->thing) == 0x3F);
	Check("attack move: guard area stays", Game::AttackMoveAction(0x1A, &cell, nullptr) == 0x1A);
	Check("attack move: nothing stays", Game::AttackMoveAction(0, &cell, nullptr) == 0);
	Check("attack move: an unknown action stays", Game::AttackMoveAction(0x3E, &cell, nullptr) == 0x3E);

	Check("cursor: attack move", Game::AttackMoveCursor() == 0x47);
	Check("cursor: guard area", Game::GuardAreaCursor() == 0x16);

	Game::LastSelectionCommand = 7;
	Game::ClearSelectionCommandFlag();
	Check("flag: cleared", !Game::SelectionCommandFlag);
	Check("flag: the last command kept", Game::LastSelectionCommand == 7);
	Game::ClearSelectionCommandFlag();
	Check("flag: cleared again", !Game::SelectionCommandFlag);
	Game::LastSelectionCommand = 0;
}

void TestTypeSelectable()
{
	Scene & s = *scene;
	s.Fresh();
	Check("selectable: none", !Game::IsTypeSelectable(nullptr, "TESTER"));
	Check("selectable: the player's, its type", Game::IsTypeSelectable(&s.mine, "TESTER"));
	Check("selectable: the name in any case", Game::IsTypeSelectable(&s.mine, "tester"));
	Check("selectable: another name", !Game::IsTypeSelectable(&s.mine, "OTHER"));
	Check("selectable: dead", !Game::IsTypeSelectable(&s.dead, "TESTER"));
	Check("selectable: the enemy's", !Game::IsTypeSelectable(&s.theirs, "TESTER"));
	// A campaign asks the owner's IsInPlayerControl alone: a human house
	// not in the player's control does not count (it would for
	// IsControlledByCurrentPlayer).
	s.player->IsInPlayerControl = false;
	s.player->IsHumanPlayer = true;
	Check("selectable: campaign, a human house out of control", !Game::IsTypeSelectable(&s.mine, "TESTER"));
	s.enemy->IsInPlayerControl = true;
	Check("selectable: campaign, another house in control", Game::IsTypeSelectable(&s.theirs, "TESTER"));
	// Any other game: the current player's own.
	SessionClass::Instance.GameMode = 3;
	Check("selectable: LAN, the current player's", Game::IsTypeSelectable(&s.mine, "TESTER"));
	Check("selectable: LAN, another house in control", !Game::IsTypeSelectable(&s.theirs, "TESTER"));
	s.enemy->IsInPlayerControl = false;
	s.Fresh();
}

void TestTypeSelect()
{
	Scene & s = *scene;
	s.Fresh();
	// Drawn: the player's two, the enemy's, a dead one, one of another
	// type and an object that is no techno (skipped though its type
	// matches).
	Scene::Drawn({{&s.mine, 10, 10}, {&s.theirs, 20, 20}, {&s.thing, 30, 30}, {&s.dead, 40, 40}, {&s.mine2, 50, 50},
		{&s.stranger, 60, 60}, {nullptr, 0, 0}});
	Game::UICommands_TypeSelect_7327D0("TESTER");
	Check("type select: the player's drawn ones", s.mine.Selects == 1 && s.mine2.Selects == 1);
	Check("type select: no others", s.theirs.Selects == 0 && s.thing.Selects == 0 && s.dead.Selects == 0
		&& s.stranger.Selects == 0 && s.far.Selects == 0);
	Check("type select: without move feedback", !s.mine.FeedbackAtSelect && !s.mine2.FeedbackAtSelect);
	Check("type select: the feedback restored", TechnoClass::MoveFeedback);
	TechnoClass::MoveFeedback = false;
	Game::UICommands_TypeSelect_7327D0("TESTER");
	Check("type select: a cleared feedback stays cleared", !TechnoClass::MoveFeedback && s.mine.Selects == 2);

	// Over the whole map: TechnoClass::Array, drawn or not.
	s.Fresh();
	Game::TypeSelectWholeMap = true;
	Game::UICommands_TypeSelect_7327D0("TESTER");
	Check("type select, whole map: the player's", s.mine.Selects == 1 && s.mine2.Selects == 1 && s.far.Selects == 1);
	Check("type select, whole map: no others", s.theirs.Selects == 0 && s.dead.Selects == 0 && s.stranger.Selects == 0);

	// Deselect: the same technos, the feedback not touched.
	s.Fresh();
	TechnoClass::MoveFeedback = false;
	Game::UICommands_TypeDeselect("TESTER");
	Check("type deselect: the player's drawn ones", s.mine.Deselects == 1 && s.mine2.Deselects == 1);
	Check("type deselect: no others", s.theirs.Deselects == 0 && s.thing.Deselects == 0 && s.dead.Deselects == 0
		&& s.stranger.Deselects == 0 && s.far.Deselects == 0);
	Check("type deselect: nothing selected, feedback untouched", s.mine.Selects == 0 && !TechnoClass::MoveFeedback);
	Game::TypeSelectWholeMap = true;
	Game::UICommands_TypeDeselect("tester");
	Check("type deselect, whole map", s.mine.Deselects == 2 && s.far.Deselects == 1 && s.theirs.Deselects == 0);
	Game::UICommands_TypeDeselect("NOBODY");
	Check("type deselect: an unknown type, nothing", s.mine.Deselects == 2);
	Scene::Drawn({});
	s.Fresh();
}

std::vector<ObjectClass *> called;
bool feedbackInCallback = false;

void Collect(ObjectClass * object)
{
	called.push_back(object);
	feedbackInCallback = TechnoClass::MoveFeedback;
}

bool Called(std::initializer_list<ObjectClass *> expected)
{
	return std::vector<ObjectClass *>(expected) == called;
}

void TestSelectInRect()
{
	Scene & s = *scene;
	TacticalClass & tactical = *TacticalClass::Instance;
	tactical.TacticalPos = Point2D{100, 50};
	// The rectangle (10, 10) to (39, 39) in view points: map points less
	// the view's corner.
	RectangleStruct const rect{10, 10, 30, 30};
	auto drawAll = [&] {
		Scene::Drawn({{&s.mine, 110, 60},      // (10, 10): in, the corner
			{&s.theirs, 139, 89},              // (39, 39): in, the far corner
			{&s.dead, 120, 70},                // in, dead
			{nullptr, 120, 70},                // no object
			{&s.plain, 125, 75},               // in, a building
			{&s.packed, 126, 76},              // in, a building that packs up
			{&s.mine2, 140, 70},               // (40, 20): out to the right
			{&s.stranger, 120, 49},            // (20, -1): out above
			{&s.far, 109, 70}});               // (9, 20): out to the left
	};

	// With a callback: every live object inside, in order.
	s.Fresh();
	drawAll();
	called.clear();
	TechnoClass::MoveFeedback = false;
	tactical.SelectInRect(&rect, &Collect);
	Check("rect, callback: the live ones inside", Called({&s.mine, &s.theirs, &s.plain, &s.packed}));
	Check("rect, callback: feedback on meanwhile and after", feedbackInCallback && TechnoClass::MoveFeedback);
	Check("rect, callback: nothing selected", s.mine.Selects == 0 && s.packed.Selects == 0);

	// An empty rectangle: nothing, the feedback set all the same.
	called.clear();
	TechnoClass::MoveFeedback = false;
	RectangleStruct const flat{10, 10, 30, 0};
	tactical.SelectInRect(&flat, &Collect);
	Check("rect, no height: nothing, feedback on", called.empty() && TechnoClass::MoveFeedback);
	RectangleStruct const thin{10, 10, 0, 30};
	tactical.SelectInRect(&thin, &Collect);
	Check("rect, no width: nothing", called.empty());

	// The plain selection: the current player's selectable objects, a
	// building only when it packs up into a vehicle on one cell; the
	// feedback goes off after the first that was selected.
	s.Fresh();
	tactical.SelectInRect(&rect, nullptr);
	Check("rect: the player's techno, with feedback", s.mine.Selects == 1 && s.mine.FeedbackAtSelect);
	Check("rect: not the enemy's", s.theirs.Selects == 0 && s.theirs.Asked == 0);
	Check("rect: a plain building asked, not selected", s.plain.Asked == 1 && s.plain.Selects == 0);
	Check("rect: the packing building, without feedback", s.packed.Selects == 1 && !s.packed.FeedbackAtSelect);
	Check("rect: none outside", s.mine2.Selects == 0 && s.stranger.Selects == 0 && s.far.Selects == 0
		&& s.dead.Selects == 0);
	Check("rect: feedback on after", TechnoClass::MoveFeedback);
	// A refused selection keeps the feedback; an unselectable object is
	// not selected.
	s.Fresh();
	s.mine.SelectAnswer = false;
	tactical.SelectInRect(&rect, nullptr);
	Check("rect: a refusal keeps the feedback", s.mine.Selects == 1 && s.packed.FeedbackAtSelect);
	s.mine.SelectAnswer = true;
	s.Fresh();
	s.mine.Selectable = false;
	tactical.SelectInRect(&rect, nullptr);
	Check("rect: not selectable", s.mine.Asked == 1 && s.mine.Selects == 0 && s.packed.FeedbackAtSelect);
	s.mine.Selectable = true;
	// In a LAN game the current player's house alone.
	s.Fresh();
	SessionClass::Instance.GameMode = 3;
	s.enemy->IsInPlayerControl = true;
	tactical.SelectInRect(&rect, nullptr);
	Check("rect, LAN: the current player's", s.mine.Selects == 1 && s.theirs.Selects == 0);
	s.enemy->IsInPlayerControl = false;

	// Type selecting: each object inside selects its type among the drawn
	// ones (all of the player's, inside the rectangle or not), once per
	// object inside of that type.
	s.Fresh();
	Game::TypeSelecting = true;
	Scene::Drawn({{&s.mine, 110, 60}, {&s.theirs, 120, 70}, {&s.mine2, 300, 300}, {&s.stranger, 300, 310}});
	called.clear();
	tactical.SelectInRect(&rect, &Collect);
	Check("rect, type selecting: the callback not called", called.empty());
	Check("rect, type selecting: by type, twice", s.mine.Selects == 2 && s.mine2.Selects == 2);
	Check("rect, type selecting: the enemy's and another type not", s.theirs.Selects == 0 && s.stranger.Selects == 0);
	Check("rect, type selecting: feedback on after", TechnoClass::MoveFeedback);
	Game::TypeSelecting = false;

	tactical.TacticalPos = Point2D{0, 0};
	Scene::Drawn({});
	s.Fresh();
}

void TestBand()
{
	Scene & s = *scene;
	TacticalClass & tactical = *TacticalClass::Instance;
	tactical.TacticalPos = Point2D{0, 0};
	s.Fresh();
	Scene::Drawn({{&s.mine, 10, 20}, {&s.theirs, 40, 50}, {&s.mine2, 41, 50}, {&s.far, 9, 20}, {&s.stranger, 40, 51}});
	// No band: nothing (and the feedback left alone).
	tactical.Band = LTRBStruct{0, 0, 40, 50};
	called.clear();
	TechnoClass::MoveFeedback = false;
	tactical.SelectBand(&Collect);
	Check("band: none, nothing", called.empty() && !TechnoClass::MoveFeedback && tactical.Band.Right == 40);
	// Corners given backwards: the rectangle from the smaller to the
	// larger, both inclusive; the band's start cleared after.
	tactical.Band = LTRBStruct{40, 50, 10, 20};
	tactical.SelectBand(&Collect);
	Check("band: the objects inside", Called({&s.mine, &s.theirs}));
	Check("band: feedback on", TechnoClass::MoveFeedback);
	Check("band: its start cleared, its end kept", tactical.Band.Left == 0 && tactical.Band.Top == 0
		&& tactical.Band.Right == 10 && tactical.Band.Bottom == 20);
	// One corner at zero is still a band.
	tactical.Band = LTRBStruct{0, 20, 10, 50};
	called.clear();
	tactical.SelectBand(&Collect);
	Check("band: from x 0", Called({&s.mine, &s.far}) && tactical.Band.Top == 0);
	// The plain selection through the band.
	tactical.Band = LTRBStruct{10, 20, 40, 50};
	tactical.SelectBand(nullptr);
	Check("band, plain: the player's", s.mine.Selects == 1 && s.theirs.Selects == 0 && s.mine2.Selects == 0);
	Scene::Drawn({});
	tactical.Band = LTRBStruct{0, 0, 0, 0};
	s.Fresh();
}

// The message lines: a font whose every character is glyph 1.
struct Lines
{
	Lines()
	{
		static std::vector<unsigned short> symbols(0x10000, 1);
		static unsigned char bitmaps[32] = {4};
		static BitFont::InternalData data{};
		data.SymbolDataSize = 1;
		data.SymbolTable = symbols.data();
		data.Bitmaps = bitmaps;
		W15aFont::Own(font, data, sizeof bitmaps);
		font.DefaultGlyph = nullptr;
		font.LineHeight = 10;
		font.TabWidth = 8;
		font.CharSpacing = 1;
		savedFont = BitFont::Instance;
		BitFont::Instance = &font;
		savedLabels = StringTable::Labels;
		savedCount = StringTable::LabelCount;
		StringTable::Labels = &noLabel;
		StringTable::LabelCount = 0;
		Clear();
	}
	~Lines()
	{
		Clear();
		BitFont::Instance = savedFont;
		StringTable::Labels = savedLabels;
		StringTable::LabelCount = savedCount;
	}
	static void Clear() { MessageListClass::Instance.Init(10, 20, 3, 100, 0, 5, 5, 0, 0, 0, 400); }
	static TextLabelClass * Line(int index)
	{
		TextLabelClass * label = MessageListClass::Instance.MessageList;
		while (label != nullptr && index-- > 0) {
			label = static_cast<TextLabelClass *>(label->GetNext());
		}
		return label;
	}
	static int Count()
	{
		int count = 0;
		while (Line(count) != nullptr) {
			++count;
		}
		return count;
	}

	BitFont font;
	BitFont * savedFont = nullptr;
	CSFLabel noLabel{};
	CSFLabel * savedLabels = nullptr;
	int savedCount = 0;
};

void TestEndTogether()
{
	Scene & s = *scene;
	PlanningNodeClass a, b, c;
	PlanningMemberClass mineAtA{&s.mine}, mine2AtA{&s.mine2}, mineAtB{&s.mine}, mine2AtC{&s.mine2};
	PlanningTokenClass first(&s.mine);
	PlanningTokenClass second(&s.mine2);
	PlanningTokenClass empty(&s.far);

	Check("together: no paths", PlanningTokenClass::EndTogether(nullptr, nullptr));
	Check("together: none and an empty one", PlanningTokenClass::EndTogether(nullptr, &empty)
		&& PlanningTokenClass::EndTogether(&empty, nullptr) && PlanningTokenClass::EndTogether(&empty, &empty));
	first.PlanningNodes.AddItem(&b);
	first.PlanningNodes.AddItem(&a);
	Check("together: a path and none", !PlanningTokenClass::EndTogether(&first, nullptr)
		&& !PlanningTokenClass::EndTogether(nullptr, &first) && !PlanningTokenClass::EndTogether(&empty, &first)
		&& !PlanningTokenClass::EndTogether(&first, &empty));
	// Both end at node a, each a member there.
	second.PlanningNodes.AddItem(&a);
	a.PlanningMembers.AddItem(&mineAtA);
	a.PlanningMembers.AddItem(&mine2AtA);
	b.PlanningMembers.AddItem(&mineAtB);
	Check("together: the same last node", PlanningTokenClass::EndTogether(&first, &second)
		&& PlanningTokenClass::EndTogether(&second, &first));
	// The test is membership of the other's owner at each last node, not
	// the node itself: c ends the second path and holds mine2 only.
	second.PlanningNodes.Clear();
	second.PlanningNodes.AddItem(&c);
	c.PlanningMembers.AddItem(&mine2AtC);
	Check("together: different last nodes", !PlanningTokenClass::EndTogether(&first, &second));
	// The first's last node holds mine2 and c gets mine: together.
	PlanningMemberClass mineAtC{&s.mine};
	c.PlanningMembers.AddItem(&mineAtC);
	Check("together: each owner at the other's end", PlanningTokenClass::EndTogether(&first, &second));
	// Only one way: mine2 leaves node a.
	a.PlanningMembers.Clear();
	a.PlanningMembers.AddItem(&mineAtA);
	Check("together: one way only", !PlanningTokenClass::EndTogether(&first, &second)
		&& !PlanningTokenClass::EndTogether(&second, &first));
	Check("together: a path with itself", PlanningTokenClass::EndTogether(&first, &first));

	for (PlanningNodeClass * node : {&a, &b, &c}) {
		node->PlanningMembers.Clear();
	}
	first.PlanningNodes.Clear();
	second.PlanningNodes.Clear();
}

void TestPlanningRefusals()
{
	Scene & s = *scene;
	s.Fresh();
	Lines::Clear();
	DynamicVectorClass<ObjectClass *> & selected = ObjectClass::CurrentObjects;
	PlanningNodeClass a, b;
	PlanningMemberClass mineAtA{&s.mine}, mine2AtA{&s.mine2};
	PlanningTokenClass mineToken(&s.mine);
	PlanningTokenClass mine2Token(&s.mine2);
	PlanningTokenClass emptyToken(&s.theirs);
	Planning::WarningShown = false;
	PlanningNodeClass::PlanningModeActive = false;

	// Out of planning mode: anything goes.
	selected.AddItem(&s.thing);
	Check("homogeneous: not planning", Planning::IsSelectionHomogeneous());
	Check("maximum: not planning", Planning::IsWithinPlannerMaximum());
	PlanningNodeClass::PlanningModeActive = true;
	// No techno at all: refused, nobody told.
	Check("homogeneous: no techno, refused", !Planning::IsSelectionHomogeneous());
	Check("homogeneous: no techno, untold", !Planning::WarningShown && Lines::Count() == 0);
	selected.Clear();
	Check("homogeneous: nothing selected", Planning::IsSelectionHomogeneous());
	// Technos without paths go together.
	selected.AddItem(&s.mine);
	selected.AddItem(&s.mine2);
	Check("homogeneous: no paths", Planning::IsSelectionHomogeneous());
	// Both ending together at a.
	mineToken.PlanningNodes.AddItem(&a);
	mine2Token.PlanningNodes.AddItem(&a);
	a.PlanningMembers.AddItem(&mineAtA);
	a.PlanningMembers.AddItem(&mine2AtA);
	s.mine.PlanningToken = &mineToken;
	s.mine2.PlanningToken = &mine2Token;
	Check("homogeneous: one end", Planning::IsSelectionHomogeneous() && Lines::Count() == 0);
	// The first techno's path is the one to match: a techno with an
	// empty token is refused, the player told once.
	selected.Clear();
	selected.AddItem(&s.mine);
	selected.AddItem(&s.mine2);
	selected.AddItem(&s.theirs);
	s.theirs.PlanningToken = &emptyToken;
	Check("homogeneous: one without a path, refused", !Planning::IsSelectionHomogeneous());
	Check("homogeneous: told once", Planning::WarningShown && Lines::Count() == 1
		&& SameText(Lines::Line(0)->Text, "MISSING:'MSG:PlanningModeHeteroSel'"));
	Check("homogeneous: the line silent, the player's colour", !Lines::Line(0)->Animate
		&& Lines::Line(0)->ColorSchemeIndex == 6 && Lines::Line(0)->Style == (0x4046u | 0x8000u));
	Check("homogeneous: not told again", !Planning::IsSelectionHomogeneous() && Lines::Count() == 1);
	// Once there is a techno, an object that is none refuses the
	// selection wherever it is, and the player is told.
	for (bool thingFirst : {true, false}) {
		Planning::WarningShown = false;
		Lines::Clear();
		selected.Clear();
		selected.AddItem(thingFirst ? static_cast<ObjectClass *>(&s.thing) : &s.mine);
		selected.AddItem(thingFirst ? static_cast<ObjectClass *>(&s.mine) : &s.thing);
		Check("homogeneous: a techno and a non-techno, refused and told", !Planning::IsSelectionHomogeneous()
			&& Lines::Count() == 1 && Planning::WarningShown);
	}

	// The maximum: planned technos of the player's house plus the
	// selected technos without a path, at most 128.
	Planning::WarningShown = false;
	Lines::Clear();
	selected.Clear();
	selected.AddItem(&s.mine);    // a path: not counted
	selected.AddItem(&s.theirs);  // an empty token: counted
	selected.AddItem(&s.far);     // no token: counted
	selected.AddItem(&s.thing);   // no techno: skipped
	PlanningTokenClass::PlannedCount[2] = 0x7E;
	Check("maximum: 126 and 2", Planning::IsWithinPlannerMaximum() && Lines::Count() == 0);
	PlanningTokenClass::PlannedCount[2] = 0x7F;
	Check("maximum: 127 and 2, refused", !Planning::IsWithinPlannerMaximum());
	Check("maximum: told", Planning::WarningShown && Lines::Count() == 1
		&& SameText(Lines::Line(0)->Text, "MISSING:'MSG:PlannerMaximum'"));
	Check("maximum: not told again", !Planning::IsWithinPlannerMaximum() && Lines::Count() == 1);
	// Another house's count is not read; a house index outside 0 to 23
	// reads none.
	PlanningTokenClass::PlannedCount[2] = 0;
	PlanningTokenClass::PlannedCount[3] = 0x7F;
	Check("maximum: another house's count", Planning::IsWithinPlannerMaximum());
	s.player->ArrayIndex = 24;
	PlanningTokenClass::PlannedCount[2] = 0x7F;
	Check("maximum: house 24 reads no count", Planning::IsWithinPlannerMaximum());
	s.player->ArrayIndex = 2;
	// LIBRARY Delta6 (Phobos 0.6): at most 256.
	Library::Select(Library::Id::Delta6);
	Planning::WarningShown = false;
	Lines::Clear();
	PlanningTokenClass::PlannedCount[3] = 0;
	PlanningTokenClass::PlannedCount[2] = 0xFE;
	Check("delta6 maximum: 254 and 2", Planning::IsWithinPlannerMaximum() && Lines::Count() == 0);
	PlanningTokenClass::PlannedCount[2] = 0xFF;
	Check("delta6 maximum: 255 and 2, refused", !Planning::IsWithinPlannerMaximum() && Lines::Count() == 1);
	Library::Clear();
	Planning::WarningShown = false;
	Lines::Clear();

	PlanningTokenClass::PlannedCount[2] = 0;
	PlanningTokenClass::PlannedCount[3] = 0;
	PlanningNodeClass::PlanningModeActive = false;
	Planning::WarningShown = false;
	a.PlanningMembers.Clear();
	b.PlanningMembers.Clear();
	mineToken.PlanningNodes.Clear();
	mine2Token.PlanningNodes.Clear();
	s.mine.PlanningToken = nullptr;
	s.mine2.PlanningToken = nullptr;
	s.theirs.PlanningToken = nullptr;
	selected.Clear();
	Lines::Clear();
}

// A global channel that records what it is asked to send.
struct Channel : IPXGlobalConnClass
{
	struct Sent
	{
		std::vector<unsigned char> Bytes;
		IPXAddressClass const * Address;
		int Ack;
		unsigned short Port;
		int Id;
	};
	int Send_Packet(void const * buf, int buflen, IPXAddressClass const * address, int ack_req, unsigned short port,
		int id) override
	{
		unsigned char const * const bytes = static_cast<unsigned char const *>(buf);
		Packets.push_back(Sent{std::vector<unsigned char>(bytes, bytes + buflen), address, ack_req, port, id});
		return 1;
	}
	std::vector<Sent> Packets;
};

int Word(std::vector<unsigned char> const & bytes, int at)
{
	int value = 0;
	std::memcpy(&value, bytes.data() + at, 4);
	return value;
}

// The radar events made since the probe was made; deleted at its end.
struct Radar
{
	Radar() : From(RadarEventClass::Array.Count) {}
	~Radar()
	{
		while (RadarEventClass::Array.Count > From) {
			RadarEventClass * const event = RadarEventClass::Array.Items[RadarEventClass::Array.Count - 1];
			--RadarEventClass::Array.Count;
			delete event;
		}
	}
	int Made() const { return RadarEventClass::Array.Count - From; }
	RadarEventClass const * Event(int index) const { return RadarEventClass::Array.Items[From + index]; }
	int From;
};

void TestPlaceBeacon()
{
	Scene & s = *scene;
	s.Fresh();
	Lines::Clear();
	BeaconManagerClass manager;
	CoordStruct const where{1000, 2000, 30};

	// A campaign: the beacon goes in the first free slot, nobody told.
	manager.PlaceBeacon(2, where, -1);
	BeaconClass * const first = manager.Beacons[2][0];
	Check("campaign: placed in slot 0", first != nullptr && manager.AllocatedCount == 1);
	Check("campaign: its place and house", first->Coord.X == 1000 && first->Coord.Y == 2000 && first->Coord.Z == 30
		&& first->HouseID == 2 && (first->Bitfield & BeaconClass::HasHouse) != 0);
	Check("campaign: nobody told", Lines::Count() == 0);
	manager.PlaceBeacon(2, CoordStruct{1, 2, 3}, -1);
	manager.PlaceBeacon(2, CoordStruct{4, 5, 6}, -1);
	BeaconClass * const second = manager.Beacons[2][1];
	BeaconClass * const third = manager.Beacons[2][2];
	Check("campaign: slots 1 and 2", second != nullptr && third != nullptr && second->Coord.X == 1
		&& third->Coord.X == 4 && manager.AllocatedCount == 3);
	// Full: a beacon without an id is not placed.
	manager.PlaceBeacon(2, CoordStruct{7, 8, 9}, -1);
	Check("campaign: full, nothing", manager.AllocatedCount == 3 && manager.Beacons[2][0] == first
		&& manager.Beacons[2][1] == second && manager.Beacons[2][2] == third);
	// With an id: the old one in that slot freed and replaced (the count
	// down and up again).
	manager.PlaceBeacon(2, CoordStruct{7, 8, 9}, 1);
	Check("campaign: replaced by id", manager.Beacons[2][1] != nullptr && manager.Beacons[2][1]->Coord.X == 7
		&& manager.AllocatedCount == 3 && manager.Beacons[2][0] == first);
	// An id into an empty slot of another house.
	manager.PlaceBeacon(5, CoordStruct{10, 11, 12}, 2);
	Check("campaign: by id into an empty slot", manager.Beacons[5][2] != nullptr && manager.Beacons[5][0] == nullptr
		&& manager.Beacons[5][2]->HouseID == 5 && manager.AllocatedCount == 4);
	// A skirmish tells nobody either.
	SessionClass::Instance.GameMode = 5;
	manager.PlaceBeacon(2, where, 0);
	Check("skirmish: nobody told", Lines::Count() == 0 && manager.AllocatedCount == 4);
	manager.Reset();

	// LIBRARY Delta6 AutoRemoveEarliestBeacon= (Phobos 0.5): with the
	// slots full the earliest goes and the new one takes its slot.
	{
		// DeleteBeacon asks whether the player sees the beacon: house 2 is
		// the player's.
		HouseClass ** const savedItems = HouseClass::ArrayItems;
		int const savedHouses = HouseClass::ArrayCount;
		HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
		HouseClass * houses[3] = {nullptr, nullptr, s.player};
		HouseClass::ArrayItems = houses;
		HouseClass::ArrayCount = 3;
		HouseClass::CurrentPlayer = s.player;
		CCINIClass ini;
		ini.WriteString("General", "AutoRemoveEarliestBeacon", "yes");
		auto fill = [&](Library::Id id) {
			Library::Clear();
			Library::Select(id);
			Library::Read_General(&ini);
			manager.Reset();
			manager.PlaceBeacon(2, CoordStruct{1, 0, 0}, -1);
			manager.PlaceBeacon(2, CoordStruct{2, 0, 0}, -1);
			manager.PlaceBeacon(2, CoordStruct{3, 0, 0}, -1);
		};
		fill(Library::Id::Delta5);
		Check("delta5 AutoRemoveEarliestBeacon=yes: full, may not", !manager.CanPlaceBeacon(2));
		manager.PlaceBeacon(2, CoordStruct{4, 0, 0}, -1);
		Check("delta5: full, nothing placed", manager.AllocatedCount == 3 && manager.Beacons[2][0]->Coord.X == 1);
		fill(Library::Id::Delta6);
		Check("delta6: full, may place", manager.CanPlaceBeacon(2));
		manager.PlaceBeacon(2, CoordStruct{4, 0, 0}, -1);
		Check("delta6: the earliest (slot 0) replaced", manager.AllocatedCount == 3
			&& manager.Beacons[2][0]->Coord.X == 4 && manager.Beacons[2][1]->Coord.X == 2
			&& manager.Beacons[2][2]->Coord.X == 3);
		manager.PlaceBeacon(2, CoordStruct{5, 0, 0}, -1);
		Check("delta6: then slot 1's", manager.AllocatedCount == 3 && manager.Beacons[2][1]->Coord.X == 5
			&& manager.Beacons[2][0]->Coord.X == 4);
		// A beacon put by slot (another computer's) counts in the order.
		manager.PlaceBeacon(2, CoordStruct{6, 0, 0}, 2);
		manager.PlaceBeacon(2, CoordStruct{7, 0, 0}, -1);
		Check("delta6: one put by slot is later; slot 0 is now earliest", manager.Beacons[2][0]->Coord.X == 7
			&& manager.Beacons[2][1]->Coord.X == 5 && manager.Beacons[2][2]->Coord.X == 6);
		Check("delta6: another house untouched", manager.Beacons[3][0] == nullptr);
		manager.Reset();
		Library::Clear();
		HouseClass::ArrayItems = savedItems;
		HouseClass::ArrayCount = savedHouses;
		HouseClass::CurrentPlayer = savedPlayer;
	}

	// A LAN game with three players: this computer's is the first node.
	SessionClass::Instance.GameMode = 3;
	SessionClass::Instance.AnimateLanMessages = true;
	NodeNameType nodes[3]{};
	char16_t const * const names[3] = {u"Me", u"You", u"Them"};
	for (int i = 0; i < 3; ++i) {
		for (int c = 0; names[i][c] != 0; ++c) {
			nodes[i].Name[c] = static_cast<WideChar>(names[i][c]);
		}
		nodes[i].Address[4] = static_cast<unsigned char>(0x10 + i);
		NodeNameType::Array.AddItem(&nodes[i]);
	}
	Channel channel;
	IPXManagerClass & ipx = IPXManagerClass::Instance;
	unsigned char const savedStatus = ipx.IPXStatus;
	unsigned char const savedListening = ipx.Listening;
	IPXGlobalConnClass * const savedChannel = ipx.GlobalChannel;
	ipx.IPXStatus = 1;
	ipx.Listening = 1;
	ipx.GlobalChannel = &channel;
	// The announcer, ready to queue its two lines.
	VoxClass::QueuedInterrupts.InitHead();
	VoxClass::Criticals.InitHead();
	for (AudioListNode & queue : VoxClass::PriorityQueues) {
		queue.InitHead();
	}
	VoxClass::Reserved = nullptr;
	VoxClass::Current = nullptr;
	VoxClass::DisableCount = 0;
	VoxClass::QueuesReady = 1;
	static AudioStream stream;
	VoxClass::Stream = &stream;
	static VoxClass * const placed = new VoxClass("EVA_BeaconPlaced");
	static VoxClass * const detected = new VoxClass("EVA_BeaconDetected");
	auto quiet = [] {
		VoxClass::ClearQueues();
		VoxClass::Current = nullptr;
	};
	quiet();

	// The player's own: two help lines, the EVA, and the placement sent
	// to the two other nodes.
	CoordStruct const mark{0x1234, 0x5678, 0x9A};
	manager.PlaceBeacon(2, mark, -1);
	Check("own: placed", manager.Beacons[2][0] != nullptr && manager.AllocatedCount == 1);
	Check("own: two help lines", Lines::Count() == 2 && SameText(Lines::Line(0)->Text, "MISSING:'TXT_BEACON_HELP1'")
		&& SameText(Lines::Line(1)->Text, "MISSING:'TXT_BEACON_HELP2'"));
	Check("own: in the player's colour, typed out", Lines::Line(0)->ColorSchemeIndex == 6
		&& Lines::Line(0)->Style == (0x4046u | 0x8000u) && Lines::Line(0)->Animate && Lines::Line(1)->Animate);
	Check("own: the EVA", placed->State == VoxClass::Waiting && detected->State != VoxClass::Waiting);
	Check("own: sent to the two others", channel.Packets.size() == 2);
	if (channel.Packets.size() == 2) {
		for (int i = 0; i < 2; ++i) {
			Channel::Sent const & sent = channel.Packets[static_cast<std::size_t>(i)];
			Check("own: to the node's address, acknowledged, no port or id",
				sent.Address == reinterpret_cast<IPXAddressClass const *>(nodes[i + 1].Address) && sent.Ack == 1
					&& sent.Port == 0 && sent.Id == 0);
			std::vector<unsigned char> const & bytes = sent.Bytes;
			Check("own: 0x3D bytes", bytes.size() == 0x3D);
			if (bytes.size() == 0x3D) {
				Check("own: command 0x20", Word(bytes, 0) == 0x20);
				Check("own: this computer's name", std::memcmp(bytes.data() + 4, "Me", 3) == 0);
				Check("own: the place", Word(bytes, 0x2F) == 0x1234 && Word(bytes, 0x33) == 0x5678
					&& Word(bytes, 0x37) == 0x9A);
				Check("own: the slot and the house", bytes[0x3B] == 0 && bytes[0x3C] == 2);
			}
		}
	}
	// A second one goes in slot 1 and says so.
	channel.Packets.clear();
	manager.PlaceBeacon(2, mark, -1);
	Check("own: the second in slot 1", channel.Packets.size() == 2 && channel.Packets[0].Bytes.size() == 0x3D
		&& channel.Packets[0].Bytes[0x3B] == 1);

	// An ally's beacon the player sees: a radar event at its cell and the
	// EVA; no lines, nothing sent.
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedHouses = HouseClass::ArrayCount;
	HouseClass * stranger = new HouseClass; // kept, as the others
	stranger->ArrayIndex = 4;
	HouseClass * houses[5] = {nullptr, nullptr, s.player, s.enemy, stranger};
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 5;
	s.player->Allies = 1u << 3;
	s.enemy->Allies = 1u << 2;
	Lines::Clear();
	channel.Packets.clear();
	quiet();
	{
		Radar radar;
		manager.PlaceBeacon(3, CoordStruct{5 * 256 + 10, 6 * 256 + 255, 0}, -1);
		Check("ally: placed", manager.Beacons[3][0] != nullptr);
		Check("ally: a radar event at the cell", radar.Made() == 1 && radar.Event(0)->Type == 0xB
			&& radar.Event(0)->MapCoords.X == 5 && radar.Event(0)->MapCoords.Y == 6);
		Check("ally: the EVA", detected->State == VoxClass::Waiting && placed->State != VoxClass::Waiting);
		Check("ally: no lines, nothing sent", Lines::Count() == 0 && channel.Packets.empty());
		// Another one close by: the radar refuses the event (kind 11's
		// events keep 8 cells apart), so no EVA.
		quiet();
		manager.PlaceBeacon(3, CoordStruct{7 * 256, 9 * 256, 0}, -1);
		Check("ally, again close by: no event, no EVA", radar.Made() == 1 && detected->State != VoxClass::Waiting
			&& manager.Beacons[3][1] != nullptr);
	}
	// With no radar event left, the beacons that are not seen.
	manager.Reset();
	quiet();
	{
		Radar radar;
		// A defeated ally's.
		s.enemy->Defeated = true;
		manager.PlaceBeacon(3, CoordStruct{256, 256, 0}, -1);
		Check("ally defeated: not seen", radar.Made() == 0 && manager.Beacons[3][0] != nullptr
			&& detected->State != VoxClass::Waiting);
		s.enemy->Defeated = false;
		// A house that is no ally.
		manager.PlaceBeacon(4, CoordStruct{256, 256, 0}, -1);
		Check("no ally: not seen", radar.Made() == 0 && manager.Beacons[4][0] != nullptr);
		// Allied one way only.
		s.enemy->Allies = 0;
		manager.PlaceBeacon(3, CoordStruct{256, 256, 0}, 0);
		Check("allied one way: not seen", radar.Made() == 0);
		// Both ways again: seen (the radar was free to take it).
		s.enemy->Allies = 1u << 2;
		manager.PlaceBeacon(3, CoordStruct{256, 256, 0}, 1);
		Check("allied both ways: seen", radar.Made() == 1 && detected->State == VoxClass::Waiting);
		Check("not seen: no lines, nothing sent", Lines::Count() == 0 && channel.Packets.empty());
	}
	s.player->Allies = 0;
	s.enemy->Allies = 0;
	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedHouses;

	manager.Reset();
	quiet();
	VoxClass::Stream = nullptr;
	ipx.IPXStatus = savedStatus;
	ipx.Listening = savedListening;
	ipx.GlobalChannel = savedChannel;
	NodeNameType::Array.Clear();
	SessionClass::Instance.GameMode = 0;
	SessionClass::Instance.AnimateLanMessages = false;
	Lines::Clear();
}

} // namespace

int main()
{
	static World world;
	static Scene theScene;
	scene = &theScene;
	static Lines lines;
	(void)lines;

	TestAttackMove();
	TestTypeSelectable();
	TestTypeSelect();
	TestSelectInRect();
	TestBand();
	TestEndTogether();
	TestPlanningRefusals();
	TestPlaceBeacon();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
