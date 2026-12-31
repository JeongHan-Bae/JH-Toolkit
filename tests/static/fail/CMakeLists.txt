project_static_fail(enum_case_rejects_unscoped_enum concepts/enum_case_rejects_unscoped_enum.cpp)
project_static_fail(
        generator_range_rejects_move_only_value
        concepts/generator_range_rejects_move_only_value.cpp
        EXPECT_DIAGNOSTIC "constraints not satisfied"
)
project_static_fail(
        generator_range_rejects_copy_only_value
        concepts/generator_range_rejects_copy_only_value.cpp
        EXPECT_DIAGNOSTIC "constraints not satisfied"
)
project_static_fail(
        to_range_rejects_nonmovable_temporary
        concepts/to_range_rejects_nonmovable_temporary.cpp
        EXPECT_DIAGNOSTIC "deleted"
)
project_static_fail(
        to_range_rejects_temporary_initializer_list
        concepts/to_range_rejects_temporary_initializer_list.cpp
        EXPECT_DIAGNOSTIC "constraints not satisfied"
)
project_static_fail(
        serializable_rejects_temporary_borrowed_string
        concepts/serializable_rejects_temporary_borrowed_string.cpp
        EXPECT_DIAGNOSTIC "deleted"
)
project_static_fail(
        serializable_rejects_temporary_stream_input
        concepts/serializable_rejects_temporary_stream_input.cpp
        EXPECT_DIAGNOSTIC "deleted"
)
project_static_fail(
        runtime_arr_bool_has_no_data
        concepts/runtime_arr_bool_has_no_data.cpp
        EXPECT_DIAGNOSTIC "deleted"
)
project_static_fail(
        flatten_proxy_rejects_reference_wrapper
        concepts/flatten_proxy_rejects_reference_wrapper.cpp
        EXPECT_DIAGNOSTIC "deleted"
)
project_static_fail(
        flatten_proxy_rejects_dangling_rvalue_reference
        concepts/flatten_proxy_rejects_dangling_rvalue_reference.cpp
        EXPECT_DIAGNOSTIC "deleted"
)
project_static_fail(
        flatten_proxy_rejects_dangling_const_lvalue_reference
        concepts/flatten_proxy_rejects_dangling_const_lvalue_reference.cpp
        EXPECT_DIAGNOSTIC "deleted"
)
project_static_fail(
        flatten_proxy_rejects_temporary_get_ref
        concepts/flatten_proxy_rejects_temporary_get_ref.cpp
        EXPECT_DIAGNOSTIC "deleted"
)
project_static_fail(
        flatten_proxy_rejects_value_returning_get_ref
        concepts/flatten_proxy_rejects_value_returning_get_ref.cpp
        EXPECT_DIAGNOSTIC "constraints not satisfied"
)

project_static_fail(
        immutable_str_rejects_implicit_c_string
        core/immutable_str_rejects_implicit_c_string.cpp
)
project_static_fail(
        generator_rejects_coroutine_handle_access
        core/generator_rejects_coroutine_handle_access.cpp
        EXPECT_DIAGNOSTIC "private"
)
project_static_fail(
        collect_tuple_lvalue_move_only_rejected
        core/collect_tuple_lvalue_move_only_rejected.cpp
        EXPECT_DIAGNOSTIC "constraints not satisfied"
)
project_static_fail(
        fiber_rejects_coroutine_handle_access
        core/fiber_rejects_coroutine_handle_access.cpp
        EXPECT_DIAGNOSTIC "private"
)
project_static_fail(
        addition_bounds_rejects_unrepresentable_sum
        core/addition_bounds_rejects_unrepresentable_sum.cpp
)
project_static_fail(
        multiplication_bounds_rejects_unrepresentable_product
        core/multiplication_bounds_rejects_unrepresentable_product.cpp
)
project_static_fail(
        array_rejects_zero_extent
        core/array_rejects_zero_extent.cpp
        EXPECT_DIAGNOSTIC "constraints not satisfied"
)
project_static_fail(
        bitflags_rejects_zero_extent
        core/bitflags_rejects_zero_extent.cpp
        EXPECT_DIAGNOSTIC "constraints not satisfied"
)
project_static_fail(
        array_rejects_multiplication_overflow
        core/array_rejects_multiplication_overflow.cpp
        EXPECT_DIAGNOSTIC "constraints not satisfied"
)
project_static_fail(
        bytes_to_uint_rejects_narrowed_extent
        core/bytes_to_uint_rejects_narrowed_extent.cpp
        EXPECT_DIAGNOSTIC "constraints not satisfied"
)
project_static_fail(
        immutable_str_rejects_removed_atomic_str_ptr_alias
        core/immutable_str_rejects_removed_atomic_str_ptr_alias.cpp
        EXPECT_DIAGNOSTIC "atomic_str_ptr"
)
project_static_fail(
        occ_box_rejects_mixed_multi_operation
        core/occ_box_rejects_mixed_multi_operation.cpp
        EXPECT_DIAGNOSTIC "constraints not satisfied"
)
project_static_fail(
        occ_box_read_from_rejects_reference
        core/occ_box_read_from_rejects_reference.cpp
        EXPECT_DIAGNOSTIC "constraints not satisfied"
)
project_static_fail(
        occ_box_read_from_rejects_optional_tag
        core/occ_box_read_from_rejects_optional_tag.cpp
        EXPECT_DIAGNOSTIC "constraints not satisfied"
)
project_static_fail(
        occ_box_apply_from_to_rejects_reference_output
        core/occ_box_apply_from_to_rejects_reference_output.cpp
        EXPECT_DIAGNOSTIC "constraints not satisfied"
)
project_static_fail(
        occ_box_apply_from_to_rejects_throwing_result_destructor
        core/occ_box_apply_from_to_rejects_throwing_result_destructor.cpp
        EXPECT_DIAGNOSTIC "constraints not satisfied"
)
project_static_fail(
        occ_box_apply_from_to_rejects_mixed_modes
        core/occ_box_apply_from_to_rejects_mixed_modes.cpp
        EXPECT_DIAGNOSTIC "constraints not satisfied"
)
project_static_fail(
        occ_box_apply_to_rejects_member_pointer
        core/occ_box_apply_to_rejects_member_pointer.cpp
        EXPECT_DIAGNOSTIC "constraints not satisfied"
)
project_static_fail(
        occ_box_rejects_mixed_apply_operations
        core/occ_box_rejects_mixed_apply_operations.cpp
        EXPECT_DIAGNOSTIC "constraints not satisfied"
)
project_static_fail(
        occ_box_rejects_nonvoid_retry_hook
        core/occ_box_rejects_nonvoid_retry_hook.cpp
        EXPECT_DIAGNOSTIC "constraints not satisfied"
)
project_static_fail(
        occ_box_requires_fixed_retry_hook_position
        core/occ_box_requires_fixed_retry_hook_position.cpp
        EXPECT_DIAGNOSTIC "constraints not satisfied"
)
project_static_fail(
        flatten_rejects_nonmovable_temporary_direct
        concepts/flatten_rejects_nonmovable_temporary_direct.cpp
        EXPECT_DIAGNOSTIC "constraints not satisfied"
)
project_static_fail(
        flatten_rejects_nonmovable_temporary_pipe
        concepts/flatten_rejects_nonmovable_temporary_pipe.cpp
        EXPECT_DIAGNOSTIC "constraints not satisfied"
)
project_static_fail(
        transform_rejects_nonmovable_temporary_direct
        concepts/transform_rejects_nonmovable_temporary_direct.cpp
        EXPECT_DIAGNOSTIC "constraints not satisfied"
)
project_static_fail(
        transform_rejects_nonmovable_temporary_pipe
        concepts/transform_rejects_nonmovable_temporary_pipe.cpp
        EXPECT_DIAGNOSTIC "constraints not satisfied"
)
project_static_fail(
        immutable_str_rejects_single_argument_std_string
        core/immutable_str_rejects_single_argument_std_string.cpp
        EXPECT_DIAGNOSTIC "deleted"
)
project_static_fail(
        immutable_str_rejects_unlocked_string_view
        core/immutable_str_rejects_unlocked_string_view.cpp
        EXPECT_DIAGNOSTIC "deleted"
)
project_static_fail(
        immutable_str_make_atomic_slot_rejects_mutable_c_string
        core/immutable_str_make_atomic_slot_rejects_mutable_c_string.cpp
        EXPECT_DIAGNOSTIC "deleted"
)
project_static_fail(
        immutable_str_make_atomic_slot_rejects_std_string
        core/immutable_str_make_atomic_slot_rejects_std_string.cpp
        EXPECT_DIAGNOSTIC "deleted"
)
project_static_fail(
        immutable_str_make_atomic_slot_rejects_implicit_c_string
        core/immutable_str_make_atomic_slot_rejects_implicit_c_string.cpp
        EXPECT_DIAGNOSTIC "deleted"
)
project_static_fail(
        runtime_arr_rejects_copy_construction
        core/runtime_arr_rejects_copy_construction.cpp
        EXPECT_DIAGNOSTIC "deleted"
)
project_static_fail(
        ordered_map_rejects_unordered_key
        core/ordered_map_rejects_unordered_key.cpp
        EXPECT_DIAGNOSTIC "constraints not satisfied"
)
project_static_fail(
        flat_multimap_rejects_unordered_key
        core/flat_multimap_rejects_unordered_key.cpp
        EXPECT_DIAGNOSTIC "constraints not satisfied"
)

project_static_fail(
        pattern_matcher_rejects_duplicate_rule_ranks
        core/pattern_matcher_rejects_duplicate_rule_ranks.cpp
        EXPECT_DIAGNOSTIC "unique_rule_ranks"
)
project_static_fail(
        pattern_matcher_builder_rejects_duplicate_rule_ranks
        core/pattern_matcher_builder_rejects_duplicate_rule_ranks.cpp
        EXPECT_DIAGNOSTIC "unique_rule_ranks"
)

if (JH_TOOLKIT_ENABLE_IPCS)
    project_static_fail(
            ipc_limits_rejects_dot_segments
            ipc/ipc_limits_rejects_dot_segments.cpp
    )
    project_static_fail(
            ipc_limits_parent_paths_rejects_dot_segments
            ipc/ipc_limits_parent_paths_rejects_dot_segments.cpp
    )
endif ()

if (WIN32)
    project_static_fail(
            process_launcher_rejects_nonbinary_executable
            ipc/process_launcher_rejects_nonbinary_executable.cpp
            EXPECT_DIAGNOSTIC "Windows script path must end in .bat or .cmd"
    )
    project_static_fail(
            process_launcher_rejects_powershell_script
            ipc/process_launcher_rejects_powershell_script.cpp
            EXPECT_DIAGNOSTIC "Windows script path must end in .bat or .cmd"
    )
endif ()

project_static_fail_finalize()
