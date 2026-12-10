cmake_minimum_required(VERSION 3.21)

file(MAKE_DIRECTORY "${OUTPUT_DIR}")
set(square "${DATA_DIR}/square.mtx")
set(rect "${DATA_DIR}/rectangular.mtx")
set(header "%%MatrixMarket matrix coordinate real general\n")

function(check_result name expected operation)
	set(output "${OUTPUT_DIR}/${name}.txt")
	# A previous run's output must never satisfy this run's check.
	file(WRITE "${output}" "")
	execute_process(
		COMMAND "${PROGRAM}" "${operation}" "${output}" ${ARGN}
		WORKING_DIRECTORY "${DATA_DIR}"
		COMMAND_ERROR_IS_FATAL ANY
	)
	file(READ "${output}" actual)
	if(NOT actual STREQUAL expected)
		message(FATAL_ERROR "${name}: expected [${expected}], got [${actual}]")
	endif()
endfunction()

check_result(add "${header}2 2 4\n1 1 4\n1 2 -2\n2 1 6\n2 2 2\n" "+" "${square}" "${square}")
check_result(subtract "${header}2 3 0\n" "-" "${rect}" "${rect}")
check_result(rectangular_product "${header}2 3 6\n1 1 -5\n1 2 8\n1 3 -7\n2 1 5\n2 2 12\n2 3 -3\n" "*" "${square}" "${rect}")
file(WRITE "${OUTPUT_DIR}/three.txt" "3\n")
check_result(cube "${header}2 2 4\n1 1 -7\n1 2 -4\n2 1 12\n2 2 -11\n" "^" "${square}" "${OUTPUT_DIR}/three.txt")
check_result(determinant "5\n" "|" "${square}")
check_result(clockwise "${header}3 2 4\n1 1 5\n2 2 4\n3 1 3\n3 2 -2\n" "1" "${rect}")
check_result(counterclockwise "${header}3 2 4\n1 1 -2\n1 2 3\n2 1 4\n3 2 5\n" "2" "${rect}")
check_result(incompatible_product "no solution\n" "*" "${rect}" "${square}")

file(WRITE "${OUTPUT_DIR}/zero.txt" "0\n")
check_result(power_zero "${header}2 2 2\n1 1 1\n2 2 1\n" "^" "${square}" "${OUTPUT_DIR}/zero.txt")

file(WRITE "${OUTPUT_DIR}/truncated.mtx" "${header}2 2 2\n1 1 7\n")
execute_process(
	COMMAND "${PROGRAM}" "|" "${OUTPUT_DIR}/truncated-result.txt" "${OUTPUT_DIR}/truncated.mtx"
	RESULT_VARIABLE status
	ERROR_VARIABLE diagnostic
)
if(NOT status STREQUAL "1" OR diagnostic STREQUAL "")
	message(FATAL_ERROR "Truncated input: expected exit code 1 and a diagnostic, got [${status}] [${diagnostic}]")
endif()
