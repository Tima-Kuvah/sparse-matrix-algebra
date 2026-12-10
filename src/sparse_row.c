#include "sparse_row.h"

#include "matrix.h"

#include <stdint.h>
#include <stdlib.h>

#define SPARSE_ROW_INITIAL_CAPACITY 8

void sparse_row_init(struct sparse_row *row)
{
	if (row == NULL)
		return;

	*row = (struct sparse_row){ 0 };
}

int sparse_row_reserve(struct sparse_row *row, size_t capacity)
{
	if (row == NULL)
		return 1;
	if (capacity <= row->capacity)
		return 0;
	if (capacity > SIZE_MAX / sizeof(*row->elements))
		return 1;

	struct sparse_row_element *new_elements = realloc(row->elements, capacity * sizeof(*row->elements));
	if (new_elements == NULL)
		return 1;

	row->elements = new_elements;
	row->capacity = capacity;
	return 0;
}

int sparse_row_append(struct sparse_row *row, size_t column, double value)
{
	if (row == NULL)
		return 1;
	if (value == 0.0)
		return 0;
	if (row->count != 0 && row->elements[row->count - 1].column >= column)
		return 1;

	if (row->count == row->capacity)
	{
		size_t new_capacity = SPARSE_ROW_INITIAL_CAPACITY;
		if (row->capacity != 0)
		{
			if (row->capacity > SIZE_MAX / 2)
				return 1;
			new_capacity = row->capacity * 2;
		}

		if (sparse_row_reserve(row, new_capacity) != 0)
			return 1;
	}

	row->elements[row->count++] = (struct sparse_row_element){ .column = column, .value = value };
	return 0;
}

int sparse_row_eliminate(struct sparse_row *target, const struct sparse_row *pivot, size_t pivot_column, double factor)
{
	if (target == NULL || pivot == NULL || target == pivot)
		return 1;
	if (target->count > SIZE_MAX - pivot->count)
		return 1;

	struct sparse_row temporary;
	sparse_row_init(&temporary);
	if (sparse_row_reserve(&temporary, target->count + pivot->count) != 0)
		return 1;

	size_t target_index = 0;
	size_t pivot_index = 0;
	while (target_index < target->count || pivot_index < pivot->count)
	{
		size_t column;
		double value;
		if (pivot_index == pivot->count ||
			(target_index < target->count && target->elements[target_index].column < pivot->elements[pivot_index].column))
		{
			column = target->elements[target_index].column;
			value = target->elements[target_index].value;
			target_index++;
		}
		else if (target_index == target->count || pivot->elements[pivot_index].column < target->elements[target_index].column)
		{
			column = pivot->elements[pivot_index].column;
			value = -factor * pivot->elements[pivot_index].value;
			pivot_index++;
		}
		else
		{
			column = target->elements[target_index].column;
			value = target->elements[target_index].value - factor * pivot->elements[pivot_index].value;
			target_index++;
			pivot_index++;
		}

		if (column != pivot_column && sparse_row_append(&temporary, column, value) != 0)
		{
			sparse_row_free(&temporary);
			return 1;
		}
	}

	free(target->elements);
	*target = temporary;
	return 0;
}

void sparse_row_free(struct sparse_row *row)
{
	if (row == NULL)
		return;

	free(row->elements);
	*row = (struct sparse_row){ 0 };
}

void sparse_rows_free(struct sparse_row *rows, size_t row_count)
{
	if (rows == NULL)
		return;

	for (size_t row = 0; row < row_count; row++)
		sparse_row_free(&rows[row]);
	free(rows);
}

int dcsr_to_sparse_rows(const struct matrix *source, struct sparse_row **result)
{
	if (source == NULL || result == NULL)
		return 1;

	*result = NULL;
	if (source->nonempty_row_count > source->row_count || source->row_count > SIZE_MAX / sizeof(struct sparse_row))
		return 1;
	if (source->nonempty_row_count == 0 && source->nonzero_count != 0)
		return 1;
	if (source->nonempty_row_count != 0 && (source->row_indices == NULL || source->row_offsets == NULL))
		return 1;
	if (source->nonzero_count != 0 && (source->column_indices == NULL || source->values == NULL))
		return 1;
	if (source->nonempty_row_count != 0 &&
		(source->row_offsets[0] != 0 || source->row_offsets[source->nonempty_row_count] != source->nonzero_count))
		return 1;

	if (source->row_count == 0)
		return 0;

	struct sparse_row *rows = calloc(source->row_count, sizeof(*rows));
	if (rows == NULL)
		return 1;

	for (size_t nonempty_row_index = 0; nonempty_row_index < source->nonempty_row_count; nonempty_row_index++)
	{
		size_t row = source->row_indices[nonempty_row_index];
		size_t row_begin = source->row_offsets[nonempty_row_index];
		size_t row_end = source->row_offsets[nonempty_row_index + 1];
		if (row >= source->row_count || (nonempty_row_index != 0 && source->row_indices[nonempty_row_index - 1] >= row) ||
			row_begin >= row_end || row_end > source->nonzero_count)
		{
			sparse_rows_free(rows, source->row_count);
			return 1;
		}

		if (sparse_row_reserve(&rows[row], row_end - row_begin) != 0)
		{
			sparse_rows_free(rows, source->row_count);
			return 1;
		}

		for (size_t value_index = row_begin; value_index < row_end; value_index++)
		{
			size_t column = source->column_indices[value_index];
			double value = source->values[value_index];
			if (column >= source->column_count || value == 0.0 ||
				(value_index != row_begin && source->column_indices[value_index - 1] >= column) ||
				sparse_row_append(&rows[row], column, value) != 0)
			{
				sparse_rows_free(rows, source->row_count);
				return 1;
			}
		}
	}

	*result = rows;
	return 0;
}
