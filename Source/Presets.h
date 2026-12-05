#pragma once
// LUMN 0.4 - factory presets: a built-in sound and the settings that differ from the defaults.
// Six groups of 16, matching the sound groups. Presets never touch OUTPUT, MPE or BEND: those belong to your session.
#include "ParamDefs.h"
#include <map>

namespace lumn
{
struct FactoryPreset
{
    const char* name;
    const char* category;   // PADS, KEYS, LEADS, BASSES, VOCALS or PULSES
    const char* tag;        // short line next to the name
    int sound;              // the built-in sound it plays (see dsp/Builtins.h)
    std::vector<std::pair<std::string, float>> values;
};

inline const std::vector<FactoryPreset>& factoryPresets()
{
    static const std::vector<FactoryPreset> list = []
    {
        std::vector<FactoryPreset> v;
        auto add = [&v] (const char* name, const char* cat, const char* tag, int sound, std::vector<std::pair<std::string, float>> vals)
        { v.push_back ({ name, cat, tag, sound, std::move (vals) }); };
        constexpr float TONE = 0, PAD = 1;
        constexpr float MONO = 1, LEGATO = 2;
        constexpr float BAND = 1, HIGH = 2, VOWEL = 3;

        // ---------------------------------------------------------------- PADS
        add ("Init", "PADS", "PLAIN AND OPEN", 0, {});
        add ("Silk Strings", "PADS", "WIDE + WARM", 0, {
            { "engine", PAD }, { "position", 35 }, { "pad_speed", 10 }, { "pad_size", 180 }, { "unison", 3 }, { "detune", 10 },
            { "attack", 0.6f }, { "release", 1.8f }, { "cutoff", 7000 }, { "chorus", 30 }, { "reverb", 45 }, { "width", 140 } });
        add ("Glass Cathedral", "PADS", "SHIMMER HALL", 1, {
            { "engine", PAD }, { "position", 20 }, { "pad_speed", 6 }, { "pad_size", 260 }, { "pad_jitter", 20 }, { "oct_up12", 1 }, { "layers", 40 },
            { "attack", 1.2f }, { "release", 3.0f }, { "reverb", 70 }, { "shimmer", 45 }, { "width", 160 } });
        add ("Haze Machine", "PADS", "OLD SYNTH DRIFT", 2, {
            { "engine", TONE }, { "position", 40 }, { "scan", 30 }, { "scan_rate", 3 }, { "grain", 3 }, { "unison", 4 }, { "detune", 14 }, { "drift", 35 },
            { "attack", 0.5f }, { "release", 1.5f }, { "cutoff", 4200 }, { "chorus", 40 }, { "reverb", 40 } });
        add ("Breathing Pipes", "PADS", "AIRY + ALIVE", 3, {
            { "engine", PAD }, { "position", 30 }, { "pad_speed", 20 }, { "pad_size", 220 }, { "pad_jitter", 25 },
            { "attack", 0.9f }, { "release", 2.5f }, { "reverb", 60 }, { "delay", 15 }, { "delay_time", 4 }, { "width", 150 } });
        add ("Organ Bloom", "PADS", "DRAWBARS OPENING", 4, {
            { "engine", TONE }, { "position", 10 }, { "scan", 70 }, { "scan_rate", 0 }, { "grain", 4 }, { "unison", 2 }, { "detune", 5 },
            { "attack", 0.15f }, { "release", 0.8f }, { "chorus", 45 }, { "reverb", 35 } });
        add ("Dusk Wash", "PADS", "DARK TO BRIGHT", 5, {
            { "engine", PAD }, { "position", 0 }, { "pad_speed", 25 }, { "pad_size", 300 }, { "pad_jitter", 15 }, { "oct_dn12", 1 }, { "layers", 35 },
            { "attack", 1.5f }, { "release", 3.5f }, { "reverb", 65 }, { "width", 170 } });
        add ("Velvet Unison", "PADS", "SEVEN VOICES", 0, {
            { "engine", TONE }, { "position", 50 }, { "grain", 3 }, { "unison", 7 }, { "detune", 18 }, { "drift", 20 },
            { "attack", 0.4f }, { "release", 1.6f }, { "cutoff", 5000 }, { "reverb", 40 }, { "width", 170 } });
        add ("Frozen Choir", "PADS", "ONE MOMENT HELD", 29, {
            { "engine", PAD }, { "position", 45 }, { "pad_speed", 0 }, { "pad_size", 320 }, { "pad_jitter", 30 },
            { "attack", 1.0f }, { "release", 3.0f }, { "reverb", 60 }, { "shimmer", 25 }, { "width", 160 } });
        add ("Fifths Field", "PADS", "OPEN FIFTHS", 2, {
            { "engine", PAD }, { "position", 30 }, { "pad_speed", 12 }, { "oct_up7", 1 }, { "oct_dn12", 1 }, { "layers", 45 },
            { "attack", 0.8f }, { "release", 2.2f }, { "cutoff", 6000 }, { "reverb", 55 }, { "chorus", 25 } });
        add ("Underwater Lights", "PADS", "MOVING FILTER", 5, {
            { "engine", TONE }, { "position", 60 }, { "grain", 4 }, { "unison", 3 }, { "detune", 9 },
            { "attack", 0.7f }, { "release", 2.0f }, { "cutoff", 1500 }, { "resonance", 35 },
            { "mod2_amt", 45 }, { "lfo2_rate", 0.15f }, { "chorus", 35 }, { "reverb", 55 } });
        add ("Tape Strings", "PADS", "WOBBLY + WARM", 0, {
            { "engine", PAD }, { "position", 55 }, { "pad_speed", 8 }, { "pad_size", 160 }, { "drift", 40 }, { "unison", 2 }, { "detune", 6 },
            { "attack", 0.5f }, { "release", 1.5f }, { "cutoff", 3500 }, { "drive", 20 }, { "reverb", 35 } });
        add ("Halo", "PADS", "OCTAVES UP", 1, {
            { "engine", PAD }, { "position", 70 }, { "pad_speed", 4 }, { "pad_size", 400 }, { "pad_jitter", 35 }, { "oct_up12", 1 }, { "oct_up19", 1 }, { "layers", 30 },
            { "attack", 2.0f }, { "release", 4.0f }, { "reverb", 75 }, { "shimmer", 55 }, { "width", 180 } });
        add ("Slow Swell", "PADS", "BOWED AND HUGE", 3, {
            { "engine", TONE }, { "position", 50 }, { "grain", 5 }, { "unison", 5 }, { "detune", 12 }, { "noise", 20 },
            { "attack", 2.5f }, { "release", 3.0f }, { "cutoff", 4000 }, { "filter_env", 25 }, { "reverb", 65 }, { "width", 160 } });
        add ("Night Bus", "PADS", "LO-FI WARMTH", 2, {
            { "engine", TONE }, { "position", 25 }, { "grain", 2.5f }, { "unison", 3 }, { "detune", 20 }, { "drift", 50 },
            { "attack", 0.3f }, { "release", 1.2f }, { "cutoff", 2200 }, { "drive", 30 }, { "chorus", 50 }, { "reverb", 30 } });
        add ("Aurora", "PADS", "ALWAYS MOVING", 1, {
            { "engine", PAD }, { "position", 10 }, { "pad_speed", 30 }, { "pad_size", 240 }, { "pad_jitter", 40 }, { "unison", 3 }, { "detune", 12 },
            { "mod1_amt", 30 }, { "lfo1_rate", 0.08f }, { "attack", 1.4f }, { "release", 3.0f }, { "reverb", 70 }, { "shimmer", 35 }, { "delay", 20 } });

        // ---------------------------------------------------------------- KEYS
        add ("Tine Piano", "KEYS", "CLASSIC ELECTRIC", 6, {
            { "engine", TONE }, { "position", 5 }, { "scan", 45 }, { "scan_rate", 0 }, { "grain", 3 },
            { "attack", 0.002f }, { "decay", 1.6f }, { "sustain", 35 }, { "release", 0.5f }, { "chorus", 25 }, { "reverb", 25 } });
        add ("Felt Room", "KEYS", "SOFT + INTIMATE", 7, {
            { "engine", PAD }, { "position", 0 }, { "pad_speed", 100 }, { "pad_size", 90 }, { "pad_jitter", 0 },
            { "attack", 0.002f }, { "decay", 3.0f }, { "sustain", 0 }, { "release", 0.6f }, { "cutoff", 5000 }, { "reverb", 30 } });
        add ("Mallet Bars", "KEYS", "STRUCK + RINGING", 8, {
            { "engine", PAD }, { "position", 0 }, { "pad_speed", 100 }, { "pad_size", 70 }, { "pad_jitter", 0 },
            { "attack", 0.001f }, { "decay", 1.8f }, { "sustain", 0 }, { "release", 0.8f }, { "reverb", 30 }, { "delay", 15 }, { "delay_time", 1 } });
        add ("Wood Pluck", "KEYS", "PLUCKED STRING", 9, {
            { "engine", TONE }, { "position", 2 }, { "scan", 55 }, { "scan_rate", 0 }, { "grain", 2 },
            { "attack", 0.001f }, { "decay", 0.9f }, { "sustain", 10 }, { "release", 0.3f }, { "reverb", 20 } });
        add ("Music Box", "KEYS", "TINY + SWEET", 10, {
            { "engine", PAD }, { "position", 0 }, { "pad_speed", 100 }, { "pad_size", 60 }, { "pad_jitter", 0 },
            { "attack", 0.001f }, { "decay", 2.2f }, { "sustain", 0 }, { "release", 1.2f }, { "reverb", 45 }, { "delay", 20 }, { "delay_time", 2 } });
        add ("Funk Clav", "KEYS", "BITE + SNAP", 11, {
            { "engine", TONE }, { "position", 3 }, { "scan", 40 }, { "scan_rate", 0 }, { "grain", 2 },
            { "attack", 0.001f }, { "decay", 0.35f }, { "sustain", 25 }, { "release", 0.12f }, { "filter_env", 35 }, { "cutoff", 3000 }, { "resonance", 30 }, { "reverb", 10 } });
        add ("Dreamy Rhodes", "KEYS", "CHORUS + SPACE", 6, {
            { "engine", TONE }, { "position", 15 }, { "scan", 30 }, { "scan_rate", 0 }, { "grain", 3 }, { "unison", 2 }, { "detune", 7 },
            { "attack", 0.004f }, { "decay", 2.2f }, { "sustain", 40 }, { "release", 1.0f }, { "chorus", 55 }, { "reverb", 45 }, { "delay", 20 } });
        add ("Glass Keys", "KEYS", "BELL TONES", 8, {
            { "engine", TONE }, { "position", 8 }, { "scan", 50 }, { "scan_rate", 0 }, { "grain", 4 }, { "fm", 15 }, { "fm_ratio", 4 },
            { "attack", 0.002f }, { "decay", 1.4f }, { "sustain", 20 }, { "release", 0.9f }, { "reverb", 40 }, { "shimmer", 20 } });
        add ("Lo-Fi Upright", "KEYS", "DUSTY PIANO", 7, {
            { "engine", PAD }, { "position", 0 }, { "pad_speed", 100 }, { "pad_size", 110 }, { "pad_jitter", 4 }, { "drift", 30 },
            { "attack", 0.003f }, { "decay", 2.5f }, { "sustain", 0 }, { "release", 0.5f }, { "cutoff", 3200 }, { "drive", 25 }, { "noise", 12 }, { "reverb", 20 } });
        add ("Toy Steps", "KEYS", "PING-PONG BOX", 10, {
            { "engine", TONE }, { "position", 4 }, { "scan", 60 }, { "scan_rate", 0 }, { "grain", 3 },
            { "attack", 0.001f }, { "decay", 0.8f }, { "sustain", 15 }, { "release", 0.6f }, { "delay", 40 }, { "delay_time", 2 }, { "reverb", 35 } });
        add ("Harp Haze", "KEYS", "PLUCK + BLOOM", 9, {
            { "engine", PAD }, { "position", 0 }, { "pad_speed", 70 }, { "pad_size", 150 }, { "pad_jitter", 10 }, { "oct_up12", 1 }, { "layers", 30 },
            { "attack", 0.002f }, { "decay", 2.5f }, { "sustain", 20 }, { "release", 2.0f }, { "reverb", 60 }, { "shimmer", 20 } });
        add ("Stage Tines", "KEYS", "DRIVEN EP", 6, {
            { "engine", TONE }, { "position", 3 }, { "scan", 35 }, { "scan_rate", 0 }, { "grain", 2.5f },
            { "attack", 0.002f }, { "decay", 1.2f }, { "sustain", 45 }, { "release", 0.4f }, { "drive", 45 }, { "chorus", 20 }, { "reverb", 20 } });
        add ("Mellow Clav", "KEYS", "ROUND + WARM", 11, {
            { "engine", TONE }, { "position", 20 }, { "scan", 30 }, { "scan_rate", 0 }, { "grain", 3 },
            { "attack", 0.002f }, { "decay", 0.8f }, { "sustain", 40 }, { "release", 0.3f }, { "cutoff", 2000 }, { "chorus", 30 }, { "reverb", 20 } });
        add ("Celeste Air", "KEYS", "HIGH + SPARKLY", 8, {
            { "engine", PAD }, { "position", 0 }, { "pad_speed", 100 }, { "pad_size", 70 }, { "pad_jitter", 0 }, { "oct_up12", 1 }, { "layers", 60 },
            { "attack", 0.001f }, { "decay", 1.5f }, { "sustain", 0 }, { "release", 1.5f }, { "reverb", 55 }, { "shimmer", 30 } });
        add ("Koto Wood", "KEYS", "BRIGHT PLUCK", 9, {
            { "engine", TONE }, { "position", 1 }, { "scan", 70 }, { "scan_rate", 0 }, { "grain", 1.5f }, { "fm", 10 }, { "fm_ratio", 3 },
            { "attack", 0.001f }, { "decay", 0.6f }, { "sustain", 5 }, { "release", 0.5f }, { "reverb", 30 }, { "delay", 20 }, { "delay_time", 1 } });
        add ("Late Night Keys", "KEYS", "SOFT CHORDS", 7, {
            { "engine", TONE }, { "position", 10 }, { "scan", 40 }, { "scan_rate", 0 }, { "grain", 4 }, { "unison", 2 }, { "detune", 6 },
            { "attack", 0.004f }, { "decay", 2.0f }, { "sustain", 30 }, { "release", 0.9f }, { "cutoff", 4000 }, { "chorus", 35 }, { "reverb", 40 } });

        // ---------------------------------------------------------------- LEADS
        add ("Saw Lead", "LEADS", "BRIGHT + FAT", 12, {
            { "engine", TONE }, { "position", 30 }, { "grain", 2 }, { "unison", 3 }, { "detune", 12 }, { "keys_mode", LEGATO }, { "glide", 60 },
            { "attack", 0.005f }, { "release", 0.25f }, { "reverb", 20 }, { "delay", 20 }, { "delay_time", 2 } });
        add ("Reed Solo", "LEADS", "WOODY + VOCAL", 13, {
            { "engine", TONE }, { "position", 40 }, { "grain", 3 }, { "keys_mode", MONO }, { "glide", 40 },
            { "mod1_src", 5 }, { "mod1_dst", 8 }, { "mod1_amt", 3 }, { "attack", 0.03f }, { "release", 0.2f }, { "reverb", 25 } });
        add ("Glow Square", "LEADS", "SOFT + ROUND", 14, {
            { "engine", TONE }, { "position", 50 }, { "grain", 2 }, { "unison", 2 }, { "detune", 6 }, { "keys_mode", LEGATO }, { "glide", 90 },
            { "attack", 0.01f }, { "release", 0.3f }, { "cutoff", 3500 }, { "chorus", 25 }, { "reverb", 25 } });
        add ("Whistle Song", "LEADS", "BREATHY + PURE", 15, {
            { "engine", PAD }, { "position", 30 }, { "pad_speed", 40 }, { "pad_size", 120 }, { "pad_jitter", 5 }, { "keys_mode", MONO }, { "glide", 70 },
            { "attack", 0.05f }, { "release", 0.4f }, { "reverb", 40 }, { "delay", 25 }, { "delay_time", 2 } });
        add ("Brass Rise", "LEADS", "SWELLING HORNS", 16, {
            { "engine", TONE }, { "position", 5 }, { "scan", 40 }, { "scan_rate", 0 }, { "grain", 3 }, { "unison", 3 }, { "detune", 8 },
            { "attack", 0.08f }, { "release", 0.3f }, { "filter_env", 20 }, { "reverb", 30 } });
        add ("Sync Scream", "LEADS", "TEARING + WILD", 17, {
            { "engine", TONE }, { "position", 20 }, { "scan", 60 }, { "scan_rate", 1 }, { "grain", 2 }, { "keys_mode", LEGATO }, { "glide", 50 },
            { "drive", 40 }, { "attack", 0.003f }, { "release", 0.2f }, { "delay", 25 }, { "delay_time", 1 }, { "reverb", 20 } });
        add ("Supersaw", "LEADS", "SEVEN SAWS", 12, {
            { "engine", TONE }, { "position", 30 }, { "grain", 2 }, { "unison", 7 }, { "detune", 22 },
            { "attack", 0.005f }, { "release", 0.35f }, { "chorus", 20 }, { "reverb", 30 }, { "width", 170 } });
        add ("Formant Lead", "LEADS", "TALKING EDGE", 12, {
            { "engine", TONE }, { "position", 30 }, { "grain", 2 }, { "keys_mode", LEGATO }, { "glide", 40 },
            { "filter_type", VOWEL }, { "cutoff", 1200 }, { "resonance", 60 }, { "mod2_amt", 50 }, { "lfo2_rate", 1.5f }, { "lfo2_sync", 6 },
            { "attack", 0.005f }, { "release", 0.2f }, { "reverb", 20 } });
        add ("FM Bell Lead", "LEADS", "METAL SHINE", 14, {
            { "engine", TONE }, { "position", 50 }, { "grain", 2 }, { "fm", 45 }, { "fm_ratio", 4 }, { "keys_mode", MONO },
            { "attack", 0.002f }, { "decay", 0.8f }, { "sustain", 60 }, { "release", 0.4f }, { "delay", 30 }, { "delay_time", 2 }, { "reverb", 30 } });
        add ("Chiptune", "LEADS", "8-BIT BUZZ", 14, {
            { "engine", TONE }, { "position", 50 }, { "grain", 1 }, { "keys_mode", MONO }, { "glide", 20 },
            { "attack", 0.001f }, { "release", 0.08f }, { "cutoff", 9000 }, { "reverb", 10 } });
        add ("Silver Flute", "LEADS", "AIRY TONE", 15, {
            { "engine", TONE }, { "position", 40 }, { "grain", 4 }, { "noise", 18 }, { "keys_mode", MONO }, { "glide", 30 },
            { "mod1_src", 5 }, { "mod1_dst", 8 }, { "mod1_amt", 3 }, { "attack", 0.06f }, { "release", 0.3f }, { "reverb", 35 } });
        add ("Big Horn Stack", "LEADS", "BRASS CHORDS", 16, {
            { "engine", TONE }, { "position", 30 }, { "scan", 30 }, { "scan_rate", 0 }, { "grain", 3 }, { "unison", 5 }, { "detune", 12 },
            { "attack", 0.06f }, { "release", 0.4f }, { "drive", 20 }, { "reverb", 35 }, { "width", 150 } });
        add ("Acid Lead", "LEADS", "SQUELCHY TOP", 23, {
            { "engine", TONE }, { "position", 10 }, { "scan", 40 }, { "scan_rate", 1 }, { "grain", 2 }, { "keys_mode", LEGATO }, { "glide", 80 },
            { "resonance", 55 }, { "cutoff", 2500 }, { "drive", 35 }, { "attack", 0.002f }, { "release", 0.15f }, { "delay", 30 }, { "delay_time", 2 } });
        add ("Glide Sine", "LEADS", "SMOOTH SLIDES", 18, {
            { "engine", TONE }, { "position", 50 }, { "grain", 3 }, { "keys_mode", LEGATO }, { "glide", 250 },
            { "attack", 0.01f }, { "release", 0.4f }, { "reverb", 35 }, { "delay", 25 }, { "delay_time", 3 } });
        add ("Grit Lead", "LEADS", "DIRTY + LOUD", 17, {
            { "engine", TONE }, { "position", 40 }, { "grain", 2 }, { "fm", 25 }, { "fm_ratio", 1 }, { "chaos", 15 }, { "keys_mode", MONO },
            { "drive", 60 }, { "attack", 0.003f }, { "release", 0.15f }, { "reverb", 15 } });
        add ("Vox Lead", "LEADS", "SINGING SYNTH", 24, {
            { "engine", TONE }, { "position", 40 }, { "grain", 2 }, { "unison", 2 }, { "detune", 8 }, { "keys_mode", LEGATO }, { "glide", 60 },
            { "attack", 0.02f }, { "release", 0.3f }, { "chorus", 25 }, { "reverb", 30 }, { "delay", 20 }, { "delay_time", 2 } });

        // ---------------------------------------------------------------- BASSES
        add ("Round Sub", "BASSES", "CLEAN LOW END", 18, {
            { "engine", TONE }, { "position", 50 }, { "grain", 3 }, { "keys_mode", MONO }, { "glide", 30 },
            { "attack", 0.003f }, { "release", 0.15f }, { "reverb", 0 }, { "width", 0 } });
        add ("Growl Bass", "BASSES", "WOBBLE + BITE", 19, {
            { "engine", TONE }, { "position", 30 }, { "grain", 2 }, { "keys_mode", MONO }, { "fm", 20 }, { "fm_ratio", 1 },
            { "cutoff", 1500 }, { "resonance", 45 }, { "mod2_amt", 55 }, { "lfo2_sync", 6 },
            { "drive", 50 }, { "attack", 0.003f }, { "release", 0.15f }, { "reverb", 0 }, { "width", 60 } });
        add ("FM Punch", "BASSES", "TIGHT + PUNCHY", 20, {
            { "engine", TONE }, { "position", 2 }, { "scan", 30 }, { "scan_rate", 0 }, { "grain", 2 }, { "keys_mode", MONO },
            { "attack", 0.001f }, { "decay", 0.4f }, { "sustain", 60 }, { "release", 0.12f }, { "reverb", 0 }, { "width", 40 } });
        add ("Reese", "BASSES", "DARK + BEATING", 21, {
            { "engine", TONE }, { "position", 40 }, { "grain", 2 }, { "unison", 2 }, { "detune", 15 }, { "keys_mode", LEGATO }, { "glide", 40 },
            { "cutoff", 1800 }, { "drive", 30 }, { "attack", 0.005f }, { "release", 0.2f }, { "reverb", 0 }, { "width", 80 } });
        add ("Upright Pluck", "BASSES", "WOODY JAZZ", 22, {
            { "engine", PAD }, { "position", 0 }, { "pad_speed", 100 }, { "pad_size", 120 }, { "pad_jitter", 0 }, { "keys_mode", MONO },
            { "attack", 0.002f }, { "decay", 1.2f }, { "sustain", 0 }, { "release", 0.2f }, { "reverb", 10 }, { "width", 40 } });
        add ("Acid Line", "BASSES", "303-STYLE SQUELCH", 23, {
            { "engine", TONE }, { "position", 5 }, { "scan", 25 }, { "scan_rate", 0 }, { "grain", 2 }, { "keys_mode", LEGATO }, { "glide", 70 },
            { "cutoff", 1400 }, { "resonance", 65 }, { "filter_env", 45 }, { "decay", 0.25f }, { "sustain", 40 },
            { "drive", 40 }, { "attack", 0.001f }, { "release", 0.1f }, { "reverb", 0 }, { "delay", 15 }, { "delay_time", 2 } });
        add ("808 Glide", "BASSES", "LONG + SLIDING", 18, {
            { "engine", TONE }, { "position", 10 }, { "grain", 3 }, { "keys_mode", LEGATO }, { "glide", 120 },
            { "attack", 0.001f }, { "decay", 2.5f }, { "sustain", 30 }, { "release", 0.4f }, { "drive", 25 }, { "reverb", 0 }, { "width", 0 } });
        add ("Talking Bass", "BASSES", "VOWEL WOBBLE", 19, {
            { "engine", TONE }, { "position", 30 }, { "grain", 2 }, { "keys_mode", MONO },
            { "filter_type", VOWEL }, { "cutoff", 900 }, { "resonance", 55 }, { "mod2_amt", 70 }, { "lfo2_sync", 5 },
            { "drive", 45 }, { "attack", 0.003f }, { "release", 0.15f }, { "reverb", 0 } });
        add ("Sub Octaves", "BASSES", "SUB + OCTAVE", 18, {
            { "engine", TONE }, { "position", 50 }, { "grain", 3 }, { "keys_mode", MONO }, { "oct_up12", 1 }, { "layers", 30 },
            { "attack", 0.003f }, { "release", 0.15f }, { "drive", 15 }, { "reverb", 0 }, { "width", 30 } });
        add ("Fuzz Bass", "BASSES", "CRUNCHY MID BASS", 21, {
            { "engine", TONE }, { "position", 30 }, { "grain", 1.5f }, { "keys_mode", MONO }, { "chaos", 10 },
            { "drive", 75 }, { "cutoff", 2500 }, { "attack", 0.002f }, { "release", 0.12f }, { "reverb", 0 }, { "width", 50 } });
        add ("Mellow FM", "BASSES", "SOFT + ROUND", 20, {
            { "engine", TONE }, { "position", 60 }, { "grain", 3 }, { "keys_mode", MONO }, { "glide", 30 },
            { "attack", 0.005f }, { "release", 0.2f }, { "cutoff", 1200 }, { "reverb", 5 }, { "width", 30 } });
        add ("Riddim Growl", "BASSES", "HEAVY TEAROUT", 19, {
            { "engine", TONE }, { "position", 30 }, { "grain", 2 }, { "keys_mode", MONO }, { "fm", 55 }, { "fm_ratio", 1 }, { "chaos", 12 },
            { "filter_type", VOWEL }, { "cutoff", 1100 }, { "resonance", 60 }, { "mod2_amt", 80 }, { "lfo2_sync", 6 }, { "lfo2_shape", 3 },
            { "drive", 80 }, { "attack", 0.002f }, { "release", 0.12f }, { "reverb", 0 }, { "width", 50 } });
        add ("Deep House", "BASSES", "ROUND ORGAN BASS", 4, {
            { "engine", TONE }, { "position", 5 }, { "grain", 3 }, { "keys_mode", MONO }, { "formant", -5 },
            { "attack", 0.002f }, { "decay", 0.5f }, { "sustain", 50 }, { "release", 0.12f }, { "cutoff", 1500 }, { "reverb", 0 } });
        add ("Plucky Sub", "BASSES", "SHORT + TIGHT", 22, {
            { "engine", TONE }, { "position", 2 }, { "scan", 50 }, { "scan_rate", 0 }, { "grain", 2 }, { "keys_mode", MONO },
            { "attack", 0.001f }, { "decay", 0.3f }, { "sustain", 20 }, { "release", 0.1f }, { "reverb", 0 }, { "width", 20 } });
        add ("Wide Reese", "BASSES", "STEREO BEATING", 21, {
            { "engine", TONE }, { "position", 50 }, { "grain", 2 }, { "unison", 4 }, { "detune", 20 }, { "keys_mode", LEGATO }, { "glide", 60 },
            { "cutoff", 2200 }, { "chorus", 30 }, { "drive", 25 }, { "attack", 0.005f }, { "release", 0.2f }, { "reverb", 5 }, { "width", 140 } });
        add ("Acid Pulse", "BASSES", "SQUELCHING EIGHTHS", 23, {
            { "engine", PAD }, { "position", 0 }, { "pad_speed", 100 }, { "pad_size", 60 }, { "pad_jitter", 0 }, { "keys_mode", MONO },
            { "attack", 0.002f }, { "release", 0.15f }, { "drive", 30 }, { "reverb", 0 }, { "delay", 10 }, { "delay_time", 2 } });

        // ---------------------------------------------------------------- VOCALS
        add ("Sung Ah", "VOCALS", "WARM VOICE", 24, {
            { "engine", TONE }, { "position", 40 }, { "grain", 3 }, { "unison", 2 }, { "detune", 7 },
            { "attack", 0.08f }, { "release", 0.6f }, { "chorus", 20 }, { "reverb", 40 } });
        add ("Choir Pad", "VOCALS", "MANY VOICES", 29, {
            { "engine", PAD }, { "position", 30 }, { "pad_speed", 15 }, { "pad_size", 200 }, { "pad_jitter", 15 }, { "unison", 3 }, { "detune", 10 },
            { "attack", 0.6f }, { "release", 2.0f }, { "reverb", 60 }, { "width", 160 } });
        add ("Ooh Lead", "VOCALS", "SOFT SINGER", 25, {
            { "engine", TONE }, { "position", 40 }, { "grain", 3 }, { "keys_mode", LEGATO }, { "glide", 70 },
            { "mod1_src", 5 }, { "mod1_dst", 8 }, { "mod1_amt", 3 }, { "attack", 0.06f }, { "release", 0.5f }, { "reverb", 40 }, { "delay", 20 } });
        add ("Whisper Pad", "VOCALS", "BREATHY + CLOSE", 26, {
            { "engine", PAD }, { "position", 20 }, { "pad_speed", 20 }, { "pad_size", 180 }, { "pad_jitter", 30 },
            { "attack", 0.8f }, { "release", 2.0f }, { "reverb", 55 }, { "width", 170 } });
        add ("Monk Chant", "VOCALS", "LOW + STEADY", 27, {
            { "engine", PAD }, { "position", 40 }, { "pad_speed", 8 }, { "pad_size", 250 }, { "pad_jitter", 10 }, { "oct_dn12", 1 }, { "layers", 40 },
            { "attack", 0.7f }, { "release", 2.5f }, { "reverb", 65 } });
        add ("Talk Box", "VOCALS", "ROBOT VOWELS", 28, {
            { "engine", TONE }, { "position", 0 }, { "scan", 100 }, { "scan_rate", 2 }, { "grain", 2 }, { "keys_mode", MONO }, { "glide", 40 },
            { "drive", 20 }, { "attack", 0.005f }, { "release", 0.2f }, { "reverb", 15 } });
        add ("Vowel Morph", "VOCALS", "AH TO OO", 1, {
            { "engine", TONE }, { "position", 10 }, { "scan", 80 }, { "scan_rate", 0 }, { "grain", 3 }, { "unison", 3 }, { "detune", 9 },
            { "attack", 0.15f }, { "release", 1.2f }, { "reverb", 50 } });
        add ("Angel Choir", "VOCALS", "HIGH + SHINING", 29, {
            { "engine", PAD }, { "position", 50 }, { "pad_speed", 10 }, { "pad_size", 280 }, { "pad_jitter", 25 }, { "oct_up12", 1 }, { "layers", 45 },
            { "attack", 1.2f }, { "release", 3.0f }, { "reverb", 75 }, { "shimmer", 50 }, { "width", 180 } });
        add ("Vocal Chops", "VOCALS", "SHORT + PUNCHY", 24, {
            { "engine", PAD }, { "position", 20 }, { "pad_speed", 100 }, { "pad_size", 80 }, { "pad_jitter", 0 },
            { "attack", 0.002f }, { "decay", 0.25f }, { "sustain", 0 }, { "release", 0.1f }, { "delay", 30 }, { "delay_time", 1 }, { "reverb", 25 } });
        add ("Formant Choir", "VOCALS", "SHIFTED VOICES", 24, {
            { "engine", TONE }, { "position", 40 }, { "grain", 3 }, { "formant", -4 }, { "unison", 5 }, { "detune", 14 },
            { "attack", 0.3f }, { "release", 1.5f }, { "chorus", 30 }, { "reverb", 55 }, { "width", 160 } });
        add ("Tiny Voices", "VOCALS", "CHIPMUNK CHOIR", 25, {
            { "engine", TONE }, { "position", 40 }, { "grain", 3 }, { "formant", 7 }, { "unison", 4 }, { "detune", 12 },
            { "attack", 0.1f }, { "release", 0.8f }, { "reverb", 45 } });
        add ("Breath Texture", "VOCALS", "AIR AND VOICE", 26, {
            { "engine", TONE }, { "position", 50 }, { "grain", 5 }, { "chaos", 25 }, { "noise", 25 },
            { "attack", 0.4f }, { "release", 1.5f }, { "reverb", 55 }, { "delay", 20 }, { "width", 170 } });
        add ("Gospel Hum", "VOCALS", "WARM CHORDS", 27, {
            { "engine", TONE }, { "position", 50 }, { "grain", 4 }, { "unison", 3 }, { "detune", 8 },
            { "attack", 0.2f }, { "release", 1.0f }, { "cutoff", 4000 }, { "reverb", 45 }, { "chorus", 20 } });
        add ("Robot Singer", "VOCALS", "VOCODER FEEL", 28, {
            { "engine", TONE }, { "position", 30 }, { "scan", 60 }, { "scan_rate", 1 }, { "grain", 1.5f }, { "unison", 2 }, { "detune", 5 },
            { "attack", 0.01f }, { "release", 0.3f }, { "chorus", 30 }, { "reverb", 25 } });
        add ("Ghost Ee", "VOCALS", "EERIE + DISTANT", 26, {
            { "engine", PAD }, { "position", 30 }, { "pad_speed", -15 }, { "pad_size", 300 }, { "pad_jitter", 40 }, { "oct_up12", 1 }, { "layers", 30 },
            { "attack", 1.5f }, { "release", 3.5f }, { "reverb", 75 }, { "shimmer", 30 }, { "delay", 25 }, { "delay_time", 4 } });
        add ("Hook Vox", "VOCALS", "UPFRONT LEAD", 24, {
            { "engine", TONE }, { "position", 40 }, { "grain", 2.5f }, { "keys_mode", LEGATO }, { "glide", 50 }, { "drive", 20 },
            { "attack", 0.01f }, { "release", 0.3f }, { "delay", 25 }, { "delay_time", 2 }, { "reverb", 30 } });

        // ---------------------------------------------------------------- PULSES
        add ("Gated Chords", "PULSES", "EIGHTH CHOPS", 30, {
            { "engine", PAD }, { "position", 0 }, { "pad_speed", 100 }, { "pad_size", 60 }, { "pad_jitter", 0 },
            { "attack", 0.005f }, { "release", 0.3f }, { "reverb", 30 }, { "chorus", 20 } });
        add ("Noise Groove", "PULSES", "PITCHED HATS", 31, {
            { "engine", PAD }, { "position", 0 }, { "pad_speed", 100 }, { "pad_size", 50 }, { "pad_jitter", 0 },
            { "attack", 0.002f }, { "release", 0.2f }, { "cutoff", 9000 }, { "reverb", 20 }, { "delay", 15 }, { "delay_time", 1 } });
        add ("Glass Arp", "PULSES", "SIXTEENTH SPARKLE", 32, {
            { "engine", PAD }, { "position", 0 }, { "pad_speed", 100 }, { "pad_size", 50 }, { "pad_jitter", 0 },
            { "attack", 0.002f }, { "release", 0.5f }, { "reverb", 40 }, { "delay", 25 }, { "delay_time", 2 } });
        add ("Bell Ticks", "PULSES", "CLOCKWORK BELLS", 33, {
            { "engine", PAD }, { "position", 0 }, { "pad_speed", 100 }, { "pad_size", 60 }, { "pad_jitter", 0 },
            { "attack", 0.002f }, { "release", 0.5f }, { "reverb", 45 }, { "shimmer", 20 } });
        add ("Stutter Saw", "PULSES", "BROKEN SIXTEENTHS", 34, {
            { "engine", PAD }, { "position", 0 }, { "pad_speed", 100 }, { "pad_size", 40 }, { "pad_jitter", 0 },
            { "attack", 0.002f }, { "release", 0.2f }, { "drive", 25 }, { "reverb", 20 } });
        add ("Heartbeat", "PULSES", "LUB-DUB", 35, {
            { "engine", PAD }, { "position", 0 }, { "pad_speed", 100 }, { "pad_size", 60 }, { "pad_jitter", 0 },
            { "attack", 0.002f }, { "release", 0.3f }, { "reverb", 15 }, { "width", 40 } });
        add ("Chord Stabs", "PULSES", "OFFBEAT STABS", 30, {
            { "engine", TONE }, { "position", 30 }, { "grain", 2 }, { "unison", 2 }, { "detune", 10 },
            { "mod1_src", 1 }, { "mod1_dst", 21 }, { "mod1_amt", -90 }, { "lfo1_shape", 3 }, { "lfo1_sync", 6 },
            { "attack", 0.003f }, { "release", 0.2f }, { "reverb", 30 }, { "delay", 20 }, { "delay_time", 2 } });
        add ("Trance Gate", "PULSES", "SIXTEENTH GATE", 0, {
            { "engine", TONE }, { "position", 50 }, { "grain", 3 }, { "unison", 5 }, { "detune", 16 },
            { "mod1_src", 1 }, { "mod1_dst", 21 }, { "mod1_amt", -100 }, { "lfo1_shape", 3 }, { "lfo1_sync", 7 },
            { "attack", 0.01f }, { "release", 0.4f }, { "reverb", 40 }, { "delay", 20 }, { "delay_time", 1 }, { "width", 160 } });
        add ("Wobble Pulse", "PULSES", "QUARTER WOBBLE", 19, {
            { "engine", TONE }, { "position", 30 }, { "grain", 2 },
            { "mod2_amt", 70 }, { "lfo2_sync", 5 }, { "cutoff", 900 }, { "resonance", 50 },
            { "drive", 40 }, { "attack", 0.003f }, { "release", 0.2f }, { "reverb", 10 } });
        add ("Scan Rhythm", "PULSES", "MOVING IN TIME", 28, {
            { "engine", TONE }, { "position", 0 }, { "scan", 100 }, { "scan_rate", 1 }, { "grain", 2 }, { "unison", 2 }, { "detune", 8 },
            { "attack", 0.005f }, { "release", 0.3f }, { "reverb", 25 }, { "delay", 25 }, { "delay_time", 2 } });
        add ("Tremolo Keys", "PULSES", "PULSING EP", 6, {
            { "engine", TONE }, { "position", 10 }, { "grain", 3 },
            { "mod1_src", 1 }, { "mod1_dst", 21 }, { "mod1_amt", -60 }, { "lfo1_sync", 6 },
            { "attack", 0.003f }, { "decay", 1.5f }, { "sustain", 50 }, { "release", 0.6f }, { "reverb", 30 }, { "chorus", 20 } });
        add ("Bell Cascade", "PULSES", "ECHOING BELLS", 33, {
            { "engine", PAD }, { "position", 0 }, { "pad_speed", 100 }, { "pad_size", 70 }, { "pad_jitter", 5 }, { "oct_up12", 1 }, { "layers", 35 },
            { "attack", 0.002f }, { "release", 1.0f }, { "delay", 45 }, { "delay_time", 2 }, { "reverb", 55 } });
        add ("Glitch Grid", "PULSES", "BROKEN + RANDOM", 34, {
            { "engine", TONE }, { "position", 0 }, { "scan", 100 }, { "scan_rate", 2 }, { "grain", 1.5f }, { "chaos", 30 },
            { "mod1_src", 1 }, { "mod1_dst", 1 }, { "mod1_amt", 60 }, { "lfo1_shape", 4 }, { "lfo1_sync", 7 },
            { "attack", 0.002f }, { "release", 0.2f }, { "delay", 30 }, { "delay_time", 1 }, { "reverb", 20 } });
        add ("Pulse Pad", "PULSES", "BREATHING CHORDS", 30, {
            { "engine", PAD }, { "position", 0 }, { "pad_speed", 100 }, { "pad_size", 120 }, { "pad_jitter", 5 }, { "unison", 2 }, { "detune", 10 },
            { "attack", 0.3f }, { "release", 1.5f }, { "reverb", 55 }, { "chorus", 30 }, { "width", 160 } });
        add ("Rhythm Breath", "PULSES", "SHAKING AIR", 31, {
            { "engine", PAD }, { "position", 0 }, { "pad_speed", 100 }, { "pad_size", 50 }, { "pad_jitter", 0 }, { "noise", 10 },
            { "attack", 0.002f }, { "release", 0.3f }, { "cutoff", 7000 }, { "resonance", 20 }, { "drive", 20 }, { "reverb", 35 } });
        add ("Sync Arp", "PULSES", "STEPPING SAW", 17, {
            { "engine", TONE }, { "position", 0 }, { "scan", 100 }, { "scan_rate", 1 }, { "grain", 2 },
            { "mod1_src", 1 }, { "mod1_dst", 21 }, { "mod1_amt", -80 }, { "lfo1_shape", 3 }, { "lfo1_sync", 7 },
            { "attack", 0.002f }, { "release", 0.15f }, { "delay", 30 }, { "delay_time", 2 }, { "reverb", 20 } });
        // PRESET LEVEL: measured so each preset plays about as loud as the others in its group's phrase
        static const std::map<std::string, float> level {
            { "Init", -3.5f },
            { "Silk Strings", 0.5f },
            { "Glass Cathedral", -2.0f },
            { "Haze Machine", 0.5f },
            { "Breathing Pipes", 2.0f },
            { "Organ Bloom", 4.5f },
            { "Dusk Wash", -1.5f },
            { "Velvet Unison", -2.0f },
            { "Frozen Choir", -3.0f },
            { "Fifths Field", -2.5f },
            { "Underwater Lights", 6.0f },
            { "Tape Strings", 1.0f },
            { "Halo", -2.5f },
            { "Slow Swell", 2.5f },
            { "Night Bus", -3.0f },
            { "Aurora", 0.5f },
            { "Tine Piano", 2.0f },
            { "Felt Room", 4.5f },
            { "Mallet Bars", 0.5f },
            { "Wood Pluck", 6.5f },
            { "Music Box", 1.0f },
            { "Funk Clav", 3.0f },
            { "Dreamy Rhodes", 3.0f },
            { "Glass Keys", 10.0f },
            { "Lo-Fi Upright", 2.0f },
            { "Toy Steps", 10.0f },
            { "Harp Haze", 7.0f },
            { "Stage Tines", -3.5f },
            { "Mellow Clav", 6.5f },
            { "Celeste Air", 0.5f },
            { "Koto Wood", 2.0f },
            { "Late Night Keys", 14.0f },
            { "Reed Solo", -4.0f },
            { "Glow Square", 5.5f },
            { "Whistle Song", 2.0f },
            { "Brass Rise", 14.0f },
            { "Sync Scream", -3.5f },
            { "Formant Lead", 6.5f },
            { "FM Bell Lead", 1.0f },
            { "Chiptune", -3.0f },
            { "Silver Flute", -1.5f },
            { "Big Horn Stack", 2.5f },
            { "Acid Lead", -6.0f },
            { "Glide Sine", -5.5f },
            { "Grit Lead", -3.5f },
            { "Vox Lead", 2.0f },
            { "Round Sub", -4.0f },
            { "Growl Bass", -2.5f },
            { "FM Punch", 2.5f },
            { "Reese", -2.5f },
            { "Upright Pluck", 10.0f },
            { "Acid Line", -1.0f },
            { "808 Glide", -3.5f },
            { "Talking Bass", 1.5f },
            { "Sub Octaves", -4.5f },
            { "Fuzz Bass", -3.0f },
            { "Riddim Growl", 1.5f },
            { "Deep House", 12.0f },
            { "Plucky Sub", 7.0f },
            { "Wide Reese", -1.0f },
            { "Acid Pulse", -4.0f },
            { "Sung Ah", -4.0f },
            { "Ooh Lead", -4.0f },
            { "Whisper Pad", 0.5f },
            { "Monk Chant", 1.0f },
            { "Talk Box", -4.0f },
            { "Vowel Morph", 2.0f },
            { "Angel Choir", -3.0f },
            { "Vocal Chops", 8.0f },
            { "Formant Choir", 1.5f },
            { "Tiny Voices", 1.0f },
            { "Breath Texture", 10.0f },
            { "Robot Singer", -10.0f },
            { "Ghost Ee", 3.5f },
            { "Hook Vox", -1.0f },
            { "Gated Chords", 2.0f },
            { "Noise Groove", 2.5f },
            { "Glass Arp", 0.5f },
            { "Bell Ticks", 1.0f },
            { "Stutter Saw", -3.0f },
            { "Heartbeat", -2.0f },
            { "Chord Stabs", -2.5f },
            { "Trance Gate", -5.0f },
            { "Wobble Pulse", -6.0f },
            { "Scan Rhythm", -9.0f },
            { "Tremolo Keys", -4.0f },
            { "Bell Cascade", 1.5f },
            { "Glitch Grid", -3.5f },
            { "Pulse Pad", 1.0f },
            { "Rhythm Breath", 4.0f },
            { "Sync Arp", -6.5f } };
        for (auto& pr : v)
            if (auto it = level.find (pr.name); it != level.end()) pr.values.push_back ({ "level", it->second });
        (void) HIGH;
        return v;
    }();
    return list;
}
} // namespace lumn
