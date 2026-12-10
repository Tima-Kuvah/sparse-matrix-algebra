cmake_minimum_required(VERSION 3.21)
project(sparse_matrix C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_library(matrix_core STATIC
	src/coo_buffer.c
	include/coo_buffer.h
	src/coo_to_dcsr.c
	include/coo_to_dcsr.h
	src/matrix.c
	include/matrix.h
	src/matrix_algebra.c
	include/matrix_algebra.h
	src/matrix_market.c
	include/matrix_market.h
	src/matrix_market_writer.c
	include/matrix_market_writer.h
	src/sparse_row.c
	include/sparse_row.h
)
target_include_directories(matrix_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
if(UNIX)
	target_link_libraries(matrix_core PUBLIC m)
endif()

add_executable(sparse_matrix src/main.c)
target_link_libraries(sparse_matrix PRIVATE matrix_core)

include(CTest)
if(BUILD_TESTING)
	foreach(suite IN ITEMS coo_to_dcsr matrix_algebra sparse_row)
		add_executable(${suite}_tests tests/${suite}_test.c)
		target_link_libraries(${suite}_tests PRIVATE matrix_core)
		add_test(NAME ${suite}_tests COMMAND ${suite}_tests)
	endforeach()

	add_test(NAME matrix_cli_tests COMMAND "${CMAKE_COMMAND}"
		"-DPROGRAM=$<TARGET_FILE:sparse_matrix>"
		"-DDATA_DIR=${CMAKE_CURRENT_SOURCE_DIR}/tests/data"
		"-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}/cli-tests/$<CONFIG>"
		-P "${CMAKE_CURRENT_SOURCE_DIR}/tests/matrix_cli_test.cmake"
	)
endif()
