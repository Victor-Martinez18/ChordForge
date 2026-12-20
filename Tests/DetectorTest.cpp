// Prueba del detector: sintetiza una progresión conocida, la guarda como WAV y la analiza.
#include <juce_audio_formats/juce_audio_formats.h>
#include "../Source/ChordDetector.h"
#include "../Source/MusicTheory.h"
#include <iostream>

struct Ch { int root; std::vector<int> iv; };

static void render (std::vector<float>& out, double sr, const Ch& c, double secs, juce::Random& rng)
{
    const int n = (int) (secs * sr);
    const size_t start = out.size();
    out.resize (start + (size_t) n, 0.0f);

    std::vector<int> notes;
    for (auto i : c.iv) notes.push_back (60 + c.root + i - (c.root > 6 ? 12 : 0));
    notes.push_back (36 + c.root);                                 // bajo

    for (auto note : notes)
    {
        const double f = 440.0 * std::pow (2.0, (note - 69) / 12.0);
        const double ph = rng.nextDouble();
        for (int i = 0; i < n; ++i)
        {
            const double t = i / sr;
            double s = 0;
            for (int h = 1; h <= 8; ++h) s += std::sin (juce::MathConstants<double>::twoPi * (f * h * t + ph)) / (h * 1.3);
            const double env = std::min (1.0, t * 40.0) * std::exp (-t * 0.6);
            out[start + (size_t) i] += (float) (0.06 * s * env);
        }
    }
    for (int i = 0; i < n; ++i) out[start + (size_t) i] += (rng.nextFloat() - 0.5f) * 0.01f;
}

static int runCase (const char* label, const std::vector<Ch>& prog, double secsEach)
{
    const double sr = 44100.0;
    juce::Random rng (42);
    std::vector<float> audio;
    for (int rep = 0; rep < 2; ++rep)
        for (auto& c : prog) render (audio, sr, c, secsEach, rng);

    // Escribir WAV para probar también la ruta de lectura de archivos
    auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (juce::String (label) + ".wav");
    f.deleteFile();
    {
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::OutputStream> os (new juce::FileOutputStream (f));
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), sr, 1, 16, {}, 0));
        if (w) os.release();
        const float* ch[] = { audio.data() };
        w->writeFromAudioSampleBuffer (juce::AudioBuffer<float> (const_cast<float**> (ch), 1, (int) audio.size()), 0, (int) audio.size());
    }

    auto r = ChordDetector::analyseFile (f);
    std::cout << "\n== " << label << " ==  ok=" << r.ok << "  tonalidad: " << r.keyName << "\n";
    for (auto& c : r.chords) std::cout << "  " << c.start << "-" << c.end << "  " << c.name << "\n";

    // Comparar con lo esperado
    auto got = r.collapsed();
    int correct = 0, total = 0;
    for (int rep = 0; rep < 2; ++rep)
        for (size_t i = 0; i < prog.size(); ++i)
        {
            const double mid = (rep * (double) prog.size() + (double) i + 0.5) * secsEach;
            const auto expected = mt::chordName (prog[i].root, prog[i].iv);
            for (auto& g : r.chords)
                if (mid >= g.start && mid < g.end) { correct += (g.name == expected); break; }
            ++total;
        }
    std::cout << "  acierto en el centro de cada acorde: " << correct << "/" << total << "\n";
    return correct == total ? 0 : 1;
}

int main()
{
    int fails = 0;
    fails += runCase ("pop_C", { { 0, {0,4,7} }, { 9, {0,3,7} }, { 5, {0,4,7} }, { 7, {0,4,7,10} } }, 2.0);
    fails += runCase ("minor_E", { { 4, {0,3,7} }, { 0, {0,4,7} }, { 7, {0,4,7} }, { 2, {0,4,7} } }, 1.5);
    fails += runCase ("jazz_Bb", { { 0, {0,3,7,10} }, { 5, {0,4,7,10} }, { 10, {0,4,7,11} }, { 3, {0,4,7,11} } }, 2.0);

    // Generador
    juce::Random rng (7);
    for (int g = 0; g < 7; ++g)
    {
        auto d = mt::generateDegrees (g, g % 2 ? 1 : 0, rng);
        std::vector<mt::Chord> cs;
        for (auto deg : d) cs.push_back (mt::buildDiatonic (9, g % 2 ? 1 : 0, deg, mt::notesForComplexity (0, g, deg, rng)));
        auto v = mt::voiceProgression (cs, {});
        std::cout << mt::genreNames()[g] << (g % 2 ? " (A menor): " : " (A mayor): ");
        for (size_t i = 0; i < cs.size(); ++i) std::cout << cs[i].name() << "[" << mt::romanNumeral (cs[i], 9) << "] ";
        std::cout << "\n";
    }

    std::cout << (fails == 0 ? "\nTODAS LAS PRUEBAS OK\n" : "\nHAY FALLOS\n");
    return fails;
}
