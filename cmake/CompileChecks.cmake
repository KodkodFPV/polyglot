# Each header is compiled in its own translation unit, without a prefix header.
file(GLOB_RECURSE polyglot_headers CONFIGURE_DEPENDS RELATIVE "${PROJECT_SOURCE_DIR}/include" "${PROJECT_SOURCE_DIR}/include/polyglot/*.hpp")
set(header_sources)
foreach(header IN LISTS polyglot_headers)
  string(MAKE_C_IDENTIFIER "${header}" source_name)
  set(source "${PROJECT_BINARY_DIR}/header_checks/${source_name}.cpp")
  file(GENERATE OUTPUT "${source}" CONTENT "#include <${header}>\n")
  list(APPEND header_sources "${source}")
endforeach()
add_library(polyglot_header_checks OBJECT ${header_sources})
set_target_properties(polyglot_header_checks PROPERTIES UNITY_BUILD OFF)
target_link_libraries(polyglot_header_checks PRIVATE polyglot)
add_dependencies(polyglot_tests polyglot_header_checks)

function(polyglot_compile_failure source name diagnostic)
  add_library(compile_fail_${name} OBJECT EXCLUDE_FROM_ALL "${PROJECT_SOURCE_DIR}/tests/compile_fail/${source}.cpp")
  target_link_libraries(compile_fail_${name} PRIVATE polyglot)
  target_compile_definitions(compile_fail_${name} PRIVATE POLYGLOT_CASE_${name})
  add_test(NAME "compile_fail.${name}" COMMAND "${CMAKE_COMMAND}"
    "-DBUILD_DIR=${PROJECT_BINARY_DIR}"
    "-DCONFIG=$<CONFIG>"
    "-DCASE_NAME=${name}"
    "-DEXPECTED_DIAGNOSTIC=${diagnostic}"
    -P "${PROJECT_SOURCE_DIR}/cmake/ExpectCompileFailure.cmake")
  # Build tools may share bookkeeping files within one build tree.
  set_tests_properties("compile_fail.${name}" PROPERTIES LABELS compile_fail TIMEOUT 120 RESOURCE_LOCK compile_fail_build)
endfunction()

# Root frame structure, rejected by check::validate_structure.
polyglot_compile_failure(schema empty_frame "Frame: must contain at least one field")
foreach(case IN ITEMS unsupported_field unwrapped_element message_outside_contents)
  polyglot_compile_failure(schema ${case} "Frame: members must be Field, Contents, or framing fields")
endforeach()
polyglot_compile_failure(schema duplicate_start "Frame: at most one Start field is allowed")
polyglot_compile_failure(schema duplicate_stop "Frame: at most one Stop field is allowed")
polyglot_compile_failure(schema duplicate_delimiter "Frame: at most one Delimiter field is allowed")
polyglot_compile_failure(schema duplicate_length "Frame: at most one Length field is allowed")
polyglot_compile_failure(schema duplicate_checksum "Frame: at most one Checksum field is allowed")
polyglot_compile_failure(schema start_order "Frame: Start must be first")
polyglot_compile_failure(schema stop_order "Frame: Stop must be last")
polyglot_compile_failure(schema delimiter_order "Frame: Delimiter must be last")
polyglot_compile_failure(schema stop_before_delimiter "Frame: Stop must be last")
polyglot_compile_failure(schema duplicate_bytes_id "Frame: field IDs must be unique")
polyglot_compile_failure(schema length_from "Field Length: from must refer to an existing")
polyglot_compile_failure(schema length_to "Field Length: to must refer to an existing")
polyglot_compile_failure(schema length_limit "Field Length: codec must be able to state the smallest range size")
polyglot_compile_failure(schema checksum_from "Field Checksum: from must refer to an existing")
polyglot_compile_failure(schema checksum_to "Field Checksum: to must refer to an existing")
polyglot_compile_failure(schema checksum_self "Field Checksum: range must not include the Checksum field")
foreach(case IN ITEMS to_region_end_unbounded to_region_end_multiple to_region_end_variable_suffix
                      to_region_end_length_after to_region_end_length_outside to_region_end_length_variable_suffix)
  polyglot_compile_failure(schema ${case} "ToRegionEnd: requires an independent end and a fixed wire suffix")
endforeach()

# Local declarations, rejected by the element, policy, container, or framing field itself.
polyglot_compile_failure(schema_local enum_duplicate_value "Enum: case values must be unique")
foreach(case IN ITEMS enum_duplicate_sequence enum_padded_collision)
  polyglot_compile_failure(schema_local ${case} "Enum: wire sequences must be unique")
endforeach()
polyglot_compile_failure(schema_local enum_oversized "Enum: sequence exceeds fixed size")
foreach(case IN ITEMS enum_contains_terminator enum_joins_terminator)
  polyglot_compile_failure(schema_local ${case} "Enum: sequence must not complete the terminator early")
endforeach()
polyglot_compile_failure(schema_local length_order "Length: from must not follow to")
polyglot_compile_failure(schema_local checksum_order "Checksum: from must not follow to")
polyglot_compile_failure(schema_local list_zero_capacity "List: MaxNum must be greater than zero")
polyglot_compile_failure(schema_local list_count_order "List: MinNum must not exceed MaxNum")
polyglot_compile_failure(schema_local tuple_no_members "Tuple: must contain at least one field")
polyglot_compile_failure(schema_local content_field_ids "Content: field IDs must be unique")
polyglot_compile_failure(schema_local match_repeated_field "All: conditions must compare different fields")
foreach(case IN ITEMS contents_repeated_key contents_general_first contents_always_first)
  polyglot_compile_failure(schema_local ${case} "Contents: a message is unreachable behind an earlier one")
endforeach()
polyglot_compile_failure(schema_local quote_duplicate_marker "Quoted: marker sequences must be unique")
polyglot_compile_failure(schema_local quote_duplicate_marker_escape "Quoted: marker sequences must be unique")
polyglot_compile_failure(schema_local quote_separator_marker "Quoted: separator must differ from every opening marker")
polyglot_compile_failure(schema_local quote_empty_marker "Quote: marker must not be empty")

# Recursive structure, rejected while traversing nested elements.
foreach(case IN ITEMS nested_variable_suffix nested_remainder_suffix quoted_variable_suffix quoted_unbounded_base
                      unbounded_tuple unbounded_list implicit_list_remainder quoted_list_remainder)
  polyglot_compile_failure(schema_recursive ${case} "ToRegionEnd: requires an independent end and a fixed wire suffix")
endforeach()
foreach(case IN ITEMS fixed_slot_child quoted_fixed_slot_child quoted_slot_too_small quoted_slot_partial_list slot_prefix_too_large
                      slot_terminator_too_large slot_content_size slot_nested_slots slot_codec_width slot_enum_width)
  polyglot_compile_failure(schema_recursive ${case} "Split Fixed: child wire size must fit a complete slot")
endforeach()
foreach(case IN ITEMS fixed_partial_slot fixed_tuple_slots fixed_list_slots implicit_tuple_size implicit_tuple_minimum implicit_list_size
                      implicit_list_count implicit_list_minimum tuple_separator_size list_separator_size delimited_tuple_maximum
                      delimited_list_maximum)
  polyglot_compile_failure(schema_recursive ${case} "Container: elements must be able to fill the known content size")
endforeach()
foreach(case IN ITEMS nested_content_size nested_terminated_content_size single_element_width reserved_codec_width)
  polyglot_compile_failure(schema_recursive ${case} "Element: must be able to fill the width its container leaves")
endforeach()
foreach(case IN ITEMS dynamic_prefix_limit dynamic_text_prefix_limit)
  polyglot_compile_failure(schema_recursive ${case} "Dynamic: prefix must be able to state the smallest content size")
endforeach()
foreach(case IN ITEMS terminator_same terminator_contains terminator_through_quoted terminator_all_ancestors
                      terminator_outer_separator scanned_stop scanned_delimiter scanned_fixed_suffix)
  polyglot_compile_failure(schema_recursive ${case} "Terminated: terminator conflicts with a sequence scanned around it")
endforeach()
foreach(case IN ITEMS separator_same separator_through_quoted separator_terminator separator_scanned terminator_separator terminator_quoted_separator)
  polyglot_compile_failure(schema_recursive ${case} "Delimited: separator conflicts with a sequence scanned around it")
endforeach()
polyglot_compile_failure(schema_recursive nested_field_ids "Tuple: field IDs must be unique")

# Parser and codec API.
polyglot_compile_failure(api invalid_callback "Parser: expected callback signature")
polyglot_compile_failure(api missing_bytes_policy "too few template arguments|wrong number of template arguments")
polyglot_compile_failure(api negative_float_precision "Codec ascii::Float: precision must be nonnegative")
polyglot_compile_failure(api hex_float_format "Codec ascii::Float: format must be general")
