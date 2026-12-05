// Wave 26 batch B01 (w26b09, upper range): the select commands' small
// helpers of UICmnds.cpp, the string table's getters and tests, the
// sound and announcer helpers, the voxel tables' helpers and the
// DynamicVectorClass<char const *> constructor. Expected values by hand
// from the disassembly; the voxel facing values from a small Python model
// of the x87 steps (atan2 less a quarter turn, times -10430.06, chopped,
// low word, ((w >> 7) + 1) >> 1 from 0x20), at the four axis directions
// where the table atan2's error cannot move the answer.
// VERIFIES 0x731BE0
// VERIFIES 0x731D10
// VERIFIES 0x731EB0
// VERIFIES 0x732210
// VERIFIES 0x733640
// VERIFIES 0x733930
// VERIFIES 0x7336A0
// VERIFIES 0x733990
// VERIFIES 0x734330
// VERIFIES 0x734E30
// VERIFIES 0x734F20
// VERIFIES 0x734FB0
// VERIFIES 0x734FC0
// VERIFIES 0x7503F0
// VERIFIES 0x750FF0
// VERIFIES 0x751010
// VERIFIES 0x7515F0
// VERIFIES 0x751600
// VERIFIES 0x7518A0
// VERIFIES 0x752250
// VERIFIES 0x753350
// VERIFIES 0x7533A0
// VERIFIES 0x753520
// VERIFIES 0x753540
// VERIFIES 0x7559D0
// VERIFIES 0x755AC0
// VERIFIES 0x755AD0
// VERIFIES 0x755B30
// VERIFIES 0x755BF0
// VERIFIES 0x758930
// VERIFIES 0x758940
// VERIFIES 0x75EF30
// VERIFIES 0x765BB0
#include "audio/audiocontroller.h"
#include "audio/audiostream.h"
#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "game/typeselecting.h"
#include "graphics/voxeldraw.h"
#include "graphics/voxeltables.h"
#include "object/objectclass.h"
#include "runtime/fixes.h"
#include "techno/technoclass.h"
#include "text/stringtable.h"
#include "drawing/drawing.h"
#include "wave/waveclass.h"
#include "wol/wdt.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <type_traits>

namespace {

int Failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++Failures;
	}
}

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

// An empty table: every label comes out as "MISSING:'<label>'".
struct EmptyTable
{
	CSFLabel NoLabel{};
	CSFLabel * SavedLabels = StringTable::Labels;
	int SavedCount = StringTable::LabelCount;
	EmptyTable()
	{
		StringTable::Labels = &NoLabel;
		StringTable::LabelCount = 0;
	}
	~EmptyTable()
	{
		StringTable::Labels = SavedLabels;
		StringTable::LabelCount = SavedCount;
	}
};

void TestSelectHelpers()
{
	EmptyTable table;

	Game::SelectionCommandFlag = true;
	Game::EndAttackMove();
	Check("EndAttackMove clears the flag", !Game::SelectionCommandFlag);

	// SelectionMessage reads only the selection's count.
	WideChar text[256];
	Game::SelectionMessage(text);
	Check("SelectionMessage: nothing selected", SameText(text, "MISSING:'MSG:NothingSelected'"));
	ObjectClass * const fake = reinterpret_cast<ObjectClass *>(&table);
	ObjectClass::CurrentObjects.AddItem(fake);
	Game::TypeSelectWholeMap = true;
	Game::SelectionMessage(text);
	Check("SelectionMessage: the whole map", SameText(text, "MISSING:'MSG:SelAcrossMap'"));
	Game::TypeSelectWholeMap = false;
	Game::SelectionMessage(text);
	Check("SelectionMessage: the screen", SameText(text, "MISSING:'MSG:SelAcrossScreen'"));
	ObjectClass::CurrentObjects.Clear();

	// MapTechnos: every techno of the array the filter takes, no techno
	// test of its own (the entries are only compared here).
	int cells[4] = {};
	for (int & cell : cells) {
		TechnoClass * const techno = reinterpret_cast<TechnoClass *>(&cell);
		TechnoClass::Array.AddItem(techno);
	}
	static int Asked = 0;
	static int Parameter = 0;
	static int * Rejected = nullptr;
	Asked = 0;
	Rejected = &cells[1];
	auto * const list = Game::MapTechnos(
		[](TechnoClass * techno, int parameter) {
			++Asked;
			Parameter = parameter;
			return reinterpret_cast<int *>(techno) != Rejected;
		},
		7);
	Check("MapTechnos asks the filter for every techno", Asked == 4 && Parameter == 7);
	Check("MapTechnos keeps the ones taken, in order", list->Count == 3
		&& list->Items[0] == reinterpret_cast<ObjectClass *>(&cells[0])
		&& list->Items[1] == reinterpret_cast<ObjectClass *>(&cells[2])
		&& list->Items[2] == reinterpret_cast<ObjectClass *>(&cells[3]));
	delete list;
	TechnoClass::Array.Clear();

	DynamicVectorClass<char const *> names;
	char const * const listed[] = {"HTNK", "MTNK", "htnk", "MTNK"};
	for (char const * name : listed) {
		names.AddItem(name);
	}
	Check("FindName: the first equal name", Game::FindName(names, "MTNK") == 1);
	Check("FindName: case counts", Game::FindName(names, "htnk") == 2);
	Check("FindName: -1 for none", Game::FindName(names, "APOC") == -1);

	struct LabelCase
	{
		WideChar const * (*Label)(int);
		int Level;
		char const * Text;
	};
	LabelCase const labels[] = {
		{Game::HealthLabel, 0, "MISSING:'MSG:Critical'"},
		{Game::HealthLabel, 1, "MISSING:'MSG:HeavilyDamaged'"},
		{Game::HealthLabel, 2, "MISSING:'MSG:Healthy'"},
		{Game::HealthLabel, 3, ""},
		{Game::HealthLabel, -1, ""},
		{Game::VeterancyLabel, 0, "MISSING:'MSG:Elite'"},
		{Game::VeterancyLabel, 1, "MISSING:'MSG:Veteran'"},
		{Game::VeterancyLabel, 2, "MISSING:'MSG:LittleExperience'"},
		{Game::VeterancyLabel, 7, ""},
	};
	for (LabelCase const & item : labels) {
		Check(item.Text, SameText(item.Label(item.Level), item.Text));
	}

	int (* const steps[])(int) = {Game::NextHealthLevel, Game::NextVeterancyLevel};
	int const from[] = {-1, 0, 1, 2, 5, -7};
	int const to[] = {0, 1, 2, 0, 0, 0};
	for (auto step : steps) {
		for (int i = 0; i < 6; ++i) {
			Check("Next...Level steps -1, 0, 1, 2 and the rest", step(from[i]) == to[i]);
		}
	}

	DynamicVectorClass<char const *> owned(4, nullptr);
	Check("DynamicVectorClass<char const *>(4): owned storage", owned.Capacity == 4 && owned.IsAllocated
		&& owned.Items != nullptr && owned.Count == 0 && owned.CapacityIncrement == 10);
	char const * buffer[3] = {};
	DynamicVectorClass<char const *> lent(3, buffer);
	Check("DynamicVectorClass<char const *>(3, buffer): the buffer", lent.Items == buffer && !lent.IsAllocated
		&& lent.Capacity == 3 && lent.Count == 0);
}

void TestStringTable()
{
	int const jabber = StringTable::Jabber;
	int const show = StringTable::ShowStrings;
	StringTable::Jabber = 5;
	StringTable::ShowStrings = 9;
	Check("Get_Jabber / Get_Show_Strings", StringTable::Get_Jabber() == 5 && StringTable::Get_Show_Strings() == 9);
	StringTable::Jabber = jabber;
	StringTable::ShowStrings = show;

	Check("IsNarrowText: empty", StringTable::IsNarrowText(u""));
	Check("IsNarrowText: up to 0xFF", StringTable::IsNarrowText(u"abÿ"));
	Check("IsNarrowText: 0x100", !StringTable::IsNarrowText(u"aĀb"));

	int const language = StringTable::Language;
	int const languages[] = {0, 1, 2, 3, 6, 7, 9, 10};
	bool const english[] = {true, true, false, false, false, true, false, true};
	for (int i = 0; i < 8; ++i) {
		StringTable::Language = languages[i];
		Check("IsEnglish by the row's letter", StringTable::IsEnglish() == english[i]);
	}
	if constexpr (Fixes::Enabled) {
		StringTable::Language = 99;
		Check("IsEnglish: FIX StringTableLanguageRow", StringTable::IsEnglish());
	}
	StringTable::Language = language;
}

void TestSounds()
{
	int const sounds = VocClass::Array.Count;
	VocClass * const first = new VocClass("W26B09A");
	VocClass * const second = new VocClass("W26B09B");
	Check("VocClass: both listed", VocClass::Array.Count == sounds + 2);
	Check("HasEventClass / GetName without a description", !first->HasEventClass()
		&& std::strcmp(first->GetName(), "Invalid Voc") == 0);
	int marker = 0;
	AudioEventClassTag * const type = reinterpret_cast<AudioEventClassTag *>(&marker);
	second->EventClass = type;
	Check("HasEventClass with one", second->HasEventClass());

	AudioController controller;
	VocClass::BindController(&controller, sounds + 1);
	Check("BindController: the type, no event", controller.EventType == type && controller.Event == nullptr);
	controller.EventType = nullptr;
	VocClass::BindController(&controller, sounds + 2);
	VocClass::BindController(&controller, -1);
	Check("BindController: nothing outside the array", controller.EventType == nullptr);

	second->EventClass = nullptr;
	delete first;
	Check("~VocClass takes the sound out", VocClass::Array.Count == sounds + 1
		&& VocClass::Array.Items[sounds] == second);
	delete second;
	Check("~VocClass: the last one", VocClass::Array.Count == sounds);

	// The handles have no event (the sound system is not started).
	VocTrackedSound sound;
	sound.Pause();
	sound.Pause();
	Check("VocTrackedSound::Pause counts up", sound.PauseCount == 2);
	sound.Resume();
	Check("VocTrackedSound::Resume counts down", sound.PauseCount == 1);
	sound.Resume();
	sound.Resume();
	Check("VocTrackedSound::Resume: nothing at 0", sound.PauseCount == 0);
	sound.PauseCount = -3;
	sound.Resume();
	Check("VocTrackedSound::Resume: below 0 back to 0", sound.PauseCount == 0);
}

static_assert(!std::is_trivially_destructible_v<DynamicVectorClass<VoxClass *>>,
	"VoxClass::Array has an exit routine (0x752250)");

void TestAnnouncer()
{
	int cells[3] = {};
	int const count = VoxClass::Array.Count;
	for (int & cell : cells) {
		VoxClass * const vox = reinterpret_cast<VoxClass *>(&cell);
		VoxClass::Array.AddItem(vox);
	}
	Check("VoxClass::IndexOf: found", VoxClass::IndexOf(reinterpret_cast<VoxClass *>(&cells[1])) == count + 1);
	Check("VoxClass::IndexOf: -1", VoxClass::IndexOf(reinterpret_cast<VoxClass *>(&cells[2]) + 1) == -1);
	VoxClass::Array.Count = count;
	Check("VoxClass::ReturnTrue", VoxClass::ReturnTrue());

	int const taunts = VoxClass::TauntsOff;
	AudioStream * const stream = AudioStream::Instance;
	AudioStream::Instance = nullptr;
	VoxClass::TauntsOff = 2;
	VoxClass::DisableTaunts();
	VoxClass::EnableTaunts();
	VoxClass::EnableTaunts();
	Check("Disable/EnableTaunts: nothing without the stream", VoxClass::TauntsOff == 2);
	AudioStream::Instance = reinterpret_cast<AudioStream *>(&cells[0]);
	VoxClass::DisableTaunts();
	Check("DisableTaunts counts up", VoxClass::TauntsOff == 3);
	VoxClass::EnableTaunts();
	Check("EnableTaunts counts down", VoxClass::TauntsOff == 2);
	VoxClass::TauntsOff = 0;
	VoxClass::EnableTaunts();
	Check("EnableTaunts: back to 0 from below", VoxClass::TauntsOff == 0);
	AudioStream::Instance = stream;
	VoxClass::TauntsOff = taunts;
}

void TestVoxelTables()
{
	int const slopes[17] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 5, 6, 7, 8, 9, 10, 11, 12};
	for (int i = 0; i < 17; ++i) {
		Check("VoxelSlopeIndex", VoxelSlopeIndex(i) == slopes[i]);
	}

	Point2D const origin{0, 0};
	struct FacingCase
	{
		Point2D To;
		unsigned char Facing;
	};
	FacingCase const facings[] = {{{1, 0}, 0xE0}, {{0, -1}, 0x20}, {{-1, 0}, 0x60}, {{0, 1}, 0xA0}};
	for (FacingCase const & item : facings) {
		Check("VoxelFacing32 at the axes", VoxelFacing32(origin, item.To) == item.Facing);
	}

	Vector3D<float> const savedLight = VoxelFacingLight[5];
	VoxelFacingLight[5] = Vector3D<float>{1.0f, -2.0f, 0.5f};
	Vector3D<float> scaled{};
	Check("VoxelFacingLightScaled answers `out`", VoxelFacingLightScaled(&scaled, 5, 0) == &scaled);
	Check("VoxelFacingLightScaled: times 1.5", scaled.X == 1.5f && scaled.Y == -3.0f && scaled.Z == 0.75f);

	// Tilt 0 turns by nothing: the identity moved by -3 times the light
	// and by (0, 0, 3).
	Vector3D<float> const savedAxis = VoxelFacingAxis[5];
	VoxelFacingAxis[5] = Vector3D<float>{0.0f, 1.0f, 0.0f};
	Matrix3D matrix{};
	for (int i = 0; i < 3; ++i) {
		matrix.row[i][i] = 1.0f;
	}
	VoxelLightMatrix(&matrix, 5, 0);
	bool turned = true;
	for (int i = 0; i < 3; ++i) {
		for (int j = 0; j < 3; ++j) {
			turned = turned && std::fabs(matrix.row[i][j] - (i == j ? 1.0f : 0.0f)) < 1e-6f;
		}
	}
	Check("VoxelLightMatrix: tilt 0 keeps the axes", turned);
	Check("VoxelLightMatrix: moved by -3 light, then 3 up", matrix.row[0][3] == -3.0f && matrix.row[1][3] == 6.0f
		&& matrix.row[2][3] == 1.5f);
	VoxelFacingAxis[5] = savedAxis;
	VoxelFacingLight[5] = savedLight;

	Matrix3D const savedSlope = VoxelSlopeMatrix[3];
	VoxelSlopeMatrix[3].row[1][2] = 42.0f;
	Matrix3D blended{};
	Check("BlendVoxelSlopeMatrix answers `out`", BlendVoxelSlopeMatrix(&blended, 3, 3, 0.25) == &blended);
	Check("BlendVoxelSlopeMatrix: equal indices copy the slope", blended.row[1][2] == 42.0f);
	VoxelSlopeMatrix[3] = savedSlope;

	unsigned char saved[256];
	std::memcpy(saved, VoxelDraw::Shades, sizeof(saved));
	std::memset(VoxelDraw::Shades, 0, sizeof(saved));
	VoxelDraw::ResetShades();
	bool sixteen = true;
	for (unsigned char shade : VoxelDraw::Shades) {
		sixteen = sixteen && shade == 0x10;
	}
	Check("ResetShades: every level 16", sixteen);
	std::memcpy(VoxelDraw::Shades, saved, sizeof(saved));
}

void TestTintAndRefs()
{
	int const saved[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	// 565: red 11 / 3, green 5 / 2, blue 0 / 3.
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	unsigned short pixel = 0x8408; // red 0x80, green 0x80, blue 0x40
	WaveClass::TintPixel(&pixel, 256);
	Check("TintPixel: red + 64, blue + 96", pixel == 0xC414);
	pixel = 0x8408;
	WaveClass::TintPixel(&pixel, 2048);
	Check("TintPixel: cut at 255", pixel == 0xFC1F);
	Drawing::RedShiftLeft = saved[0];
	Drawing::RedShiftRight = saved[1];
	Drawing::GreenShiftLeft = saved[2];
	Drawing::GreenShiftRight = saved[3];
	Drawing::BlueShiftLeft = saved[4];
	Drawing::BlueShiftRight = saved[5];

	// The vector deleting destructor: delete[] of empty references.
	auto * const refs = new rc_ptr<WorldDominationTour::Conflict>[3];
	Check("rc_ptr<Conflict>[3]: empty", refs[0].Pointer == nullptr && refs[2].Pointer == nullptr);
	delete[] refs;
}

} // namespace

int main()
{
	TestSelectHelpers();
	TestStringTable();
	TestSounds();
	TestAnnouncer();
	TestVoxelTables();
	TestTintAndRefs();
	if (Failures != 0) {
		std::printf("%d failure(s)\n", Failures);
		return 1;
	}
	std::printf("w26b09 batch: all passed\n");
	return 0;
}
