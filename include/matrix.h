#ifndef MATRIX_H
#define MATRIX_H

#include <stddef.h>

struct matrix
{
	size_t row_count;
	size_t column_count;
	size_t nonzero_count;
	size_t nonempty_row_count;

	size_t *row_indices;
	size_t *row_offsets;
	size_t *column_indices;
	float *values;
};

void matrix_init(struct matrix *matrix);
void matrix_free(struct matrix *matrix);

#endif
