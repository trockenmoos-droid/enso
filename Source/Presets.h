#pragma once

#include <juce_core/juce_core.h>

class EnsoProcessor;

namespace enso
{
int numFactoryPresets();
juce::String factoryPresetName (int index);
/** Sets every parameter and fills all eight pattern slots (slot 1 = the preset, 2–8 = variations). */
void buildFactoryPreset (int index, EnsoProcessor& p);
}
