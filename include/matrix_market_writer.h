#ifndef MATRIX_MARKET_WRITER_H
#define MATRIX_MARKET_WRITER_H

#include "matrix.h"

enum mm_write_status
{
	MM_WRITE_SUCCESS,
	MM_WRITE_INVALID_ARGUMENT,
	MM_WRITE_FILE_OPEN_ERROR,
	MM_WRITE_IO_ERROR
};

enum mm_write_status mm_write(const char *filename, const struct matrix *matrix);
enum mm_write_status mm_write_number(const char *filename, double value);
enum mm_write_status mm_write_no_solution(const char *filename);
const char *mm_write_status_message(enum mm_write_status status);

#endif
