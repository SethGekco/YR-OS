// The Performance plugin's world effects (performanceworld.cpp): the
// [Performance] keys read (WorldEffects= for all of them, each key on its
// own, the weather's names, the wind's way), the model (its own random
// numbers: the same seed, the same particles; paused, nothing moves; each
// emitter gives off what its key asks for and nothing with the key at 0;
// smoke rises, rain falls and splashes, snow settles, debris comes to
// rest, the wind carries them, the moon has no air; the most particles at
// once; sprites only in view), the game's particles drawn softer, and the
// frame's sprites carried to the screen with the battlefield's copy as the
// laser glow's lines are (the copy's offset and stretch, another picture
// over the battlefield, a second without a copy). World_Frame with no
// renderer does nothing; with it, the weather over an empty battlefield.
#include "fakes.h"

#include "game/globals.h"
#include "graphics/surface.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "library/performancegpu.h"
#include "library/performanceworld.h"
#include "platform/ddraw.h"
#include "platform/ddrawmode.h"
#include "tactical/tacticalclass.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <thread>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

namespace P = Library::Performance;

P::World_Settings Read(char const * const * pairs)
{
	CCINIClass ini;
	for (; *pairs != nullptr; pairs += 2) {
		ini.WriteString("Performance", pairs[0], pairs[1]);
	}
	return P::Read_World_Settings(ini);
}

void TestReading()
{
	char const * none[] = {nullptr};
	P::World_Settings settings = Read(none);
	Check("reading: off by default", !settings.Any() && settings.Exhaust == 0 && settings.Clouds == 0);
	Check("reading: weather none, 50; wind 30, its way turning", settings.Weather == P::Weather_Kind::None
		&& settings.WeatherStrength == 50 && settings.Wind == 30 && settings.WindDirection == -1);

	char const * all[] = {"WorldEffects", "60", nullptr};
	settings = Read(all);
	Check("reading: WorldEffects= sets every key", settings.Exhaust == 60 && settings.Steam == 60
		&& settings.HeatHaze == 60 && settings.Smoke == 60 && settings.Dust == 60 && settings.Debris == 60
		&& settings.Particles == 60 && settings.Leaves == 60 && settings.SunRays == 60 && settings.Clouds == 60);
	Check("reading: and the weather Auto", settings.Weather == P::Weather_Kind::Auto && settings.Any());

	char const * own[] = {"WorldEffects", "60", "Smoke", "100", "Clouds", "0", "Debris", "250", "Dust", "-4", "Weather",
		"storm", "WeatherStrength", "80", "Wind", "70", "WindDirection", "450", nullptr};
	settings = Read(own);
	Check("reading: a key of its own over WorldEffects=", settings.Smoke == 100 && settings.Clouds == 0
		&& settings.Exhaust == 60);
	Check("reading: held to 0..100", settings.Debris == 100 && settings.Dust == 0);
	Check("reading: a weather's name in any case", settings.Weather == P::Weather_Kind::Storm);
	Check("reading: its strength and the wind", settings.WeatherStrength == 80 && settings.Wind == 70);
	Check("reading: the wind's way in degrees, past 360 around", settings.WindDirection == 90);

	char const * odd[] = {"Weather", "Sleet", "WindDirection", "-90", "Rain", "1", nullptr};
	settings = Read(odd);
	Check("reading: an unknown weather is the default (none)", settings.Weather == P::Weather_Kind::None);
	Check("reading: a negative way around too", settings.WindDirection == 270);
	char const * weather[] = {"Weather", "Snow", nullptr};
	settings = Read(weather);
	Check("reading: weather alone is an effect", settings.Any() && settings.Weather == P::Weather_Kind::Snow);
	char const * calm[] = {"Weather", "Snow", "WeatherStrength", "0", nullptr};
	Check("reading: weather at strength 0 is none", !Read(calm).Any());
	Check("reading: the log line", P::World_Description(Read(own)).find("Smoke 100") != std::string::npos
		&& P::World_Description(Read(own)).find("Weather Storm 80") != std::string::npos);
}

P::World_Settings Only(int P::World_Settings::*key, int value = 100)
{
	P::World_Settings settings;
	settings.Wind = 0;
	settings.*key = value;
	return settings;
}

P::Emitter At(P::Emitter_Kind kind, float x = 500.0f, float y = 400.0f, float height = 0.0f)
{
	P::Emitter emitter;
	emitter.Kind = kind;
	emitter.X = x;
	emitter.Y = y;
	emitter.Height = height;
	return emitter;
}

// The model run `steps` times 1/30 s with `emitters` over a 1,000 by 800
// view at the map's corner; its sprites in that view.
std::vector<P::World_Sprite> Run(P::World_Model & model, std::vector<P::Emitter> const & emitters, int steps,
	std::vector<P::Burst> const & bursts = {}, bool storm = false)
{
	for (int step = 0; step < steps; ++step) {
		model.Step(1.0f / 30.0f, emitters, step == 0 ? bursts : std::vector<P::Burst>{}, 0.0f, 0.0f, 1000, 800, storm);
	}
	std::vector<P::World_Sprite> sprites;
	model.Sprites(sprites, 0.0f, 0.0f, 0, 0, 1000, 800, {});
	return sprites;
}

int Count(std::vector<P::World_Sprite> const & sprites, P::Sprite_Kind kind)
{
	int count = 0;
	for (P::World_Sprite const & sprite : sprites) {
		count += sprite.Kind == kind ? 1 : 0;
	}
	return count;
}

void TestModel()
{
	// The same seed, the same particles.
	P::World_Model first(7), second(7), other(8);
	P::World_Settings all;
	all.Exhaust = all.Smoke = all.Dust = all.Steam = all.HeatHaze = 100;
	for (P::World_Model * model : {&first, &second, &other}) {
		model->Configure(all, 0);
	}
	std::vector<P::Emitter> const engines{At(P::Emitter_Kind::Engine), At(P::Emitter_Kind::Dust, 300, 300)};
	std::vector<P::World_Sprite> const a = Run(first, engines, 40);
	std::vector<P::World_Sprite> const b = Run(second, engines, 40);
	std::vector<P::World_Sprite> const c = Run(other, engines, 40);
	bool same = a.size() == b.size() && !a.empty();
	for (std::size_t index = 0; same && index < a.size(); ++index) {
		same = a[index].X == b[index].X && a[index].Y == b[index].Y && a[index].A == b[index].A;
	}
	Check("model: the same seed, the same particles", same);
	bool differs = a.size() != c.size();
	for (std::size_t index = 0; !differs && index < a.size(); ++index) {
		differs = a[index].X != c[index].X;
	}
	Check("model: another seed, others", differs);

	// Paused: nothing spawns or moves.
	int const before = first.Count();
	std::vector<P::World_Sprite> held;
	first.Sprites(held, 0, 0, 0, 0, 1000, 800, {});
	first.Step(0.0f, engines, {}, 0, 0, 1000, 800, false);
	std::vector<P::World_Sprite> still;
	first.Sprites(still, 0, 0, 0, 0, 1000, 800, {});
	Check("model: paused, nothing spawns", first.Count() == before);
	Check("model: paused, nothing moves", held.size() == still.size() && !held.empty() && held[0].X == still[0].X
		&& held[0].Y == still[0].Y);

	// Each kind gives off what its key asks for, nothing at 0.
	struct Case
	{
		char const * Name;
		P::Emitter_Kind Kind;
		int P::World_Settings::*Key;
		P::Sprite_Kind Gives;
		float Height;
	};
	Case const cases[] = {
		{"engine smoke", P::Emitter_Kind::Engine, &P::World_Settings::Exhaust, P::Sprite_Kind::Puff, 8.0f},
		{"engine shimmer", P::Emitter_Kind::Engine, &P::World_Settings::HeatHaze, P::Sprite_Kind::Haze, 8.0f},
		{"thruster flame", P::Emitter_Kind::Thruster, &P::World_Settings::Exhaust, P::Sprite_Kind::Glow, 60.0f},
		{"rocket vapour", P::Emitter_Kind::Rocket, &P::World_Settings::Steam, P::Sprite_Kind::Puff, 60.0f},
		{"a ship's spray", P::Emitter_Kind::Wake, &P::World_Settings::Steam, P::Sprite_Kind::Puff, 0.0f},
		{"dust", P::Emitter_Kind::Dust, &P::World_Settings::Dust, P::Sprite_Kind::Puff, 0.0f},
		{"damage smoke", P::Emitter_Kind::Damage, &P::World_Settings::Smoke, P::Sprite_Kind::Puff, 10.0f},
		{"leaves", P::Emitter_Kind::Tree, &P::World_Settings::Leaves, P::Sprite_Kind::Leaf, 38.0f},
	};
	for (Case const & test : cases) {
		char what[128];
		P::World_Model on(3), off(3);
		bool const tree = test.Kind == P::Emitter_Kind::Tree;
		P::World_Settings wanted = Only(test.Key);
		wanted.Wind = tree ? 100 : 0; // the trees shed in the wind: a wood of 20 in a gale
		on.Configure(wanted, 0);
		off.Configure(Only(test.Key, 0), 0);
		std::vector<P::Emitter> one{At(test.Kind, 500, 400, test.Height)};
		for (int index = 1; tree && index < 20; ++index) {
			one.push_back(At(test.Kind, 300.0f + index * 20.0f, 400, test.Height));
		}
		std::vector<P::World_Sprite> const given = Run(on, one, tree ? 300 : 30);
		std::snprintf(what, sizeof(what), "emitters: %s with its key", test.Name);
		Check(what, Count(given, test.Gives) > 0);
		std::snprintf(what, sizeof(what), "emitters: no %s at 0", test.Name);
		Check(what, Run(off, one, 30).empty());
	}

	// Red damage burns: flames.
	P::World_Model burning(4);
	burning.Configure(Only(&P::World_Settings::Smoke), 0);
	P::Emitter red = At(P::Emitter_Kind::Damage, 500, 400, 10);
	red.Rate = 1.0f;
	Check("emitters: red damage has flames", Count(Run(burning, {red}, 30), P::Sprite_Kind::Glow) > 0);
	P::World_Model smoking(4);
	smoking.Configure(Only(&P::World_Settings::Smoke), 0);
	P::Emitter yellow = red;
	yellow.Rate = 0.6f;
	Check("emitters: yellow only smokes", Count(Run(smoking, {yellow}, 30), P::Sprite_Kind::Glow) == 0);

	// Smoke rises; without wind it stays over its source.
	P::World_Model rising(5);
	rising.Configure(Only(&P::World_Settings::Smoke), 0);
	Run(rising, {yellow}, 60);
	std::vector<P::World_Sprite> const column = Run(rising, {}, 30);
	float sumY = 0.0f;
	float sumX = 0.0f;
	for (P::World_Sprite const & sprite : column) {
		sumY += sprite.Y;
		sumX += sprite.X;
	}
	Check("physics: smoke rises (above its source on the screen)", !column.empty() && sumY / column.size() < 380.0f);
	Check("physics: no wind, no drift", !column.empty() && std::abs(sumX / column.size() - 500.0f) < 15.0f);

	// The wind carries it: to the right at 90 degrees.
	P::World_Model windy(5);
	P::World_Settings blown = Only(&P::World_Settings::Smoke);
	blown.Wind = 80;
	blown.WindDirection = 90;
	windy.Configure(blown, 0);
	Run(windy, {yellow}, 60);
	std::vector<P::World_Sprite> const carried = Run(windy, {}, 30);
	sumX = 0.0f;
	for (P::World_Sprite const & sprite : carried) {
		sumX += sprite.X;
	}
	Check("physics: the wind carries the smoke its way", !carried.empty() && sumX / carried.size() > 540.0f);
	Check("physics: the wind's way", windy.Wind_X() > 30.0f && std::abs(windy.Wind_Y()) < 1.0f);
	Check("physics: it carries the clouds", windy.Drift_X() > 0.0f);
	P::World_Model moon(5);
	moon.Configure(blown, 5);
	Run(moon, {}, 10);
	Check("physics: no wind on the moon", moon.Wind_X() == 0.0f && moon.Wind_Y() == 0.0f);
	P::World_Model lunar(5);
	lunar.Configure(Only(&P::World_Settings::Leaves), 5);
	Check("physics: no leaves on the moon", Run(lunar, {At(P::Emitter_Kind::Tree, 500, 400, 38)}, 600).empty());

	// Debris flies, falls and comes to rest.
	P::World_Model blast(6);
	blast.Configure(Only(&P::World_Settings::Debris), 0);
	P::Burst burst;
	burst.X = 500;
	burst.Y = 400;
	burst.Size = 2.0f;
	std::vector<P::World_Sprite> const flying = Run(blast, {}, 1, {burst});
	Check("bursts: sparks, chunks and a flash", Count(flying, P::Sprite_Kind::Spark) > 0
		&& Count(flying, P::Sprite_Kind::Chunk) > 0 && Count(flying, P::Sprite_Kind::Glow) > 0);
	std::vector<P::World_Sprite> const rested = Run(blast, {}, 60);
	std::vector<P::World_Sprite> const later = Run(blast, {}, 3);
	bool resting = Count(rested, P::Sprite_Kind::Chunk) > 0 && Count(rested, P::Sprite_Kind::Spark) == 0;
	for (std::size_t index = 0; resting && index < rested.size() && index < later.size(); ++index) {
		resting = rested[index].X == later[index].X && rested[index].Y == later[index].Y;
	}
	Check("bursts: the sparks die out, the chunks lie still", resting);
	P::World_Model quiet(6);
	quiet.Configure(Only(&P::World_Settings::Debris, 0), 0);
	Check("bursts: nothing with the keys at 0", Run(quiet, {}, 1, {burst}).empty());
	P::World_Model wreck(6);
	wreck.Configure(Only(&P::World_Settings::Smoke), 0);
	P::Burst destroyed = burst;
	destroyed.Kind = P::Burst_Kind::Wreck;
	Run(wreck, {}, 1, {destroyed});
	Check("bursts: a wreck burns on", Count(Run(wreck, {}, 90), P::Sprite_Kind::Glow) > 0);
	Check("bursts: and goes out", Run(wreck, {}, 600).empty());

	// Rain falls and splashes; snow settles; the weather darkens the sky.
	P::World_Settings rainy;
	rainy.Wind = 0;
	rainy.Weather = P::Weather_Kind::Rain;
	rainy.WeatherStrength = 100;
	P::World_Model rain(9);
	rain.Configure(rainy, 0);
	std::vector<P::World_Sprite> const drops = Run(rain, {}, 30);
	Check("weather: rain falls as streaks", Count(drops, P::Sprite_Kind::Streak) > 100);
	Check("weather: and splashes", Count(drops, P::Sprite_Kind::Puff) > 0);
	bool down = true;
	for (P::World_Sprite const & sprite : drops) {
		if (sprite.Kind == P::Sprite_Kind::Streak) {
			down = down && sprite.DY > 10.0f;
		}
	}
	Check("weather: down the screen", down);
	Check("weather: the sky darkens", rain.Darkness() > 0.0f && rain.Weather_Now() == P::Weather_Kind::Rain);
	P::World_Settings snowy = rainy;
	snowy.Weather = P::Weather_Kind::Auto;
	P::World_Model snow(9), temperate(9), storm(9);
	snow.Configure(snowy, 1);
	temperate.Configure(snowy, 0);
	storm.Configure(snowy, 0);
	std::vector<P::World_Sprite> const flakes = Run(snow, {}, 200);
	Check("weather: Auto snows on a snow map", snow.Weather_Now() == P::Weather_Kind::Snow
		&& Count(flakes, P::Sprite_Kind::Puff) > 100);
	Check("weather: Auto is clear elsewhere", Run(temperate, {}, 30).empty()
		&& temperate.Weather_Now() == P::Weather_Kind::None);
	Run(storm, {}, 30, {}, true);
	Check("weather: Auto storms with a lightning storm", storm.Weather_Now() == P::Weather_Kind::Storm
		&& storm.Count() > 200 && storm.Darkness() > rain.Darkness());
	// The weather only over ground the player has seen.
	std::vector<P::World_Sprite> hidden;
	rain.Sprites(hidden, 0, 0, 0, 0, 1000, 800, {}, [](float x, float) { return x < 500.0f; });
	bool left = !hidden.empty() && hidden.size() < drops.size();
	for (P::World_Sprite const & sprite : hidden) {
		left = left && sprite.X < 500.0f + 80.0f; // a drop's ground point left of 500, blown a little
	}
	Check("weather: only over ground seen", left);
	P::World_Settings hailing = rainy;
	hailing.Weather = P::Weather_Kind::Hail;
	P::World_Model hail(9);
	hail.Configure(hailing, 0);
	Check("weather: hail", Count(Run(hail, {}, 30), P::Sprite_Kind::Streak) > 50);

	// Never more than the most at once; only those in view drawn.
	P::World_Settings heavy = rainy;
	heavy.Weather = P::Weather_Kind::Storm;
	heavy.Exhaust = heavy.Smoke = heavy.Dust = 100;
	P::World_Model crowded(10);
	crowded.Configure(heavy, 0);
	std::vector<P::Emitter> many;
	for (int index = 0; index < 300; ++index) {
		P::Emitter damage = At(P::Emitter_Kind::Damage, 100.0f + index * 3.0f, 400, 10);
		damage.Rate = 1.0f;
		damage.Size = 90.0f;
		many.push_back(damage);
	}
	Run(crowded, many, 120);
	Check("model: at most the most", crowded.Count() <= P::World_Model::Most && crowded.Count() > 5000);
	std::vector<P::World_Sprite> part;
	crowded.Sprites(part, 5000.0f, 5000.0f, 0, 0, 1000, 800, {});
	Check("model: none out of view", part.empty());
	std::vector<P::World_Sprite> moved;
	P::World_Model one(11);
	one.Configure(Only(&P::World_Settings::Smoke), 0);
	Run(one, {yellow}, 10);
	one.Sprites(moved, 400.0f, 300.0f, 20, 10, 1000, 800, {});
	std::vector<P::World_Sprite> base;
	one.Sprites(base, 0.0f, 0.0f, 0, 0, 1000, 800, {});
	Check("model: sprites at the view's offset", !moved.empty() && moved.size() == base.size()
		&& std::abs(moved[0].X - (base[0].X - 380.0f)) < 0.01f && std::abs(moved[0].Y - (base[0].Y - 290.0f)) < 0.01f);
}

void TestGameParticles()
{
	std::vector<P::Game_Particle> particles(4);
	for (int index = 0; index < 4; ++index) {
		particles[index].Behaves = index;
		particles[index].X = 100.0f + index * 50.0f;
		particles[index].Y = 100.0f;
	}
	P::World_Model off(1), on(1);
	off.Configure(Only(&P::World_Settings::Particles, 0), 0);
	on.Configure(Only(&P::World_Settings::Particles), 0);
	std::vector<P::World_Sprite> none;
	off.Sprites(none, 0, 0, 0, 0, 1000, 800, particles);
	Check("game particles: not with Particles=0", none.empty());
	std::vector<P::World_Sprite> soft;
	on.Sprites(soft, 0, 0, 0, 0, 1000, 800, particles);
	Check("game particles: one sprite each", soft.size() == 4);
	if (soft.size() == 4) {
		Check("game particles: gas and smoke soft clouds, fire and sparks glow", soft[0].Kind == P::Sprite_Kind::Puff
			&& soft[1].Kind == P::Sprite_Kind::Puff && soft[2].Kind == P::Sprite_Kind::Glow
			&& soft[3].Kind == P::Sprite_Kind::Glow);
		Check("game particles: larger than the particle", soft[0].Size > particles[0].Size);
		Check("game particles: where it is", std::abs(soft[2].X - 200.0f) < 0.01f && std::abs(soft[2].Y - 100.0f) < 0.01f);
	}
	particles[0].X = -500.0f;
	std::vector<P::World_Sprite> fewer;
	on.Sprites(fewer, 0, 0, 0, 0, 1000, 800, particles);
	Check("game particles: none out of view", fewer.size() == 3);
}

void Choose(char const * renderer, char const * world)
{
	Library::Clear();
	Library::Select(Library::Id::Performance);
	CCINIClass ini;
	ini.WriteString("Performance", "Renderer", renderer);
	if (world != nullptr) {
		ini.WriteString("Performance", "WorldEffects", world);
	}
	P::Video_Settings(ini);
}

bool Near(float a, float b)
{
	return a > b - 0.001f && a < b + 0.001f;
}

void TestShown()
{
	Choose("OpenGL", nullptr);
	Check("shown: off by default", !P::World_On());
	Choose("DirectDraw", "50");
	Check("shown: not with DirectDraw", !P::World_On());
	// No renderer: nothing is gathered.
	P::World_Frame(nullptr);
	Check("shown: nothing without the renderer", !P::World_Now().Shown);
	Choose("OpenGL", "50");
	Check("shown: on", P::World_On() && P::World_Config().Smoke == 50);

	Platform::IDirectDraw * object = nullptr;
	Platform::DirectDrawCreate(&object);
	Platform::SetDisplayMode(object, 800, 600, 16);
	Platform::DDSurfaceDesc wanted{};
	wanted.Size = 0x6C;
	wanted.Flags = Platform::DDSD_CAPS;
	wanted.Caps = Platform::DDSCAPS_PRIMARYSURFACE;
	Platform::IDirectDrawSurface * screen = nullptr;
	object->CreateSurface(&wanted, &screen, nullptr);
	Platform::DDSurfaceDesc desc{};
	desc.Size = 0x6C;
	desc.Flags = Platform::DDSD_CAPS | Platform::DDSD_WIDTH | Platform::DDSD_HEIGHT;
	desc.Caps = Platform::DDSCAPS_OFFSCREENPLAIN | Platform::DDSCAPS_SYSTEMMEMORY;
	desc.Width = 400;
	desc.Height = 300;
	Platform::IDirectDrawSurface * view = nullptr;
	Platform::IDirectDrawSurface * otherView = nullptr;
	object->CreateSurface(&desc, &view, nullptr);
	object->CreateSurface(&desc, &otherView, nullptr);
	DSurface * const tactical = new DSurface(view);
	DSurface * const other = new DSurface(otherView);

	// A frame's sprites: kept until the battlefield's copy.
	std::vector<P::World_Sprite> sprites(2);
	sprites[0].X = 10.0f;
	sprites[0].Y = 20.0f;
	sprites[0].Size = 3.0f;
	sprites[1].Kind = P::Sprite_Kind::Streak;
	sprites[1].X = 100.0f;
	sprites[1].Y = 50.0f;
	sprites[1].DX = 4.0f;
	sprites[1].DY = 8.0f;
	P::World_Picture frame;
	frame.ViewX = 1000.0f;
	frame.ViewY = 2000.0f;
	frame.Clouds = 0.5f;
	P::Laser_Frame(tactical);
	P::Hand_World(other, std::vector<P::World_Sprite>(sprites), frame);
	Check("shown: another surface's frame is not taken", !P::World_Now().Shown);
	P::Hand_World(tactical, std::vector<P::World_Sprite>(sprites), frame);
	Check("shown: nothing before the copy", !P::World_Now().Shown);
	Platform::DDRect at{100, 50, 500, 350};
	screen->Blt(&at, view, nullptr, 0, nullptr);
	P::World_Picture shown = P::World_Now();
	Check("shown: with the copy", shown.Shown && shown.Sprites.size() == 2);
	if (shown.Sprites.size() == 2) {
		Check("shown: moved with it", Near(shown.Sprites[0].X, 110.0f) && Near(shown.Sprites[0].Y, 70.0f)
			&& Near(shown.Sprites[0].Size, 3.0f));
		Check("shown: the view's map pixel at the screen's corner", Near(shown.ViewX, 900.0f) && Near(shown.ViewY, 1950.0f));
		Check("shown: the battlefield's part", shown.Clip[0] == 100 && shown.Clip[1] == 50 && shown.Clip[2] == 500
			&& shown.Clip[3] == 350);
		Check("shown: the strengths", Near(shown.Clouds, 0.5f));
	}
	// Stretched twice: the sprites scale.
	P::Laser_Frame(tactical);
	P::Hand_World(tactical, std::vector<P::World_Sprite>(sprites), frame);
	Platform::DDRect half{0, 0, 400, 300};
	Platform::DDRect whole{0, 0, 800, 600};
	screen->Blt(&whole, view, &half, 0, nullptr);
	shown = P::World_Now();
	Check("shown: stretched", shown.Sprites.size() == 2 && Near(shown.Sprites[0].X, 20.0f)
		&& Near(shown.Sprites[0].Size, 6.0f) && Near(shown.Sprites[1].DX, 8.0f) && Near(shown.Sprites[1].DY, 16.0f));
	// Copied again without a new frame: the same.
	screen->Blt(&whole, view, &half, 0, nullptr);
	Check("shown: kept until the next frame", P::World_Now().Sprites.size() == 2);
	// Another picture over the whole battlefield (a menu): gone.
	screen->Blt(&whole, otherView, &half, 0, nullptr);
	Check("shown: another picture over it takes them away", !P::World_Now().Shown);
	// A second without a copy: gone.
	P::Laser_Frame(tactical);
	P::Hand_World(tactical, std::vector<P::World_Sprite>(sprites), frame);
	screen->Blt(&whole, view, &half, 0, nullptr);
	Check("shown: again", P::World_Now().Shown);
	std::this_thread::sleep_for(std::chrono::milliseconds(1200));
	Check("shown: none a second after the last copy", !P::World_Now().Shown);

	// World_Frame over an empty battlefield: the weather.
	Choose("OpenGL", nullptr);
	CCINIClass rain;
	rain.WriteString("Performance", "Renderer", "OpenGL");
	rain.WriteString("Performance", "Weather", "Rain");
	rain.WriteString("Performance", "WeatherStrength", "100");
	P::Video_Settings(rain);
	TacticalClass * const savedTactical = TacticalClass::Instance;
	TacticalClass tacticalView;
	tacticalView.TacticalPos = Point2D{3000, 1500};
	TacticalClass::Instance = &tacticalView;
	RectangleStruct const savedBounds = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{0, 0, 400, 300};
	int const savedFrame = Unsorted::CurrentFrame;
	for (int step = 0; step < 12; ++step) {
		++Unsorted::CurrentFrame;
		P::Laser_Frame(tactical);
		P::World_Frame(tactical);
		screen->Blt(&at, view, nullptr, 0, nullptr);
		std::this_thread::sleep_for(std::chrono::milliseconds(20));
	}
	shown = P::World_Now();
	int streaks = 0;
	bool inside = true;
	for (P::World_Sprite const & sprite : shown.Sprites) {
		streaks += sprite.Kind == P::Sprite_Kind::Streak ? 1 : 0;
		inside = inside && sprite.X > 100.0f - 300.0f && sprite.X < 500.0f + 300.0f;
	}
	Check("frame: rain over the battlefield", shown.Shown && streaks > 10);
	Check("frame: on the screen near the battlefield's part", inside);
	Check("frame: the view's map pixel", Near(shown.ViewX, 2900.0f) && Near(shown.ViewY, 1450.0f));
	Check("frame: the sky darkens", shown.Darkness > 0.0f);
	// The frame counter standing still (paused): nothing moves.
	P::Laser_Frame(tactical);
	P::World_Frame(tactical);
	screen->Blt(&at, view, nullptr, 0, nullptr);
	P::World_Picture const paused = P::World_Now();
	std::this_thread::sleep_for(std::chrono::milliseconds(30));
	P::Laser_Frame(tactical);
	P::World_Frame(tactical);
	screen->Blt(&at, view, nullptr, 0, nullptr);
	P::World_Picture const again = P::World_Now();
	Check("frame: paused, the same picture", paused.Sprites.size() == again.Sprites.size() && !paused.Sprites.empty()
		&& Near(paused.Sprites[0].X, again.Sprites[0].X) && Near(paused.Sprites[0].Y, again.Sprites[0].Y));
	Unsorted::CurrentFrame = savedFrame;
	DSurface::ViewBounds = savedBounds;
	TacticalClass::Instance = savedTactical;

	Choose("OpenGL", "0");
	Check("shown: 0 is off", !P::World_On() && !P::World_Now().Shown);
	delete tactical;
	delete other;
	screen->Release();
	Platform::ReleaseDirectDraw(object);
	Library::Clear();
}

} // namespace

int main()
{
	TestReading();
	TestModel();
	TestGameParticles();
	TestShown();
	if (failures == 0) {
		std::printf("performanceworld_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
