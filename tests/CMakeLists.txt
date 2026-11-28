add_executable(core_tests
  check.h
  main.cpp
  test_aspect_fit.cpp
  test_audio_mixer.cpp
  test_channel_profile.cpp
  test_delay_line.cpp
  test_effect_chain.cpp
  test_line_quality.cpp
  test_look.cpp
  test_mic_feed.cpp
  test_nv12.cpp
  test_osc.cpp
  test_output_limiter.cpp
  test_preshow_check.cpp
  test_quality_policy.cpp
  test_recovery.cpp
  test_resampler.cpp
  test_role.cpp
  test_route_matrix.cpp
  test_sdk_token.cpp
  test_show_log.cpp
  test_slot_output.cpp
  test_slot_recorder.cpp
  test_test_tone.cpp
  test_update_policy.cpp
  test_watcher.cpp
  test_wav_writer.cpp
  wav_test_file.h
  test_yuv.cpp
)
target_link_libraries(core_tests PRIVATE backhaul_core)
backhaul_warnings(core_tests strict)
add_test(NAME core_tests COMMAND core_tests)
if(BACKHAUL_PLUGINS)
  add_subdirectory(plugins)
endif()
