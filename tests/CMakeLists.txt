
add_executable(test_arena
    test_arenas.c
)

target_link_libraries(test_arena
    PRIVATE
        aether::aether
)

set(ARENA_TEST_CASES
    array_count alloc_basic alloc_ex_custom push_alignment push_array_contiguous
    push_macro_coverage zero_policy pop_to_and_pop temp_basic
    temp_nested temp_out_of_order_is_safe temp_rk4_pattern clear decommit_flag
    commit_chunked_flag debug_fill_on_clear_flag strings overflow_guard
    align_forward_overflow release many_small_pushes header_survives_clear
    first_push_at_header_floor null_arena_guard
)

foreach(case ${ARENA_TEST_CASES})
    add_test(NAME arena_${case} COMMAND test_arena ${case})
endforeach()

add_executable(test_pool
    test_pool.c
)

target_link_libraries(test_pool
    PRIVATE
        aether::aether
)

set(POOL_TEST_CASES
    alloc_basic take_single_slot_usable give_take_reuses_same_address
    give_multiple_lifo_order take_beyond_recycled_grows_fresh
    alignment_of_sequential_fresh_slots clear_resets_arena_and_free_list
    capacity_reflects_real_reservation_and_exhausts_cleanly
    slots_free_tracks_taken give_poisons_remainder_in_debug
    double_give_release_mode_tradeoff release_null_is_safe
)

foreach(case ${POOL_TEST_CASES})
    add_test(NAME pool_${case} COMMAND test_pool ${case})
endforeach()

add_executable(test_strings
    test_strings.c
)

target_link_libraries(test_strings
    PRIVATE
        aether::aether
)

set(STRING_TEST_CASES eq cmp slice trim str_macro c_str split
    split_trim_foreach skip_drop trim_lr eq_nocase prefix_suffix find cut
    cut_ex concat fmt join case_convert replace parse parse_bases
    parse_int_range parse_int_wrappers from_c_str utf8_decode utf8_width)

foreach(case ${STRING_TEST_CASES})
    add_test(NAME str8_${case} COMMAND test_strings ${case})
endforeach()

add_executable(test_args
    test_args.c
)

target_link_libraries(test_args
    PRIVATE
        aether::aether
)

set(ARGS_TEST_CASES
    flag_str_positional alias_and_inline_value flag_rejects_inline_value numeric_roundtrip
    numeric_zero_is_valid numeric_rejects_bad_value unrecognized_option
    missing_value_for_option empty_inline_value_falls_through unexpected_positional required_positional
    required_keyword was_set_tracking was_set_reset_across_calls err_out_cleared_on_success
    has_flag_prescan has_option_prescan validate_duplicate_name validate_null_out_and_bad_kind
    validate_positional_flag validate_optional_before_required_positional
)

foreach(case ${ARGS_TEST_CASES})
    add_test(NAME args_${case} COMMAND test_args ${case})
endforeach()

add_executable(test_files
    test_files.c
)

target_link_libraries(test_files
    PRIVATE
        aether::aether
)

set(FILE_TEST_CASES
    write_read_roundtrip write_truncates write_failure read_missing
    map_roundtrip map_missing
    stream_open_truncates stream_open_failure stream_open_null_path
    stream_write_roundtrip stream_auto_flush_on_full stream_write_large_goes_direct
    stream_write_zero_len stream_write_null_src stream_mixed_writes_keep_order
    stream_direct_roundtrip stream_direct_zero_cap_buffer
    stream_fmt_roundtrip stream_fmt_truncation stream_fmt_cap_is_ceiling
    stream_fmt_cap_clamped_to_buffer stream_fmt_flushes_when_full
    stream_fmt_direct_truncation stream_fmt_zero_output stream_fmt_null_fmt
    stream_flush_empty_is_noop stream_flush_writes_staged
    stream_close_idempotent stream_write_after_close
    stream_zeroed_struct stream_null_fs
    stream_ok_write_failure stream_os_failure_paths
)

foreach(case ${FILE_TEST_CASES})
    add_test(NAME file_${case} COMMAND test_files ${case})
endforeach()

add_executable(test_ring
    test_ring.c
)

target_link_libraries(test_ring
    PRIVATE
        aether::aether
)

set(RING_TEST_CASES mirror alloc roundtrip seam peek_no_consume available_advance guards
    stream counter_wrap reserve_commit_roundtrip reserve_seam reserve_guards reserve_cancel
    reserve_partial_commit write_zero_preserves_reservation cache_line_layout spsc_stress)

foreach(case ${RING_TEST_CASES})
    add_test(NAME ring_${case} COMMAND test_ring ${case})
endforeach()

add_executable(test_ring_spsc
    test_ring_spsc.c
)

target_link_libraries(test_ring_spsc
    PRIVATE
        aether::aether
)

set(RING_SPSC_TEST_CASES thread_api thread_sleep consumer_hot producer_hot)

foreach(case ${RING_SPSC_TEST_CASES})
    add_test(NAME ring_spsc_${case} COMMAND test_ring_spsc ${case})
endforeach()

add_executable(test_networking
    test_networking.c
)

target_link_libraries(test_networking
    PRIVATE
        iris::iris
        aether::aether
)

set(NETWORKING_TEST_CASES context parse_hostport parse_rejects_non_decimal
    parse_hostport_trailing_colon addr_to_cstr_and_str8 tcp_roundtrip udp_roundtrip
    socket_close_race)

foreach(case ${NETWORKING_TEST_CASES})
    add_test(NAME iris_${case} COMMAND test_networking ${case})
endforeach()

add_executable(test_serial
    test_serial.c
)

target_link_libraries(test_serial
    PRIVATE
        hermes::hermes
        aether::aether
)

# handshake needs a manually-created virtual null-modem pair (com0com or
# equivalent) -- same rationale as CONSOLE_SIGNAL_TEST_CASES' fires_on_ctrl_c
# above: ctest can't provide that setup. Run it by hand:
#     test_serial.exe handshake
set(SERIAL_TEST_CASES context)

foreach(case ${SERIAL_TEST_CASES})
    add_test(NAME hermes_${case} COMMAND test_serial ${case})
endforeach()

add_executable(test_timer
    test_timer.c
)

target_link_libraries(test_timer
    PRIVATE
        aether::aether
)

set(TIMER_TEST_CASES alloc_basic alloc_clamps_spin_margin_high_rate alloc_uses_fixed_margin_low_rate
    wait_without_arm_is_safe arm_sets_state create_convenience
    wait_paces_interval wait_reports_overrun wait_sets_wake_time_on_success wait_sets_wake_time_on_overrun
    rearm_resets_overrun_and_phase set_rate_changes_period_only release_clears_state
    datetime_epoch_roundtrip datetime_leap_years datetime_to_ns_rejects_invalid
    datetime_now_is_plausible wall_clock_ns_consistent)

foreach(case ${TIMER_TEST_CASES})
    add_test(NAME timer_${case} COMMAND test_timer ${case})
endforeach()

add_executable(test_vec_math
    test_vec_math.c
)

target_link_libraries(test_vec_math
    PRIVATE
        aether::aether
)

set(VEC_MATH_TEST_CASES
    layout swizzle_alias elementwise scalar_ops dot cross magnitude
    normalize normalize_zero_vector lerp eq eq_approx
)

foreach(case ${VEC_MATH_TEST_CASES})
    add_test(NAME vec_${case} COMMAND test_vec_math ${case})
endforeach()

add_executable(test_console_signal
    test_console_signal.c
)

target_link_libraries(test_console_signal
    PRIVATE
        aether::aether
)

# fires_on_ctrl_c is deliberately not registered as a ctest case: it fires a
# real GenerateConsoleCtrlEvent, which needs a normal interactive console
# session to be delivered at all (confirmed absent even in a minimal Win32-only
# repro under this environment's automated process launches -- not an aether
# bug). Run it manually: test_console_signal.exe fires_on_ctrl_c
set(CONSOLE_SIGNAL_TEST_CASES install_contract)

foreach(case ${CONSOLE_SIGNAL_TEST_CASES})
    add_test(NAME console_signal_${case} COMMAND test_console_signal ${case})
endforeach()

# --- standard-conformance probes (compile is the test; pedantic where supported) ---
enable_language(CXX)   # only needed when building tests; keeps the top-level project C-only

add_executable(verify_c11   verify_c11.c)
add_executable(verify_cxx11 verify_cxx11.cpp)

target_link_libraries(verify_c11   PRIVATE aether::aether)
target_link_libraries(verify_cxx11 PRIVATE aether::aether)

# *_EXTENSIONS OFF forces -std=c11 / -std=c++11 (not the gnu* variants), so extensions are rejected
set_target_properties(verify_c11 PROPERTIES
    C_STANDARD 11   C_STANDARD_REQUIRED ON   C_EXTENSIONS OFF)
set_target_properties(verify_cxx11 PROPERTIES
    CXX_STANDARD 11 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)

if(MSVC)
    target_compile_options(verify_c11   PRIVATE /permissive-)
    # verify_cxx11 keeps /permissive- -- it was never what rejected the
    # anonymous-struct extension in the first place (MSVC treats nameless
    # struct/union members as a legacy-blessed extension regardless of
    # conformance mode, just a C4201 warning), so there's nothing to loosen
    # here. See the -pedantic-errors note in the else() branch below for the
    # compiler where this actually mattered.
    target_compile_options(verify_cxx11 PRIVATE /permissive-)
else()
    target_compile_options(verify_c11   PRIVATE -pedantic-errors)
    # verify_cxx11 is intentionally -pedantic (warn), not -pedantic-errors (fail):
    # vec2/vec3/vec4's swizzle unions use anonymous struct members, standard C11
    # but not standard C++ in any version -- a GNU/MS extension every mainstream
    # compiler supports in practice (see docs/vec-math-design.md decision 3).
    # Downgrading to a warning keeps this probe useful for catching anything else
    # non-standard that shows up later, without failing the build over a known,
    # accepted, deliberate exception.
    target_compile_options(verify_cxx11 PRIVATE -pedantic)
endif()

add_test(NAME verify_c11   COMMAND verify_c11)
add_test(NAME verify_cxx11 COMMAND verify_cxx11)

# --- linkage-mode probes (AETHER_STATIC / AETHER_BUILD_DLL / AETHER_DLL) ---

add_executable(verify_static verify_static.c)
target_link_libraries(verify_static PRIVATE aether::aether)

set(VERIFY_STATIC_CASES arena_roundtrip strings ring_buffer)
foreach(case ${VERIFY_STATIC_CASES})
    add_test(NAME verify_static_${case} COMMAND verify_static ${case})
endforeach()

add_library(aether_dll_probe SHARED dll_probe_lib.c)
target_link_libraries(aether_dll_probe PRIVATE aether::aether)

add_executable(dll_probe_consumer dll_probe_consumer.c)
target_link_libraries(dll_probe_consumer PRIVATE aether::aether aether_dll_probe)

set(DLL_PROBE_CASES arena_roundtrip strings ring_buffer)
foreach(case ${DLL_PROBE_CASES})
    add_test(NAME verify_dll_${case} COMMAND dll_probe_consumer ${case})
endforeach()
