#pragma once
#include <tracktion_engine/tracktion_engine.h>

namespace te = tracktion::engine;

// Owns the Tracktion Engine and the Edit (the single source of project state).
// Mutators never start undo transactions: callers use begin() so that edits can be grouped.
class DawSession
{
public:
    static constexpr int maxTracks = 8, maxBars = 8, stepsPerBar = 16;
    struct NoteInfo { int pitch, step, length, velocity; };
    struct Row { int track, pitch; juce::String name; bool firstOfTrack; };

    int generation = 0;   // changes when another project is opened

    DawSession()
    {
        createDrumSamples();
        edit = te::Edit::createSingleTrackEdit (engine);
        addTrack ("Drums", true);
        addTrack ("Bass", false);
        addTrack ("Chords", false);
        addTrack ("Lead", false);
        updateLoop();
        edit->getUndoManager().clearUndoHistory();
    }

    ~DawSession() { edit->getTransport().stop (false, false); }

    void begin (const juce::String& name) { edit->getUndoManager().beginNewTransaction (name); }
    void undo() { edit->getUndoManager().undo(); updateLoop(); }
    void redo() { edit->getUndoManager().redo(); updateLoop(); }

    int getNumTracks() const { return te::getAudioTracks (*edit).size(); }
    juce::String getTrackName (int i) const { auto* t = getTrack (i); return t != nullptr ? t->getName() : juce::String(); }
    bool isDrum (int i) const { auto* t = getTrack (i); return t != nullptr && t->pluginList.findFirstPluginOfType<te::SamplerPlugin>() != nullptr; }

    int findTrack (const juce::String& name) const
    {
        for (int i = 0; i < getNumTracks(); ++i)
            if (getTrackName (i).equalsIgnoreCase (name.trim()))
                return i;

        return -1;
    }

    void setTrackName (int i, const juce::String& name) { if (auto* t = getTrack (i)) t->setName (name); }

    // Returns the new track's index, or -1 when the project is full.
    int addTrack (const juce::String& name, bool drums)
    {
        int index = getNumTracks();

        // A new Edit already has one empty track: use it for the first call.
        if (index == 1 && getClip (0) == nullptr)
            index = 0;

        if (index >= maxTracks)
            return -1;

        edit->ensureNumberOfAudioTracks (index + 1);
        auto* track = getTrack (index);
        track->setName (name);
        const auto type = drums ? te::SamplerPlugin::xmlTypeName : te::FourOscPlugin::xmlTypeName;

        if (auto plugin = edit->getPluginCache().createNewPlugin (type, {}))
        {
            track->pluginList.insertPlugin (plugin, 0, nullptr);

            if (auto* sampler = dynamic_cast<te::SamplerPlugin*> (plugin.get()))
                for (const auto& d : drumKit())
                {
                    sampler->addSound (sampleFile (d.name).getFullPathName(), d.name, 0.0, 0.0, 0.0f);
                    sampler->setSoundParams (sampler->getNumSounds() - 1, d.note, d.note, d.note);
                }
        }

        track->insertMIDIClip (patternRange(), nullptr);
        return index;
    }

    std::vector<Row> getRows() const
    {
        std::vector<Row> rows;

        for (int i = 0; i < getNumTracks(); ++i)
        {
            if (isDrum (i))
            {
                bool first = true;
                for (const auto& d : drumKit())
                {
                    rows.push_back ({ i, d.note, d.name, first });
                    first = false;
                }
            }
            else
            {
                const auto name = getTrackName (i);
                const int pitch = name.equalsIgnoreCase ("Bass") ? 36 : name.equalsIgnoreCase ("Lead") ? 72 : 60;
                rows.push_back ({ i, pitch, name, true });
            }
        }

        return rows;
    }

    float getVolumeDb (int i) const { auto* v = mixer (i); return v != nullptr ? v->getVolumeDb() : 0.0f; }
    float getPan (int i) const      { auto* v = mixer (i); return v != nullptr ? v->getPan() : 0.0f; }
    void setVolumeDb (int i, float db) { setMix (i, false, juce::jlimit (-60.0f, 6.0f, db)); }
    void setPan (int i, float pan)     { setMix (i, true, juce::jlimit (-1.0f, 1.0f, pan)); }
    bool isMuted (int i) const      { auto* t = getTrack (i); return t != nullptr && t->isMuted (false); }
    void setMuted (int i, bool m)
    {
        if (auto* t = getTrack (i))
            edit->getUndoManager().perform (new MuteAction (t, m));
    }

    int getBars() const { return juce::jlimit (1, maxBars, (int) edit->state.getProperty ("aiBars", 1)); }
    int getNumSteps() const { return getBars() * stepsPerBar; }

    void setBars (int bars)
    {
        edit->state.setProperty ("aiBars", juce::jlimit (1, maxBars, bars), &edit->getUndoManager());

        for (int i = 0; i < getNumTracks(); ++i)
            if (auto* clip = getClip (i))
                clip->setEnd (patternRange().getEnd(), true);

        updateLoop();
    }

    juce::Array<NoteInfo> getNotes (int track) const
    {
        juce::Array<NoteInfo> result;

        if (auto* clip = getClip (track))
            for (auto* n : clip->getSequence().getNotes())
                result.add (info (*n));

        return result;
    }

    bool hasNote (int track, int pitch, int step) const { return findNote (track, pitch, step) != nullptr; }

    void addNote (int track, int pitch, int step, int length = 1, int velocity = 100)
    {
        if (auto* clip = getClip (track))
            clip->getSequence().addNote (juce::jlimit (0, 127, pitch),
                                         tracktion::BeatPosition::fromBeats (step * 0.25),
                                         tracktion::BeatDuration::fromBeats (length * 0.25),
                                         juce::jlimit (1, 127, velocity), 0, &edit->getUndoManager());
    }

    void removeNote (int track, int pitch, int step)
    {
        if (auto* note = findNote (track, pitch, step))
            getClip (track)->getSequence().removeNote (*note, &edit->getUndoManager());
    }

    void clearNotes (int track)
    {
        if (auto* clip = getClip (track))
        {
            const auto notes = clip->getSequence().getNotes();   // copy, as we remove while iterating
            for (auto* n : juce::Array<te::MidiNote*> (notes))
                clip->getSequence().removeNote (*n, &edit->getUndoManager());
        }
    }

    void setLength (int track, int pitch, int step, int length)
    {
        if (auto* n = findNote (track, pitch, step))
            n->setStartAndLength (n->getStartBeat(), tracktion::BeatDuration::fromBeats (length * 0.25),
                                  &edit->getUndoManager());
    }

    void changeVelocity (int track, int pitch, int step, int delta)
    {
        if (auto* n = findNote (track, pitch, step))
            n->setVelocity (juce::jlimit (1, 127, n->getVelocity() + delta), &edit->getUndoManager());
    }

    double getBpm() const { return edit->tempoSequence.getTempo (0)->getBpm(); }

    void setBpm (double bpm)
    {
        edit->tempoSequence.getTempo (0)->setBpm (juce::jlimit (40.0, 240.0, bpm));
        updateLoop();
    }

    void play() { updateLoop(); edit->getTransport().play (false); }

    void stop()
    {
        auto& transport = edit->getTransport();
        transport.stop (false, false);
        transport.setPosition (tracktion::TimePosition());
    }

    bool isPlaying() const { return edit->getTransport().isPlaying(); }

    int getPlayStep() const
    {
        if (! isPlaying())
            return -1;

        const auto beats = edit->tempoSequence.toBeats (edit->getTransport().getPosition()).inBeats();
        return juce::jlimit (0, getNumSteps() - 1, (int) (beats * 4.0));
    }

    bool save (const juce::File& file)
    {
        edit->flushState();
        const auto xml = edit->state.createXml();
        return xml != nullptr && xml->writeTo (file);
    }

    bool load (const juce::File& file)
    {
        const auto xml = juce::parseXML (file);

        if (xml == nullptr || ! xml->hasTagName ("EDIT"))
            return false;

        stop();
        edit = te::loadEditFromFile (engine, file);
        ++generation;
        updateLoop();
        edit->getUndoManager().clearUndoHistory();
        return true;
    }

    bool exportWav (const juce::File& file)
    {
        stop();
        return te::Renderer::renderToFile (*edit, file, false) && file.getSize() > 0;
    }

private:
    // Plugin parameters do not record undo history themselves, so this does.
    struct MixAction final : juce::UndoableAction
    {
        MixAction (te::Plugin::Ptr p, bool isPan, float v) : plugin (std::move (p)), pan (isPan), next (v) {}

        bool perform() override
        {
            auto* m = dynamic_cast<te::VolumeAndPanPlugin*> (plugin.get());
            previous = pan ? m->getPan() : m->getVolumeDb();
            apply (next);
            return true;
        }

        bool undo() override { apply (previous); return true; }

        void apply (float value)
        {
            auto* m = dynamic_cast<te::VolumeAndPanPlugin*> (plugin.get());
            if (pan) m->setPan (value);
            else     m->setVolumeDb (value);
        }

        te::Plugin::Ptr plugin;
        bool pan;
        float next, previous = 0.0f;
    };

    void setMix (int track, bool pan, float value)
    {
        if (auto* m = mixer (track))
            edit->getUndoManager().perform (new MixAction (m, pan, value));
    }

    struct MuteAction final : juce::UndoableAction
    {
        MuteAction (te::Track::Ptr t, bool m) : track (std::move (t)), next (m) {}
        bool perform() override { previous = track->isMuted (false); track->setMute (next); return true; }
        bool undo() override    { track->setMute (previous); return true; }

        te::Track::Ptr track;
        bool next, previous = false;
    };

    struct Drum { const char* name; int note; };
    static const std::array<Drum, 4>& drumKit()
    {
        static const std::array<Drum, 4> kit { { { "Kick", 36 }, { "Snare", 38 }, { "Clap", 39 }, { "Hat", 42 } } };
        return kit;
    }

    static juce::File sampleFile (const juce::String& name)
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("AI DAW").getChildFile ("drums").getChildFile (name + ".wav");
    }

    // The stock kit is synthesised on first run, so no sample files ship with the app.
    static void createDrumSamples()
    {
        constexpr double rate = 44100.0;

        for (const auto& drum : drumKit())
        {
            const auto file = sampleFile (drum.name);

            if (file.existsAsFile() || ! file.getParentDirectory().createDirectory())
                continue;

            const int note = drum.note;
            const double seconds = note == 42 ? 0.12 : 0.5;
            juce::AudioBuffer<float> buffer (1, (int) (rate * seconds));
            juce::Random random (note);
            double phase = 0.0;
            float previous = 0.0f;

            for (int i = 0; i < buffer.getNumSamples(); ++i)
            {
                const double t = i / rate;
                const float noise = random.nextFloat() * 2.0f - 1.0f;
                phase += (note == 36 ? 45.0 + 130.0 * std::exp (-t * 28.0) : 185.0) / rate;
                const auto sine = (float) std::sin (phase * juce::MathConstants<double>::twoPi);
                float x = 0.0f;

                if (note == 36)      x = sine * (float) std::exp (-t / 0.18);
                else if (note == 38) x = (0.4f * sine + 0.6f * noise) * (float) std::exp (-t / 0.09);
                else if (note == 39) x = (noise - previous) * 0.6f * (float) std::exp (-(t < 0.03 ? std::fmod (t, 0.01) / 0.006 : (t - 0.03) / 0.08));
                else                 x = (noise - previous) * 0.5f * (float) std::exp (-t / 0.02);

                previous = noise;
                buffer.setSample (0, i, 0.7f * x * (float) juce::jmin (1.0, (seconds - t) / 0.01));
            }

            auto stream = file.createOutputStream();
            juce::WavAudioFormat wav;

            if (stream != nullptr)
                if (std::unique_ptr<juce::AudioFormatWriter> writer { wav.createWriterFor (stream.get(), rate, 1, 16, {}, 0) })
                {
                    stream.release();   // the writer owns it now
                    writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
                }
        }
    }

    static NoteInfo info (const te::MidiNote& n)
    {
        return { n.getNoteNumber(), juce::roundToInt (n.getStartBeat().inBeats() * 4.0),
                 juce::jmax (1, juce::roundToInt (n.getLengthBeats().inBeats() * 4.0)), n.getVelocity() };
    }

    te::AudioTrack* getTrack (int i) const { return te::getAudioTracks (*edit)[i]; }
    te::VolumeAndPanPlugin* mixer (int i) const { auto* t = getTrack (i); return t != nullptr ? t->getVolumePlugin() : nullptr; }

    te::MidiClip* getClip (int track) const
    {
        if (auto* t = getTrack (track))
            for (auto* clip : t->getClips())
                if (auto* midi = dynamic_cast<te::MidiClip*> (clip))
                    return midi;

        return nullptr;
    }

    te::MidiNote* findNote (int track, int pitch, int step) const
    {
        if (auto* clip = getClip (track))
            for (auto* n : clip->getSequence().getNotes())
                if (const auto i = info (*n); i.pitch == pitch && step >= i.step && step < i.step + i.length)
                    return n;

        return nullptr;
    }

    tracktion::TimeRange patternRange() const
    {
        return { tracktion::TimePosition(),
                 edit->tempoSequence.toTime (tracktion::BeatPosition::fromBeats (4.0 * getBars())) };
    }

    void updateLoop()
    {
        auto& transport = edit->getTransport();
        transport.setLoopRange (patternRange());
        transport.looping = true;
    }

    te::Engine engine { "AI DAW" };
    std::unique_ptr<te::Edit> edit;
};
