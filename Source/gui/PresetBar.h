// =============================================================================
//  CORROTTI BITCRUSH - PresetBar.h
//  Preset browser: category sub-menus (factory + user), prev / next, save.
// =============================================================================
#pragma once

#include "Theme.h"
#include "../plugin/PluginProcessor.h"

namespace corrotti::ui
{

class PresetBar final : public juce::Component, private juce::ChangeListener, private juce::Timer
{
public:
    explicit PresetBar (CorrottiBitcrushProcessor&);
    ~PresetBar() override;

    void resized() override;

private:
    class NameDisplay final : public juce::Button
    {
    public:
        explicit NameDisplay (PresetBar& o) : juce::Button ("preset"), owner (o) {}
        void paintButton (juce::Graphics&, bool over, bool down) override;
    private:
        PresetBar& owner;
    };

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void showBrowser();
    void showSaveDialog();
    void finishSave (int result);

    CorrottiBitcrushProcessor& proc;
    juce::TextButton prev { "<" }, next { ">" }, save { "SAVE" };
    NameDisplay name { *this };
    std::unique_ptr<juce::AlertWindow> dialog;
    bool lastModified = false;
};

} // namespace corrotti::ui
