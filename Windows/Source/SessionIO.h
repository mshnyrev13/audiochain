#pragma once
#include "GraphDocument.h"
#include <juce_core/juce_core.h>
namespace audiochain {
juce::Result saveSession(const GraphDocument&, const juce::File&);
juce::Result loadSession(const juce::File&, GraphDocument&);
juce::File defaultSessionFile();
}
