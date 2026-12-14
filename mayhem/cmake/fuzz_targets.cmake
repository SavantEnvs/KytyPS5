# Fuzz harnesses (mayhem/harnesses/*.cpp). Each is linked twice: with libFuzzer (KYTY_FUZZ_ENGINE,
# the Mayhem target) and with the run-once standalone driver (<name>-standalone, a reproducer).
set(kyty_mayhem_dir "${CMAKE_CURRENT_LIST_DIR}/..")
separate_arguments(kyty_fuzz_engine NATIVE_COMMAND "${KYTY_FUZZ_ENGINE}")

add_library(kyty_mayhem_lsan_off OBJECT EXCLUDE_FROM_ALL "${KYTY_LSAN_OFF}")
add_library(kyty_mayhem_standalone_main OBJECT EXCLUDE_FROM_ALL "${KYTY_STANDALONE_MAIN}")
set_source_files_properties("${KYTY_STANDALONE_MAIN}" PROPERTIES LANGUAGE C)

function(kyty_mayhem_fuzzer name)
	set(src "${kyty_mayhem_dir}/harnesses/${name}.cpp")
	add_executable(${name} EXCLUDE_FROM_ALL ${src} $<TARGET_OBJECTS:kyty_mayhem_lsan_off>)
	add_executable(${name}-standalone EXCLUDE_FROM_ALL ${src} $<TARGET_OBJECTS:kyty_mayhem_lsan_off>
		$<TARGET_OBJECTS:kyty_mayhem_standalone_main>)
	foreach(t ${name} ${name}-standalone)
		target_link_libraries(${t} ${ARGN})
		target_include_directories(${t} PRIVATE ${inc_headers} "${kyty_mayhem_dir}/harnesses")
		target_link_options(${t} PRIVATE ${KYTY_LD_OPTIONS})
	endforeach()
	target_link_options(${name} PRIVATE ${kyty_fuzz_engine})
endfunction()

kyty_mayhem_fuzzer(fuzz_trophy_package common Vulkan::Headers)
kyty_mayhem_fuzzer(fuzz_archive common ZArchive::zarchive)
kyty_mayhem_fuzzer(fuzz_jpeg_dec common fmt::fmt)
kyty_mayhem_fuzzer(fuzz_png_dec common fmt::fmt)
kyty_mayhem_fuzzer(fuzz_ngs2_waveform common fmt::fmt LibAtrac9)
kyty_mayhem_fuzzer(fuzz_http_uri common fmt::fmt)
kyty_mayhem_fuzzer(fuzz_ces common fmt::fmt SDL3::SDL3-static)
foreach(t fuzz_ngs2_waveform fuzz_ngs2_waveform-standalone)
	target_sources(${t} PRIVATE "${KYTY_SOURCE_DIR}/loader/timer.cpp")
endforeach()
# Link sets follow upstream's own test programs: psml_tests, ajm_resample_tests, font_tests, playgo_tests,
# macos_sse4a_tests.
kyty_mayhem_fuzzer(fuzz_font common SDL3::SDL3-static FFmpeg::ffmpeg)
kyty_mayhem_fuzzer(fuzz_param_sfo common nlohmann_json::nlohmann_json)
kyty_mayhem_fuzzer(fuzz_eh_frame common fmt::fmt Zydis::Zydis xbyak::xbyak)
kyty_mayhem_fuzzer(fuzz_psml common)
kyty_mayhem_fuzzer(fuzz_ajm_parse common fmt::fmt FFmpeg::ffmpeg LibAtrac9 opus)
foreach(t fuzz_ajm_parse fuzz_ajm_parse-standalone)
	target_sources(${t} PRIVATE "${KYTY_SOURCE_DIR}/loader/timer.cpp")
endforeach()
foreach(t fuzz_psml fuzz_psml-standalone)
	target_sources(${t} PRIVATE "${KYTY_SOURCE_DIR}/loader/symbolDatabase.cpp"
		"${KYTY_SOURCE_DIR}/loader/timer.cpp")
endforeach()
foreach(t fuzz_font fuzz_font-standalone)
	target_sources(${t} PRIVATE "${KYTY_SOURCE_DIR}/loader/symbolDatabase.cpp"
		"${KYTY_SOURCE_DIR}/loader/timer.cpp")
endforeach()
foreach(t fuzz_param_sfo fuzz_param_sfo-standalone)
	target_sources(${t} PRIVATE "${KYTY_SOURCE_DIR}/loader/systemContent.cpp")
endforeach()
foreach(t fuzz_eh_frame fuzz_eh_frame-standalone)
	target_sources(${t} PRIVATE "${KYTY_SOURCE_DIR}/loader/guestInstructionPatcher.cpp"
		"${KYTY_SOURCE_DIR}/loader/x64InstructionEmulator.cpp")
endforeach()

add_custom_target(kyty_mayhem_fuzzers DEPENDS
	fuzz_trophy_package fuzz_trophy_package-standalone
	fuzz_archive fuzz_archive-standalone
	fuzz_jpeg_dec fuzz_jpeg_dec-standalone
	fuzz_png_dec fuzz_png_dec-standalone
	fuzz_ngs2_waveform fuzz_ngs2_waveform-standalone
	fuzz_http_uri fuzz_http_uri-standalone
	fuzz_ces fuzz_ces-standalone
	fuzz_font fuzz_font-standalone
	fuzz_param_sfo fuzz_param_sfo-standalone
	fuzz_eh_frame fuzz_eh_frame-standalone
	fuzz_psml fuzz_psml-standalone
	fuzz_ajm_parse fuzz_ajm_parse-standalone)
