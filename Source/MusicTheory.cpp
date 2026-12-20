#include "MusicTheory.h"
#include <algorithm>
#include <cmath>
#include <set>

namespace mt
{
    const juce::StringArray& noteNames()
    {
        static const juce::StringArray n { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
        return n;
    }

    const juce::StringArray& modeNames()
    {
        static const juce::StringArray n { "Mayor", "Menor", "Dorico", "Menor armonica", "Mixolidio" };
        return n;
    }

    const juce::StringArray& genreNames()
    {
        static const juce::StringArray n { "Pop", "R&B", "Trap", "Lo-fi", "Jazz", "Reggaeton", "Rock" };
        return n;
    }

    const juce::StringArray& complexityNames()
    {
        static const juce::StringArray n { "Auto", "Triadas", "Septimas", "Novenas" };
        return n;
    }

    const juce::StringArray& styleNames()
    {
        static const juce::StringArray n { "Sostenido", "Stabs", "Arpegio", "Strum" };
        return n;
    }

    const juce::StringArray& soundNames()
    {
        static const juce::StringArray n { "80s Synth", "Pad suave", "Piano electrico" };
        return n;
    }

    const std::array<int, 7>& scaleFor (int mode)
    {
        static const std::array<int, 7> major    { 0, 2, 4, 5, 7, 9, 11 };
        static const std::array<int, 7> minor    { 0, 2, 3, 5, 7, 8, 10 };
        static const std::array<int, 7> dorian   { 0, 2, 3, 5, 7, 9, 10 };
        static const std::array<int, 7> harmonic { 0, 2, 3, 5, 7, 8, 11 };
        static const std::array<int, 7> mixo     { 0, 2, 4, 5, 7, 9, 10 };

        switch (mode)
        {
            case 1:  return minor;
            case 2:  return dorian;
            case 3:  return harmonic;
            case 4:  return mixo;
            default: return major;
        }
    }

    bool modeIsMinor (int mode) { return mode == 1 || mode == 2 || mode == 3; }

    //==============================================================================
    static std::set<int> pcSet (const std::vector<int>& intervals)
    {
        std::set<int> s;
        for (auto i : intervals) s.insert (((i % 12) + 12) % 12);
        return s;
    }

    bool chordIsMinor (const std::vector<int>& intervals)
    {
        auto s = pcSet (intervals);
        return s.count (3) && ! s.count (4);
    }

    juce::String chordName (int root, const std::vector<int>& intervals)
    {
        auto s = pcSet (intervals);
        auto has = [&] (int i) { return s.count (i) > 0; };

        const bool maj3 = has (4), min3 = has (3) && ! maj3;
        const bool p5 = has (7), b5 = has (6) && ! p5, s5 = has (8) && ! p5 && maj3;
        const bool b7 = has (10), M7 = has (11);
        const bool dim7 = min3 && b5 && has (9) && ! b7;
        const bool nine = has (2) && (maj3 || min3), flat9 = has (1);

        juce::String n = noteNames()[root];

        if (min3 && b5)
        {
            if (dim7)    return n + "dim7";
            if (b7)      return n + (nine ? "m9b5" : "m7b5");
            return n + "dim";
        }

        if (maj3 && s5 && ! b7 && ! M7) return n + "aug";

        if (! maj3 && ! min3)
        {
            if (has (5)) return n + (b7 ? "7sus4" : "sus4");
            if (has (2)) return n + "sus2";
            return n + "5";
        }

        juce::String q = min3 ? "m" : "";

        if (M7)        q += (min3 ? "Maj" : "maj") + juce::String (nine ? "9" : "7");
        else if (b7)   q += nine ? "9" : "7";
        else if (nine) q += min3 ? "(add9)" : "add9";

        if (flat9 && (b7 || M7)) q += "(b9)";
        if (has (9) && ! b7 && ! M7 && ! dim7) q += "6";

        return n + q;
    }

    juce::String Chord::name() const { return chordName (root, intervals); }

    std::vector<int> Chord::pitchClasses() const
    {
        std::vector<int> r;
        for (auto i : intervals) r.push_back ((root + i) % 12);
        return r;
    }

    juce::String romanNumeral (const Chord& c, int keyRoot)
    {
        static const char* up[] = { "I", "bII", "II", "bIII", "III", "IV", "#IV", "V", "bVI", "VI", "bVII", "VII" };
        auto rel = ((c.root - keyRoot) % 12 + 12) % 12;
        juce::String r = up[rel];
        auto s = pcSet (c.intervals);

        if (s.count (3) && ! s.count (4))
        {
            // minúsculas manteniendo alteraciones
            r = r.toLowerCase();
            if (s.count (6) && ! s.count (7)) r += juce::String (juce::CharPointer_UTF8 ("\xc2\xb0"));
        }
        return r;
    }

    Chord buildDiatonic (int keyRoot, int mode, int degree, int numNotes)
    {
        const auto& sc = scaleFor (mode);
        Chord c;
        c.degree = degree;
        c.root = (keyRoot + sc[(size_t) degree]) % 12;

        for (int k = 0; k < numNotes; ++k)
        {
            int idx = degree + 2 * k;
            int abs = sc[(size_t) (idx % 7)] + 12 * (idx / 7);
            c.intervals.push_back (abs - sc[(size_t) degree]);
        }
        return c;
    }

    int notesForComplexity (int complexity, int genre, int degree, juce::Random& rng)
    {
        switch (complexity)
        {
            case 1: return 3;
            case 2: return 4;
            case 3: return 5;
            default: break;
        }

        // Auto: cada género tiene su color
        switch (genre)
        {
            case 0:  return rng.nextFloat() < 0.15f ? 4 : 3;                   // Pop
            case 1:  return rng.nextFloat() < 0.6f ? 5 : 4;                    // R&B
            case 2:  return rng.nextFloat() < 0.3f ? 4 : 3;                    // Trap
            case 3:  return rng.nextFloat() < 0.5f ? 5 : 4;                    // Lo-fi
            case 4:  return degree == 4 ? 4 : (rng.nextBool() ? 5 : 4);        // Jazz
            case 5:  return 3;                                                 // Reggaeton
            default: return 3;                                                 // Rock
        }
    }

    //==============================================================================
    using Tpl = std::array<int, 4>;

    static const std::vector<Tpl>& templatesFor (int genre, bool minor)
    {
        // Grados 0..6 (I=0). En menor se aplican sobre la escala menor.
        static const std::vector<std::vector<Tpl>> majorT {
            { {0,4,5,3}, {5,3,0,4}, {0,5,3,4}, {0,3,0,4}, {3,0,4,5} },          // Pop
            { {3,2,1,0}, {1,4,0,5}, {0,2,3,4}, {3,4,2,5}, {1,2,3,4} },          // R&B
            { {0,5,3,4}, {5,3,0,4}, {5,4,3,4} },                                // Trap
            { {1,4,0,5}, {3,2,1,4}, {0,5,1,4}, {3,4,2,5} },                     // Lo-fi
            { {1,4,0,0}, {0,5,1,4}, {2,5,1,4}, {3,6,2,5} },                     // Jazz
            { {0,4,5,3}, {5,3,0,4}, {3,4,5,5} },                                // Reggaeton
            { {0,3,4,3}, {0,4,5,3}, {0,3,0,4}, {3,0,4,4} }                      // Rock
        };

        static const std::vector<std::vector<Tpl>> minorT {
            { {0,5,2,6}, {0,6,5,6}, {5,6,0,0}, {0,3,5,4} },                     // Pop
            { {0,3,6,2}, {5,3,0,4}, {1,4,0,5}, {3,4,2,5} },                     // R&B
            { {0,5,6,5}, {0,3,5,4}, {0,6,5,6}, {0,0,5,6}, {0,1,0,5} },          // Trap
            { {3,4,0,5}, {0,3,6,2}, {5,6,0,3}, {1,4,0,0} },                     // Lo-fi
            { {1,4,0,0}, {0,3,1,4}, {5,1,4,0} },                                // Jazz
            { {0,5,2,6}, {0,3,6,2}, {5,3,0,6}, {0,6,5,6} },                     // Reggaeton
            { {0,5,6,0}, {0,6,5,6}, {0,3,6,0} }                                 // Rock
        };

        auto g = (size_t) juce::jlimit (0, 6, genre);
        return minor ? minorT[g] : majorT[g];
    }

    std::array<int, 8> generateDegrees (int genre, int mode, juce::Random& rng)
    {
        const auto& t = templatesFor (genre, modeIsMinor (mode));
        auto a = t[(size_t) rng.nextInt ((int) t.size())];
        auto b = t[(size_t) rng.nextInt ((int) t.size())];

        // Variación en la segunda frase para que no suene a copia exacta
        if (b == a)
        {
            if (rng.nextBool()) std::swap (b[2], b[3]);
            else b[3] = (a[3] == 4 ? 3 : 4);
        }

        return { a[0], a[1], a[2], a[3], b[0], b[1], b[2], b[3] };
    }

    int randomDegree (int genre, int mode, int avoid, juce::Random& rng)
    {
        const auto& t = templatesFor (genre, modeIsMinor (mode));
        std::vector<int> pool;
        for (auto& tp : t) for (auto d : tp) if (d != avoid) pool.push_back (d);
        if (pool.empty()) return (avoid + 3) % 7;
        return pool[(size_t) rng.nextInt ((int) pool.size())];
    }

    //==============================================================================
    static float voicingCost (const std::vector<int>& cand, const std::vector<int>& prev)
    {
        float cost = 0.0f;
        for (auto n : cand)
        {
            int best = 128;
            for (auto p : prev) best = std::min (best, std::abs (n - p));
            cost += (float) best;
        }

        auto mean = [] (const std::vector<int>& v) { float s = 0; for (auto x : v) s += (float) x; return s / (float) v.size(); };
        cost += 0.5f * std::abs (mean (cand) - mean (prev));
        return cost;
    }

    std::vector<VoicedChord> voiceProgression (const std::vector<Chord>& chords, const VoicingOptions& opts)
    {
        std::vector<VoicedChord> out;
        std::vector<int> prev;
        const int centre = 60 + 12 * opts.octave;

        for (auto& c : chords)
        {
            VoicedChord v;
            if (c.intervals.empty()) { out.push_back (v); continue; }

            // Posición fundamental alrededor del centro
            int rootMidi = centre - 12 + c.root;
            if (rootMidi < centre - 7) rootMidi += 12;

            std::vector<int> base;
            for (auto i : c.intervals) base.push_back (rootMidi + i);
            std::sort (base.begin(), base.end());

            std::vector<int> chosen = base;

            if (opts.voiceLeading && ! prev.empty())
            {
                float bestCost = 1e9f;
                for (int inv = 0; inv < (int) base.size(); ++inv)
                {
                    std::vector<int> cand = base;
                    for (int k = 0; k < inv; ++k) cand[(size_t) k] += 12;
                    std::sort (cand.begin(), cand.end());

                    for (int shift : { -12, 0, 12 })
                    {
                        std::vector<int> s = cand;
                        for (auto& n : s) n += shift;
                        if (s.front() < centre - 14 || s.back() > centre + 22) continue;
                        auto cst = voicingCost (s, prev);
                        if (cst < bestCost) { bestCost = cst; chosen = s; }
                    }
                }
            }

            prev = chosen;

            if (opts.open && chosen.size() >= 3)
            {
                chosen[1] += 12;
                std::sort (chosen.begin(), chosen.end());
            }

            v.notes = chosen;
            if (opts.bass)
            {
                v.bass = 36 + 12 * opts.octave + c.root;
                while (v.bass >= v.notes.front() - 7) v.bass -= 12;
                v.bass = juce::jlimit (21, 127, v.bass);
            }

            out.push_back (v);
        }

        return out;
    }
}
