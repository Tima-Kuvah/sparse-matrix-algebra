#include "matrix.h"

#include <stdlib.h>

void matrix_init(struct matrix *matrix)
{
	if (matrix == NULL)
		return;

	*matrix = (struct matrix){ 0 };
}

void matrix_free(struct matrix *matrix)
{
	if (matrix == NULL)
		return;

	free(matrix->row_indices);
	free(matrix->row_offsets);
	free(matrix->column_indices);
	free(matrix->values);
	matrix_init(matrix);
}
