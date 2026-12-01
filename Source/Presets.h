#pragma once
// LUMN - factory presets. Each lists only what differs from the defaults.
// Presets never touch SOURCE, FREEZE, INPUT, OUTPUT or GO: those belong to your session, not to a sound.
#include "ParamDefs.h"

namespace lumn
{
struct FactoryPreset
{
    const char* name;
    const char* category;   // PADS, RISERS, ATMOSPHERES or TEXTURES
    const char* tag;        // short line next to the name
    std::vector<std::pair<std::string, float>> values;
};

inline const std::vector<FactoryPreset>& factoryPresets()
{
    static const std::vector<FactoryPreset> list = []
    {
        std::vector<FactoryPreset> v;
        v.push_back ({ "Init", "PADS", "PLAIN CLOUD", {} });

        // ---------------------------------------------------------------- pads
        v.push_back ({ "Velvet Hold", "PADS", "LONG + SOFT", {
            { "grain_size", 480 }, { "density", 32 }, { "spray", 700 }, { "shape", 0 }, { "drift", 10 }, { "bloom", 55 },
            { "tone", -15 }, { "width", 130 }, { "mix", 85 } } });
        v.push_back ({ "Sub Choir", "PADS", "OCTAVE DOWN BED", {
            { "grain_size", 380 }, { "density", 28 }, { "spray", 500 }, { "shape", 0 }, { "layer_dn12", 1 }, { "drift", 8 },
            { "bloom", 50 }, { "tone", -25 }, { "width", 120 }, { "mix", 80 } } });
        v.push_back ({ "Glass Organ", "PADS", "FIFTHS + OCTAVES", {
            { "grain_size", 300 }, { "density", 36 }, { "spray", 300 }, { "shape", 1 }, { "layer_up7", 1 }, { "layer_up12", 1 },
            { "snap", 1 }, { "drift", 4 }, { "bloom", 60 }, { "tone", 15 }, { "width", 140 }, { "mix", 80 } } });
        v.push_back ({ "Warm Blanket", "PADS", "DARK + CLOSE", {
            { "grain_size", 600 }, { "density", 24 }, { "spray", 900 }, { "shape", 0 }, { "drift", 14 }, { "bloom", 40 },
            { "tone", -45 }, { "width", 90 }, { "mix", 75 } } });
        v.push_back ({ "Cathedral", "PADS", "HUGE HALL", {
            { "grain_size", 520 }, { "density", 30 }, { "spray", 1100 }, { "shape", 0 }, { "layer_dn12", 1 }, { "layer_up12", 1 },
            { "drift", 9 }, { "bloom", 90 }, { "tone", 0 }, { "width", 170 }, { "mix", 90 } } });
        v.push_back ({ "Slow Bloom", "PADS", "BREATHES IN", {
            { "grain_size", 700 }, { "density", 18 }, { "spray", 600 }, { "shape", 3 }, { "drift", 12 }, { "bloom", 70 },
            { "tone", -5 }, { "width", 150 }, { "mix", 85 } } });

        // ---------------------------------------------------------------- risers
        v.push_back ({ "Up And Over", "RISERS", "PRESS GO, 4 BARS", {
            { "grain_size", 140 }, { "density", 40 }, { "spray", 250 }, { "shape", 1 }, { "scan", 1 }, { "layer_up12", 1 },
            { "bloom", 45 }, { "tone", 20 }, { "width", 140 }, { "mix", 75 }, { "rise_bars", 2 } } });
        v.push_back ({ "Short Lift", "RISERS", "PRESS GO, 1 BAR", {
            { "grain_size", 90 }, { "density", 55 }, { "spray", 150 }, { "shape", 2 }, { "scan", 1 }, { "bloom", 30 },
            { "tone", 30 }, { "width", 130 }, { "mix", 70 }, { "rise_bars", 0 } } });
        v.push_back ({ "Long Climb", "RISERS", "PRESS GO, 8 BARS", {
            { "grain_size", 220 }, { "density", 30 }, { "spray", 500 }, { "shape", 0 }, { "scan", 2 }, { "layer_up7", 1 },
            { "layer_up12", 1 }, { "bloom", 60 }, { "tone", 10 }, { "width", 160 }, { "mix", 80 }, { "rise_bars", 3 } } });
        v.push_back ({ "Tension Swarm", "RISERS", "BUZZING BUILD", {
            { "grain_size", 50 }, { "density", 80 }, { "spray", 900 }, { "shape", 2 }, { "scan", 1 }, { "drift", 40 },
            { "reverse", 30 }, { "bloom", 25 }, { "tone", 35 }, { "width", 180 }, { "mix", 70 }, { "rise_bars", 1 } } });
        v.push_back ({ "Reverse Suck", "RISERS", "BACKWARDS INTO THE DROP", {
            { "grain_size", 260 }, { "density", 30 }, { "spray", 400 }, { "shape", 3 }, { "reverse", 100 }, { "bloom", 50 },
            { "tone", 15 }, { "width", 130 }, { "mix", 80 }, { "rise_bars", 1 } } });
        v.push_back ({ "Sky Ladder", "RISERS", "SCALE STEPS UP", {
            { "grain_size", 160 }, { "density", 36 }, { "spray", 300 }, { "shape", 1 }, { "scan", 2 }, { "snap", 3 },
            { "layer_up12", 1 }, { "layer_up19", 1 }, { "bloom", 55 }, { "tone", 25 }, { "width", 150 }, { "mix", 75 },
            { "rise_bars", 2 } } });

        // ---------------------------------------------------------------- atmospheres
        v.push_back ({ "Fog Bank", "ATMOSPHERES", "WIDE + MOVING", {
            { "grain_size", 260 }, { "density", 20 }, { "spray", 1500 }, { "shape", 0 }, { "scan", 3 }, { "reverse", 35 },
            { "drift", 25 }, { "layer_up7", 1 }, { "bloom", 65 }, { "tone", -20 }, { "width", 180 }, { "mix", 85 } } });
        v.push_back ({ "Night Air", "ATMOSPHERES", "DARK + SPARSE", {
            { "grain_size", 340 }, { "density", 8 }, { "spray", 1800 }, { "shape", 0 }, { "scan", 4 }, { "reverse", 50 },
            { "drift", 30 }, { "bloom", 80 }, { "tone", -40 }, { "width", 170 }, { "mix", 90 } } });
        v.push_back ({ "Shimmer Field", "ATMOSPHERES", "OCTAVES THAT SPARKLE", {
            { "grain_size", 220 }, { "density", 28 }, { "spray", 500 }, { "shape", 1 }, { "reverse", 10 }, { "drift", 6 },
            { "layer_up12", 1 }, { "layer_up19", 1 }, { "bloom", 75 }, { "tone", 35 }, { "width", 150 }, { "mix", 75 } } });
        v.push_back ({ "Underwater", "ATMOSPHERES", "MUFFLED DRIFT", {
            { "grain_size", 450 }, { "density", 16 }, { "spray", 1200 }, { "shape", 0 }, { "scan", 3 }, { "pitch", -5 },
            { "drift", 45 }, { "bloom", 60 }, { "tone", -70 }, { "width", 140 }, { "mix", 85 } } });
        v.push_back ({ "Ghost Room", "ATMOSPHERES", "HALF BACKWARDS", {
            { "grain_size", 300 }, { "density", 14 }, { "spray", 1400 }, { "shape", 3 }, { "scan", 4 }, { "reverse", 50 },
            { "layer_dn12", 1 }, { "drift", 20 }, { "bloom", 85 }, { "tone", -10 }, { "width", 190 }, { "mix", 90 } } });
        v.push_back ({ "Weather", "ATMOSPHERES", "SLOW SCAN", {
            { "grain_size", 180 }, { "density", 26 }, { "spray", 2000 }, { "shape", 0 }, { "scan", 3 }, { "reverse", 25 },
            { "drift", 35 }, { "bloom", 50 }, { "tone", -5 }, { "width", 200 }, { "mix", 85 } } });

        // ---------------------------------------------------------------- textures
        v.push_back ({ "Glitter", "TEXTURES", "TINY + BRIGHT", {
            { "grain_size", 25 }, { "density", 70 }, { "spray", 600 }, { "shape", 2 }, { "layer_up12", 1 }, { "drift", 15 },
            { "bloom", 40 }, { "tone", 45 }, { "width", 180 }, { "mix", 65 } } });
        v.push_back ({ "Stutter Dust", "TEXTURES", "QUARTER-NOTE SCAN", {
            { "grain_size", 70 }, { "density", 22 }, { "spray", 100 }, { "shape", 2 }, { "scan", 1 }, { "reverse", 20 },
            { "bloom", 20 }, { "tone", 10 }, { "width", 140 }, { "mix", 60 } } });
        v.push_back ({ "Tape Smear", "TEXTURES", "WOBBLY + WARM", {
            { "grain_size", 200 }, { "density", 30 }, { "spray", 350 }, { "shape", 0 }, { "drift", 60 }, { "reverse", 15 },
            { "bloom", 30 }, { "tone", -30 }, { "width", 110 }, { "mix", 70 } } });
        v.push_back ({ "Grain Rain", "TEXTURES", "SCATTERED DROPS", {
            { "grain_size", 40 }, { "density", 12 }, { "spray", 1800 }, { "shape", 2 }, { "reverse", 40 }, { "layer_up7", 1 },
            { "layer_up12", 1 }, { "drift", 20 }, { "bloom", 60 }, { "tone", 20 }, { "width", 200 }, { "mix", 70 } } });
        v.push_back ({ "Octave Blur", "TEXTURES", "UP AND DOWN AT ONCE", {
            { "grain_size", 150 }, { "density", 45 }, { "spray", 400 }, { "shape", 1 }, { "layer_dn12", 1 }, { "layer_up12", 1 },
            { "drift", 8 }, { "bloom", 35 }, { "width", 160 }, { "mix", 70 } } });
        return v;
    }();
    return list;
}
} // namespace lumn
