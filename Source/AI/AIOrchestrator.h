#pragma once
#include <string>
#include "../DawSession.h"
#include "IAIProvider.h"

inline const std::string musicProducerSystemPrompt =
    "You are an expert Music Producer, Mixing Engineer, and Mastering Engineer integrated inside a DAW. "
    "Receive the project state JSON and immediately invoke DAW tool functions to compose MIDI in key/scale "
    "with human velocity, apply high-pass EQ (80-120Hz) to prevent masking, maintain -6dB headroom, and "
    "master using EQ -> Glue Compression -> True-Peak Limiter (-1.0 dBTP) targeting -14 LUFS (streaming) "
    "or -8 LUFS (club). Summarize your actions briefly.";

// What this build can really do, so the model does not claim more.
inline const std::string capabilityNotes =
    "\n\nCurrent DAW limits: the only tools are set_tempo, set_length, set_track and write_notes. There are no "
    "EQ, compressor, limiter or loudness tools yet, so never claim to have used them; say they are not available. "
    "Mixing means track volume and pan. Make every tool call you need in this one reply; you get no results back. "
    "Time is in 16th-note steps from 0, with 16 steps per 4/4 bar. Drum tracks use pitch 36 kick, 38 snare, "
    "39 clap, 42 hi-hat. Middle C is 60. Put drum grooves on the Drums track and chord progressions on the Chords track.";

namespace orchestrator
{
    inline juce::var toolDeclarations()
    {
        return juce::JSON::parse (R"([
          {"name":"set_tempo","description":"Set the tempo.",
           "parameters":{"type":"object","properties":{"bpm":{"type":"number"}},"required":["bpm"]}},
          {"name":"set_length","description":"Set the pattern length in bars, 1 to 8.",
           "parameters":{"type":"object","properties":{"bars":{"type":"integer"}},"required":["bars"]}},
          {"name":"set_track","description":"Add a track, or rename it or set its mix. Creates the track if it does not exist.",
           "parameters":{"type":"object","properties":{"track":{"type":"string"},"new_name":{"type":"string"},
             "drums":{"type":"boolean"},"volume_db":{"type":"number"},"pan":{"type":"number","description":"-1 to 1"}},"required":["track"]}},
          {"name":"write_notes","description":"Write MIDI notes to a track. Use mode replace to edit or delete existing notes.",
           "parameters":{"type":"object","properties":{"track":{"type":"string"},
             "mode":{"type":"string","enum":["replace","append"]},
             "notes":{"type":"array","items":{"type":"object","properties":{"pitch":{"type":"integer"},"step":{"type":"integer"},
               "length":{"type":"integer"},"velocity":{"type":"integer"}},"required":["pitch","step","length","velocity"]}}}},
             "required":["track","mode","notes"]}}
        ])");
    }

    inline juce::String snapshot (const DawSession& session)
    {
        juce::Array<juce::var> tracks;

        for (int i = 0; i < session.getNumTracks(); ++i)
        {
            juce::Array<juce::var> notes;
            for (const auto& n : session.getNotes (i))
                notes.add (juce::Array<juce::var> { n.pitch, n.step, n.length, n.velocity });

            auto* t = new juce::DynamicObject();
            t->setProperty ("name", session.getTrackName (i));
            t->setProperty ("drums", session.isDrum (i));
            t->setProperty ("volume_db", juce::roundToInt (session.getVolumeDb (i)));
            t->setProperty ("pan", session.getPan (i));
            t->setProperty ("muted", session.isMuted (i));
            t->setProperty ("notes_pitch_step_length_velocity", notes);
            tracks.add (juce::var (t));
        }

        auto* root = new juce::DynamicObject();
        root->setProperty ("bpm", session.getBpm());
        root->setProperty ("bars", session.getBars());
        root->setProperty ("tracks", tracks);
        return juce::JSON::toString (juce::var (root), true);
    }

    // Applies all calls synchronously as ONE undo step. Returns a line per action.
    inline juce::StringArray execute (DawSession& session, const juce::Array<ToolCall>& calls)
    {
        juce::StringArray log;
        session.begin ("AI edit");

        for (const auto& call : calls)
        {
            const auto& a = call.args;

            if (call.name == "set_tempo" && a.hasProperty ("bpm"))
            {
                session.setBpm ((double) a["bpm"]);
                log.add ("Tempo " + juce::String (session.getBpm(), 1));
            }
            else if (call.name == "set_length" && a.hasProperty ("bars"))
            {
                session.setBars ((int) a["bars"]);
                log.add ("Length " + juce::String (session.getBars()) + " bar(s)");
            }
            else if (call.name == "set_track" || call.name == "write_notes")
            {
                const auto name = a["track"].toString().trim();
                if (name.isEmpty()) { log.add ("Skipped a call with no track name"); continue; }

                int track = session.findTrack (name);
                if (track < 0)
                    track = session.addTrack (name, (bool) a["drums"] || name.containsIgnoreCase ("drum"));
                if (track < 0) { log.add ("Skipped " + name + ": track limit reached"); continue; }

                if (call.name == "set_track")
                {
                    if (a.hasProperty ("volume_db")) session.setVolumeDb (track, (float) a["volume_db"]);
                    if (a.hasProperty ("pan"))       session.setPan (track, (float) a["pan"]);
                    if (a["new_name"].toString().isNotEmpty()) session.setTrackName (track, a["new_name"].toString());
                    log.add ("Updated track " + session.getTrackName (track));
                    continue;
                }

                const auto* notes = a["notes"].getArray();
                if (notes == nullptr) { log.add ("Skipped " + name + ": no notes"); continue; }

                const int limit = DawSession::maxBars * DawSession::stepsPerBar;
                int end = 0, written = 0;
                for (const auto& n : *notes)
                    end = juce::jmax (end, juce::jlimit (0, limit, (int) n["step"] + (int) n["length"]));

                if (end > session.getNumSteps())
                    session.setBars ((end + DawSession::stepsPerBar - 1) / DawSession::stepsPerBar);

                if (a["mode"].toString() == "replace")
                    session.clearNotes (track);

                for (const auto& n : *notes)
                {
                    const int step = n["step"];
                    if (step < 0 || step >= session.getNumSteps() || written >= 1024)
                        continue;

                    session.addNote (track, n["pitch"], step,
                                     juce::jlimit (1, session.getNumSteps() - step, (int) n["length"]), n["velocity"]);
                    ++written;
                }

                log.add (juce::String (written) + " notes on " + name);
            }
            else
            {
                log.add ("Skipped unsupported call: " + call.name);
            }
        }

        return log;
    }
}
