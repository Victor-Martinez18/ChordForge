#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <functional>
#include <vector>

/**
    Detector de acordes offline:
      1. Mezcla a mono y remuestrea a 11025 Hz
      2. FFT por tramas -> cromagrama (12 clases de altura) + croma de bajos
      3. Comparación con plantillas de acordes (mayor, menor, 7, maj7, m7, dim, sus4)
      4. Suavizado temporal con Viterbi (evita saltos de acorde cada trama)
      5. Estimación de tonalidad con perfiles de Krumhansl-Kessler
*/
struct DetectedChord
{
    double start = 0.0, end = 0.0;  // segundos
    int root = -1;                  // -1 = sin acorde
    std::vector<int> intervals;
    juce::String name;
};

struct DetectionResult
{
    bool ok = false;
    juce::String error;
    juce::String fileName;
    double duration = 0.0;
    int keyRoot = 0;
    bool keyMinor = false;
    juce::String keyName;
    std::vector<DetectedChord> chords;

    /** Secuencia de acordes sin repeticiones consecutivas ni silencios. */
    std::vector<DetectedChord> collapsed() const;
};

class ChordDetector
{
public:
    /** progress recibe 0..1; si devuelve false se cancela. */
    using ProgressFn = std::function<bool (float)>;

    static DetectionResult analyseFile (const juce::File& file, ProgressFn progress = {});
    static DetectionResult analyseSamples (std::vector<float> mono, double sampleRate, ProgressFn progress = {});

    static constexpr double maxSeconds = 900.0;
};
