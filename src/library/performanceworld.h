#pragma once

// Library Performance: the world effects (YR OS's own plugin). With the
// OpenGL renderer (performancegpu.h) the graphics card adds to the
// battlefield what the game does not draw: engine exhaust and rocket
// flames, heat shimmer, steam, smoke from damaged and burning things,
// dust, debris, softer smoke and gas, leaves in the wind, rain, snow and
// hail, cloud shadows and sun rays. RA2MD.INI [Performance], each 0 (off)
// to 100 (strongest):
// - WorldEffects= (0): the strength of every key below that is not given
//   (Weather= Auto with it). `WorldEffects=60` turns them all on.
// - Exhaust=: vehicles' engines (a puff from behind when they move),
//   aircraft and jumpjet thrusters (a flame and its trail), rocket and
//   missile flames.
// - Steam=: white vapour behind rockets and missiles, and the spray of
//   ships and hovercraft on water.
// - HeatHaze=: shimmering air over flames, thrusters and burning wrecks.
// - Smoke=: damaged units and buildings smoke (more when red, with
//   flames), wrecks burn for a while, explosions leave a column of smoke.
// - Dust=: vehicles on bare ground raise dust (snow on snow maps),
//   jumpjets low over it, explosions throw up a dust cloud.
// - Debris=: explosions throw sparks and chunks; destroyed vehicles and
//   aircraft burst into pieces.
// - Particles=: the game's own smoke, gas and fire particles get soft
//   volume and glow around them.
// - Leaves=: trees shed leaves in the wind (snow from them on snow maps).
// - Weather= (None): None, Auto (snow on a snow map, a storm during a
//   lightning storm), Rain, Snow, Hail or Storm (heavy rain, strong wind,
//   a darker sky). WeatherStrength= (50): how much of it.
// - Wind= (30): its strength; WindDirection= (Auto, turning slowly; or 0
//   to 359, the way it blows in degrees clockwise from the top of the
//   screen: 90 blows to the right). Rain, snow, smoke, dust, leaves and
//   the clouds drift with it.
// - SunRays=: shafts of light from the top left of the screen over bright
//   ground. Clouds=: cloud shadows drifting over the map with the wind.
// Only the picture changes: the effects read the game, never change it,
// and draw their own random numbers (never the game's), so every machine
// plays the same game and online games stay in step. Nothing shows for
// what the player cannot see (under the shroud or the fog, a cloaked or
// disguised enemy). The effects are drawn on the picture before Effects=
// (performanceeffects.h), so Bloom makes flames and sparks glow.

#include "runtime/structures.h"

#include <cstdint>
#include <string>
#include <vector>

class INIClass;
class Surface;
class TechnoClass;
class WarheadTypeClass;

namespace Library {
namespace Performance {

enum class Weather_Kind : int
{
	None = 0,
	Auto = 1,
	Rain = 2,
	Snow = 3,
	Hail = 4,
	Storm = 5,
};

struct World_Settings
{
	int Exhaust = 0;
	int Steam = 0;
	int HeatHaze = 0;
	int Smoke = 0;
	int Dust = 0;
	int Debris = 0;
	int Particles = 0;
	int Leaves = 0;
	Weather_Kind Weather = Weather_Kind::None;
	int WeatherStrength = 50;
	int Wind = 30;
	int WindDirection = -1; // -1 Auto
	int SunRays = 0;
	int Clouds = 0;
	// Whether any effect is on (the renderer's world pass runs).
	bool Any() const;
};

// [Performance] read (Video_Settings).
World_Settings Read_World_Settings(INIClass & ini);
// The settings in a line for openyr-effects.log.
std::string World_Description(World_Settings const & settings);
// The world pass's fragment shader: the body after the effects' prelude
// (performanceeffects.h), with its own uniforms: HazeMask (the haze
// sprites' strength in red), Clip (the battlefield: left, top, right,
// bottom in picture pixels), View (the map pixel at the picture's
// top-left), Drift, Haze, Clouds, SunRays and Darkness.
char const * World_Shader();

// What the game shows, each battlefield frame, as the effects need it: the
// emitters (in map pixels: a point's screen pixel plus the view's
// TacticalPos; `Height` pixels above its ground point) and the bursts.
enum class Emitter_Kind : unsigned char
{
	Engine,   // a vehicle's engine: Rate its speed (0 idle to 1)
	Thruster, // an aircraft's or a jumpjet's: (DirX, DirY) its exhaust's way on screen
	Rocket,   // a rocket or missile in flight: (DirX, DirY) the way it flies
	Wake,     // a ship's or hovercraft's on water: Rate its speed
	Dust,     // a vehicle on bare ground: Rate its speed
	Damage,   // a damaged techno: Rate 0.5 yellow to 1 red; Size its width
	Tree,     // a tree that may shed leaves
	Burning,  // a wreck or a red building on fire
};

struct Emitter
{
	Emitter_Kind Kind = Emitter_Kind::Engine;
	float X = 0.0f;
	float Y = 0.0f;
	float Height = 0.0f;
	float DirX = 0.0f;
	float DirY = 0.0f;
	float Rate = 1.0f;
	float Size = 1.0f;
	// How far it moved since the last frame (pixels): what it gives off is
	// spread along the way, so a fast rocket leaves a whole trail.
	float MovedX = 0.0f;
	float MovedY = 0.0f;
	float MovedHeight = 0.0f;
};

enum class Burst_Kind : unsigned char
{
	Blast, // a warhead going off: Size its spread in cells
	Wreck, // a vehicle or aircraft destroyed: Size 1 small to 3 large
};

struct Burst
{
	Burst_Kind Kind = Burst_Kind::Blast;
	float X = 0.0f;
	float Y = 0.0f;
	float Height = 0.0f;
	float Size = 1.0f;
};

// One of the game's own particles shown this frame (Particles=): at its
// map pixel, BehavesLike 0 gas, 1 smoke, 2 fire, 3 spark; its colour and
// size in pixels.
struct Game_Particle
{
	int Behaves = 1;
	float X = 0.0f;
	float Y = 0.0f;
	float Size = 8.0f;
	float R = 0.6f;
	float G = 0.6f;
	float B = 0.6f;
};

// What the renderer draws: sprites in the pixels of the picture they are
// committed to (the battlefield's surface at first, the screen once
// shown).
enum class Sprite_Kind : unsigned char
{
	Puff,   // a soft round blob, blended (smoke, dust, steam, gas, snow)
	Glow,   // the same, added (flames, flashes, sparks' cores)
	Chunk,  // a small solid piece (debris), turned by Angle
	Streak, // a line from (X, Y) back along (DX, DY), blended (rain, hail)
	Spark,  // the same, added (sparks)
	Leaf,   // a small flat oval, turned by Angle
	Haze,   // heat shimmer (the haze pass only)
};

struct World_Sprite
{
	Sprite_Kind Kind = Sprite_Kind::Puff;
	float X = 0.0f;
	float Y = 0.0f;
	float Size = 1.0f;  // its radius in pixels
	float Angle = 0.0f; // radians
	float DX = 0.0f;
	float DY = 0.0f;
	float R = 1.0f;
	float G = 1.0f;
	float B = 1.0f;
	float A = 1.0f;
};

// The particles: spawned by the emitters, bursts and weather, moved by
// their own physics and the wind, faded out; their own random numbers
// (`seed`). Map pixels throughout; Sprites gives them in a picture's
// pixels for a view.
class World_Model
{
public:
	explicit World_Model(std::uint32_t seed = 0x9E3779B9u);

	void Configure(World_Settings const & settings, int theater);
	World_Settings const & Settings() const { return settings; }

	// One step of `seconds` (0: paused, nothing moves or spawns) with this
	// frame's emitters and bursts, over the view whose top-left map pixel
	// is (viewX, viewY), `width` x `height` pixels; `storm` while a
	// lightning storm is under way (Weather=Auto).
	void Step(float seconds, std::vector<Emitter> const & emitters, std::vector<Burst> const & bursts, float viewX,
		float viewY, int width, int height, bool storm);

	// The particles in view as sprites, (viewX, viewY) at the picture's
	// (left, top), and the game's particles (Particles=) with them. With
	// `seen`, the weather only where it answers that its ground point (a
	// map pixel) is seen: no rain over the shroud.
	void Sprites(std::vector<World_Sprite> & out, float viewX, float viewY, int left, int top, int width, int height,
		std::vector<Game_Particle> const & particles, bool (*seen)(float x, float y) = nullptr) const;

	int Count() const { return static_cast<int>(particles.size()); }
	// The wind now (pixels a second, on screen).
	float Wind_X() const { return windX; }
	float Wind_Y() const { return windY; }
	// How far the wind has carried the clouds (map pixels).
	float Drift_X() const { return driftX; }
	float Drift_Y() const { return driftY; }
	// The weather in force (Auto resolved), and how dark the sky is (0
	// to 1) for the renderer's tint.
	Weather_Kind Weather_Now() const { return weatherNow; }
	float Darkness() const { return darkness; }
	float Time() const { return time; }

	// The most particles at once.
	static constexpr int Most = 9000;

private:
	struct Particle
	{
		Sprite_Kind Kind;
		float X, Y, H;    // map pixels; H above the ground point
		float VX, VY, VH; // pixels a second
		float Age, Life;  // seconds
		float Size0, Size1;
		float R, G, B, A;
		float Angle, Spin;
		float Drag;    // how much the air slows it (0 none, 1 a lot)
		float Gravity; // pixels a second squared, down
		float Lift;    // pixels a second squared, up (smoke)
		float Windy;   // how much the wind carries it (0 to 1)
		float Sway;    // pixels a second side to side (snow, leaves), with Angle
		bool Bounce;   // debris and hail: bounces once off the ground
		bool Splash;   // rain: a splash where it lands
		bool Settles;  // snow: lies on the ground till it fades
		bool Sky;      // weather: shown only over ground the player has seen
	};

	float Random();                       // 0 to 1
	float Random(float low, float high);  // low to high
	bool Chance(float probability);       // `probability` of the times
	// How many to spawn for `rate` a second over `seconds`: whole ones,
	// the fraction by chance.
	int Spawn_Count(float rate, float seconds);
	void Add(Particle const & particle);
	void Emit(Emitter const & emitter, float seconds);
	void Burst_Out(Burst const & burst);
	void Weather_Step(float seconds, float viewX, float viewY, int width, int height);
	void Wind_Step(float seconds);

	// A wreck that burns on for a while (Burst_Kind::Wreck).
	struct Fire
	{
		float X, Y, H, Size, Left;
	};
	std::vector<Fire> fires;

	World_Settings settings;
	int theater = 0;
	std::uint32_t state;
	std::vector<Particle> particles;
	float time = 0.0f;
	float windX = 0.0f;
	float windY = 0.0f;
	float windAngle = 0.6f;
	float driftX = 0.0f;
	float driftY = 0.0f;
	Weather_Kind weatherNow = Weather_Kind::None;
	float darkness = 0.0f;
};

// The game's side. World_On: the OpenGL renderer runs and an effect is on.
bool World_On();
// TacticalClass::Render, after the battlefield's objects are drawn on
// `surface`: this frame's emitters read from the game, the model stepped,
// the sprites kept for the copy to the screen.
void World_Frame(Surface * surface);
// BulletClass::Detonate: a warhead with damage went off at `where`.
void World_Blast(CoordStruct const & where, WarheadTypeClass const * warhead, int damage);
// TechnoClass::ReceiveDamage: `techno`, a vehicle or aircraft, destroyed.
void World_Wreck(TechnoClass const * techno);
// (The battlefield's copy to the screen carries the sprites there with the
// laser glow's lines: Laser_Shown and the stand-in's Blt.)

// What the renderer draws now (its thread): the sprites in screen pixels,
// the battlefield's part of the screen (left, top, right, bottom), the map
// pixel at the screen's top-left, how far the wind carried the clouds, the
// effects' strengths for its passes (0 to 1) and the time. Empty (Shown
// false) when the battlefield has not been on the screen for a second.
struct World_Picture
{
	bool Shown = false;
	std::vector<World_Sprite> Sprites;
	int Clip[4] = {0, 0, 0, 0};
	float ViewX = 0.0f;
	float ViewY = 0.0f;
	float DriftX = 0.0f;
	float DriftY = 0.0f;
	float Haze = 0.0f;
	float Clouds = 0.0f;
	float SunRays = 0.0f;
	float Darkness = 0.0f;
	float Time = 0.0f;
	int Theater = 0;
};
World_Picture World_Now();
// World_Frame's sprites for the frame drawn on `surface` (in its pixels;
// `frame` with the map pixel of its top-left as ViewX and ViewY), kept
// until that surface is copied to the screen (performancegpu.cpp).
void Hand_World(Surface * surface, std::vector<World_Sprite> && sprites, World_Picture const & frame);
// The settings in force (the renderer's passes; the tests set them).
World_Settings const & World_Config();
void Set_World_Settings(World_Settings const & settings);

} // namespace Performance
} // namespace Library
