cmake_minimum_required(VERSION 3.20)
project(a11y_soundfont VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(A11Y_SF_BUILD_TESTS "Build C++ unit and integration tests" ON)
option(A11Y_SF_BUILD_UI "Build wxWidgets accessible desktop UI" ON)

# Locate find-modules installed alongside static codecs (e.g. C:/deps/cmake)
foreach(_prefix IN LISTS CMAKE_PREFIX_PATH)
    if(EXISTS "${_prefix}/cmake")
        list(APPEND CMAKE_MODULE_PATH "${_prefix}/cmake")
    endif()
endforeach()

# Static audio/compression codecs (zlib, ogg, vorbis, opus, FLAC, libsndfile)
find_library(ZLIB_STATIC_LIBRARY NAMES zs zlibstatic HINTS "C:/deps/lib")
if(NOT ZLIB_STATIC_LIBRARY)
    find_package(ZLIB REQUIRED)
    set(ZLIB_STATIC_LIBRARY ZLIB::ZLIB)
endif()
find_package(Ogg REQUIRED)
find_package(Vorbis REQUIRED)
find_package(FLAC REQUIRED)
find_package(Opus REQUIRED)
find_package(SndFile CONFIG REQUIRED)

if(WIN32)
    add_compile_definitions(_USE_MATH_DEFINES NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

# Qt-free synthesizer core (reused from Polyphone)
add_subdirectory(src/synth_core)

# Phase 2 foundational types & utilities (being incrementally migrated from Qt to C++17)
add_library(a11y_sf_core_base STATIC
    src/core/types/eltid.cpp
    src/core/types/idlist.cpp
    src/core/types/attribute.cpp
    src/core/types/serializabletypes.cpp
    src/core/action.cpp
    src/core/actionset.cpp
    src/core/actionmanager.cpp
    src/core/coresettings.cpp
    src/core/duplicator.cpp
    src/core/solomanager.cpp
    src/core/soundfontbinder.cpp
    src/core/soundfontmanager.cpp
    src/core/utils.cpp
    src/core/model/division.cpp
    src/core/model/instprst.cpp
    src/core/model/smpl.cpp
    src/core/model/soundfont.cpp
    src/core/model/soundfonts.cpp
    src/core/model/treeitem.cpp
    src/core/model/treeitemfirstlevel.cpp
    src/core/model/treeitemroot.cpp
    src/core/model/treemodel.cpp
    src/core/sample/gaincurve.cpp
    src/core/sample/sampleloader.cpp
    src/core/sample/samplereaderdls.cpp
    src/core/sample/samplereaderfactory.cpp
    src/core/sample/samplereaderfile.cpp
    src/core/sample/samplereadersf.cpp
    src/core/sample/sampletrimming.cpp
    src/core/sample/sampleutils.cpp
    src/core/sample/samplewriterwav.cpp
    src/core/sample/sound.cpp
    src/core/sample/soundanalyzer.cpp
    src/core/input/abstractinputparser.cpp
    src/core/input/inputfactory.cpp
    src/core/input/soundfontmanagerbuilder.cpp
    src/core/input/empty/inputparserempty.cpp
    src/core/input/not_supported/inputparsernotsupported.cpp
    src/core/input/sf/inputparsersf.cpp
    src/core/input/sf/inputsf.cpp
    src/core/input/sf/sf2header.cpp
    src/core/input/sf/sf2pdtapart.cpp
    src/core/input/sf/sf2pdtapart_bag.cpp
    src/core/input/sf/sf2pdtapart_gen.cpp
    src/core/input/sf/sf2pdtapart_inst.cpp
    src/core/input/sf/sf2pdtapart_mod.cpp
    src/core/input/sf/sf2pdtapart_phdr.cpp
    src/core/input/sf/sf2pdtapart_shdr.cpp
    src/core/input/sf/sf2sdtapart.cpp
    src/core/input/dls/inputdls.cpp
    src/core/input/dls/inputparserdls.cpp
    src/core/input/sfz/inputsfz.cpp
    src/core/input/sfz/inputparsersfz.cpp
    src/core/input/sfark/inputsfark.cpp
    src/core/input/sfark/inputparsersfark.cpp
    src/core/input/sfark/sfarkfilemanager.cpp
    src/core/input/sfark/sfarkglobal.cpp
    src/core/input/sfark/sfarkextractor1.cpp
    src/core/input/sfark/sfarkextractor2.cpp
    src/core/input/grandorgue/inputgrandorgue.cpp
    src/core/input/grandorgue/inputparsergrandorgue.cpp
    src/core/input/grandorgue/grandorguedatathrough.cpp
    src/core/input/grandorgue/grandorguepipe.cpp
    src/core/input/grandorgue/grandorguerank.cpp
    src/core/input/grandorgue/grandorgueranklink.cpp
    src/core/input/grandorgue/grandorguestop.cpp
    src/core/input/grandorgue/grandorgueswitch.cpp
    src/core/output/abstractoutput.cpp
    src/core/output/outputfactory.cpp
    src/core/output/empty/outputdummy.cpp
    src/core/output/not_supported/outputnotsupported.cpp
    src/core/output/sf/outputsf.cpp
    src/core/output/sf/sfindexconverter.cpp
    src/core/output/sfz/balanceparameters.cpp
    src/core/output/sfz/conversion_sfz.cpp
    src/core/output/sfz/outputsfz.cpp
    src/core/output/sfz/sfzparamlist.cpp
    src/core/output/sfz/sfzwriter.cpp
    src/core/output/dls/conversion_dls.cpp
    src/core/output/dls/outputdls.cpp
    src/core/output/csv/abstractcsvfile.cpp
    src/core/output/csv/csvfileinstprst.cpp
    src/core/output/csv/csvfilesamples.cpp
    src/core/output/csv/outputcsv.cpp
    src/core/tools/sampletools.cpp
    src/core/tools/divisiontools.cpp
    src/core/tools/maintenancetools.cpp
    src/core/tools/toolregistry.cpp
)
target_include_directories(a11y_sf_core_base PUBLIC
    src/core
    src/core/input
    src/core/model
    src/core/output
    src/core/sample
    src/core/tools
    src/core/types
)
target_link_libraries(a11y_sf_core_base PUBLIC
    polyphone_synth_core
    SndFile::sndfile
    Vorbis::vorbis
    Vorbis::vorbisenc
    Ogg::ogg
    ${ZLIB_STATIC_LIBRARY}
)

# Application settings, key naming, real-time synthesizer, and RtAudio/RtMidi backends
add_library(a11y_sf_audio STATIC
    src/app/confmanager.cpp
    src/app/keynamemanager.cpp
    src/audio/oscsinus.cpp
    src/audio/calibrationsinus.cpp
    src/audio/fileplayer.cpp
    src/audio/recorder.cpp
    src/audio/enginevoiceparameters.cpp
    src/audio/soundengine.cpp
    src/audio/synth.cpp
    src/audio/midirecorder.cpp
    src/audio/audiodevicewatcher.cpp
    src/audio/audiodevice.cpp
    src/audio/mididevice.cpp
    third_party/rtaudio/RtAudio.cpp
    third_party/rtmidi/RtMidi.cpp
)
target_include_directories(a11y_sf_audio PUBLIC
    src/app
    src/audio
    third_party/rtaudio
    third_party/rtaudio/include
    third_party/rtmidi
)
target_compile_definitions(a11y_sf_audio PUBLIC
    $<$<BOOL:${WIN32}>:__WINDOWS_WASAPI__ __WINDOWS_DS__ __WINDOWS_MM__>
)
target_link_libraries(a11y_sf_audio PUBLIC
    a11y_sf_core_base
    polyphone_synth_core
    SndFile::sndfile
    $<$<BOOL:${WIN32}>:winmm ole32 uuid ksuser dsound mfuuid wmcodecdspuuid>
)

if(A11Y_SF_BUILD_UI)
    find_package(wxWidgets CONFIG REQUIRED COMPONENTS core base adv)
    add_executable(a11y_soundfont WIN32
        src/ui/a11y_helpers.cpp
        src/ui/qwerty_mapper.cpp
        src/ui/audition_bar.cpp
        src/ui/tool_dialog.cpp
        src/ui/settings_dialog.cpp
        src/ui/soundfont_tree.cpp
        src/ui/sample_editor.cpp
        src/ui/generator_table.cpp
        src/ui/soundfont_panel.cpp
        src/ui/main_frame.cpp
        src/ui/main_frame_menus.cpp
        src/ui/app.cpp
    )
    target_include_directories(a11y_soundfont PRIVATE src/ui)
    target_compile_definitions(a11y_soundfont PRIVATE wxUSE_ACCESSIBILITY=1)
    target_link_libraries(a11y_soundfont PRIVATE
        a11y_sf_audio
        a11y_sf_core_base
        polyphone_synth_core
        wx::core
        wx::base
        wx::adv
        $<$<BOOL:${WIN32}>:oleacc ole32 uuid>
    )
    set_target_properties(a11y_soundfont PROPERTIES
        WIN32_EXECUTABLE TRUE
    )
    add_custom_command(TARGET a11y_soundfont POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E remove_directory "$<TARGET_FILE_DIR:a11y_soundfont>/docs"
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/docs"
            "$<TARGET_FILE_DIR:a11y_soundfont>/docs"
        COMMENT "Bundling docs/ into $<TARGET_FILE_DIR:a11y_soundfont>/docs"
    )
    add_custom_target(a11y_soundfont_docs ALL
        COMMAND ${CMAKE_COMMAND} -E remove_directory "$<TARGET_FILE_DIR:a11y_soundfont>/docs"
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/docs"
            "$<TARGET_FILE_DIR:a11y_soundfont>/docs"
        COMMENT "Syncing docs/ beside a11y_soundfont executable"
    )
    add_dependencies(a11y_soundfont_docs a11y_soundfont)
    install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/docs" DESTINATION .)
endif()

if(A11Y_SF_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests/cpp)
endif()
