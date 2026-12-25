// =============================================================================
//  CORROTTI BITCRUSH - PresetManager.h
//  Factory + user presets. All public methods are message-thread only, except
//  getCurrentName() which is safe from any thread (used by getStateInformation).
// =============================================================================
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>
#include <vector>

namespace corrotti
{

class PresetManager final : public juce::ChangeBroadcaster,
                            private juce::AudioProcessorValueTreeState::Listener
{
public:
    struct Entry
    {
        juce::String name, category, tags;
        int          factoryIndex = -1;   // >= 0 for factory presets
        juce::File   file;                // user presets
        bool isFactory() const noexcept { return factoryIndex >= 0; }
    };

    static constexpr const char* kFileExtension = ".cbpreset";
    static constexpr const char* kUserCategory  = "User";

    PresetManager (juce::AudioProcessorValueTreeState& state, juce::UndoManager& undo);
    ~PresetManager() override;

    static juce::File getUserPresetFolder();

    void rescan();
    const std::vector<Entry>& getEntries() const noexcept { return entries; }
    juce::StringArray getCategories() const;

    bool loadPreset (int entryIndex);
    void loadNext();
    void loadPrevious();
    bool saveUserPreset (const juce::String& name, juce::String& errorMessage);

    int  getCurrentIndex();
    juce::String getCurrentName() const;
    bool isModified() const noexcept { return modified.load(); }

    /** Restores the displayed name after the host reloads a session (any thread). */
    void restoreFromState (const juce::String& name, bool wasModified);

private:
    void parameterChanged (const juce::String& parameterID, float newValue) override;
    void readCurrentValues (float* values) const;
    void applyValues (const float* values, const juce::String& undoName);
    void setCurrent (int index, const juce::String& name);

    juce::AudioProcessorValueTreeState& apvts;
    juce::UndoManager& undoManager;
    std::vector<Entry> entries;
    int currentIndex = 0;

    mutable juce::CriticalSection nameLock;
    juce::String currentName;
    std::atomic<bool> modified { false }, applying { false }, indexNeedsResolve { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PresetManager)
};

} // namespace corrotti
