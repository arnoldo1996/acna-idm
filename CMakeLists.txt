cmake_minimum_required(VERSION 3.22)

project(AcnaIdm
        VERSION 0.1.0
        DESCRIPTION "ACNA IDM - eight-track IDM groovebox and sequencer"
        LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

if(MSVC)
  add_compile_options(/utf-8)
endif()

option(ACNA_IDM_BUILD_PLUGIN "Build the JUCE standalone app and VST3" ON)
option(ACNA_IDM_BUILD_TESTS "Build the engine test suite" ON)
option(ACNA_IDM_BUILD_TOOLS "Build the offline demo renderer" ON)

# ---------------------------------------------------------------------------
# Vendored Mutable Instruments Plaits DSP (portable subset, as used by
# ACNA PLAITBOX). MIT licensed; see THIRD_PARTY_NOTICES.md.
# ---------------------------------------------------------------------------

set(ACNA_EURORACK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/eurorack")

if(NOT EXISTS "${ACNA_EURORACK_DIR}/plaits/dsp/voice.cc")
  message(FATAL_ERROR
    "Plaits DSP sources not found at ${ACNA_EURORACK_DIR}.\n"
    "Restore third_party/eurorack from ACNA PLAITBOX or clone pichenettes/eurorack.")
endif()

file(GLOB_RECURSE PLAITS_DSP_SOURCES CONFIGURE_DEPENDS
  "${ACNA_EURORACK_DIR}/plaits/dsp/*.cc")

add_library(acna_plaits_dsp STATIC
  ${PLAITS_DSP_SOURCES}
  "${ACNA_EURORACK_DIR}/plaits/resources.cc"
  "${ACNA_EURORACK_DIR}/stmlib/dsp/units.cc"
  "${ACNA_EURORACK_DIR}/stmlib/utils/random.cc")

set_target_properties(acna_plaits_dsp PROPERTIES
  POSITION_INDEPENDENT_CODE ON
  CXX_STANDARD 17
  FOLDER "ThirdParty")

target_compile_definitions(acna_plaits_dsp PUBLIC TEST _USE_MATH_DEFINES NOMINMAX)
target_include_directories(acna_plaits_dsp PUBLIC "${ACNA_EURORACK_DIR}")
if(MSVC)
  target_compile_options(acna_plaits_dsp PRIVATE /W0 /wd4244 /wd4305 /wd4267)
else()
  target_compile_options(acna_plaits_dsp PRIVATE -w)
endif()

# ---------------------------------------------------------------------------
# Engine core. Deliberately JUCE-free so it can be tested headlessly and
# rendered offline with the exact same signal path as the plug-in.
# ---------------------------------------------------------------------------

add_library(acna_idm_core STATIC
  Source/Core/IdmTypes.cpp
  Source/Core/ModelCatalog.cpp
  Source/Core/Pattern.cpp
  Source/Core/Sample.cpp
  Source/Core/Sequencer.cpp
  Source/Core/Song.cpp
  Source/DSP/PlaitsAdapter.cpp
  Source/DSP/VoiceInstance.cpp
  Source/Engine/Engines/AnalogDrumVoice.cpp
  Source/Engine/Engines/CustomVoice.cpp
  Source/Engine/Engines/DigitalVoice.cpp
  Source/Engine/Engines/FmVoice.cpp
  Source/Engine/Engines/GranularVoice.cpp
  Source/Engine/Engines/PluckVoice.cpp
  Source/Engine/Engines/SamplerVoice.cpp
  Source/Engine/Engines/WavetableVoice.cpp
  Source/Engine/MasterFx.cpp
  Source/Engine/GrooveEngine.cpp)

target_include_directories(acna_idm_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/Source")
target_link_libraries(acna_idm_core PUBLIC acna_plaits_dsp)
target_compile_definitions(acna_idm_core PUBLIC _USE_MATH_DEFINES NOMINMAX)
if(MSVC)
  target_compile_options(acna_idm_core PRIVATE /W4 /WX- /permissive- /Zc:__cplusplus /utf-8)
else()
  target_compile_options(acna_idm_core PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------

if(ACNA_IDM_BUILD_TESTS)
  enable_testing()
  add_executable(AcnaIdmTests Tests/EngineTests.cpp)
  target_link_libraries(AcnaIdmTests PRIVATE acna_idm_core)
  target_compile_definitions(AcnaIdmTests PRIVATE _USE_MATH_DEFINES NOMINMAX)
  set_target_properties(AcnaIdmTests PROPERTIES FOLDER "Tests")
  add_test(NAME AcnaIdmTests COMMAND AcnaIdmTests)
endif()

# ---------------------------------------------------------------------------
# Offline demo renderer
# ---------------------------------------------------------------------------

if(ACNA_IDM_BUILD_TOOLS)
  add_executable(AcnaIdmRender Tools/RenderDemo.cpp)
  target_link_libraries(AcnaIdmRender PRIVATE acna_idm_core)
  target_compile_definitions(AcnaIdmRender PRIVATE _USE_MATH_DEFINES NOMINMAX)
  set_target_properties(AcnaIdmRender PROPERTIES FOLDER "Tools")
endif()

# ---------------------------------------------------------------------------
# JUCE application + VST3
# ---------------------------------------------------------------------------

if(ACNA_IDM_BUILD_PLUGIN)
  include(FetchContent)

  set(ACNA_JUCE_DIR "" CACHE PATH "Local JUCE checkout (must contain modules/)")
  if(ACNA_JUCE_DIR AND EXISTS "${ACNA_JUCE_DIR}/CMakeLists.txt")
    add_subdirectory("${ACNA_JUCE_DIR}" "${CMAKE_BINARY_DIR}/JUCE")
  else()
    FetchContent_Declare(JUCE
      GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
      GIT_TAG 8.0.6
      GIT_SHALLOW TRUE)
    set(JUCE_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(JUCE_BUILD_EXTRAS OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(JUCE)
  endif()

  set(ACNA_IDM_JUCE_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_MODAL_LOOPS_PERMITTED=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

  juce_add_plugin(AcnaIdm
    COMPANY_NAME "ACNA Audio"
    BUNDLE_ID "audio.acna.idm"
    PLUGIN_MANUFACTURER_CODE Acna
    PLUGIN_CODE AcId
    PRODUCT_NAME "ACNA IDM"
    DESCRIPTION "Eight-track IDM groovebox and sequencer"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    PLUGIN_CATEGORY "Instrument"
    VST3_CATEGORIES "Instrument"
    FORMATS VST3 Standalone
    COPY_PLUGIN_AFTER_BUILD FALSE
    MICROPHONE_PERMISSION_ENABLED FALSE
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/acna-icon.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/Assets/acna-icon.png"
    )

  target_sources(AcnaIdm PRIVATE
    Source/Plugin/PluginProcessor.cpp
    Source/Plugin/PluginEditor.cpp
    Source/Plugin/PresetManager.cpp
    Source/UI/Theme.cpp
    Source/UI/Widgets.cpp
    Source/UI/StepGrid.cpp
    Source/UI/TrackHeader.cpp
    Source/UI/Inspector.cpp
    Source/UI/MainComponent.cpp
    Source/UI/SampleEditor.cpp
    Source/UI/SongEditor.cpp
    Source/UI/PresetBrowser.cpp
    Source/UI/HelpOverlay.cpp)

  target_link_libraries(AcnaIdm PRIVATE
    acna_idm_core
    juce::juce_audio_utils
    juce::juce_audio_processors
    juce::juce_dsp
    juce::juce_gui_extra)

  target_compile_definitions(AcnaIdm PRIVATE ${ACNA_IDM_JUCE_DEFINITIONS})
  target_include_directories(AcnaIdm PRIVATE Source)
  if(MSVC)
    target_compile_options(AcnaIdm PRIVATE /utf-8)
  endif()
  set_target_properties(AcnaIdm PROPERTIES FOLDER "App")

  # Processor-level integration tests run headlessly: they link the audio
  # processor but not the editor, so undo/redo and the pattern clipboard can be
  # checked without opening a window.
  if(ACNA_IDM_BUILD_TESTS)
    juce_add_console_app(AcnaIdmProcessorTests
      PRODUCT_NAME "ACNA IDM Processor Tests")
    target_sources(AcnaIdmProcessorTests PRIVATE
      Tests/ProcessorTests.cpp
      Tests/TestEditorStub.cpp
      Source/Plugin/PluginProcessor.cpp
      Source/Plugin/PresetManager.cpp)
    target_include_directories(AcnaIdmProcessorTests PRIVATE Source)
    target_link_libraries(AcnaIdmProcessorTests PRIVATE
      acna_idm_core
      juce::juce_audio_utils
      juce::juce_audio_processors
      juce::juce_dsp
      juce::juce_gui_extra)
    target_compile_definitions(AcnaIdmProcessorTests PRIVATE
      ${ACNA_IDM_JUCE_DEFINITIONS}
      _USE_MATH_DEFINES
      NOMINMAX)
    if(MSVC)
      target_compile_options(AcnaIdmProcessorTests PRIVATE /utf-8)
    endif()
    set_target_properties(AcnaIdmProcessorTests PROPERTIES FOLDER "Tests")
    add_test(NAME AcnaIdmProcessorTests COMMAND AcnaIdmProcessorTests)
  endif()

  # Documentation snapshot renderer. Not shipped; produces docs images from
  # the real components without opening a window.
  if(ACNA_IDM_BUILD_TOOLS)
    juce_add_console_app(AcnaIdmSnapshots
      PRODUCT_NAME "ACNA IDM Snapshots")
    target_sources(AcnaIdmSnapshots PRIVATE
      Tools/UiSnapshots.cpp
      Tests/TestEditorStub.cpp
      Source/Plugin/PluginProcessor.cpp
      Source/Plugin/PresetManager.cpp
      Source/UI/PresetBrowser.cpp
      Source/UI/HelpOverlay.cpp
      Source/UI/MainComponent.cpp
      Source/UI/StepGrid.cpp
      Source/UI/Inspector.cpp
      Source/UI/TrackHeader.cpp
      Source/UI/SongEditor.cpp
      Source/UI/SampleEditor.cpp
      Source/UI/Widgets.cpp
      Source/UI/Theme.cpp)
    target_include_directories(AcnaIdmSnapshots PRIVATE Source)
    target_link_libraries(AcnaIdmSnapshots PRIVATE
      acna_idm_core
      juce::juce_audio_utils
      juce::juce_audio_processors
      juce::juce_dsp
      juce::juce_gui_extra)
    target_compile_definitions(AcnaIdmSnapshots PRIVATE
      ${ACNA_IDM_JUCE_DEFINITIONS}
      _USE_MATH_DEFINES
      NOMINMAX)
    if(MSVC)
      target_compile_options(AcnaIdmSnapshots PRIVATE /utf-8)
    endif()
    set_target_properties(AcnaIdmSnapshots PROPERTIES FOLDER "Tools")
  endif()
endif()



