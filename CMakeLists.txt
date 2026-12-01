# Dual-mode (zmk-config docs/dual-mode/SPEC.md §5.5, §5.10, §11).
if(CONFIG_ZMK_DUAL_MODE)
  zephyr_include_directories(include)

  zephyr_library()
  zephyr_library_include_directories(${APPLICATION_SOURCE_DIR}/include)
  zephyr_library_sources(src/behavior_dual_mode.c src/behavior_dual_mode_layer.c)
  zephyr_library_sources_ifdef(CONFIG_ZMK_DUAL_MODE_STORE src/mode_record.c src/mode_store.c src/override.c)
  zephyr_library_sources_ifdef(CONFIG_ZMK_DUAL_MODE_LAYER_RELAY src/layer_relay.c)
  if(CONFIG_ZMK_DUAL_MODE_STORE AND CONFIG_ZMK_DUAL_MODE_STANDALONE_IMAGE)
    zephyr_library_sources(src/first_install.c)
  endif()
endif()
