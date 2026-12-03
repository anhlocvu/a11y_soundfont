add_executable(a11y_sf_tests
    test_synth_core.cpp
    test_core_types.cpp
    test_sample_dsp.cpp
    test_sf2_roundtrip.cpp
    test_extra_formats.cpp
    test_tools.cpp
    test_audition.cpp
    test_batch_binding.cpp
)

target_include_directories(a11y_sf_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party
)

target_link_libraries(a11y_sf_tests PRIVATE
    a11y_sf_audio
    a11y_sf_core_base
    polyphone_synth_core
)

add_test(NAME a11y_sf_tests COMMAND a11y_sf_tests)
