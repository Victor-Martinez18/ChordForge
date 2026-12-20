#include "ChordDetector.h"
#include "MusicTheory.h"
#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <cmath>

namespace
{
    struct Quality
    {
        std::vector<int> intervals;
        std::vector<float> weights;
        float bias;
    };

    const std::vector<Quality>& qualities()
    {
        static const std::vector<Quality> q {
            { { 0, 4, 7 },     { 1.0f, 1.0f, 0.8f },       1.00f },  // mayor
            { { 0, 3, 7 },     { 1.0f, 1.0f, 0.8f },       1.00f },  // menor
            { { 0, 4, 7, 10 }, { 1.0f, 1.0f, 0.8f, 0.8f }, 0.96f },  // 7
            { { 0, 4, 7, 11 }, { 1.0f, 1.0f, 0.8f, 0.8f }, 0.96f },  // maj7
            { { 0, 3, 7, 10 }, { 1.0f, 1.0f, 0.8f, 0.8f }, 0.96f },  // m7
            { { 0, 3, 6 },     { 1.0f, 1.0f, 0.9f },       0.88f },  // dim
            { { 0, 5, 7 },     { 1.0f, 0.9f, 0.8f },       0.85f },  // sus4
        };
        return q;
    }

    using Chroma = std::array<float, 12>;

    float cosine (const Chroma& a, const Chroma& b)
    {
        float d = 0, na = 0, nb = 0;
        for (size_t i = 0; i < 12; ++i) { d += a[i] * b[i]; na += a[i] * a[i]; nb += b[i] * b[i]; }
        if (na <= 1e-12f || nb <= 1e-12f) return 0.0f;
        return d / std::sqrt (na * nb);
    }

    void normaliseMax (Chroma& c)
    {
        float m = *std::max_element (c.begin(), c.end());
        if (m > 1e-9f) for (auto& x : c) x /= m;
    }

    float pearson (const Chroma& a, const float* b)
    {
        float ma = 0, mb = 0;
        for (size_t i = 0; i < 12; ++i) { ma += a[i]; mb += b[i]; }
        ma /= 12; mb /= 12;
        float num = 0, da = 0, db = 0;
        for (size_t i = 0; i < 12; ++i)
        {
            num += (a[i] - ma) * (b[i] - mb);
            da  += (a[i] - ma) * (a[i] - ma);
            db  += (b[i] - mb) * (b[i] - mb);
        }
        return (da > 0 && db > 0) ? num / std::sqrt (da * db) : 0.0f;
    }
}

//==============================================================================
std::vector<DetectedChord> DetectionResult::collapsed() const
{
    std::vector<DetectedChord> out;
    for (auto& c : chords)
    {
        if (c.root < 0) continue;
        if (! out.empty() && out.back().name == c.name) { out.back().end = c.end; continue; }
        out.push_back (c);
    }
    return out;
}

//==============================================================================
DetectionResult ChordDetector::analyseFile (const juce::File& file, ProgressFn progress)
{
    DetectionResult res;
    res.fileName = file.getFileName();

    juce::AudioFormatManager fm;
    fm.registerBasicFormats();

    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
    if (reader == nullptr)
    {
        res.error = juce::String::fromUTF8 ("No se pudo leer el archivo (formatos: WAV, AIFF, FLAC, OGG, MP3).");
        return res;
    }

    const double sr = reader->sampleRate;
    const auto total = (juce::int64) std::min ((double) reader->lengthInSamples, maxSeconds * sr);
    if (sr <= 0 || total <= 0) { res.error = juce::String::fromUTF8 ("El archivo está vacío."); return res; }

    std::vector<float> mono ((size_t) total, 0.0f);
    const int chunk = 1 << 16;
    const int numCh = (int) std::max (1u, reader->numChannels);
    juce::AudioBuffer<float> buf (numCh, chunk);

    for (juce::int64 pos = 0; pos < total; pos += chunk)
    {
        const int n = (int) std::min ((juce::int64) chunk, total - pos);
        buf.clear();
        reader->read (&buf, 0, n, pos, true, true);

        for (int ch = 0; ch < numCh; ++ch)
        {
            auto* d = buf.getReadPointer (ch);
            for (int i = 0; i < n; ++i) mono[(size_t) (pos + i)] += d[i] / (float) numCh;
        }

        if (progress && ! progress (0.3f * (float) pos / (float) total)) { res.error = juce::String::fromUTF8 ("Cancelado"); return res; }
    }

    auto r = analyseSamples (std::move (mono), sr, [&] (float p) { return progress ? progress (0.3f + 0.7f * p) : true; });
    r.fileName = res.fileName;
    return r;
}

//==============================================================================
DetectionResult ChordDetector::analyseSamples (std::vector<float> mono, double sampleRate, ProgressFn progress)
{
    DetectionResult res;
    const double targetSr = 11025.0;
    res.duration = (double) mono.size() / sampleRate;

    // --- 1. Filtro anti-alias + remuestreo ----------------------------------
    std::vector<float> x;
    if (sampleRate > targetSr * 1.05)
    {
        for (int pass = 0; pass < 2; ++pass)
        {
            juce::IIRFilter f;
            f.setCoefficients (juce::IIRCoefficients::makeLowPass (sampleRate, 4500.0));
            f.processSamples (mono.data(), (int) mono.size());
        }

        const double ratio = sampleRate / targetSr;
        const int outN = (int) ((double) mono.size() / ratio) - 4;
        if (outN <= 0) { res.error = juce::String::fromUTF8 ("Audio demasiado corto."); return res; }
        x.resize ((size_t) outN);
        juce::LagrangeInterpolator interp;
        interp.process (ratio, mono.data(), x.data(), outN);
    }
    else
    {
        x = std::move (mono);
    }

    const double sr = sampleRate > targetSr * 1.05 ? targetSr : sampleRate;

    // --- 2. Cromagrama ------------------------------------------------------
    constexpr int order = 12, N = 1 << order, hop = 1024;
    if ((int) x.size() < N * 2) { res.error = juce::String::fromUTF8 ("Audio demasiado corto (mínimo ~1 segundo)."); return res; }

    const int T = ((int) x.size() - N) / hop + 1;
    const double hopSec = hop / sr;

    juce::dsp::FFT fft (order);
    std::vector<float> window ((size_t) N), fbuf ((size_t) N * 2);
    for (int i = 0; i < N; ++i) window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) (N - 1));

    std::vector<Chroma> chroma ((size_t) T), bass ((size_t) T);
    std::vector<float> rms ((size_t) T);

    const int kMin = (int) std::floor (30.0 * N / sr), kMax = std::min (N / 2 - 2, (int) std::ceil (2100.0 * N / sr));

    for (int t = 0; t < T; ++t)
    {
        const float* src = x.data() + (size_t) t * hop;
        float e = 0;
        for (int i = 0; i < N; ++i) { fbuf[(size_t) i] = src[i] * window[(size_t) i]; e += src[i] * src[i]; }
        std::fill (fbuf.begin() + N, fbuf.end(), 0.0f);
        rms[(size_t) t] = std::sqrt (e / (float) N);

        fft.performFrequencyOnlyForwardTransform (fbuf.data(), true);

        float fmax = 0;
        for (int k = kMin; k <= kMax; ++k) fmax = std::max (fmax, fbuf[(size_t) k]);

        Chroma c {}, b {};
        if (fmax > 0)
        {
            for (int k = std::max (1, kMin); k <= kMax; ++k)
            {
                const float a = fbuf[(size_t) k - 1], m = fbuf[(size_t) k], z = fbuf[(size_t) k + 1];
                if (! (m > a && m >= z && m > 0.02f * fmax)) continue;

                const float denom = a - 2 * m + z;
                const float p = std::abs (denom) > 1e-12f ? 0.5f * (a - z) / denom : 0.0f;
                const double f = ((double) k + p) * sr / N;
                if (f < 30.0) continue;

                const double midi = 69.0 + 12.0 * std::log2 (f / 440.0);
                const double nearest = std::round (midi);
                const double dev = std::abs (midi - nearest);
                if (dev > 0.4) continue;

                const int pc = ((int) nearest % 12 + 12) % 12;
                const float w = m * (float) (1.0 - dev);

                if (f >= 55.0 && f <= 2000.0) c[(size_t) pc] += w;
                if (f <= 220.0)               b[(size_t) pc] += w;
            }
        }

        normaliseMax (c);
        normaliseMax (b);
        chroma[(size_t) t] = c;
        bass[(size_t) t] = b;

        if (progress && (t % 64) == 0 && ! progress (0.8f * (float) t / (float) T)) { res.error = juce::String::fromUTF8 ("Cancelado"); return res; }
    }

    // --- Silencio + suavizado ------------------------------------------------
    const float maxRms = *std::max_element (rms.begin(), rms.end());
    std::vector<bool> silent ((size_t) T);
    for (int t = 0; t < T; ++t) silent[(size_t) t] = rms[(size_t) t] < std::max (1e-4f, 0.03f * maxRms);

    auto smooth = [T] (const std::vector<Chroma>& in, int half)
    {
        std::vector<Chroma> out ((size_t) T);
        for (int t = 0; t < T; ++t)
        {
            Chroma acc {};
            int n = 0;
            for (int j = std::max (0, t - half); j <= std::min (T - 1, t + half); ++j, ++n)
                for (size_t i = 0; i < 12; ++i) acc[i] += in[(size_t) j][i];
            for (auto& v : acc) v /= (float) n;
            out[(size_t) t] = acc;
        }
        return out;
    };

    auto sc = smooth (chroma, 3);
    auto sb = smooth (bass, 3);

    // --- 3. Plantillas ---------------------------------------------------------
    const auto& Q = qualities();
    const int numQ = (int) Q.size();
    const int S = 12 * numQ + 1;           // último estado = sin acorde
    const int NO_CHORD = S - 1;

    std::vector<Chroma> templ ((size_t) S - 1);
    for (int q = 0; q < numQ; ++q)
        for (int r = 0; r < 12; ++r)
        {
            Chroma tp {};
            for (size_t i = 0; i < Q[(size_t) q].intervals.size(); ++i)
                tp[(size_t) ((r + Q[(size_t) q].intervals[i]) % 12)] = Q[(size_t) q].weights[i];
            templ[(size_t) (q * 12 + r)] = tp;
        }

    // --- 4. Viterbi -----------------------------------------------------------
    const float beta = 14.0f, switchPenalty = 4.0f;
    std::vector<float> prevScore ((size_t) S, 0.0f), curScore ((size_t) S);
    std::vector<std::vector<short>> back ((size_t) T, std::vector<short> ((size_t) S));

    auto emission = [&] (int t, int s) -> float
    {
        if (s == NO_CHORD) return beta * (silent[(size_t) t] ? 1.0f : 0.35f);
        if (silent[(size_t) t]) return 0.0f;
        const int q = s / 12, r = s % 12;
        float v = cosine (sc[(size_t) t], templ[(size_t) s]) * Q[(size_t) q].bias;
        v += 0.12f * sb[(size_t) t][(size_t) r];
        return beta * v;
    };

    for (int s = 0; s < S; ++s) prevScore[(size_t) s] = emission (0, s);

    for (int t = 1; t < T; ++t)
    {
        int bestPrev = 0;
        for (int s = 1; s < S; ++s) if (prevScore[(size_t) s] > prevScore[(size_t) bestPrev]) bestPrev = s;
        const float bestSwitch = prevScore[(size_t) bestPrev] - switchPenalty;

        for (int s = 0; s < S; ++s)
        {
            const float stay = prevScore[(size_t) s];
            if (stay >= bestSwitch) { curScore[(size_t) s] = stay; back[(size_t) t][(size_t) s] = (short) s; }
            else                    { curScore[(size_t) s] = bestSwitch; back[(size_t) t][(size_t) s] = (short) bestPrev; }
            curScore[(size_t) s] += emission (t, s);
        }

        std::swap (prevScore, curScore);

        if (progress && (t % 256) == 0 && ! progress (0.8f + 0.15f * (float) t / (float) T)) { res.error = juce::String::fromUTF8 ("Cancelado"); return res; }
    }

    std::vector<int> path ((size_t) T);
    path[(size_t) T - 1] = (int) (std::max_element (prevScore.begin(), prevScore.end()) - prevScore.begin());
    for (int t = T - 1; t > 0; --t) path[(size_t) t - 1] = back[(size_t) t][(size_t) path[(size_t) t]];

    // --- Segmentos --------------------------------------------------------------
    struct Seg { int state; int a, b; };
    std::vector<Seg> segs;
    for (int t = 0; t < T; ++t)
    {
        if (segs.empty() || segs.back().state != path[(size_t) t]) segs.push_back ({ path[(size_t) t], t, t + 1 });
        else segs.back().b = t + 1;
    }

    // Fusionar segmentos muy cortos (< 0.35 s) con el anterior
    const int minFrames = std::max (1, (int) std::ceil (0.35 / hopSec));
    std::vector<Seg> merged;
    for (auto& s : segs)
    {
        if (! merged.empty() && (s.b - s.a < minFrames || merged.back().state == s.state)) merged.back().b = s.b;
        else merged.push_back (s);
    }

    for (auto& s : merged)
    {
        DetectedChord dc;
        dc.start = s.a * hopSec;
        dc.end = std::min (res.duration, s.b * hopSec + (double) N / sr * 0.5);
        if (s.state != NO_CHORD)
        {
            dc.root = s.state % 12;
            dc.intervals = Q[(size_t) (s.state / 12)].intervals;
            dc.name = mt::chordName (dc.root, dc.intervals);
        }
        else
        {
            dc.name = "N.C.";
        }
        res.chords.push_back (dc);
    }

    // --- 5. Tonalidad ---------------------------------------------------------
    static const float majP[12] = { 6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f, 2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f };
    static const float minP[12] = { 6.33f, 2.68f, 3.52f, 5.38f, 2.60f, 3.53f, 2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f };

    Chroma total {};
    for (int t = 0; t < T; ++t)
        if (! silent[(size_t) t])
            for (size_t i = 0; i < 12; ++i) total[i] += sc[(size_t) t][i];

    float best = -2.0f;
    for (int k = 0; k < 12; ++k)
        for (int m = 0; m < 2; ++m)
        {
            float prof[12];
            for (int i = 0; i < 12; ++i) prof[(i + k) % 12] = (m == 0 ? majP : minP)[i];
            auto r = pearson (total, prof);
            if (r > best) { best = r; res.keyRoot = k; res.keyMinor = (m == 1); }
        }

    // Desempate mayor / relativa menor: ¿qué acorde de tónica pesa más (duración + inicio/final)?
    {
        const int majRoot = res.keyMinor ? (res.keyRoot + 3) % 12 : res.keyRoot;
        const int minRoot = (majRoot + 9) % 12;
        double wMaj = 0, wMin = 0;
        auto list = res.collapsed();
        for (size_t i = 0; i < list.size(); ++i)
        {
            const auto& c = list[i];
            const double w = (c.end - c.start) * ((i == 0 || i + 1 == list.size()) ? 2.0 : 1.0);
            const bool minorQ = mt::chordIsMinor (c.intervals);
            if (c.root == majRoot && ! minorQ) wMaj += w;
            if (c.root == minRoot && minorQ)   wMin += w;
        }
        if (wMaj > 1.2 * wMin)      { res.keyRoot = majRoot; res.keyMinor = false; }
        else if (wMin > 1.2 * wMaj) { res.keyRoot = minRoot; res.keyMinor = true; }
    }

    res.keyName = mt::noteNames()[res.keyRoot] + (res.keyMinor ? " menor" : " mayor");
    res.ok = true;
    if (progress) progress (1.0f);
    return res;
}
