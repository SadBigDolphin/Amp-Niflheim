juce_add_plugin(Niflheim
    VERSION 0.1.1
    COMPANY_NAME "Melancholy Dolphin"
    BUNDLE_ID com.melancholydolphin.niflheim
    PLUGIN_MANUFACTURER_CODE Mdph
    PLUGIN_CODE NfHm
    PRODUCT_NAME "Amp-Niflheim"
    FORMATS VST3 Standalone
    VST3_CATEGORIES Fx Distortion
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(NiflheimArt NAMESPACE NiflArt HEADER_NAME NiflArt.h
    SOURCES Design/Niflheim-concept-v2.png Design/MelancholyDolphin.png)
target_sources(Niflheim PRIVATE Source/Processor.cpp Source/Panel.cpp)
target_compile_features(Niflheim PRIVATE cxx_std_20)
target_compile_definitions(Niflheim PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(Niflheim PRIVATE NiflheimArt juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags)

option(NIFLHEIM_TESTS "Build Amp-Niflheim verification tools" OFF)
if(NIFLHEIM_TESTS)
    add_executable(NiflheimChecks Tests/Checks.cpp)
    target_compile_features(NiflheimChecks PRIVATE cxx_std_20)
    target_link_libraries(NiflheimChecks PRIVATE Niflheim)
    target_include_directories(NiflheimChecks PRIVATE $<TARGET_PROPERTY:Niflheim,INCLUDE_DIRECTORIES>)
    target_compile_definitions(NiflheimChecks PRIVATE $<TARGET_PROPERTY:Niflheim,COMPILE_DEFINITIONS>)

    juce_add_console_app(NiflheimHost VERSION 0.1.0 PRODUCT_NAME "NiflheimHost")
    target_sources(NiflheimHost PRIVATE Tests/Host.cpp)
    target_compile_features(NiflheimHost PRIVATE cxx_std_20)
    target_compile_definitions(NiflheimHost PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(NiflheimHost PRIVATE juce::juce_audio_processors juce::juce_recommended_config_flags)
endif()
if(MSVC)
    foreach(t Niflheim NiflheimChecks NiflheimHost)
        if(TARGET ${t})
            target_compile_options(${t} PRIVATE /MP5 /utf-8)
        endif()
    endforeach()
endif()
