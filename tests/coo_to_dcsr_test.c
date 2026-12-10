#undef NDEBUG
#include <assert.h>

#include "coo_to_dcsr.h"

static void test_unsorted_entries_and_empty_rows(void)
{
	struct coo_element entries[] = { { 3, 2, -2 }, { 1, 4, 5 }, { 0, 0, 0 }, { 1, 0, 1 } };
	struct coo_buffer buffer = { .elements = entries, .count = 4, .capacity = 4 };
	struct matrix result = { 0 };

	assert(coo_to_dcsr(&buffer, 5, 6, true, &result) == COO_TO_DCSR_SUCCESS);
	assert(result.row_count == 5 && result.column_count == 6);
	assert(result.nonempty_row_count == 2 && result.nonzero_count == 3);
	assert(result.row_indices[0] == 1 && result.row_indices[1] == 3);
	assert(result.row_offsets[0] == 0 && result.row_offsets[1] == 2 && result.row_offsets[2] == 3);
	assert(result.column_indices[0] == 0 && result.values[0] == 1);
	assert(result.column_indices[1] == 4 && result.values[1] == 5);
	assert(result.column_indices[2] == 2 && result.values[2] == -2);
	matrix_free(&result);
}

static void test_duplicate_coordinates(void)
{
	struct coo_element entries[] = { { 0, 1, 2 }, { 0, 1, 3 } };
	struct coo_buffer buffer = { .elements = entries, .count = 2, .capacity = 2 };
	struct matrix result = { 0 };

	assert(coo_to_dcsr(&buffer, 1, 2, false, &result) == COO_TO_DCSR_INVALID_INPUT);
	matrix_free(&result);
}

int main(void)
{
	test_unsorted_entries_and_empty_rows();
	test_duplicate_coordinates();
	return 0;
}
