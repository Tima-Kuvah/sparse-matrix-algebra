#include "matrix_market_writer.h"

#include <stdio.h>

static enum mm_write_status mm_write_file(FILE *output, const struct matrix *matrix)
{
	if (fprintf(output, "%%%%MatrixMarket matrix coordinate real general\n") < 0)
		return MM_WRITE_IO_ERROR;

	if (fprintf(output, "%zu %zu %zu\n", matrix->row_count, matrix->column_count, matrix->nonzero_count) < 0)
		return MM_WRITE_IO_ERROR;

	for (size_t nonempty_row_index = 0; nonempty_row_index < matrix->nonempty_row_count; nonempty_row_index++)
	{
		size_t row = matrix->row_indices[nonempty_row_index];
		size_t row_begin = matrix->row_offsets[nonempty_row_index];
		size_t row_end = matrix->row_offsets[nonempty_row_index + 1];

		for (size_t element_index = row_begin; element_index < row_end; element_index++)
		{
			if (fprintf(output, "%zu %zu %g\n", row + 1, matrix->column_indices[element_index] + 1, (double)matrix->values[element_index]) < 0)
				return MM_WRITE_IO_ERROR;
		}
	}

	return MM_WRITE_SUCCESS;
}

enum mm_write_status mm_write(const char *filename, const struct matrix *matrix)
{
	if (filename == NULL || matrix == NULL)
		return MM_WRITE_INVALID_ARGUMENT;

	FILE *output = fopen(filename, "w");
	if (output == NULL)
		return MM_WRITE_FILE_OPEN_ERROR;

	enum mm_write_status status = mm_write_file(output, matrix);
	if (fclose(output) != 0 && status == MM_WRITE_SUCCESS)
		status = MM_WRITE_IO_ERROR;
	return status;
}

enum mm_write_status mm_write_number(const char *filename, double value)
{
	if (filename == NULL)
		return MM_WRITE_INVALID_ARGUMENT;

	FILE *output = fopen(filename, "w");
	if (output == NULL)
		return MM_WRITE_FILE_OPEN_ERROR;

	enum mm_write_status status = MM_WRITE_SUCCESS;
	if (fprintf(output, "%g\n", value) < 0)
		status = MM_WRITE_IO_ERROR;
	if (fclose(output) != 0 && status == MM_WRITE_SUCCESS)
		status = MM_WRITE_IO_ERROR;
	return status;
}

enum mm_write_status mm_write_no_solution(const char *filename)
{
	if (filename == NULL)
		return MM_WRITE_INVALID_ARGUMENT;

	FILE *output = fopen(filename, "w");
	if (output == NULL)
		return MM_WRITE_FILE_OPEN_ERROR;

	enum mm_write_status status = MM_WRITE_SUCCESS;
	if (fputs("no solution\n", output) == EOF)
		status = MM_WRITE_IO_ERROR;
	if (fclose(output) != 0 && status == MM_WRITE_SUCCESS)
		status = MM_WRITE_IO_ERROR;
	return status;
}

const char *mm_write_status_message(enum mm_write_status status)
{
	switch (status)
	{
	case MM_WRITE_SUCCESS:
		return "success";
	case MM_WRITE_INVALID_ARGUMENT:
		return "invalid writer argument";
	case MM_WRITE_FILE_OPEN_ERROR:
		return "cannot open file";
	case MM_WRITE_IO_ERROR:
		return "file input/output error";
	default:
		return "unknown Matrix Market writer error";
	}
}
