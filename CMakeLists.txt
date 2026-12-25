cmake_minimum_required(VERSION 3.22)
project(AyjaxNight VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Windows: C++-Runtime fest einbauen, damit der Kunde kein Visual-C++-Paket nachinstallieren muss
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# macOS: Universal Binary (Intel + Apple Silicon), ab macOS 10.13
if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS")
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Mac architectures" FORCE)
    endif()
endif()

option(AYJAX_BUILD_AU    "Audio Unit mitbauen (nur macOS)" OFF)
option(AYJAX_BUILD_TESTS "Test-Programm mitbauen" ON)

# JUCE liegt als Unterordner im Projekt (nicht im Repo):
#   git init JUCE && git -C JUCE fetch --depth 1 https://github.com/juce-framework/JUCE.git 454fe891acc8204f99f4ef1e3a28c84b1a4da145 && git -C JUCE checkout FETCH_HEAD
# Gleicher Stand wie in AYJAX Visuals und AYJAX Places (JUCE 9.0.4).
add_subdirectory(JUCE)

set(AYJAX_FORMATS VST3 Standalone)
if(APPLE AND AYJAX_BUILD_AU)
    list(APPEND AYJAX_FORMATS AU)
endif()

# Instrument: FL Studio lädt es als Generator und schickt MIDI aus dem Piano-Roll.
# Herstellercode Ayjx = gleiche Firma wie Visuals/Places (so verlangt es Apple für AU); Plugin-Code Aynt ist eindeutig.
juce_add_plugin(AyjaxNight
    PLUGIN_MANUFACTURER_CODE Ayjx
    PLUGIN_CODE Aynt
    FORMATS ${AYJAX_FORMATS}
    PRODUCT_NAME "AYJAX NIGHT"
    COMPANY_NAME "AYJAX"
    COMPANY_WEBSITE "https://ayjax.com"
    BUNDLE_ID "com.ayjax.night"
    DESCRIPTION "Dark melodic bells, plucks and pads - no samples"
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

# Schriften (SIL Open Font License 1.1) sind eingebettet: beim Kunden muss nichts installiert werden.
juce_add_binary_data(AyjaxNightFonts HEADER_NAME NightFonts.h NAMESPACE NightFonts SOURCES
    Assets/fonts/IBMPlexSans-Regular.ttf
    Assets/fonts/IBMPlexSans-Medium.ttf
    Assets/fonts/IBMPlexSans-SemiBold.ttf
    Assets/fonts/Michroma-Regular.ttf)
set_target_properties(AyjaxNightFonts PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Werkspresets als Daten (JSON), nicht als Code
file(GLOB AYJAX_PRESET_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/Source/presets/factory/*.json)
juce_add_binary_data(AyjaxNightPresets HEADER_NAME NightPresets.h NAMESPACE NightPresets SOURCES ${AYJAX_PRESET_FILES})
set_target_properties(AyjaxNightPresets PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Klänge für Sound A/B (fertige Layer) als Daten
file(GLOB AYJAX_SOURCE_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/Source/presets/sources/*.json)
juce_add_binary_data(AyjaxNightSources HEADER_NAME NightSources.h NAMESPACE NightSources SOURCES ${AYJAX_SOURCE_FILES})
set_target_properties(AyjaxNightSources PROPERTIES POSITION_INDEPENDENT_CODE ON)

# IDEA: Stil-Profile als Daten (zum Tunen die JSON-Datei ändern und neu bauen)
juce_add_binary_data(AyjaxNightIdea HEADER_NAME NightIdea.h NAMESPACE NightIdea SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/Source/music/idea/idea_profiles.json)
set_target_properties(AyjaxNightIdea PROPERTIES POSITION_INDEPENDENT_CODE ON)

set(AYJAX_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Params.cpp
    Source/Macros.cpp
    Source/Synth.cpp
    Source/engines/EngineRegistry.cpp
    Source/engines/BellEngine.cpp
    Source/engines/PluckEngine.cpp
    Source/engines/PadEngine.cpp
    Source/engines/AirEngine.cpp
    Source/engines/KeysEngine.cpp
    Source/engines/VoxEngine.cpp
    Source/engines/GrainEngine.cpp
    Source/engines/TineEngine.cpp
    Source/engines/BodyEngine.cpp
    Source/music/NoteProcessor.cpp
    Source/music/Arpeggiator.cpp
    Source/music/idea/Theory.cpp
    Source/music/idea/Profiles.cpp
    Source/music/idea/Generator.cpp
    Source/music/idea/DefaultProfiles.cpp
    Source/idea/IdeaSequencer.cpp
    Source/idea/IdeaSession.cpp
    Source/idea/IdeaMidi.cpp
    Source/presets/PresetLibrary.cpp
    Source/presets/SourceLibrary.cpp
    Source/ui/shared/UiTokens.cpp
    Source/ui/Widgets.cpp
    Source/ui/Keyboard.cpp
    Source/ui/NightBackground.cpp
    Source/ui/PresetBrowser.cpp
    Source/idea/IdeaPanel.cpp
    Source/ui/Controls.cpp)

target_sources(AyjaxNight PRIVATE ${AYJAX_SOURCES})
target_include_directories(AyjaxNight PUBLIC Source)
# JUCE-Header als System-Header: die strengen Warnungen gelten nur für unseren eigenen Code
target_include_directories(AyjaxNight SYSTEM PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/JUCE/modules)

target_compile_definitions(AyjaxNight PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_MODAL_LOOPS_PERMITTED=0)

target_link_libraries(AyjaxNight
    PRIVATE
        AyjaxNightFonts
        AyjaxNightPresets
        AyjaxNightSources
        AyjaxNightIdea
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# Eigener Code: strenge Warnungen (JUCE-Empfehlung oben plus diese)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set_source_files_properties(${AYJAX_SOURCES} PROPERTIES COMPILE_OPTIONS "-Wextra;-Wnon-virtual-dtor;-Wold-style-cast;-Wnull-dereference;-Wdouble-promotion;-Wshadow")
elseif(MSVC)
    set_source_files_properties(${AYJAX_SOURCES} PROPERTIES COMPILE_OPTIONS "/W4")
endif()

#===================================================================================================
# Test-Programm ohne Oberfläche (MIDI, Stimmung, Aliasing, Zustand, Rechenzeit, Hörproben) - mit --shots die Bildschirmfotos.
if(AYJAX_BUILD_TESTS)
    add_executable(NightTests)
    set(AYJAX_TEST_SOURCES Tests/TestMain.cpp Tests/AudioTests.cpp Tests/StateTests.cpp Tests/RenderTests.cpp Tests/ShotTests.cpp Tests/FeatureTests.cpp Tests/SimilarityTests.cpp Tests/V3Tests.cpp Tests/V4Tests.cpp Tests/QualityTests.cpp Tests/IdeaTests.cpp Tests/IdeaPlayTests.cpp Tests/BodyTests.cpp)
    target_sources(NightTests PRIVATE ${AYJAX_TEST_SOURCES})
    target_compile_definitions(NightTests PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_MODAL_LOOPS_PERMITTED=0
        AYJAX_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    target_include_directories(NightTests PRIVATE Source)
    target_link_libraries(NightTests PRIVATE
        AyjaxNight
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
    target_include_directories(NightTests PRIVATE $<TARGET_PROPERTY:AyjaxNight,INCLUDE_DIRECTORIES>)
    target_compile_definitions(NightTests PRIVATE $<TARGET_PROPERTY:AyjaxNight,COMPILE_DEFINITIONS>)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        set_source_files_properties(${AYJAX_TEST_SOURCES} PROPERTIES COMPILE_OPTIONS "-Wextra;-Wnon-virtual-dtor")
    endif()
endif()

#===================================================================================================
# Prüfprogramm, das das fertige VST3 wie eine DAW lädt (eigener JUCE-Host, unabhängig vom Plugin-Code)
if(AYJAX_BUILD_TESTS)
    juce_add_console_app(NightHostCheck PRODUCT_NAME "NightHostCheck")
    target_sources(NightHostCheck PRIVATE Tests/HostCheck/HostCheck.cpp)
    target_compile_definitions(NightHostCheck PRIVATE
        JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_MODAL_LOOPS_PERMITTED=0)
    target_include_directories(NightHostCheck SYSTEM PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/JUCE/modules)
    target_link_libraries(NightHostCheck PRIVATE
        juce::juce_audio_utils
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
endif()

