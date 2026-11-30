add_library(backhaul_core STATIC
  arrival_notice.cpp
  aspect_fit.cpp
  audio_mixer.cpp
  auto_level.cpp
  channel_profile.cpp
  colour_adjust.cpp
  cursor_place.cpp
  delay_line.cpp
  display_rate.cpp
  effect_chain.cpp
  line_quality.cpp
  look.cpp
  mic_feed.cpp
  name_match.cpp
  menu_rules.cpp
  nv12.cpp
  plane_rotate.cpp
  osc.cpp
  png_writer.cpp
  output_limiter.cpp
  preshow_check.cpp
  project_template.cpp
  quality_policy.cpp
  rate_bridge.cpp
  record_ring.cpp
  recovery.cpp
  resampler.cpp
  role.cpp
  route_matrix.cpp
  sdk_token.cpp
  sha256.cpp
  show_log.cpp
  show_report.cpp
  slot_order.cpp
  image_rules.cpp
  slot_output.cpp
  slot_recorder.cpp
  test_tone.cpp
  update_policy.cpp
  watcher.cpp
  wav_writer.cpp
  yuv.cpp
)
find_package(Threads REQUIRED)
target_link_libraries(backhaul_core PUBLIC Threads::Threads)
target_include_directories(backhaul_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
backhaul_warnings(backhaul_core strict)
