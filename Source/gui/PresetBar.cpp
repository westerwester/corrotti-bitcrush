// =============================================================================
//  CORROTTI BITCRUSH - PresetBar.cpp
// =============================================================================
#include "PresetBar.h"

namespace corrotti::ui
{
using namespace juce;

namespace
{
    enum MenuIds { idSave = 100000, idOpenFolder, idRescan, idInit };
}

PresetBar::PresetBar (CorrottiBitcrushProcessor& p) : proc (p)
{
    for (auto* b : { &prev, &next, &save })
        addAndMakeVisible (b);
    addAndMakeVisible (name);

    prev.setTooltip ("Preset precedente");
    next.setTooltip ("Preset successivo");
    save.setTooltip ("Salva le impostazioni attuali come preset utente\n(Documenti/CORROTTI BITCRUSH/Presets)");
    name.setTooltip ("Clicca per aprire il browser dei preset (categorie factory + utente)");

    prev.onClick = [this] { proc.presets.loadPrevious(); };
    next.onClick = [this] { proc.presets.loadNext(); };
    save.onClick = [this] { showSaveDialog(); };
    name.onClick = [this] { showBrowser(); };

    proc.presets.addChangeListener (this);
    startTimerHz (6);
}

PresetBar::~PresetBar()
{
    stopTimer();
    proc.presets.removeChangeListener (this);
    if (dialog != nullptr)
        dialog->exitModalState (0);
    dialog.reset();
}

void PresetBar::resized()
{
    auto r = getLocalBounds();
    prev.setBounds (r.removeFromLeft (26));
    r.removeFromLeft (4);
    save.setBounds (r.removeFromRight (54));
    r.removeFromRight (4);
    next.setBounds (r.removeFromRight (26));
    r.removeFromRight (4);
    name.setBounds (r);
}

void PresetBar::changeListenerCallback (ChangeBroadcaster*)
{
    name.repaint();
}

void PresetBar::timerCallback()
{
    const bool m = proc.presets.isModified();
    if (m != lastModified)
    {
        lastModified = m;
        name.repaint();
    }
}

void PresetBar::NameDisplay::paintButton (Graphics& g, bool over, bool down)
{
    auto& pm = owner.proc.presets;
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (down ? col::violet.withAlpha (0.3f) : Colour (0xe00b0822));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (over ? col::violet : col::edgeDim);
    g.drawRoundedRectangle (r, 3.0f, 1.0f);

    auto t = r.reduced (8.0f, 0.0f);
    const int idx = pm.getCurrentIndex();
    String category = "USER";
    if (idx >= 0 && idx < (int) pm.getEntries().size())
        category = pm.getEntries()[(size_t) idx].category.toUpperCase();

    // pixel "folder" arrow on the right
    g.setColour (col::acid);
    const float ax = t.getRight() - 8.0f, ay = t.getCentreY() - 2.0f;
    g.fillRect (ax, ay, 7.0f, 2.0f);
    g.fillRect (ax + 2.0f, ay + 2.0f, 3.0f, 2.0f);
    t.removeFromRight (14.0f);

    g.setFont (mono (9.5f).withExtraKerningFactor (0.08f));
    g.setColour (col::acid.withAlpha (0.85f));
    g.drawText (category, t.removeFromTop (12.0f).translated (0.0f, 2.0f), Justification::centredLeft, true);

    String nm = pm.getCurrentName();
    if (pm.isModified()) nm << " *";
    g.setFont (mono (13.0f));
    g.setColour (col::text);
    g.drawText (nm, t.translated (0.0f, -1.0f), Justification::centredLeft, true);
}

void PresetBar::showBrowser()
{
    auto& pm = proc.presets;
    pm.rescan();
    const auto& entries = pm.getEntries();
    const int current = pm.getCurrentIndex();

    PopupMenu menu;
    menu.addSectionHeader ("CORROTTI BITCRUSH  -  PRESET BROWSER");
    for (const auto& cat : pm.getCategories())
    {
        PopupMenu sub;
        bool containsCurrent = false;
        for (int i = 0; i < (int) entries.size(); ++i)
        {
            if (entries[(size_t) i].category != cat)
                continue;
            sub.addItem (i + 1, entries[(size_t) i].name, true, i == current);
            containsCurrent = containsCurrent || i == current;
        }
        if (sub.getNumItems() > 0)
            menu.addSubMenu (cat, sub, true, nullptr, containsCurrent);
    }
    menu.addSeparator();
    menu.addItem (idSave, "Salva preset utente...");
    menu.addItem (idOpenFolder, "Apri cartella preset utente");
    menu.addItem (idRescan, "Aggiorna lista");

    Component::SafePointer<PresetBar> safe (this);
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (&name).withMinimumWidth (name.getWidth())
                                            .withStandardItemHeight (22),
                        [safe] (int result)
                        {
                            if (safe == nullptr || result == 0) return;
                            auto& presets = safe->proc.presets;
                            if (result == idSave)            safe->showSaveDialog();
                            else if (result == idOpenFolder)
                            {
                                const auto f = PresetManager::getUserPresetFolder();
                                f.createDirectory();
                                f.revealToUser();
                            }
                            else if (result == idRescan)     presets.rescan();
                            else                             presets.loadPreset (result - 1);
                        });
}

void PresetBar::showSaveDialog()
{
    if (dialog != nullptr && dialog->isCurrentlyModal())
        return;

    dialog = std::make_unique<AlertWindow> ("SALVA PRESET",
                                            "Nome del nuovo preset utente:",
                                            MessageBoxIconType::NoIcon);
    dialog->setLookAndFeel (&getLookAndFeel());
    String suggestion = proc.presets.getCurrentName();
    if (suggestion.startsWith ("Init")) suggestion = "My Crush";
    dialog->addTextEditor ("name", suggestion, "Nome");
    dialog->addButton ("SALVA", 1, KeyPress (KeyPress::returnKey));
    dialog->addButton ("ANNULLA", 0, KeyPress (KeyPress::escapeKey));

    Component::SafePointer<PresetBar> safe (this);
    dialog->enterModalState (true, ModalCallbackFunction::create ([safe] (int r)
                                                                  {
                                                                      if (safe != nullptr)
                                                                          safe->finishSave (r);
                                                                  }),
                             false);
}

void PresetBar::finishSave (int result)
{
    if (dialog == nullptr)
        return;
    const auto presetName = dialog->getTextEditorContents ("name");
    dialog->setVisible (false);

    if (result != 1)
        return;

    String error;
    if (! proc.presets.saveUserPreset (presetName, error))
        AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "CORROTTI BITCRUSH", error);
}

} // namespace corrotti::ui
