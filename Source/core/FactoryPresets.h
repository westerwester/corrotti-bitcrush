// =============================================================================
//  CORROTTI BITCRUSH - FactoryPresets.h
//  Factory preset table + parser (pure C++, shared with the test-suite).
//  Preset data format:  "id=value; id=value; ..."  (real units, choices by name)
//  Parameters not listed fall back to their default value.
// =============================================================================
#pragma once

#include <string>

namespace corrotti
{

struct FactoryPreset
{
    const char* name;
    const char* category;
    const char* tags;       // free words used by the browser search
    const char* data;
};

int numFactoryPresets() noexcept;
const FactoryPreset& factoryPreset (int index) noexcept;

int numFactoryCategories() noexcept;
const char* factoryCategory (int index) noexcept;

/** Writes the default value of every preset-stored parameter into values[kNumParams]. */
void setPresetDefaults (float* values) noexcept;

/** Parses preset data on top of the current content of values[]. Returns false on unknown ids/values. */
bool parsePresetData (const char* data, float* values, std::string* errorOut = nullptr);

} // namespace corrotti
