#ifndef SPARSE_ROW_H
#define SPARSE_ROW_H

#include <stddef.h>

struct matrix;

struct sparse_row_element
{
	size_t column;
	double value;
};

struct sparse_row
{
	struct sparse_row_element *elements;
	size_t count;
	size_t capacity;
};

void sparse_row_init(struct sparse_row *row);
int sparse_row_reserve(struct sparse_row *row, size_t capacity);
int sparse_row_append(struct sparse_row *row, size_t column, double value);
int sparse_row_eliminate(struct sparse_row *target, const struct sparse_row *pivot, size_t pivot_column, double factor);
void sparse_row_free(struct sparse_row *row);

int dcsr_to_sparse_rows(const struct matrix *source, struct sparse_row **result);
void sparse_rows_free(struct sparse_row *rows, size_t row_count);

#endif
