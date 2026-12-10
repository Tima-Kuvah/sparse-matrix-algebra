#undef NDEBUG
#include <assert.h>

#include "matrix_algebra.h"

int main(void)
{
	/* Off-diagonal entries force a permutation when choosing the first pivot. */
	size_t rows[] = { 0, 1 };
	size_t offsets[] = { 0, 1, 2 };
	size_t columns[] = { 1, 0 };
	float values[] = { 2, 3 };
	struct matrix input = {
		.row_count = 2, .column_count = 2, .nonzero_count = 2, .nonempty_row_count = 2,
		.row_indices = rows, .row_offsets = offsets, .column_indices = columns, .values = values
	};
	double determinant = 0;
	assert(matrix_det(&input, &determinant) == MATRIX_ALGEBRA_SUCCESS);
	assert(determinant == -6);

	struct matrix result = { 0 };
	assert(matrix_subtract(&input, &input, &result) == MATRIX_ALGEBRA_SUCCESS);
	assert(result.row_count == 2 && result.column_count == 2);
	assert(result.nonzero_count == 0 && result.nonempty_row_count == 0);
	assert(result.row_offsets[0] == 0);
	assert(matrix_det(&result, &determinant) == MATRIX_ALGEBRA_SUCCESS);
	assert(determinant == 0);
	matrix_free(&result);
	return 0;
}
