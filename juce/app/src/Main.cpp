// Xplorer JUCE application entry point. [RQ-GUI-005..007, RQ-NFR-008]
#include "Application.hpp"

// The standalone format of the plugin target, with this application instead of
// that of JUCE, which opens an audio device. [RQ-VST-002, ADR-VST-001 (DEC-VST-002)]
JUCE_CREATE_APPLICATION_DEFINE(xplorer::app::XplorerApplication)
