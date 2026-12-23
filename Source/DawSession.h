#pragma once
#include <tracktion_engine/tracktion_engine.h>

namespace te = tracktion::engine;

// Owns the Tracktion Engine and the Edit, which is the single source of project state.
class DawSession
{
public:
    static constexpr int numSteps = 16, maxTracks = 8;

    DawSession()
    {
        edit = te::Edit::createSingleTrackEdit (engine);

        for (int i = 0; i < 4; ++i)
            setUpTrack (i);

        updateLoop();
        edit->getUndoManager().clearUndoHistory();
    }

    int getNumTracks() const { return te::getAudioTracks (*edit).size(); }

    // The note a step pad plays: one octave higher for each of the first four tracks.
    static int basePitch (int track) { return 36 + 12 * (track % 4); }

    void addTrack()
    {
        if (const int count = getNumTracks(); count < maxTracks)
        {
            edit->getUndoManager().beginNewTransaction ("Add track");
            setUpTrack (count);
        }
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
        updateLoop();
        edit->getUndoManager().clearUndoHistory();
        return true;
    }

    ~DawSession() { edit->getTransport().stop (false, false); }

    void play()
    {
        updateLoop();
        edit->getTransport().play (false);
    }

    void stop()
    {
        auto& transport = edit->getTransport();
        transport.stop (false, false);
        transport.setPosition (tracktion::TimePosition());
    }

    double getBpm() const { return edit->tempoSequence.getTempo (0)->getBpm(); }

    void setBpm (double bpm)
    {
        edit->tempoSequence.getTempo (0)->setBpm (bpm);
        updateLoop();
    }

    struct NoteInfo { int pitch, step, length, velocity; };

    juce::Array<NoteInfo> getNotes (int track) const
    {
        juce::Array<NoteInfo> result;

        if (auto* clip = getClip (track))
            for (auto* n : clip->getSequence().getNotes())
                result.add ({ n->getNoteNumber(), toStep (n->getStartBeat().inBeats()),
                              juce::jmax (1, toStep (n->getLengthBeats().inBeats())), n->getVelocity() });

        return result;
    }

    bool isStepOn (int track, int step) const { return findNote (track, basePitch (track), step) != nullptr; }

    void toggleStep (int track, int step)
    {
        if (isStepOn (track, step))
            removeNote (track, basePitch (track), step);
        else
            addNote (track, basePitch (track), step);
    }

    // Starts one undo step. Later length changes during the same drag join it.
    void addNote (int track, int pitch, int step)
    {
        if (auto* clip = getClip (track))
        {
            auto& undo = edit->getUndoManager();
            undo.beginNewTransaction ("Add note");
            clip->getSequence().addNote (pitch, toBeat (step), toLength (1), 100, 0, &undo);
        }
    }

    void removeNote (int track, int pitch, int step)
    {
        if (auto* note = findNote (track, pitch, step))
        {
            auto& undo = edit->getUndoManager();
            undo.beginNewTransaction ("Delete note");
            getClip (track)->getSequence().removeNote (*note, &undo);
        }
    }

    void beginEdit (const juce::String& name) { edit->getUndoManager().beginNewTransaction (name); }

    // 'step' is any step the note covers.
    void setLength (int track, int pitch, int step, int length)
    {
        if (auto* note = findNote (track, pitch, step))
            note->setStartAndLength (note->getStartBeat(), toLength (length), &edit->getUndoManager());
    }

    void changeVelocity (int track, int pitch, int step, int delta)
    {
        if (auto* note = findNote (track, pitch, step))
        {
            beginEdit ("Velocity");
            note->setVelocity (juce::jlimit (1, 127, note->getVelocity() + delta), &edit->getUndoManager());
        }
    }

    void undo() { edit->getUndoManager().undo(); }
    void redo() { edit->getUndoManager().redo(); }

    bool exportWav (const juce::File& file)
    {
        stop();
        return te::Renderer::renderToFile (*edit, file, false) && file.getSize() > 0;
    }

private:
    tracktion::TimeRange barRange() const
    {
        return { tracktion::TimePosition(),
                 edit->tempoSequence.toTime (tracktion::BeatPosition::fromBeats (4.0)) };
    }

    void updateLoop()
    {
        auto& transport = edit->getTransport();
        transport.setLoopRange (barRange());
        transport.looping = true;
    }

    te::MidiClip* getClip (int track) const
    {
        if (auto* audioTrack = te::getAudioTracks (*edit)[track])
            for (auto* clip : audioTrack->getClips())
                if (auto* midi = dynamic_cast<te::MidiClip*> (clip))
                    return midi;

        return nullptr;
    }

    static int toStep (double beats) { return juce::roundToInt (beats * 4.0); }
    static tracktion::BeatPosition toBeat (int step) { return tracktion::BeatPosition::fromBeats (step * 0.25); }
    static tracktion::BeatDuration toLength (int steps) { return tracktion::BeatDuration::fromBeats (steps * 0.25); }

    te::MidiNote* findNote (int track, int pitch, int step) const
    {
        if (auto* clip = getClip (track))
            for (auto* n : clip->getSequence().getNotes())
            {
                const int start = toStep (n->getStartBeat().inBeats());
                const int length = juce::jmax (1, toStep (n->getLengthBeats().inBeats()));

                if (n->getNoteNumber() == pitch && step >= start && step < start + length)
                    return n;
            }

        return nullptr;
    }

    void setUpTrack (int index)
    {
        edit->ensureNumberOfAudioTracks (index + 1);
        auto* track = te::getAudioTracks (*edit)[index];

        if (auto synth = edit->getPluginCache().createNewPlugin (te::FourOscPlugin::xmlTypeName, {}))
            track->pluginList.insertPlugin (synth, 0, nullptr);

        track->insertMIDIClip (barRange(), nullptr);
    }

    te::Engine engine { "AI DAW" };
    std::unique_ptr<te::Edit> edit;
};
