// =============================================================================
//  CORROTTI BITCRUSH - PresetManager.cpp
// =============================================================================
#include "PresetManager.h"

#include "../core/FactoryPresets.h"
#include "../core/ParamSpecs.h"

namespace corrotti
{

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& state, juce::UndoManager& undo)
    : apvts (state), undoManager (undo)
{
    for (int i = 0; i < kNumParams; ++i)
        if (spec (i).inPresets)
            apvts.addParameterListener (spec (i).id, this);

    rescan();
    setCurrent (0, factoryPreset (0).name);
    modified = false;
}

PresetManager::~PresetManager()
{
    for (int i = 0; i < kNumParams; ++i)
        if (spec (i).inPresets)
            apvts.removeParameterListener (spec (i).id, this);
}

juce::File PresetManager::getUserPresetFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
               .getChildFile ("CORROTTI BITCRUSH")
               .getChildFile ("Presets");
}

void PresetManager::rescan()
{
    entries.clear();
    for (int i = 0; i < numFactoryPresets(); ++i)
    {
        const auto& p = factoryPreset (i);
        Entry e;
        e.name = p.name;
        e.category = p.category;
        e.tags = p.tags;
        e.factoryIndex = i;
        entries.push_back (e);
    }

    const auto folder = getUserPresetFolder();
    if (folder.isDirectory())
    {
        auto files = folder.findChildFiles (juce::File::findFiles, false, juce::String ("*") + kFileExtension);
        files.sort();
        for (const auto& f : files)
        {
            Entry e;
            e.name = f.getFileNameWithoutExtension();
            e.category = kUserCategory;
            e.file = f;
            entries.push_back (e);
        }
    }

    // keep the selection on the same preset if it still exists
    const auto name = getCurrentName();
    for (int i = 0; i < (int) entries.size(); ++i)
        if (entries[(size_t) i].name == name) { currentIndex = i; break; }

    sendChangeMessage();
}

juce::StringArray PresetManager::getCategories() const
{
    juce::StringArray cats;
    for (int i = 0; i < numFactoryCategories(); ++i)
        cats.add (factoryCategory (i));
    for (const auto& e : entries)
        cats.addIfNotAlreadyThere (e.category);
    return cats;
}

juce::String PresetManager::getCurrentName() const
{
    const juce::ScopedLock sl (nameLock);
    return currentName;
}

void PresetManager::setCurrent (int index, const juce::String& name)
{
    currentIndex = index;
    {
        const juce::ScopedLock sl (nameLock);
        currentName = name;
    }
    sendChangeMessage();
}

void PresetManager::restoreFromState (const juce::String& name, bool wasModified)
{
    {
        const juce::ScopedLock sl (nameLock);
        currentName = name.isNotEmpty() ? name : juce::String (factoryPreset (0).name);
    }
    modified = wasModified;
    indexNeedsResolve = true;
    sendChangeMessage();   // thread-safe (posted to the message thread)
}

int PresetManager::getCurrentIndex()
{
    if (indexNeedsResolve.exchange (false))
    {
        const auto name = getCurrentName();
        for (int i = 0; i < (int) entries.size(); ++i)
            if (entries[(size_t) i].name == name) { currentIndex = i; break; }
    }
    return currentIndex;
}

void PresetManager::parameterChanged (const juce::String&, float)
{
    if (! applying.load())
        modified = true;
}

void PresetManager::readCurrentValues (float* values) const
{
    for (int i = 0; i < kNumParams; ++i)
        values[i] = apvts.getRawParameterValue (spec (i).id)->load();
}

void PresetManager::applyValues (const float* values, const juce::String& undoName)
{
    undoManager.beginNewTransaction (undoName);
    applying = true;
    for (int i = 0; i < kNumParams; ++i)
    {
        const auto& s = spec (i);
        if (! s.inPresets)
            continue;
        if (auto* p = apvts.getParameter (s.id))
        {
            const float norm = p->convertTo0to1 (values[i]);
            if (std::abs (p->getValue() - norm) > 1.0e-7f)
                p->setValueNotifyingHost (norm);
        }
    }
    applying = false;
    modified = false;
}

bool PresetManager::loadPreset (int entryIndex)
{
    if (entryIndex < 0 || entryIndex >= (int) entries.size())
        return false;

    const auto& e = entries[(size_t) entryIndex];
    float values[kNumParams];
    readCurrentValues (values);
    setPresetDefaults (values);   // anything a preset does not mention goes back to default

    if (e.isFactory())
    {
        parsePresetData (factoryPreset (e.factoryIndex).data, values);
    }
    else
    {
        const auto xml = juce::XmlDocument::parse (e.file);
        if (xml == nullptr || ! xml->hasTagName ("CORROTTI_PRESET"))
            return false;

        for (auto* child : xml->getChildWithTagNameIterator ("PARAM"))
        {
            const int idx = indexOf (child->getStringAttribute ("id").toStdString());
            if (idx >= 0 && spec (idx).inPresets)
                values[idx] = snapToLegal (idx, (float) child->getDoubleAttribute ("value", spec (idx).defaultValue));
        }
    }

    applyValues (values, "Preset: " + e.name);
    setCurrent (entryIndex, e.name);
    return true;
}

void PresetManager::loadNext()
{
    if (! entries.empty())
        loadPreset ((getCurrentIndex() + 1) % (int) entries.size());
}

void PresetManager::loadPrevious()
{
    if (! entries.empty())
        loadPreset ((getCurrentIndex() + (int) entries.size() - 1) % (int) entries.size());
}

bool PresetManager::saveUserPreset (const juce::String& rawName, juce::String& errorMessage)
{
    const auto name = juce::File::createLegalFileName (rawName.trim());
    if (name.isEmpty())
    {
        errorMessage = "Nome del preset non valido.";
        return false;
    }

    const auto folder = getUserPresetFolder();
    if (! folder.isDirectory() && ! folder.createDirectory())
    {
        errorMessage = "Impossibile creare la cartella " + folder.getFullPathName();
        return false;
    }

    juce::XmlElement xml ("CORROTTI_PRESET");
    xml.setAttribute ("name", name);
    xml.setAttribute ("category", kUserCategory);
    xml.setAttribute ("plugin", "CORROTTI BITCRUSH");
    xml.setAttribute ("version", 1);

    float values[kNumParams];
    readCurrentValues (values);
    for (int i = 0; i < kNumParams; ++i)
    {
        if (! spec (i).inPresets)
            continue;
        auto* p = xml.createNewChildElement ("PARAM");
        p->setAttribute ("id", spec (i).id);
        p->setAttribute ("value", (double) values[i]);
    }

    const auto file = folder.getChildFile (name + kFileExtension);
    if (! xml.writeTo (file))
    {
        errorMessage = "Impossibile scrivere " + file.getFullPathName();
        return false;
    }

    rescan();
    for (int i = 0; i < (int) entries.size(); ++i)
        if (! entries[(size_t) i].isFactory() && entries[(size_t) i].file == file)
            setCurrent (i, name);
    modified = false;
    return true;
}

} // namespace corrotti
