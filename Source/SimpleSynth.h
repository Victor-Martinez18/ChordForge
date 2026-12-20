#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <cmath>

/** Sintetizador interno sencillo para escuchar los acordes dentro del plugin. */
struct ChordSound : public juce::SynthesiserSound
{
    bool appliesToNote (int) override    { return true; }
    bool appliesToChannel (int) override { return true; }
};

class ChordVoice : public juce::SynthesiserVoice
{
public:
    explicit ChordVoice (std::atomic<int>& presetRef) : preset (presetRef) {}

    bool canPlaySound (juce::SynthesiserSound* s) override { return dynamic_cast<ChordSound*> (s) != nullptr; }

    void startNote (int note, float velocity, juce::SynthesiserSound*, int) override
    {
        currentPreset = preset.load();
        freq = juce::MidiMessage::getMidiNoteInHertz (note);
        level = 0.13f * velocity;
        phase1 = phase2 = phase3 = 0.0;
        lp = 0.0f;
        time = 0.0;

        juce::ADSR::Parameters p;
        switch (currentPreset)
        {
            case 1:  p = { 0.35f, 0.6f, 0.85f, 1.2f }; break;   // Pad
            case 2:  p = { 0.004f, 1.6f, 0.25f, 0.5f }; break;  // Piano eléctrico
            default: p = { 0.01f, 0.35f, 0.7f, 0.35f }; break;  // 80s Synth
        }
        adsr.setSampleRate (getSampleRate());
        adsr.setParameters (p);
        adsr.noteOn();
    }

    void stopNote (float, bool allowTailOff) override
    {
        if (allowTailOff) adsr.noteOff();
        else { adsr.reset(); clearCurrentNote(); }
    }

    void pitchWheelMoved (int) override {}
    void controllerMoved (int, int) override {}

    void renderNextBlock (juce::AudioBuffer<float>& out, int start, int num) override
    {
        if (! isVoiceActive()) return;

        const double sr = getSampleRate();
        const double inc = freq / sr;
        const double det = std::pow (2.0, 7.0 / 1200.0);
        const float cutoff = currentPreset == 1 ? 1400.0f : 3200.0f;
        const float a = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * cutoff / (float) sr);

        for (int i = 0; i < num; ++i)
        {
            float s = 0.0f;

            if (currentPreset == 2)
            {
                // "Piano eléctrico": seno + armónicos con caída rápida del brillo
                const float bright = (float) std::exp (-time * 3.0);
                s = (float) (std::sin (juce::MathConstants<double>::twoPi * phase1)
                           + 0.5 * bright * std::sin (juce::MathConstants<double>::twoPi * phase1 * 2.0)
                           + 0.25 * bright * std::sin (juce::MathConstants<double>::twoPi * phase1 * 3.0));
                s *= 0.8f;
            }
            else
            {
                // Dos sierras desafinadas + sub (estilo 80s / pad)
                const float saw1 = (float) (2.0 * phase1 - 1.0);
                const float saw2 = (float) (2.0 * phase2 - 1.0);
                const float sub  = (float) std::sin (juce::MathConstants<double>::twoPi * phase3);
                s = 0.5f * (saw1 + saw2) + 0.3f * sub;
                lp += a * (s - lp);
                s = lp;
            }

            phase1 += inc;            if (phase1 >= 1.0) phase1 -= 1.0;
            phase2 += inc * det;      if (phase2 >= 1.0) phase2 -= 1.0;
            phase3 += inc * 0.5;      if (phase3 >= 1.0) phase3 -= 1.0;
            time += 1.0 / sr;

            const float env = adsr.getNextSample();
            const float v = s * env * level;

            for (int ch = 0; ch < out.getNumChannels(); ++ch)
                out.addSample (ch, start + i, v);

            if (! adsr.isActive()) { clearCurrentNote(); break; }
        }
    }

private:
    std::atomic<int>& preset;
    int currentPreset = 0;
    juce::ADSR adsr;
    double freq = 440.0, phase1 = 0, phase2 = 0, phase3 = 0, time = 0;
    float level = 0.0f, lp = 0.0f;
};
