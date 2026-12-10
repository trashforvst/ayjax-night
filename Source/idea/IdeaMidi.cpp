#include "IdeaMidi.h"

namespace ayx::idea
{
    namespace
    {
        juce::File& testFolder() { static juce::File f; return f; }
    }

    juce::String trackMaskName (int mask)
    {
        if ((mask & allTracksMask) == allTracksMask) return "all";
        juce::StringArray parts;
        for (int t = 0; t < TrackCount; ++t) if ((mask >> t) & 1) parts.add (trackName (t));
        return parts.joinIntoString (" + ");
    }

    juce::MidiFile buildMidi (const IdeaSession& s, double bpm, int mask)
    {
        juce::MidiFile mf;
        mf.setTicksPerQuarterNote (ticksPerQuarter);

        juce::MidiMessageSequence head;
        auto name = juce::MidiMessage::textMetaEvent (3, s.fileStem());
        name.setTimeStamp (0.0);
        head.addEvent (name);
        auto tempo = juce::MidiMessage::tempoMetaEvent (juce::roundToInt (60000000.0 / juce::jlimit (20.0, 400.0, bpm)));
        tempo.setTimeStamp (0.0);
        head.addEvent (tempo);
        auto sig = juce::MidiMessage::timeSignatureMetaEvent (4, 4);
        sig.setTimeStamp (0.0);
        head.addEvent (sig);
        auto endHead = juce::MidiMessage::endOfTrack();
        endHead.setTimeStamp (static_cast<double> (s.idea().totalTicks()));
        head.addEvent (endHead);
        mf.addTrack (head);

        for (int t = 0; t < TrackCount; ++t)
        {
            if (((mask >> t) & 1) == 0) continue;
            juce::MidiMessageSequence seq;
            auto tn = juce::MidiMessage::textMetaEvent (3, trackName (t));
            tn.setTimeStamp (0.0);
            seq.addEvent (tn);
            for (const auto& n : s.renderTrack (t))
            {
                auto on = juce::MidiMessage::noteOn (1, n.pitch, static_cast<juce::uint8> (juce::jlimit (1, 127, n.velocity)));
                on.setTimeStamp (static_cast<double> (n.start));
                auto off = juce::MidiMessage::noteOff (1, n.pitch);
                off.setTimeStamp (static_cast<double> (n.start + n.length));
                seq.addEvent (on);
                seq.addEvent (off);
            }
            seq.sort();
            seq.updateMatchedPairs();
            auto end = juce::MidiMessage::endOfTrack();
            end.setTimeStamp (std::max (seq.getEndTime(), static_cast<double> (s.idea().totalTicks())));
            seq.addEvent (end);
            mf.addTrack (seq);
        }
        return mf;
    }

    bool writeMidi (const IdeaSession& s, double bpm, int mask, const juce::File& target)
    {
        const auto mf = buildMidi (s, bpm, mask);
        target.getParentDirectory().createDirectory();
        juce::TemporaryFile tmp (target);
        {
            juce::FileOutputStream out (tmp.getFile());
            if (! out.openedOk()) return false;
            if (! mf.writeTo (out, 1)) return false;
            out.flush();
            if (out.getStatus().failed()) return false;
        }
        return tmp.overwriteTargetFileWithTemporary();
    }

    juce::File dragFolder()
    {
        if (testFolder() != juce::File()) return testFolder();
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("AYJAX").getChildFile ("Night").getChildFile ("Idea MIDI");
    }

    void setDragFolderForTests (const juce::File& f) { testFolder() = f; }

    int cleanupDragFolder (int maxAgeHours, int maxFiles)
    {
        const auto dir = dragFolder();
        if (! dir.isDirectory()) return 0;
        auto files = dir.findChildFiles (juce::File::findFiles, false, "*.mid");
        std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
                   { return a.getLastModificationTime() > b.getLastModificationTime(); });       // neueste zuerst
        const auto limit = juce::Time::getCurrentTime() - juce::RelativeTime::hours (maxAgeHours);
        int removed = 0;
        for (int i = 0; i < files.size(); ++i)
            if (i >= maxFiles || files.getReference (i).getLastModificationTime() < limit)
                if (files.getReference (i).deleteFile()) ++removed;
        return removed;
    }

    juce::File writeDragFile (const IdeaSession& s, double bpm, int mask)
    {
        cleanupDragFolder();
        const juce::String suffix = (mask & allTracksMask) == allTracksMask ? juce::String() : " " + trackMaskName (mask);
        const auto name = juce::File::createLegalFileName (s.fileStem() + suffix + ".mid");
        const auto file = dragFolder().getChildFile (name);
        if (! writeMidi (s, bpm, mask, file)) return {};
        return file;
    }
}
