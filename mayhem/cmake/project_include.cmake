# Injected with -DCMAKE_PROJECT_Kyty_INCLUDE=<this file> by mayhem/build.sh (fuzz build only), so the
# fuzz targets are added without editing upstream's CMakeLists.txt. project(Kyty) runs once at the
# top of the root CMakeLists.txt; the harness targets are deferred to the end of that directory,
# when `common`, `ZArchive::zarchive` and the include lists exist.
if(NOT KYTY_MAYHEM_FUZZ_HOOKED)
	set(KYTY_MAYHEM_FUZZ_HOOKED TRUE)
	# Deferred-call arguments are expanded when the call runs, so capture the path now.
	set(KYTY_MAYHEM_FUZZ_TARGETS "${CMAKE_CURRENT_LIST_DIR}/fuzz_targets.cmake")
	cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL include "${KYTY_MAYHEM_FUZZ_TARGETS}")
endif()
