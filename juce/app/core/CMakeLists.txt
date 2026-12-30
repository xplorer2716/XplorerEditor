# xpl_app_core: UI-framework-free application logic (control table, binding
# registry, page-family logic) — headless-testable. [ADR-JUC-006]
add_library(xpl_app_core STATIC
    src/ControlTable.cpp
    src/ParameterBindingRegistry.cpp
    src/Session.cpp
    src/HostMailbox.cpp
    src/CommandThread.cpp
    src/ProjectSettingsService.cpp
    src/HostParameterList.cpp
    src/HostPlaying.cpp
    src/ControlMetadata.cpp
    src/ComboBoxSizing.cpp
    src/PageFamilyModel.cpp
    src/ModulationHighlight.cpp
    src/MidiAutomationTable.cpp
    src/SegmentFont.cpp
    src/PianoKeyMapping.cpp
    src/KnobPresetValues.cpp
    src/LoggingConfigResolver.cpp)
target_include_directories(xpl_app_core PUBLIC include)
target_link_libraries(xpl_app_core PUBLIC xpl_controller PRIVATE xpl::warnings)
