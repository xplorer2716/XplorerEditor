# Test suites: one executable per layer, Catch2 + CTest. [RQ-TST-001, ADR-JUC-003]
set(XPL_FIXTURES_DIR "${CMAKE_CURRENT_SOURCE_DIR}/fixtures")

add_executable(xpl_tests_smoke
    smoke/SmokeTests.cpp)
target_compile_definitions(xpl_tests_smoke PRIVATE
    XPL_FIXTURES_DIR="${XPL_FIXTURES_DIR}")
target_link_libraries(xpl_tests_smoke PRIVATE
    xpl_controller xpl_settings xpl_midi_juce
    xpl::warnings
    Catch2::Catch2WithMain)
catch_discover_tests(xpl_tests_smoke)

add_executable(xpl_tests_midi
    midi/MidiMessageTests.cpp
    midi/MockMidiBackendTests.cpp
    midi/SerializedOutputPortTests.cpp
    midi/SysexStreamIteratorTests.cpp)
target_compile_definitions(xpl_tests_midi PRIVATE
    XPL_FIXTURES_DIR="${XPL_FIXTURES_DIR}")
target_link_libraries(xpl_tests_midi PRIVATE
    xpl_midi xpl::warnings Catch2::Catch2WithMain)
catch_discover_tests(xpl_tests_midi)

add_executable(xpl_tests_midi_juce
    midi/JuceMidiBackendTests.cpp)
target_link_libraries(xpl_tests_midi_juce PRIVATE
    xpl_midi_juce xpl::warnings Catch2::Catch2WithMain)
catch_discover_tests(xpl_tests_midi_juce)

add_executable(xpl_tests_framework
    framework/AbstractParameterTests.cpp
    framework/AbstractToneTests.cpp
    framework/DualDictionaryTests.cpp
    framework/AbstractControllerTests.cpp
    framework/ServicesTests.cpp
    framework/FileUtilsTests.cpp
    framework/PortableFormatTests.cpp)
target_link_libraries(xpl_tests_framework PRIVATE
    xpl_framework xpl::warnings Catch2::Catch2WithMain)
catch_discover_tests(xpl_tests_framework)

add_executable(xpl_tests_model
    model/XpanderMultiPatchTests.cpp
    model/XpanderParameterTests.cpp
    model/XpanderSinglePatchTests.cpp
    model/XpanderToneTests.cpp
    model/XpanderToneIOTests.cpp)
target_compile_definitions(xpl_tests_model PRIVATE
    XPL_FIXTURES_DIR="${XPL_FIXTURES_DIR}")
target_link_libraries(xpl_tests_model PRIVATE
    xpl_model xpl::warnings Catch2::Catch2WithMain)
catch_discover_tests(xpl_tests_model)

add_executable(xpl_tests_settings
    settings/SettingsServiceTests.cpp)
target_link_libraries(xpl_tests_settings PRIVATE
    xpl_settings xpl::warnings Catch2::Catch2WithMain)
catch_discover_tests(xpl_tests_settings)

add_executable(xpl_tests_controller
    controller/MultiPatchEditorTests.cpp
    controller/SinglePatchNamesTests.cpp
    controller/XpanderControllerTests.cpp)
target_compile_definitions(xpl_tests_controller PRIVATE
    XPL_FIXTURES_DIR="${XPL_FIXTURES_DIR}")
target_link_libraries(xpl_tests_controller PRIVATE
    xpl_controller xpl::warnings Catch2::Catch2WithMain)
catch_discover_tests(xpl_tests_controller)

add_executable(xpl_tests_app
    app/ControlTableTests.cpp
    app/ParameterBindingRegistryTests.cpp
    app/PageFamilyModelTests.cpp
    app/ComboBoxSizingTests.cpp
    app/ModulationHighlightTests.cpp
    app/SegmentFontTests.cpp
    app/WindowGeometryTests.cpp
    # Menu identity invariants: id uniqueness and View-range overlap, checked
    # in the headless target because the GUI target that consumes them is off
    # by default. [RQ-QLT-002, RQ-QLT-010, ADR-QLT-001 (DEC-QLT-001)]
    app/MenuIdsTests.cpp
    # [RQ-MLT-021, ADR-MLT-002 (DEC-MLT-016)]
    app/ModeCommandsTests.cpp
    # Layout-independent piano key mapping: OS-free, JUCE-free, so it belongs
    # in the headless target and runs even with -DXPL_BUILD_APP=OFF.
    # [RQ-GUI-074, RQ-BLD-025]
    app/PianoKeyMappingTests.cpp
    # Key-label decision logic, measurer injected (ComboBoxSizing's own
    # pattern) so it stays JUCE-free too. [RQ-GUI-075, RQ-BLD-025]
    app/PianoKeyLabelPlanTests.cpp
    # Knob preset values and the preset keymap: both halves are OS-free and
    # JUCE-free, resolved against a fake KeyboardLayoutQuery exactly as the
    # piano mapping is. [RQ-GUI-079, RQ-GUI-080, RQ-BLD-025]
    app/KnobPresetValuesTests.cpp
    # Diagnostic-logger wiring: path/severity resolution is pure string and
    # integer logic, kept JUCE-free for the same reason. [RQ-FMW-070,
    # RQ-SET-008, RQ-BLD-025]
    app/LoggingConfigResolverTests.cpp
    # The session without any window. [RQ-VST-003]
    app/SessionTests.cpp
    # Host automation against a simulated Xpander. [RQ-VST-024, RQ-VST-028]
    app/HostAutomationTests.cpp
    # Commands that wait for the synth, in the application and in a plugin.
    # [RQ-VST-012, RQ-VST-025]
    app/SessionCommandTests.cpp
    # Settings of a plugin, part project, part user. [RQ-VST-010, RQ-VST-021]
    app/ProjectSettingsServiceTests.cpp
    # What the host can automate, and its permanence. [RQ-VST-004, RQ-VST-005]
    app/HostParameterListTests.cpp
    # Notes of the host. [RQ-VST-016, RQ-VST-017]
    app/HostPlayingTests.cpp)
target_compile_definitions(xpl_tests_app PRIVATE
    XPL_FIXTURES_DIR="${XPL_FIXTURES_DIR}")
target_link_libraries(xpl_tests_app PRIVATE
    xpl_app_core xpl::warnings Catch2::Catch2WithMain)
catch_discover_tests(xpl_tests_app)

# Run by hand, with a real Xpander; no window needed. [RQ-TST-012]
if(XPL_BUILD_HARDWARE_VALIDATION)
    add_executable(xpl_multi_hardware_check hardware/MultiHardwareCheck.cpp)
    target_link_libraries(xpl_multi_hardware_check PRIVATE
        xpl_controller xpl_midi_juce xpl::warnings)
endif()

# Real-metrics combo-box fit check. Needs JUCE graphics and the embedded font,
# so it only exists in an app-enabled build; the headless layer keeps its
# JUCE-free coverage untouched. This is what makes the RQ-GUI-047 fit promise
# verifiable per platform in CI: jassert only logs when no debugger is
# attached, so the development-build assertion cannot fail a run on its own.
# [RQ-GUI-047, RQ-GUI-048, RQ-DSN-096, ADR-JUC-022 (DEC-JUC-050)]
if(XPL_BUILD_APP)
    # The target X11::X11, found for juce/app, is not visible from here, while
    # these tests link the same code. [RQ-BLD-025, RQ-VST-001]
    if(UNIX AND NOT APPLE)
        find_package(X11 REQUIRED)
    endif()

    # The window and what it needs. The application target does not turn their
    # warnings into errors, so this one does not either. [RQ-VST-003]
    set(XPL_WINDOW_SOURCES
        ../app/src/SessionFactory.cpp
        ../app/src/JuceEventDispatcher.cpp
        ../app/src/MainComponent.cpp
        ../app/src/ModeTabs.cpp
        ../app/src/PanelPainter.cpp
        ../app/src/MultiLayout.cpp
        ../app/src/MultiControls.cpp
        ../app/src/VoiceColumn.cpp
        ../app/src/ZoneBlock.cpp
        ../app/src/ZoneKeyboard.cpp
        ../app/src/MultiPanel.cpp
        ../app/src/PageFamilyBlock.cpp
        ../app/src/VfdDisplayHelper.cpp
        ../app/src/SettingsDialog.cpp
        ../app/src/PianoWindow.cpp
        ../app/src/PianoLabelledKeyboardComponent.cpp)
    set_source_files_properties(${XPL_WINDOW_SOURCES} PROPERTIES
        COMPILE_OPTIONS "$<IF:$<CXX_COMPILER_ID:MSVC>,/WX-,-Wno-error>")
    add_executable(xpl_tests_app_juce
        app/ComboBoxRealMetricsTests.cpp
        app/VfdSegmentRendererTests.cpp
        # DisplayPanel::setLines uppercases every line before rendering
        # (the physical Xpander VFD has no lowercase capability), pinned
        # against the real component so the test exercises the same
        # buffered-paint path the app does. [RQ-GUI-049, PLAN-GUI-015]
        app/DisplayPanelTests.cpp
        ../app/src/DisplayPanel.cpp
        app/BackgroundRendererTests.cpp
        # Section vertical rhythm. Reads DesignTokens.hpp (hence this
        # JUCE-linked target rather than the headless one) but instantiates no
        # juce::Graphics: it asserts layout constants against the control table.
        # [RQ-CLR-010, ADR-CLR-001 (DEC-CLR-001-D)]
        app/SectionRhythmTests.cpp
        app/ShortcutIconTests.cpp
        app/DialogIconTests.cpp
        app/BoundRadioGroupTests.cpp
        # Each bound widget reports a user edit to the registry under its own
        # parameter name. [RQ-GUI-030, RQ-QLT-017, TASK-QLT-014]
        app/BoundControlsEditTests.cpp
        app/LedPanelGeometryTests.cpp
        app/DialogsPatchNameTests.cpp
        app/SbomReaderTests.cpp
        # The double-click -> inline numeric entry now lives on
        # NumericEntryKnob, shared by BoundKnob and the modulation-matrix
        # amount knob. [RQ-GUI-034, PLAN-GUI-009 (TASK-GUI-036)]
        app/NumericEntryKnobTests.cpp
        ../app/src/NumericEntryKnob.cpp
        # Combo item lists must stay within the RQ-GUI-016 6-source cap, which
        # can only be pinned against real juce::ComboBox instances and the
        # control table their bounds come from. [RQ-GUI-016, ADR-JUC-036]
        app/ModMatrixPanelTests.cpp
        ../app/src/ModMatrixPanel.cpp
        # The knob LED colour is retuned in place for live preview, so the
        # values derived from it at construction can now go stale where a
        # rebuild made that impossible. [RQ-GUI-073, ADR-JUC-020 (DEC-JUC-113)]
        app/XplorerLookAndFeelTests.cpp
        ../app/src/XplorerLookAndFeel.cpp
        ../app/src/VfdSegmentRenderer.cpp
        ../app/src/BackgroundRenderer.cpp
        ../app/src/ShortcutIcons.cpp
        ../app/src/DialogIcons.cpp
        ../app/src/BlockPalette.cpp
        # BoundControls carries the RQ-GUI-053 orientation rule, which is a
        # widget-geometry decision: it can only be pinned against real
        # juce::Component bounds. [RQ-GUI-053, ADR-JUC-016 (DEC-JUC-086)]
        ../app/src/BoundControls.cpp
        ../app/src/BlockPalette.cpp
        # isPatchNameValid needs the whole translation unit (AlertWindow-based
        # dialogs, controller/settings/midi includes) to compile alongside it.
        # [RQ-GUI-025]
        ../app/src/Dialogs.cpp
        # The SPDX reader is pure data in / data out by design, precisely so its
        # field mapping, filtering and failure results can be pinned without a
        # display. [RQ-GUI-057, ADR-ABT-001 (DEC-ABT-006)]
        ../app/src/SbomReader.cpp
        # JuceFileLoggerSink needs real juce::FileLogger file I/O, hence this
        # target rather than the headless one. [RQ-FMW-070, ADR-FMW-001
        # (DEC-FMW-001)]
        app/LoggingSinkTests.cpp
        ../app/src/LoggingSink.cpp
        # The real window over a simulated MIDI output, closed and reopened as a
        # plugin host does. [RQ-VST-003, ADR-VST-001 (DEC-VST-001)]
        app/SessionWindowTests.cpp
        # The tabs of the two modes, over a simulated MIDI output. [RQ-MLT-001, RQ-MLT-002, RQ-MLT-015]
        app/ModeTabsTests.cpp
        # [RQ-MLT-004, RQ-MLT-005, RQ-MLT-006, RQ-MLT-007, RQ-MLT-008, RQ-MLT-016]
        app/MultiLayoutTests.cpp
        app/MultiPanelTests.cpp
        # [RQ-MLT-003, RQ-MLT-009, RQ-MLT-012, RQ-MLT-013, RQ-MLT-021]
        app/MultiCommandsTests.cpp
        ${XPL_WINDOW_SOURCES})
    if(WIN32)
        target_sources(xpl_tests_app_juce PRIVATE ../app/src/PianoKeyboardLayoutQuery_windows.cpp)
    elseif(APPLE)
        target_sources(xpl_tests_app_juce PRIVATE ../app/src/PianoKeyboardLayoutQuery_mac.cpp)
        target_link_libraries(xpl_tests_app_juce PRIVATE "-framework Carbon")
    else()
        target_sources(xpl_tests_app_juce PRIVATE ../app/src/PianoKeyboardLayoutQuery_linux.cpp)
        target_link_libraries(xpl_tests_app_juce PRIVATE X11::X11)
    endif()
    target_include_directories(xpl_tests_app_juce PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../app/src)
    # Same JUCE feature switches as the app target, so this test compiles the
    # very same juce_core/juce_graphics configuration the shipped binary does.
    target_compile_definitions(xpl_tests_app_juce PRIVATE
        JUCE_USE_CURL=0
        JUCE_WEB_BROWSER=0
        JUCE_STANDALONE_APPLICATION=1
        JUCE_APPLICATION_NAME_STRING="Xplorer"
        XPL_VERSION_FULL_STRING="${XPL_VERSION_FULL}"
        XPL_FIXTURES_DIR="${XPL_FIXTURES_DIR}")
    # juce_gui_extra + xpl_settings come in with BackgroundRenderer/BlockPalette
    # (BackgroundRenderer.hpp includes juce_gui_extra; BlockPalette.hpp includes
    # AllUsersSettings.hpp), so the paint-order test of RQ-GUI-051 can render the
    # real painter rather than a re-implementation of it. [ADR-JUC-027]
    target_link_libraries(xpl_tests_app_juce PRIVATE
        xpl_app_core xpl_settings xpl_midi_juce XplorerAssets
        juce::juce_graphics juce::juce_gui_extra juce::juce_events juce::juce_audio_utils
        xpl::warnings Catch2::Catch2WithMain)
    catch_discover_tests(xpl_tests_app_juce)

    # The plugin as its host uses it, with the very code of the product.
    # [RQ-VST-001, RQ-VST-003, RQ-VST-026]
    add_executable(xpl_tests_plugin
        plugin/ProcessorTests.cpp
        plugin/HostParametersTests.cpp
        plugin/ProjectStateTests.cpp
        plugin/PluginWindowTests.cpp
        # Hidden: draws the pictures of the user manual. [RQ-DOC-001]
        plugin/ManualPictures.cpp
        plugin/TransferProgressTests.cpp
        plugin/ProjectOpeningTests.cpp
        plugin/RestorationTests.cpp
        # Code of the application, which the shared target does not have.
        # [RQ-GUI-085]
        plugin/ApplicationTests.cpp
        ../app/src/Application.cpp)
    target_include_directories(xpl_tests_plugin SYSTEM PRIVATE
        $<TARGET_PROPERTY:XplorerApp,INCLUDE_DIRECTORIES>)
    target_compile_definitions(xpl_tests_plugin PRIVATE
        $<TARGET_PROPERTY:XplorerApp,COMPILE_DEFINITIONS>)
    target_link_libraries(xpl_tests_plugin PRIVATE
        XplorerApp xpl_app_core xpl_midi xpl::warnings Catch2::Catch2WithMain)
    catch_discover_tests(xpl_tests_plugin)

    # Run by hand, with a real synth. [RQ-TST-009]
    if(XPL_BUILD_HARDWARE_VALIDATION)
        add_executable(xpl_hardware_validation hardware/HardwareValidation.cpp)
        target_include_directories(xpl_hardware_validation SYSTEM PRIVATE
            $<TARGET_PROPERTY:XplorerApp,INCLUDE_DIRECTORIES>)
        target_compile_definitions(xpl_hardware_validation PRIVATE
            $<TARGET_PROPERTY:XplorerApp,COMPILE_DEFINITIONS>)
        target_link_libraries(xpl_hardware_validation PRIVATE
            XplorerApp xpl_app_core xpl_midi_juce xpl::warnings)
    endif()

    # Program of Steinberg that checks a VST3 plugin, in a build of its own.
    # [RQ-VST-026]
    include(ExternalProject)
    set(XPL_VALIDATOR_FOLDER "${CMAKE_CURRENT_BINARY_DIR}/vst3-validator")
    set(XPL_VALIDATOR_TIMEOUT_SECONDS 300)
    ExternalProject_Add(xpl_vst3_validator
        SOURCE_DIR "${vst3validator_SOURCE_DIR}"
        BINARY_DIR "${XPL_VALIDATOR_FOLDER}"
        CMAKE_ARGS
            -DCMAKE_BUILD_TYPE=Release
            -DSMTG_ENABLE_VSTGUI_SUPPORT=OFF
            -DSMTG_ENABLE_VST3_PLUGIN_EXAMPLES=OFF
            -DSMTG_ENABLE_VST3_HOSTING_EXAMPLES=OFF
            -DSMTG_RUN_VST_VALIDATOR=OFF
        BUILD_COMMAND "${CMAKE_COMMAND}" --build "${XPL_VALIDATOR_FOLDER}" --config Release --target validator
        INSTALL_COMMAND "")
    add_test(NAME "VST3 validator [RQ-VST-026]"
        COMMAND "${XPL_VALIDATOR_FOLDER}/bin/Release/validator${CMAKE_EXECUTABLE_SUFFIX}"
                "$<TARGET_GENEX_EVAL:XplorerApp_VST3,$<TARGET_PROPERTY:XplorerApp_VST3,JUCE_PLUGIN_ARTEFACT_FILE>>")
    set_tests_properties("VST3 validator [RQ-VST-026]" PROPERTIES TIMEOUT ${XPL_VALIDATOR_TIMEOUT_SECONDS})
endif()
