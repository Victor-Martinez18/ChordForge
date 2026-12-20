#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    const char* paramIds[] = { "key", "mode", "genre", "complexity", "octave", "bars", "style",
                               "voiceLeading", "open", "bass", "humanize", "volume", "sound",
                               "followHost", "tempo", "soundOn" };
}

juce::AudioProcessorValueTreeState::ParameterLayout ChordForgeProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;

    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "key", 1 }, "Tono", mt::noteNames(), 4));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, "Modo", mt::modeNames(), 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "genre", 1 }, "Genero", mt::genreNames(), 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "complexity", 1 }, "Complejidad", mt::complexityNames(), 0));
    l.add (std::make_unique<AudioParameterInt>    (ParameterID { "octave", 1 }, "Octava", -2, 2, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "bars", 1 }, "Compases", StringArray { "4", "8" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "style", 1 }, "Estilo", mt::styleNames(), 0));
    l.add (std::make_unique<AudioParameterBool>   (ParameterID { "voiceLeading", 1 }, "Voice leading", true));
    l.add (std::make_unique<AudioParameterBool>   (ParameterID { "open", 1 }, "Voicing abierto", false));
    l.add (std::make_unique<AudioParameterBool>   (ParameterID { "bass", 1 }, "Bajo", true));
    l.add (std::make_unique<AudioParameterFloat>  (ParameterID { "humanize", 1 }, "Humanizar", 0.0f, 1.0f, 0.3f));
    l.add (std::make_unique<AudioParameterFloat>  (ParameterID { "volume", 1 }, "Volumen",
                                                   NormalisableRange<float> (-36.0f, 6.0f, 0.1f), 0.0f));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "sound", 1 }, "Sonido", mt::soundNames(), 0));
    l.add (std::make_unique<AudioParameterBool>   (ParameterID { "followHost", 1 }, "Seguir DAW", true));
    l.add (std::make_unique<AudioParameterInt>    (ParameterID { "tempo", 1 }, "BPM interno", 50, 200, 90));
    l.add (std::make_unique<AudioParameterBool>   (ParameterID { "soundOn", 1 }, "Sonido interno", true));
    return l;
}

ChordForgeProcessor::ChordForgeProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout()),
      rng (juce::Time::currentTimeMillis())
{
    for (auto* id : paramIds) apvts.addParameterListener (id, this);

    for (int i = 0; i < 8; ++i) synth.addVoice (new ChordVoice (synthPreset));
    synth.addSound (new ChordSound());

    lastKeyRoot = getKeyRoot();
    chords.resize (8);
    generate();
    startTimerHz (20);
}

ChordForgeProcessor::~ChordForgeProcessor()
{
    stopTimer();
    for (auto* id : paramIds) apvts.removeParameterListener (id, this);
}

int ChordForgeProcessor::getNumBars() const { return paramValue ("bars") > 0.5f ? 8 : 4; }
int ChordForgeProcessor::getKeyRoot() const { return (int) paramValue ("key"); }
int ChordForgeProcessor::getMode() const    { return (int) paramValue ("mode"); }

//==============================================================================
void ChordForgeProcessor::generate()
{
    const int genre = (int) paramValue ("genre"), mode = getMode(), key = getKeyRoot();
    const int complexity = (int) paramValue ("complexity");
    auto degrees = mt::generateDegrees (genre, mode, rng);

    for (size_t i = 0; i < 8; ++i)
    {
        if (chords[i].locked && ! chords[i].intervals.empty()) continue;
        auto c = mt::buildDiatonic (key, mode, degrees[i], mt::notesForComplexity (complexity, genre, degrees[i], rng));
        chords[i] = c;
    }

    humanSeed = (juce::uint32) rng.nextInt();
    lastKeyRoot = key;
    rebuild();
}

void ChordForgeProcessor::regenerateBar (int bar)
{
    if (! juce::isPositiveAndBelow (bar, 8)) return;
    const int genre = (int) paramValue ("genre"), mode = getMode(), key = getKeyRoot();
    auto& c = chords[(size_t) bar];
    const int d = mt::randomDegree (genre, mode, c.degree, rng);
    const bool wasLocked = c.locked;
    c = mt::buildDiatonic (key, mode, d, mt::notesForComplexity ((int) paramValue ("complexity"), genre, d, rng));
    c.locked = wasLocked;
    rebuild();
    previewBar (bar);
}

void ChordForgeProcessor::toggleLock (int bar)
{
    if (! juce::isPositiveAndBelow (bar, 8)) return;
    chords[(size_t) bar].locked = ! chords[(size_t) bar].locked;
    sendChangeMessage();
}

void ChordForgeProcessor::previewBar (int bar)
{
    if (! juce::isPositiveAndBelow (bar, (int) voiced.size())) return;
    {
        const juce::SpinLock::ScopedLockType sl (seqLock);
        previewNotes = voiced[(size_t) bar].notes;
        if (voiced[(size_t) bar].bass >= 0) previewNotes.push_back (voiced[(size_t) bar].bass);
    }
    previewRequest.store (bar);
}

void ChordForgeProcessor::setInternalPlaying (bool shouldPlay)
{
    internalPlaying.store (shouldPlay);
}

//==============================================================================
void ChordForgeProcessor::parameterChanged (const juce::String&, float)
{
    needsRebuild.store (true);   // puede venir del hilo de audio: se procesa en el timer
}

void ChordForgeProcessor::timerCallback()
{
    if (needsRebuild.exchange (false))
    {
        // Si cambian tono/modo/complejidad, reconstruimos los acordes conservando los grados
        const int key = getKeyRoot(), mode = getMode(), complexity = (int) paramValue ("complexity");
        const int genre = (int) paramValue ("genre");
        const int delta = key - lastKeyRoot;
        juce::Random r ((juce::int64) humanSeed);

        for (auto& c : chords)
        {
            if (c.degree >= 0)
            {
                const bool locked = c.locked;
                const int n = complexity == 0 ? (int) c.intervals.size() : mt::notesForComplexity (complexity, genre, c.degree, r);
                c = mt::buildDiatonic (key, mode, c.degree, n);
                c.locked = locked;
            }
            else if (delta != 0)
            {
                c.root = ((c.root + delta) % 12 + 12) % 12;
            }
        }

        lastKeyRoot = key;
        rebuild();
    }
}

juce::MidiMessageSequence ChordForgeProcessor::buildSequence() const
{
    juce::MidiMessageSequence seq;
    juce::Random r ((juce::int64) humanSeed);
    const float human = paramValue ("humanize");
    const int style = (int) paramValue ("style");
    const int bars = std::min (getNumBars(), (int) voiced.size());

    auto add = [&] (int note, double on, double off, int vel)
    {
        if (note < 0 || note > 127) return;
        const double jitter = (r.nextDouble() * 2.0 - 1.0) * 0.03 * human;
        on = std::max (0.0, on + jitter);
        vel = juce::jlimit (1, 127, vel + (int) ((r.nextFloat() * 2.0f - 1.0f) * 22.0f * human));
        seq.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) vel), on);
        seq.addEvent (juce::MidiMessage::noteOff (1, note), std::max (on + 0.05, off));
    };

    for (int b = 0; b < bars; ++b)
    {
        const double s = b * 4.0;
        const auto& v = voiced[(size_t) b];
        if (v.notes.empty()) continue;

        switch (style)
        {
            case 1: // Stabs
            {
                const double hits[][2] = { { 0.0, 1.0 }, { 1.5, 0.5 }, { 2.5, 0.4 }, { 3.0, 0.75 } };
                for (auto& h : hits)
                    for (auto n : v.notes) add (n, s + h[0], s + h[0] + h[1], 100);
                break;
            }
            case 2: // Arpegio en corcheas
            {
                std::vector<int> pattern = v.notes;
                for (int i = (int) v.notes.size() - 2; i > 0; --i) pattern.push_back (v.notes[(size_t) i]);
                for (int step = 0; step < 8; ++step)
                    add (pattern[(size_t) step % pattern.size()], s + step * 0.5, s + step * 0.5 + 0.45, 92);
                break;
            }
            case 3: // Strum
            {
                for (size_t i = 0; i < v.notes.size(); ++i)
                    add (v.notes[i], s + 0.035 * (double) i, s + 3.98, 96);
                break;
            }
            default: // Sostenido
                for (auto n : v.notes) add (n, s, s + 3.98, 92);
                break;
        }

        if (v.bass >= 0)
        {
            if (style == 1) { add (v.bass, s, s + 1.4, 105); add (v.bass, s + 2.5, s + 3.9, 98); }
            else            add (v.bass, s, s + 3.98, 105);
        }
    }

    seq.sort();
    seq.updateMatchedPairs();
    return seq;
}

void ChordForgeProcessor::rebuild()
{
    mt::VoicingOptions o;
    o.octave = (int) paramValue ("octave");
    o.voiceLeading = paramValue ("voiceLeading") > 0.5f;
    o.open = paramValue ("open") > 0.5f;
    o.bass = paramValue ("bass") > 0.5f;
    voiced = mt::voiceProgression (chords, o);
    synthPreset.store ((int) paramValue ("sound"));

    auto seq = buildSequence();
    {
        const juce::SpinLock::ScopedLockType sl (seqLock);
        playSeq.swapWith (seq);
        loopBeats = getNumBars() * 4.0;
    }
    sendChangeMessage();
}

//==============================================================================
juce::String ChordForgeProcessor::suggestedMidiName() const
{
    auto key = mt::noteNames()[getKeyRoot()] + (mt::modeIsMinor (getMode()) ? "m" : "");
    auto genre = mt::genreNames()[(int) paramValue ("genre")].removeCharacters ("&-");
    return "ChordForge " + genre + " " + key.replace ("#", "s") + " " + juce::String (getNumBars()) + " compases.mid";
}

bool ChordForgeProcessor::writeMidi (const juce::File& file)
{
    constexpr int ppq = 960;
    auto seq = buildSequence();

    juce::MidiMessageSequence track;
    const double bpm = (double) paramValue ("tempo");
    track.addEvent (juce::MidiMessage::tempoMetaEvent ((int) (60000000.0 / bpm)), 0);
    track.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4), 0);
    track.addEvent (juce::MidiMessage::textMetaEvent (3, "ChordForge"), 0);

    for (int i = 0; i < seq.getNumEvents(); ++i)
    {
        auto m = seq.getEventPointer (i)->message;
        m.setTimeStamp (std::round (m.getTimeStamp() * ppq));
        track.addEvent (m);
    }
    track.addEvent (juce::MidiMessage::endOfTrack(), getNumBars() * 4.0 * ppq);
    track.updateMatchedPairs();

    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (ppq);
    mf.addTrack (track);

    file.deleteFile();
    juce::FileOutputStream out (file);
    if (! out.openedOk()) return false;
    return mf.writeTo (out);
}

juce::File ChordForgeProcessor::writeMidiToTemp()
{
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ChordForge");
    dir.createDirectory();
    auto f = dir.getChildFile (suggestedMidiName());
    return writeMidi (f) ? f : juce::File();
}

void ChordForgeProcessor::importDetection (const DetectionResult& r, bool setKey)
{
    auto list = r.collapsed();
    if (list.empty()) return;

    if (setKey)
    {
        if (auto* p = apvts.getParameter ("key"))  p->setValueNotifyingHost (p->convertTo0to1 ((float) r.keyRoot));
        if (auto* p = apvts.getParameter ("mode")) p->setValueNotifyingHost (p->convertTo0to1 (r.keyMinor ? 1.0f : 0.0f));
    }

    const int bars = list.size() > 4 ? 8 : 4;
    if (auto* p = apvts.getParameter ("bars")) p->setValueNotifyingHost (bars == 8 ? 1.0f : 0.0f);

    for (size_t i = 0; i < 8; ++i)
    {
        const auto& d = list[i % list.size()];
        mt::Chord c;
        c.root = d.root;
        c.intervals = d.intervals;
        c.degree = -1;
        chords[i] = c;
    }

    // El cambio de tono no debe transponer los acordes recién importados
    lastKeyRoot = setKey ? r.keyRoot : getKeyRoot();
    needsRebuild.store (false);
    rebuild();
}

//==============================================================================
void ChordForgeProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    synth.setCurrentPlaybackSampleRate (sampleRate);
    seqActive.fill (false);
    activePreview.clear();
    lastBlockEnd = -1.0;
}

bool ChordForgeProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void ChordForgeProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();

    juce::MidiBuffer generated;

    // --- Transporte ---------------------------------------------------------
    double bpm = (double) paramValue ("tempo");
    bool hostPlaying = false;
    double hostPpq = 0.0;
    const bool followHost = paramValue ("followHost") > 0.5f;

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) if (followHost) bpm = *b;
            hostPlaying = pos->getIsPlaying();
            if (auto p = pos->getPpqPosition()) hostPpq = *p;
        }

    const bool useHost = followHost && hostPlaying;
    const bool playing = useHost || internalPlaying.load();
    const double beatsPerSample = bpm / 60.0 / sr;

    auto allSeqNotesOff = [&]
    {
        for (int n = 0; n < 128; ++n)
            if (seqActive[(size_t) n]) { generated.addEvent (juce::MidiMessage::noteOff (1, n), 0); seqActive[(size_t) n] = false; }
    };

    if (! playing)
    {
        if (wasPlaying) allSeqNotesOff();
        internalPpq = 0.0;
        currentBeat.store (-1.0);
        lastBlockEnd = -1.0;
    }
    else
    {
        double startPpq = useHost ? hostPpq : internalPpq;
        if (! useHost) internalPpq += numSamples * beatsPerSample;

        const juce::SpinLock::ScopedTryLockType tl (seqLock);
        if (tl.isLocked() && loopBeats > 0)
        {
            const double start = std::fmod (std::max (0.0, startPpq), loopBeats);
            const double len = numSamples * beatsPerSample;

            // Salto en la línea de tiempo (el usuario movió el cursor)
            if (lastBlockEnd >= 0 && std::abs (start - std::fmod (lastBlockEnd, loopBeats)) > 0.01)
                allSeqNotesOff();

            auto emitRange = [&] (double a, double b, double offsetBeats)
            {
                for (int i = 0; i < playSeq.getNumEvents(); ++i)
                {
                    const auto& m = playSeq.getEventPointer (i)->message;
                    const double t = m.getTimeStamp();
                    if (t < a || t >= b) continue;
                    const int pos = juce::jlimit (0, numSamples - 1, (int) ((t - a + offsetBeats) / beatsPerSample));
                    if (m.isNoteOn())       seqActive[(size_t) m.getNoteNumber()] = true;
                    else if (m.isNoteOff()) { if (! seqActive[(size_t) m.getNoteNumber()]) continue; seqActive[(size_t) m.getNoteNumber()] = false; }
                    generated.addEvent (m, pos);
                }
            };

            if (start + len <= loopBeats) emitRange (start, start + len, 0.0);
            else
            {
                emitRange (start, loopBeats, 0.0);
                emitRange (0.0, start + len - loopBeats, loopBeats - start);
            }

            lastBlockEnd = start + len;
            currentBeat.store (start);
        }
    }

    wasPlaying = playing;
    playingNow.store (playing);

    // --- Pre-escucha de un compás -------------------------------------------
    const int req = previewRequest.exchange (-1);
    if (req >= 0)
    {
        for (auto n : activePreview) generated.addEvent (juce::MidiMessage::noteOff (1, n), 0);
        activePreview.clear();
        const juce::SpinLock::ScopedTryLockType tl (seqLock);
        if (tl.isLocked()) activePreview = previewNotes;
        for (auto n : activePreview) generated.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 96), 0);
        previewSamplesLeft = (juce::int64) (1.4 * sr);
    }
    else if (! activePreview.empty())
    {
        previewSamplesLeft -= numSamples;
        if (previewSamplesLeft <= 0)
        {
            for (auto n : activePreview) generated.addEvent (juce::MidiMessage::noteOff (1, n), 0);
            activePreview.clear();
        }
    }

    // --- Sonido interno + salida MIDI -----------------------------------------
    juce::MidiBuffer toSynth;
    toSynth.addEvents (midi, 0, numSamples, 0);      // también puedes tocar el synth con tu teclado
    toSynth.addEvents (generated, 0, numSamples, 0);

    if (paramValue ("soundOn") > 0.5f)
    {
        synth.renderNextBlock (buffer, toSynth, 0, numSamples);
        buffer.applyGain (juce::Decibels::decibelsToGain (paramValue ("volume")));
    }
    else
    {
        synth.allNotesOff (0, true);
    }

    midi.addEvents (generated, 0, numSamples, 0);    // el DAW recibe el MIDI generado
}

//==============================================================================
void ChordForgeProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    juce::ValueTree prog ("PROGRESSION");
    prog.setProperty ("seed", (int) humanSeed, nullptr);
    prog.setProperty ("lastKey", lastKeyRoot, nullptr);

    for (auto& c : chords)
    {
        juce::ValueTree ch ("CHORD");
        juce::StringArray iv;
        for (auto i : c.intervals) iv.add (juce::String (i));
        ch.setProperty ("root", c.root, nullptr);
        ch.setProperty ("degree", c.degree, nullptr);
        ch.setProperty ("locked", c.locked, nullptr);
        ch.setProperty ("intervals", iv.joinIntoString (","), nullptr);
        prog.appendChild (ch, nullptr);
    }

    state.removeChild (state.getChildWithName ("PROGRESSION"), nullptr);
    state.appendChild (prog, nullptr);

    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void ChordForgeProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr) return;

    auto state = juce::ValueTree::fromXml (*xml);
    if (! state.hasType (apvts.state.getType())) return;

    auto prog = state.getChildWithName ("PROGRESSION");
    state.removeChild (prog, nullptr);
    apvts.replaceState (state);

    if (prog.isValid() && prog.getNumChildren() == 8)
    {
        humanSeed = (juce::uint32) (int) prog.getProperty ("seed", 1234);
        for (int i = 0; i < 8; ++i)
        {
            auto ch = prog.getChild (i);
            mt::Chord c;
            c.root = ch.getProperty ("root", 0);
            c.degree = ch.getProperty ("degree", -1);
            c.locked = ch.getProperty ("locked", false);
            for (auto& s : juce::StringArray::fromTokens (ch.getProperty ("intervals").toString(), ",", ""))
                if (s.isNotEmpty()) c.intervals.push_back (s.getIntValue());
            chords[(size_t) i] = c;
        }
    }

    lastKeyRoot = getKeyRoot();
    needsRebuild.store (false);
    rebuild();
}

//==============================================================================
juce::AudioProcessorEditor* ChordForgeProcessor::createEditor() { return new ChordForgeEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ChordForgeProcessor(); }
