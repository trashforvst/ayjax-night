#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include "IdeaSession.h"

// IDEA – MIDI-Export: Standard-MIDI-Datei Format 1, 96 Ticks je Viertel.
// Spur 0: Tempo, 4/4, Name. Danach je eine Spur "Chords", "Melody", "Bass" (Kanal 1) – genau die Töne der Vorschau
// (Oktave, Transponieren, Slides, Humanize). Für Drag & Drop wird eine Datei im Benutzerordner angelegt; alte Dateien
// räumt cleanupDragFolder() auf.
namespace ayx::idea
{
    constexpr int allTracksMask = 0b111;

    juce::MidiFile buildMidi (const IdeaSession&, double bpm, int trackMask = allTracksMask);
    bool writeMidi (const IdeaSession&, double bpm, int trackMask, const juce::File& target);

    juce::File dragFolder();                                  // Dokumente/AYJAX/Night/Idea MIDI
    void setDragFolderForTests (const juce::File&);
    // schreibt die Datei für einen Drag (Name aus Idee + Spur) und räumt vorher alte Dateien weg
    juce::File writeDragFile (const IdeaSession&, double bpm, int trackMask);
    // löscht Dateien älter als maxAgeHours und alles über maxFiles (die ältesten zuerst)
    int cleanupDragFolder (int maxAgeHours = 48, int maxFiles = 40);

    juce::String trackMaskName (int trackMask);              // "all", "Chords", "Melody + Bass", ...
}
