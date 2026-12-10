#include "coo_to_dcsr.h"

#include <stdlib.h>

static enum coo_to_dcsr_status
	write_matrix_data(const struct coo_buffer *source, size_t row_count, size_t column_count, struct matrix *result)
{
	size_t nonzero_count = 0;
	size_t nonempty_row_count = 0;
	size_t last_nonempty_row = 0;
	for (size_t source_index = 0; source_index < source->count; source_index++)
	{
		const struct coo_element *element = &source->elements[source_index];
		if (source_index > 0)
		{
			const struct coo_element *previous = &source->elements[source_index - 1];
			if (element->row == previous->row && element->column == previous->column)
				return COO_TO_DCSR_INVALID_INPUT;
		}

		if (element->value == 0.0F)
			continue;

		nonzero_count++;
		if (nonempty_row_count == 0 || element->row != last_nonempty_row)
		{
			nonempty_row_count++;
			last_nonempty_row = element->row;
		}
	}

	struct matrix temporary = { .row_count = row_count, .column_count = column_count, .nonzero_count = nonzero_count, .nonempty_row_count = nonempty_row_count };

	temporary.row_offsets = malloc((nonempty_row_count + 1) * sizeof(*temporary.row_offsets));

	if (nonempty_row_count > 0)
		temporary.row_indices = malloc(nonempty_row_count * sizeof(*temporary.row_indices));
	if (nonzero_count > 0)
	{
		temporary.column_indices = malloc(nonzero_count * sizeof(*temporary.column_indices));
		temporary.values = malloc(nonzero_count * sizeof(*temporary.values));
	}

	if (temporary.row_offsets == NULL || (nonempty_row_count > 0 && temporary.row_indices == NULL) ||
		(nonzero_count > 0 && (temporary.column_indices == NULL || temporary.values == NULL)))
	{
		matrix_free(&temporary);
		return COO_TO_DCSR_OUT_OF_MEMORY;
	}

	size_t nonzero_index = 0;
	size_t nonempty_row_index = 0;
	for (size_t source_index = 0; source_index < source->count; source_index++)
	{
		const struct coo_element *element = &source->elements[source_index];
		if (element->value == 0.0F)
			continue;

		if (nonempty_row_index == 0 || temporary.row_indices[nonempty_row_index - 1] != element->row)
		{
			temporary.row_indices[nonempty_row_index] = element->row;
			temporary.row_offsets[nonempty_row_index] = nonzero_index;
			nonempty_row_index++;
		}

		temporary.column_indices[nonzero_index] = element->column;
		temporary.values[nonzero_index] = element->value;
		nonzero_index++;
	}
	temporary.row_offsets[nonempty_row_count] = nonzero_count;

	*result = temporary;
	return COO_TO_DCSR_SUCCESS;
}

enum coo_to_dcsr_status
	coo_to_dcsr(struct coo_buffer *source, size_t row_count, size_t column_count, bool sort_required, struct matrix *result)
{
	if (sort_required)
		coo_buffer_sort(source);
	return write_matrix_data(source, row_count, column_count, result);
}
