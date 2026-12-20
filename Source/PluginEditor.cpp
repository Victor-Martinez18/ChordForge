#include "PluginEditor.h"
#include <map>

namespace
{
    juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

    namespace col
    {
        const juce::Colour bgTop    { 0xff1b1033 };
        const juce::Colour bgBottom { 0xff2c1850 };
        const juce::Colour panel    { 0xff3a2a66 };
        const juce::Colour panelHi  { 0xff4a3880 };
        const juce::Colour inset    { 0xff1a1230 };
        const juce::Colour text     { 0xffefe6ff };
        const juce::Colour dim      { 0xffa596cc };
        const juce::Colour pink     { 0xffff7ac6 };
        const juce::Colour yellow   { 0xffffd66b };
        const juce::Colour violet   { 0xff9d7bff };
    }

    juce::Font font (float h, bool bold = false)
    {
        return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain));
    }

    juce::String formatTime (double s)
    {
        const int m = (int) (s / 60.0);
        return juce::String (m) + ":" + juce::String (s - m * 60.0, 1).paddedLeft ('0', 4);
    }

    juce::String noteList (const std::vector<int>& notes)
    {
        juce::StringArray a;
        for (auto n : notes) a.add (juce::MidiMessage::getMidiNoteName (n, true, true, 4));
        return a.joinIntoString (" ");
    }
}

//==============================================================================
ForgeLookAndFeel::ForgeLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, col::inset);
    setColour (juce::ComboBox::textColourId, col::text);
    setColour (juce::ComboBox::outlineColourId, col::panelHi);
    setColour (juce::ComboBox::arrowColourId, col::dim);
    setColour (juce::PopupMenu::backgroundColourId, col::inset);
    setColour (juce::PopupMenu::textColourId, col::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, col::violet.withAlpha (0.5f));
    setColour (juce::TextButton::buttonColourId, col::panelHi);
    setColour (juce::TextButton::buttonOnColourId, col::pink);
    setColour (juce::TextButton::textColourOffId, col::text);
    setColour (juce::TextButton::textColourOnId, col::inset);
    setColour (juce::ToggleButton::textColourId, col::text);
    setColour (juce::ToggleButton::tickColourId, col::pink);
    setColour (juce::Slider::textBoxTextColourId, col::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, col::inset);
    setColour (juce::Slider::trackColourId, col::pink);
    setColour (juce::Slider::backgroundColourId, col::inset);
    setColour (juce::Slider::thumbColourId, col::yellow);
    setColour (juce::TextEditor::backgroundColourId, col::inset);
    setColour (juce::TextEditor::textColourId, col::text);
    setColour (juce::TextEditor::outlineColourId, col::panelHi);
    setColour (juce::Label::textColourId, col::text);
}

void ForgeLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&)
{
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
    auto size = std::min (r.getWidth(), r.getHeight());
    r = r.withSizeKeepingCentre (size, size);

    g.setColour (col::inset);
    g.fillEllipse (r);

    const auto c = r.getCentre();
    const float rad = size * 0.5f - 3.0f;
    const float ang = a0 + pos * (a1 - a0);

    juce::Path bg, val;
    bg.addCentredArc (c.x, c.y, rad, rad, 0, a0, a1, true);
    val.addCentredArc (c.x, c.y, rad, rad, 0, a0, ang, true);
    g.setColour (col::panelHi);
    g.strokePath (bg, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setGradientFill (juce::ColourGradient (col::pink, r.getBottomLeft(), col::yellow, r.getTopRight(), false));
    g.strokePath (val, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour (col::text);
    g.drawLine (c.x, c.y, c.x + (rad - 6) * std::sin (ang), c.y - (rad - 6) * std::cos (ang), 2.0f);
}

void ForgeLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& base, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();

    if (b.getProperties()["accent"])
        g.setGradientFill (juce::ColourGradient (col::pink, r.getTopLeft(), col::yellow, r.getBottomRight(), false));
    else
        g.setColour (on ? col::pink : base);

    g.fillRoundedRectangle (r, 6.0f);
    if (over || down)
    {
        g.setColour (juce::Colours::white.withAlpha (down ? 0.18f : 0.08f));
        g.fillRoundedRectangle (r, 6.0f);
    }
}

void ForgeLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (box.findColour (juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle (r, 6.0f, 1.0f);

    juce::Path p;
    const float ax = (float) w - 16.0f, ay = (float) h * 0.5f;
    p.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
    g.setColour (col::dim);
    g.fillPath (p);
}

void ForgeLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    auto r = b.getLocalBounds().toFloat();
    auto pill = r.removeFromLeft (30.0f).withSizeKeepingCentre (28.0f, 14.0f);

    g.setColour (b.getToggleState() ? col::pink : col::inset);
    g.fillRoundedRectangle (pill, 7.0f);
    g.setColour (col::text.withAlpha (over ? 1.0f : 0.9f));
    const float kx = b.getToggleState() ? pill.getRight() - 12.0f : pill.getX() + 2.0f;
    g.fillEllipse (kx, pill.getY() + 2.0f, 10.0f, 10.0f);

    g.setColour (col::text);
    g.setFont (font (12.5f));
    g.drawText (b.getButtonText(), r.withTrimmedLeft (4.0f), juce::Justification::centredLeft);
}

juce::Font ForgeLookAndFeel::getComboBoxFont (juce::ComboBox&)         { return font (14.0f); }
juce::Font ForgeLookAndFeel::getTextButtonFont (juce::TextButton&, int) { return font (12.5f, true); }

//==============================================================================
void PianoRoll::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (col::inset);
    g.fillRoundedRectangle (r, 10.0f);

    const auto& voiced = proc.getVoiced();
    const auto& chords = proc.getChords();
    const int bars = std::min (proc.getNumBars(), (int) voiced.size());
    if (bars == 0) return;

    int lo = 127, hi = 0;
    for (int b = 0; b < bars; ++b)
    {
        for (auto n : voiced[(size_t) b].notes) { lo = std::min (lo, n); hi = std::max (hi, n); }
        if (voiced[(size_t) b].bass >= 0) lo = std::min (lo, voiced[(size_t) b].bass);
    }
    lo -= 2; hi += 2;

    auto area = r.reduced (12.0f, 10.0f).withTrimmedTop (22.0f).withTrimmedBottom (14.0f);
    const float barW = area.getWidth() / (float) bars;
    const float noteH = std::max (2.0f, area.getHeight() / (float) (hi - lo + 1));

    g.setFont (font (11.0f));
    g.setColour (col::dim);
    g.drawText (u8 ("ARRASTRA DESDE AQUÍ LA PROGRESIÓN A TU DAW  ⇢"), r.reduced (14.0f, 4.0f).removeFromBottom (14.0f),
                juce::Justification::centredRight);

    for (int b = 0; b < bars; ++b)
    {
        const float x = area.getX() + barW * (float) b;
        g.setColour (col::panelHi.withAlpha (0.6f));
        g.drawVerticalLine ((int) x, area.getY() - 18.0f, area.getBottom());

        g.setColour (col::text);
        g.setFont (font (13.0f, true));
        g.drawText (juce::String (b + 1) + "  " + chords[(size_t) b].name(),
                    juce::Rectangle<float> (x + 6.0f, area.getY() - 20.0f, barW - 8.0f, 16.0f), juce::Justification::centredLeft);

        const auto& v = voiced[(size_t) b];
        auto drawNote = [&] (int n, juce::Colour c)
        {
            const float y = area.getBottom() - (float) (n - lo + 1) * noteH;
            g.setColour (c);
            g.fillRoundedRectangle (x + 3.0f, y, barW - 6.0f, std::max (4.0f, noteH - 1.5f), 2.0f);
        };

        for (size_t i = 0; i < v.notes.size(); ++i)
            drawNote (v.notes[i], col::pink.interpolatedWith (col::yellow, (float) i / (float) std::max<size_t> (1, v.notes.size() - 1)));
        if (v.bass >= 0) drawNote (v.bass, col::violet);
    }

    const double beat = proc.getCurrentBeat();
    if (beat >= 0.0)
    {
        const float px = area.getX() + (float) (beat / (bars * 4.0)) * area.getWidth();
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.fillRect (px, area.getY() - 18.0f, 2.0f, area.getHeight() + 18.0f);
    }
}

void PianoRoll::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 6) return;
    dragging = true;

    auto f = proc.writeMidiToTemp();
    if (f.existsAsFile())
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this,
                                                                    [this] { dragging = false; });
}

//==============================================================================
ChordCard::ChordCard (ChordForgeProcessor& p, int index) : proc (p), bar (index)
{
    addAndMakeVisible (lockBtn);
    addAndMakeVisible (regenBtn);
    lockBtn.setClickingTogglesState (false);
    regenBtn.setButtonText ("OTRO");
    regenBtn.setTooltip ("Nuevo acorde para este compás");
    lockBtn.setTooltip ("Bloquear: GENERAR no cambiará este compás");
    lockBtn.onClick  = [this] { proc.toggleLock (bar); };
    regenBtn.onClick = [this] { proc.regenerateBar (bar); };
    refresh();
}

void ChordCard::refresh()
{
    const bool locked = proc.getChords()[(size_t) bar].locked;
    lockBtn.setButtonText (locked ? "LOCK" : "LIBRE");
    lockBtn.setToggleState (locked, juce::dontSendNotification);
    repaint();
}

void ChordCard::resized()
{
    auto r = getLocalBounds().reduced (8).removeFromBottom (22);
    regenBtn.setBounds (r.removeFromRight (44));
    r.removeFromRight (4);
    lockBtn.setBounds (r.removeFromRight (44));
}

void ChordCard::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const double beat = proc.getCurrentBeat();
    const bool active = beat >= 0 && (int) (beat / 4.0) == bar;

    g.setColour (active ? col::panelHi.brighter (0.15f) : col::panel);
    g.fillRoundedRectangle (r, 9.0f);
    g.setColour (active ? col::yellow : col::panelHi);
    g.drawRoundedRectangle (r, 9.0f, active ? 2.0f : 1.0f);

    const auto& c = proc.getChords()[(size_t) bar];
    auto t = r.reduced (10.0f, 8.0f);

    g.setColour (col::dim);
    g.setFont (font (10.5f, true));
    g.drawText (u8 ("COMPÁS ") + juce::String (bar + 1), t.removeFromTop (14.0f), juce::Justification::centredLeft);

    g.setColour (col::text);
    g.setFont (font (22.0f, true));
    g.drawFittedText (c.name(), t.removeFromTop (28.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.6f);

    g.setColour (col::pink);
    g.setFont (font (12.0f, true));
    g.drawText (mt::romanNumeral (c, proc.getKeyRoot()), t.removeFromTop (16.0f), juce::Justification::centredLeft);

    if (bar < (int) proc.getVoiced().size())
    {
        g.setColour (col::dim);
        g.setFont (font (10.0f));
        g.drawFittedText (noteList (proc.getVoiced()[(size_t) bar].notes), t.removeFromTop (14.0f).toNearestInt(),
                          juce::Justification::centredLeft, 1, 0.5f);
    }
}

void ChordCard::mouseDown (const juce::MouseEvent&) { proc.previewBar (bar); }

//==============================================================================
class ChordForgeEditor::DetectThread : public juce::Thread
{
public:
    DetectThread (ChordForgeEditor& e, juce::File f)
        : juce::Thread ("ChordForge detector"), owner (&e), progress (e.detectProgress), file (std::move (f)) {}

    void run() override
    {
        auto r = ChordDetector::analyseFile (file, [this] (float p) { progress.store (p); return ! threadShouldExit(); });
        if (threadShouldExit()) return;

        auto sp = owner;
        juce::MessageManager::callAsync ([sp, r] { if (sp != nullptr) sp->showDetection (r); });
    }

private:
    juce::Component::SafePointer<ChordForgeEditor> owner;
    std::atomic<float>& progress;
    juce::File file;
};

//==============================================================================
ChordForgeEditor::ChordForgeEditor (ChordForgeProcessor& p)
    : juce::AudioProcessorEditor (p), proc (p), roll (p)
{
    setLookAndFeel (&lnf);

    auto setupCombo = [this] (juce::ComboBox& b, const juce::StringArray& items, const char* id)
    {
        b.addItemList (items, 1);
        addAndMakeVisible (b);
        comboAtt.push_back (std::make_unique<CA> (proc.apvts, id, b));
    };

    setupCombo (genreBox, mt::genreNames(), "genre");
    setupCombo (soundBox, mt::soundNames(), "sound");
    setupCombo (keyBox, mt::noteNames(), "key");
    setupCombo (modeBox, mt::modeNames(), "mode");
    setupCombo (complexityBox, mt::complexityNames(), "complexity");
    setupCombo (styleBox, mt::styleNames(), "style");

    auto setupRotary = [this] (juce::Slider& s, const char* id)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 50, 16);
        addAndMakeVisible (s);
        sliderAtt.push_back (std::make_unique<SA> (proc.apvts, id, s));
    };

    setupRotary (volumeSlider, "volume");
    setupRotary (octaveSlider, "octave");
    setupRotary (humanSlider, "humanize");
    volumeSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    volumeSlider.setTextValueSuffix (" dB");
    volumeSlider.setPopupDisplayEnabled (true, true, this);

    tempoSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    tempoSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 64, 18);
    tempoSlider.setTextValueSuffix (" BPM");
    addAndMakeVisible (tempoSlider);
    sliderAtt.push_back (std::make_unique<SA> (proc.apvts, "tempo", tempoSlider));

    for (auto [btn, id] : { std::pair<juce::ToggleButton*, const char*> { &voiceLeadBtn, "voiceLeading" },
                            { &openBtn, "open" }, { &bassBtn, "bass" }, { &followBtn, "followHost" }, { &soundOnBtn, "soundOn" } })
    {
        addAndMakeVisible (*btn);
        buttonAtt.push_back (std::make_unique<BA> (proc.apvts, id, *btn));
    }

    auto setBars = [this] (bool eight)
    {
        if (auto* prm = proc.apvts.getParameter ("bars"))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (eight ? 1.0f : 0.0f);
            prm->endChangeGesture();
        }
    };
    bars4.onClick = [setBars] { setBars (false); };
    bars8.onClick = [setBars] { setBars (true); };
    addAndMakeVisible (bars4);
    addAndMakeVisible (bars8);

    playBtn.onClick = [this] { proc.setInternalPlaying (! proc.isPlaying()); };
    generateBtn.getProperties().set ("accent", true);
    generateBtn.setColour (juce::TextButton::textColourOffId, col::inset);
    generateBtn.onClick = [this] { proc.generate(); };
    addAndMakeVisible (playBtn);
    addAndMakeVisible (generateBtn);

    saveMidiBtn.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Guardar MIDI",
                      juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (proc.suggestedMidiName()), "*.mid");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this] (const juce::FileChooser& fc)
                              {
                                  auto f = fc.getResult();
                                  if (f != juce::File()) proc.writeMidi (f.withFileExtension (".mid"));
                              });
    };

    browseBtn.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Elige una canción", juce::File(), "*.wav;*.mp3;*.aif;*.aiff;*.flac;*.ogg");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              {
                                  if (fc.getResult().existsAsFile()) startDetection (fc.getResult());
                              });
    };

    useDetectedBtn.getProperties().set ("accent", true);
    useDetectedBtn.setColour (juce::TextButton::textColourOffId, col::inset);
    useDetectedBtn.onClick = [this] { proc.importDetection (proc.lastDetection, true); };
    copyBtn.onClick = [this] { juce::SystemClipboard::copyTextToClipboard (resultText.getText()); };

    resultText.setMultiLine (true);
    resultText.setReadOnly (true);
    resultText.setScrollbarsShown (true);
    resultText.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 13.0f, juce::Font::plain)));
    keyLabel.setFont (font (15.0f, true));
    keyLabel.setColour (juce::Label::textColourId, col::yellow);

    for (auto* c : std::initializer_list<juce::Component*> { &roll, &saveMidiBtn, &browseBtn, &useDetectedBtn, &copyBtn, &resultText, &keyLabel })
        addAndMakeVisible (c);

    for (int i = 0; i < 8; ++i) addAndMakeVisible (cards.add (new ChordCard (proc, i)));

    setSize (1040, 760);
    proc.addChangeListener (this);
    showDetection (proc.lastDetection);
    refreshAll();
    startTimerHz (30);
}

ChordForgeEditor::~ChordForgeEditor()
{
    stopTimer();
    proc.removeChangeListener (this);
    if (detectThread != nullptr) detectThread->stopThread (5000);
    setLookAndFeel (nullptr);
}

//==============================================================================
void ChordForgeEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (col::bgTop, 0, 0, col::bgBottom, 0, (float) getHeight(), false));
    g.fillAll();

    // Logo
    g.setFont (font (28.0f, true));
    g.setGradientFill (juce::ColourGradient (col::pink, 24, 10, col::yellow, 220, 50, false));
    g.drawText ("chordforge", 24, 12, 220, 40, juce::Justification::centredLeft);

    auto panelAt = [&] (juce::Rectangle<int> r, const juce::String& title)
    {
        g.setColour (col::panel);
        g.fillRoundedRectangle (r.toFloat(), 10.0f);
        g.setColour (col::dim);
        g.setFont (font (10.5f, true));
        g.drawText (title, r.withHeight (22), juce::Justification::centred);
    };

    const int y = 272, h = 134;
    panelAt ({ 20, y, 250, h }, "TONO");
    panelAt ({ 280, y, 330, h }, "VOICING");
    panelAt ({ 620, y, 190, h }, "ESTILO");
    panelAt ({ 820, y, 200, h }, u8 ("REPRODUCCIÓN"));

    g.setColour (col::dim);
    g.setFont (font (10.0f, true));
    g.drawText ("OCTAVA", 448, y + 112, 74, 14, juce::Justification::centred);
    g.drawText ("HUMANO", 528, y + 112, 74, 14, juce::Justification::centred);
    g.drawText ("VOL", 980, 50, 40, 12, juce::Justification::centred);

    // Panel detector
    juce::Rectangle<int> det (20, 552, 1000, 192);
    g.setColour (col::panel);
    g.fillRoundedRectangle (det.toFloat(), 10.0f);
    g.setColour (col::dim);
    g.setFont (font (10.5f, true));
    g.drawText (u8 ("DETECTOR DE ACORDES — suelta una canción y te digo sus acordes y su tonalidad"),
                det.withHeight (24).withTrimmedLeft (14), juce::Justification::centredLeft);

    auto dz = dropZoneBounds().toFloat();
    g.setColour (dropHover ? col::pink.withAlpha (0.18f) : col::inset);
    g.fillRoundedRectangle (dz, 8.0f);
    juce::Path border;
    border.addRoundedRectangle (dz.reduced (1.0f), 8.0f);
    juce::Path dashed;
    const float dashes[] = { 6.0f, 5.0f };
    juce::PathStrokeType (1.5f).createDashedStroke (dashed, border, dashes, 2);
    g.setColour (dropHover ? col::pink : col::panelHi.brighter (0.3f));
    g.fillPath (dashed);

    auto txt = dz.reduced (14.0f).withTrimmedBottom (34.0f);
    g.setColour (col::text);
    g.setFont (font (26.0f));
    g.drawText (u8 ("♫"), txt.removeFromTop (34.0f), juce::Justification::centred);
    g.setFont (font (13.0f));
    g.setColour (col::dim);
    g.drawFittedText (detectStatus, txt.toNearestInt(), juce::Justification::centred, 3);

    const float prog = detectProgress.load();
    if (prog >= 0.0f)
    {
        auto bar = dz.reduced (16.0f).removeFromBottom (36.0f).removeFromTop (6.0f);
        g.setColour (col::panel);
        g.fillRoundedRectangle (bar, 3.0f);
        g.setGradientFill (juce::ColourGradient (col::pink, bar.getTopLeft(), col::yellow, bar.getTopRight(), false));
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * prog), 3.0f);
    }
}

void ChordForgeEditor::paintOverChildren (juce::Graphics&) {}

juce::Rectangle<int> ChordForgeEditor::dropZoneBounds() const { return { 32, 580, 360, 152 }; }

void ChordForgeEditor::resized()
{
    genreBox.setBounds (300, 18, 190, 30);
    soundBox.setBounds (500, 18, 180, 30);
    soundOnBtn.setBounds (690, 18, 90, 30);
    followBtn.setBounds (785, 18, 115, 30);
    volumeSlider.setBounds (976, 6, 48, 46);

    roll.setBounds (20, 64, 1000, 198);

    const int y = 272;
    // TONO
    keyBox.setBounds (32, y + 30, 86, 30);
    modeBox.setBounds (124, y + 30, 134, 30);
    bars4.setBounds (32, y + 74, 110, 26);
    bars8.setBounds (148, y + 74, 110, 26);
    // VOICING
    complexityBox.setBounds (292, y + 30, 146, 30);
    voiceLeadBtn.setBounds (292, y + 70, 146, 22);
    openBtn.setBounds (292, y + 96, 146, 22);
    octaveSlider.setBounds (448, y + 26, 74, 86);
    humanSlider.setBounds (528, y + 26, 74, 86);
    // ESTILO
    styleBox.setBounds (632, y + 30, 166, 30);
    bassBtn.setBounds (632, y + 70, 166, 22);
    saveMidiBtn.setBounds (632, y + 100, 166, 24);
    // REPRODUCCIÓN
    playBtn.setBounds (832, y + 26, 176, 28);
    generateBtn.setBounds (832, y + 60, 176, 34);
    tempoSlider.setBounds (832, y + 102, 176, 22);

    // Tarjetas de acordes
    const int n = proc.getNumBars();
    const int gap = 8, cy = 416, ch = 126;
    const int cw = (1000 - gap * (n - 1)) / n;
    for (int i = 0; i < 8; ++i)
    {
        cards[i]->setVisible (i < n);
        cards[i]->setBounds (20 + i * (cw + gap), cy, cw, ch);
    }

    // Detector
    browseBtn.setBounds (dropZoneBounds().getCentreX() - 70, dropZoneBounds().getBottom() - 36, 140, 24);
    keyLabel.setBounds (408, 580, 600, 22);
    resultText.setBounds (408, 606, 600, 96);
    useDetectedBtn.setBounds (408, 708, 190, 26);
    copyBtn.setBounds (606, 708, 90, 26);
}

//==============================================================================
bool ChordForgeEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (juce::File (f).hasFileExtension ("wav;mp3;aif;aiff;flac;ogg"))
            return true;
    return false;
}

void ChordForgeEditor::filesDropped (const juce::StringArray& files, int, int)
{
    dropHover = false;
    for (auto& f : files)
        if (juce::File (f).hasFileExtension ("wav;mp3;aif;aiff;flac;ogg")) { startDetection (juce::File (f)); break; }
    repaint();
}

void ChordForgeEditor::mouseDown (const juce::MouseEvent&) {}

void ChordForgeEditor::startDetection (const juce::File& f)
{
    if (detectThread != nullptr) detectThread->stopThread (5000);

    detectProgress.store (0.0f);
    detectStatus = u8 ("Analizando “") + f.getFileName() + u8 ("”…");
    detectThread = std::make_unique<DetectThread> (*this, f);
    detectThread->startThread();
    repaint();
}

void ChordForgeEditor::showDetection (const DetectionResult& r)
{
    detectProgress.store (-1.0f);

    if (r.fileName.isEmpty() && ! r.ok)
    {
        detectStatus = u8 ("Suelta aquí un audio (WAV, MP3, AIFF, FLAC, OGG)");
        keyLabel.setText ({}, juce::dontSendNotification);
        resultText.setText (u8 ("Los acordes detectados aparecerán aquí."), false);
        useDetectedBtn.setEnabled (false);
        repaint();
        return;
    }

    if (! r.ok)
    {
        detectStatus = r.error;
        useDetectedBtn.setEnabled (false);
        repaint();
        return;
    }

    proc.lastDetection = r;
    detectStatus = u8 ("✓ ") + r.fileName + u8 ("\nSuelta otro audio para analizarlo");

    auto list = r.collapsed();
    keyLabel.setText (u8 ("Tonalidad estimada: ") + r.keyName + "   |   " + juce::String ((int) list.size()) + " cambios de acorde",
                      juce::dontSendNotification);

    // Resumen de los acordes más usados
    std::map<juce::String, double> usage;
    for (auto& c : list) usage[c.name] += c.end - c.start;
    std::vector<std::pair<juce::String, double>> top (usage.begin(), usage.end());
    std::sort (top.begin(), top.end(), [] (auto& a, auto& b) { return a.second > b.second; });

    juce::String s = u8 ("Acordes principales: ");
    for (size_t i = 0; i < std::min<size_t> (6, top.size()); ++i) s << (i ? "  " : "") << top[i].first;
    s << "\n\n";

    for (auto& c : r.chords)
        s << formatTime (c.start) << " - " << formatTime (c.end) << "   " << c.name << "\n";

    resultText.setText (s, false);
    resultText.moveCaretToTop (false);
    useDetectedBtn.setEnabled (! list.empty());
    repaint();
}

//==============================================================================
void ChordForgeEditor::refreshAll()
{
    const bool eight = proc.getNumBars() == 8;
    bars4.setToggleState (! eight, juce::dontSendNotification);
    bars8.setToggleState (eight, juce::dontSendNotification);
    for (auto* c : cards) c->refresh();
    resized();
    roll.repaint();
}

void ChordForgeEditor::changeListenerCallback (juce::ChangeBroadcaster*) { refreshAll(); }

void ChordForgeEditor::timerCallback()
{
    const bool playing = proc.isPlaying();
    playBtn.setButtonText (playing ? u8 ("■  STOP") : u8 ("▶  PLAY"));
    playBtn.setToggleState (playing, juce::dontSendNotification);

    if (playing) { roll.repaint(); for (auto* c : cards) c->repaint(); }
    if (detectProgress.load() >= 0.0f) repaint (dropZoneBounds());
}
