#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "MusicTheory.h"
#include "ChordDetector.h"
#include "SimpleSynth.h"

class ChordForgeProcessor : public juce::AudioProcessor,
                            public juce::ChangeBroadcaster,
                            private juce::AudioProcessorValueTreeState::Listener,
                            private juce::Timer
{
public:
    ChordForgeProcessor();
    ~ChordForgeProcessor() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 1.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    //==============================================================================
    // API para la interfaz (hilo de mensajes)
    juce::AudioProcessorValueTreeState apvts;

    void generate();
    void regenerateBar (int bar);
    void toggleLock (int bar);
    void previewBar (int bar);
    void setInternalPlaying (bool shouldPlay);
    bool isPlaying() const { return playingNow.load(); }
    double getCurrentBeat() const { return currentBeat.load(); }

    int getNumBars() const;
    int getKeyRoot() const;
    int getMode() const;
    const std::vector<mt::Chord>& getChords() const { return chords; }
    const std::vector<mt::VoicedChord>& getVoiced() const { return voiced; }
    juce::MidiMessageSequence buildSequence() const;   // marcas de tiempo en negras (beats)

    juce::File writeMidiToTemp();
    bool writeMidi (const juce::File& file);
    juce::String suggestedMidiName() const;

    void importDetection (const DetectionResult& r, bool setKey);
    DetectionResult lastDetection;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    void parameterChanged (const juce::String& id, float) override;
    void timerCallback() override;
    void rebuild();
    float paramValue (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    std::vector<mt::Chord> chords;          // siempre 8
    std::vector<mt::VoicedChord> voiced;
    int lastKeyRoot = 0;
    juce::uint32 humanSeed = 1234;
    juce::Random rng;
    std::atomic<bool> needsRebuild { false };

    // Compartido con el hilo de audio
    juce::SpinLock seqLock;
    juce::MidiMessageSequence playSeq;
    double loopBeats = 16.0;
    std::vector<int> previewNotes;

    std::atomic<bool> internalPlaying { false }, playingNow { false };
    std::atomic<double> currentBeat { -1.0 };
    std::atomic<int> previewRequest { -1 };
    std::atomic<int> synthPreset { 0 };

    // Solo hilo de audio
    double internalPpq = 0.0, lastBlockEnd = -1.0;
    bool wasPlaying = false;
    std::array<bool, 128> seqActive {};
    std::vector<int> activePreview;
    juce::int64 previewSamplesLeft = 0;
    double sr = 44100.0;

    juce::Synthesiser synth;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChordForgeProcessor)
};
