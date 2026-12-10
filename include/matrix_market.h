#ifndef MATRIX_MARKET_H
#define MATRIX_MARKET_H

#include "matrix.h"

enum mm_read_status
{
	MM_READ_SUCCESS,
	MM_READ_INVALID_HEADER,
	MM_READ_UNSUPPORTED_TYPE,
	MM_READ_INVALID_SIZE,
	MM_READ_INVALID_DATA,
	MM_READ_OUT_OF_MEMORY,
	MM_READ_FILE_OPEN_ERROR,
	MM_READ_IO_ERROR,
	MM_READ_LINE_TOO_LONG,
	MM_READ_UNEXPECTED_EOF
};

enum mm_read_status mm_read(const char *filename, struct matrix *matrix);
const char *mm_read_status_message(enum mm_read_status status);

#endif
