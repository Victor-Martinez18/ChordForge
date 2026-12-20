#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

//==============================================================================
class ForgeLookAndFeel : public juce::LookAndFeel_V4
{
public:
    ForgeLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int h) override;
};

//==============================================================================
class PianoRoll : public juce::Component
{
public:
    explicit PianoRoll (ChordForgeProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }
    void mouseEnter (const juce::MouseEvent&) override { setMouseCursor (juce::MouseCursor::DraggingHandCursor); }

private:
    ChordForgeProcessor& proc;
    bool dragging = false;
};

//==============================================================================
class ChordCard : public juce::Component
{
public:
    ChordCard (ChordForgeProcessor& p, int index);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void refresh();

private:
    ChordForgeProcessor& proc;
    int bar;
    juce::TextButton lockBtn, regenBtn;
};

//==============================================================================
class ChordForgeEditor : public juce::AudioProcessorEditor,
                         public juce::DragAndDropContainer,
                         public juce::FileDragAndDropTarget,
                         private juce::ChangeListener,
                         private juce::Timer
{
public:
    explicit ChordForgeEditor (ChordForgeProcessor&);
    ~ChordForgeEditor() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropHover = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override              { dropHover = false; repaint(); }
    void filesDropped (const juce::StringArray& files, int, int) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void startDetection (const juce::File& f);
    void showDetection (const DetectionResult& r);
    void refreshAll();
    juce::Rectangle<int> dropZoneBounds() const;

    ChordForgeProcessor& proc;
    ForgeLookAndFeel lnf;

    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;

    juce::ComboBox genreBox, soundBox, keyBox, modeBox, complexityBox, styleBox;
    juce::Slider volumeSlider, octaveSlider, humanSlider, tempoSlider;
    juce::ToggleButton voiceLeadBtn { "Voice leading" }, openBtn { "Abierto" }, bassBtn { "Bajo" },
                       followBtn { "Seguir DAW" }, soundOnBtn { "Sonido" };
    juce::TextButton bars4 { "4 COMPASES" }, bars8 { "8 COMPASES" };
    juce::TextButton playBtn, generateBtn { "+  GENERAR" }, saveMidiBtn { "GUARDAR MIDI" };
    juce::TextButton useDetectedBtn { "USAR EN PROGRESION" }, copyBtn { "COPIAR" }, browseBtn { "ABRIR AUDIO..." };
    juce::TextEditor resultText;
    juce::Label keyLabel;

    std::vector<std::unique_ptr<CA>> comboAtt;
    std::vector<std::unique_ptr<SA>> sliderAtt;
    std::vector<std::unique_ptr<BA>> buttonAtt;

    PianoRoll roll;
    juce::OwnedArray<ChordCard> cards;

    // Detección en segundo plano
    class DetectThread;
    std::unique_ptr<DetectThread> detectThread;
    std::atomic<float> detectProgress { -1.0f };
    juce::String detectStatus { "Suelta aqui un audio (WAV, MP3, AIFF, FLAC, OGG)" };
    bool dropHover = false;
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChordForgeEditor)
};
