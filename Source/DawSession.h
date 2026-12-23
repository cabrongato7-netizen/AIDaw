#pragma once
#include <tracktion_engine/tracktion_engine.h>

namespace te = tracktion::engine;

// Owns the Tracktion Engine and the Edit, which is the single source of project state.
class DawSession
{
public:
    static constexpr int numTracks = 4, numSteps = 16;
    static constexpr int pitches[numTracks] { 36, 48, 60, 72 };

    DawSession()
    {
        edit = te::Edit::createSingleTrackEdit (engine);
        edit->ensureNumberOfAudioTracks (numTracks);

        for (auto* track : te::getAudioTracks (*edit))
        {
            if (auto synth = edit->getPluginCache().createNewPlugin (te::FourOscPlugin::xmlTypeName, {}))
                track->pluginList.insertPlugin (synth, 0, nullptr);

            track->insertMIDIClip (barRange(), nullptr);
        }

        updateLoop();
        edit->getUndoManager().clearUndoHistory();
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

    bool isStepOn (int track, int step) const { return findNote (track, step) != nullptr; }

    void toggleStep (int track, int step)
    {
        auto* clip = getClip (track);
        if (clip == nullptr)
            return;

        auto& undo = edit->getUndoManager();
        undo.beginNewTransaction ("Toggle step");

        if (auto* note = findNote (track, step))
            clip->getSequence().removeNote (*note, &undo);
        else
            clip->getSequence().addNote (pitches[track],
                                         tracktion::BeatPosition::fromBeats (step * 0.25),
                                         tracktion::BeatDuration::fromBeats (0.25),
                                         100, 0, &undo);
    }

    void undo() { edit->getUndoManager().undo(); }
    void redo() { edit->getUndoManager().redo(); }

    bool exportWav (const juce::File& file)
    {
        stop();
        return te::Renderer::renderToFile (*edit, file, false);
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

    te::MidiNote* findNote (int track, int step) const
    {
        if (auto* clip = getClip (track))
            for (auto* note : clip->getSequence().getNotes())
                if (std::abs (note->getStartBeat().inBeats() - step * 0.25) < 0.01)
                    return note;

        return nullptr;
    }

    te::Engine engine { "AI DAW" };
    std::unique_ptr<te::Edit> edit;
};
