// VERIFIES 0x723E60 (ToggleClass::ToggleClass), VERIFIES 0x72A440
// (TextLabelClass::TextLabelClass), VERIFIES 0x646480 (Quaternion::FromAxis),
// VERIFIES 0x646590 (Quaternion::Slerp), VERIFIES 0x6D1FE0
// (TacticalClass::AdjustForZShapeMove), VERIFIES 0x7178C0
// (TechnoTypeClass::GetParticleSysOffset), VERIFIES 0x720A80
// (ThemeClass::GetRandomIndex), VERIFIES 0x720E10 (ThemeClass::GetFilename),
// VERIFIES 0x74FC80 (VersionClass::Read_Text_String), VERIFIES 0x74F960
// (Major_Version), VERIFIES 0x74FA20 (Minor_Version), VERIFIES 0x74F760
// (Version_Number), VERIFIES 0x65B1E0 (RadSiteClass::RadSiteClass),
// VERIFIES 0x65B3C0 (RadSiteClass::WhatAmI)
// VERIFIES 0x7236F0 (TiberiumClass::WhatAmI),
// VERIFIES 0x723700 (TiberiumClass::GetArrayIndex), VERIFIES 0x7730E0
// (WeaponTypeClass::WhatAmI) and VERIFIES 0x75E500 (WarheadTypeClass::WhatAmI).
// Expected values worked out by hand from the pseudocode (the quaternions
// against the closed forms, within 1e-5).
#include "game/globals.h"
#include "w13a_lastingrules.h"
#include "game/versionclass.h"
#include "graphics/quaternion.h"
#include "runtime/math.h"
#include "radsite/radsiteclass.h"
#include "session/sessionclass.h"
#include "tactical/tacticalclass.h"
#include "theme/themeclass.h"
#include "types/tiberiumclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "ui/textlabelclass.h"
#include "ui/toggleclass.h"
#include "unittype/unittypeclass.h"
#include "w15a_cellmap.h"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Near(float a, double b)
{
	return std::fabs(static_cast<double>(a) - b) < 1e-5;
}

} // namespace

int main()
{
	// Type destructors tell the rules (w13a_lastingrules.h).
	W13a::UseLastingRules();
	Unsorted::CurrentFrame = 300;

	// ToggleClass and TextLabelClass constructors.
	ToggleClass toggle(42, 10, 20, 30, 40);
	Check("toggle", toggle.ID == 42 && toggle.X == 10 && toggle.Y == 20 && toggle.Width == 30 && toggle.Height == 40
		&& toggle.Flags == 5 && toggle.IsSticky && !toggle.IsPressed && !toggle.IsOn && toggle.ToggleType == 0);
	WideChar caption[] = u"Caption";
	TextLabelClass label(caption, 5, 6, 7, 0x1234);
	Check("text label", label.X == 5 && label.Y == 6 && label.Width == 1 && label.Height == 1 && label.Flags == 0
		&& !label.IsSticky && label.Text == caption && label.ColorSchemeIndex == 7 && label.Style == 0x1234
		&& label.PixWidth == -1 && label.UserData1 == nullptr && label.UserData2 == nullptr && !label.SkipDraw
		&& !label.Animate && label.AnimPos == 0 && label.AnimTiming == 0 && label.anim_dword3C == 0);

	// Quaternion.
	Quaternion q;
	Vector3D<float> axis{0.0f, 0.0f, 2.0f};
	Quaternion::FromAxis(&q, axis, 3.14159265f);
	Check("half turn about z", Near(q.X, 0.0) && Near(q.Y, 0.0) && Near(q.Z, 1.0) && Near(q.W, 0.0));
	Vector3D<float> zero{0.0f, 0.0f, 0.0f};
	Quaternion::FromAxis(&q, zero, 1.0f);
	Check("zero axis: no vector part", Near(q.X, 0.0) && Near(q.Z, 0.0) && Near(q.W, Math::cos(0.5)));
	Quaternion const identity{0.0f, 0.0f, 0.0f, 1.0f};
	Quaternion const quarter{0.0f, 0.0f, static_cast<float>(std::sin(M_PI / 4)), static_cast<float>(std::cos(M_PI / 4))};
	Quaternion out;
	Quaternion::Slerp(&out, identity, quarter, 0.5f);
	Check("slerp halfway to a quarter turn", Near(out.X, 0.0) && Near(out.Y, 0.0) && Near(out.Z, std::sin(M_PI / 8))
		&& Near(out.W, std::cos(M_PI / 8)));
	Quaternion::Slerp(&out, identity, identity, 0.3f);
	Check("slerp between equals", Near(out.Z, 0.0) && Near(out.W, 1.0));
	Quaternion const opposite{0.0f, 0.0f, 0.0f, -1.0f};
	Quaternion::Slerp(&out, identity, opposite, 0.0f);
	Check("slerp between opposites at 0", Near(out.W, 1.0) && Near(out.X, 0.0));
	Quaternion::Slerp(&out, identity, opposite, 1.0f);
	Check("slerp between opposites at 1", Near(out.W, -1.0));

	// AdjustForZShapeMove.
	TacticalClass tactical{};
	Point2D offset{256, 0};
	Point2D pixel;
	Check("(256, 0)", tactical.AdjustForZShapeMove(&pixel, &offset) == &pixel && pixel.X == 30 && pixel.Y == 15);
	offset = Point2D{0, 256};
	tactical.AdjustForZShapeMove(&pixel, &offset);
	Check("(0, 256)", pixel.X == -30 && pixel.Y == 15);
	offset = Point2D{0, 1};
	tactical.AdjustForZShapeMove(&pixel, &offset);
	Check("(0, 1) rounds toward zero", pixel.X == 0 && pixel.Y == 0);
	offset = Point2D{-300, 100};
	tactical.AdjustForZShapeMove(&pixel, &offset);
	// x = -9000 - 3000 = -12000 -> -46; y = -4500 + 1500 = -3000 -> -11.
	Check("(-300, 100)", pixel.X == -46 && pixel.Y == -11);

	// GetParticleSysOffset.
	UnitTypeClass type;
	type.DamageSmokeOffset = CoordStruct{10, 20, 2};
	CoordStruct smoke;
	type.GetParticleSysOffset(&smoke);
	Check("plain offset", smoke.X == 10 && smoke.Y == 20 && smoke.Z == 2);
	// The identity (the constructor 0x6D1C20 sets the isometric rows).
	tactical.IsoTransformMatrix = Matrix3D{};
	tactical.IsoTransformMatrix.row[0][0] = 1.0f;
	tactical.IsoTransformMatrix.row[1][1] = 1.0f;
	tactical.IsoTransformMatrix.row[2][2] = 1.0f;
	TacticalClass::Instance = &tactical;
	type.DamSmkOffScrnRel = true;
	type.GetParticleSysOffset(&smoke);
	// sqrt(2 * 20^2) = 28.28 -> 28, negated for a non-negative Z.
	Check("screen-relative, z 2", smoke.X == 10 - 20 && smoke.Y == 20 - 20 && smoke.Z == -28);
	type.DamageSmokeOffset.Z = -1;
	type.GetParticleSysOffset(&smoke);
	// sqrt(2 * 10^2) = 14.14 -> 14, kept positive for a negative Z.
	Check("screen-relative, z -1", smoke.X == 20 && smoke.Y == 30 && smoke.Z == 14);
	TacticalClass::Instance = nullptr;

	// ThemeClass.
	ThemeControl themes[3] = {};
	for (ThemeControl & theme : themes) {
		theme.Exists = true;
		theme.Normal = true;
		theme.Side = -1;
	}
	std::strcpy(themes[1].Sound, "bigfoot");
	ThemeControl * themeItems[3] = {&themes[0], &themes[1], &themes[2]};
	ThemeClass music{};
	music.Themes.Items = themeItems;
	music.Themes.Count = 3;
	SessionClass::Instance.GameMode = 5; // GameMode::Skirmish: not the campaign
	Check("file name", std::strcmp(music.GetFilename(1), "bigfoot.WAV") == 0 && std::strcmp(music.GetFilename(3), "") == 0);
	Check("next theme", music.GetRandomIndex(0) == 1 && music.GetRandomIndex(2) == 0 && music.GetRandomIndex(-1) == 0);
	themes[1].Normal = false;
	Check("skips an unavailable one", music.GetRandomIndex(0) == 2);
	themes[1].Normal = true;
	themes[0].Repeat = true;
	Check("a repeating theme stays", music.GetRandomIndex(0) == 0 && music.GetRandomIndex(1) == 2);
	themes[0].Repeat = false;
	music.IsScoreRepeat = true;
	Check("score repeat keeps the last", music.GetRandomIndex(2) == 2 && music.GetRandomIndex(-1) == 0);
	music.IsScoreRepeat = false;
	for (ThemeControl & theme : themes) {
		theme.Normal = false;
	}
	Check("none available: 0", music.GetRandomIndex(1) == 0);
	for (ThemeControl & theme : themes) {
		theme.Normal = true;
	}
	music.IsScoreShuffle = true;
	bool shuffled = true;
	for (int i = 0; i < 20; ++i) {
		int const pick = music.GetRandomIndex(1);
		if (pick == 1 || pick < 0 || pick > 2) {
			shuffled = false;
		}
	}
	Check("shuffle picks another available theme", shuffled);
	themes[0].Normal = false;
	themes[2].Normal = false;
	Check("shuffle with nothing else: 1000 draws then 0", music.GetRandomIndex(1) == 0);

	// VersionClass (no VERSION.TXT where the test runs).
	VersionClass version;
	version.Read_Text_String();
	Check("no version text", version.VersionText[0] == '\0' && !version.TextInit);
	Check("major", version.Major_Version() == 1 && version.MajorVer == 1 && version.MajorInit && version.TextInit);
	Check("minor", version.Minor_Version() == 1 && version.MinorVer == 1 && version.MinorInit);
	Check("number", version.Version_Number() == 0x10001u && version.Version == 0x10001u && version.VersionInit);
	VersionClass again;
	again.MajorVer = 3;
	again.MajorInit = 1;
	Check("a recorded major is kept", again.Version_Number() == 0x30001u);

	// RadSiteClass. Its destructor clears its base cell's site: a map of
	// empty cells for the site's life; it leaves Array as it dies.
	{
		W15aMap::NoCells map;
		int const sitesBefore = RadSiteClass::Array.Count;
		RadSiteClass site;
		Check("rad site", site.WhatAmI() == AbstractType::RadSite && site.LightSource == nullptr
			&& site.RadLevelTimer.StartTime == 300 && site.RadLevelTimer.TimeLeft == 0
			&& site.RadLightTimer.StartTime == 300 && site.RadLightTimer.TimeLeft == 0
			&& site.BaseCell.X == 0 && site.Spread == 0 && site.RadLevel == 0 && site.RadDuration == 0
			&& RadSiteClass::Array.Count == sitesBefore + 1 && RadSiteClass::Array.Items[sitesBefore] == &site);
	}

	// Kind markers.
	TiberiumClass tiberium;
	tiberium.ArrayIndex = 2;
	WeaponTypeClass weapon;
	WarheadTypeClass warhead;
	Check("kinds", tiberium.WhatAmI() == AbstractType::Tiberium && tiberium.GetArrayIndex() == 2
		&& weapon.WhatAmI() == AbstractType::WeaponType && warhead.WhatAmI() == AbstractType::WarheadType
		&& warhead.ProneDamage == 1.0 && warhead.Verses[3] == 0.0);

	W13a::UseLastingRules();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
