#ifndef COO_TO_DCSR_H
#define COO_TO_DCSR_H

#include "coo_buffer.h"
#include "matrix.h"

#include <stdbool.h>
#include <stddef.h>

enum coo_to_dcsr_status
{
	COO_TO_DCSR_SUCCESS,
	COO_TO_DCSR_INVALID_INPUT,
	COO_TO_DCSR_OUT_OF_MEMORY
};

enum coo_to_dcsr_status
	coo_to_dcsr(struct coo_buffer *source, size_t row_count, size_t column_count, bool sort_required, struct matrix *result);

#endif
