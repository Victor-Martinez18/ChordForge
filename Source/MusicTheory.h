#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <vector>

namespace mt
{
    const juce::StringArray& noteNames();
    const juce::StringArray& modeNames();
    const juce::StringArray& genreNames();
    const juce::StringArray& complexityNames();
    const juce::StringArray& styleNames();
    const juce::StringArray& soundNames();

    /** Intervalos de la escala para un modo (0 Mayor, 1 Menor, 2 Dórico, 3 Menor armónica, 4 Mixolidio). */
    const std::array<int, 7>& scaleFor (int mode);
    bool modeIsMinor (int mode);

    struct Chord
    {
        int root = 0;                  // clase de altura 0..11
        std::vector<int> intervals;    // semitonos desde la raíz (incluye 0), ascendentes
        int degree = -1;               // grado diatónico 0..6, o -1 si viene del detector
        bool locked = false;

        juce::String name() const;
        std::vector<int> pitchClasses() const;
    };

    juce::String chordName (int root, const std::vector<int>& intervals);
    juce::String romanNumeral (const Chord& c, int keyRoot);
    bool chordIsMinor (const std::vector<int>& intervals);

    /** Construye un acorde diatónico apilando terceras. numNotes: 3 tríada, 4 séptima, 5 novena. */
    Chord buildDiatonic (int keyRoot, int mode, int degree, int numNotes);

    /** Número de notas a usar según el selector de complejidad (0 = auto según género). */
    int notesForComplexity (int complexity, int genre, int degree, juce::Random& rng);

    /** Devuelve 8 grados (dos frases de 4 compases) según el género y el modo. */
    std::array<int, 8> generateDegrees (int genre, int mode, juce::Random& rng);

    /** Escoge un grado alternativo para regenerar un único compás. */
    int randomDegree (int genre, int mode, int avoid, juce::Random& rng);

    struct VoicingOptions
    {
        int octave = 0;            // -2..2
        bool voiceLeading = true;
        bool open = false;
        bool bass = true;
    };

    struct VoicedChord
    {
        std::vector<int> notes;    // notas MIDI de la mano derecha
        int bass = -1;             // nota MIDI del bajo o -1
    };

    std::vector<VoicedChord> voiceProgression (const std::vector<Chord>& chords, const VoicingOptions& opts);
}
