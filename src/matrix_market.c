#include "matrix_market.h"

#include "coo_buffer.h"
#include "coo_to_dcsr.h"

#include <ctype.h>
#include <errno.h>
#include <inttypes.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MM_MAX_LINE_LENGTH 1024
#define MM_LINE_BUFFER_SIZE (MM_MAX_LINE_LENGTH + 3)
#define MM_BANNER "%%MatrixMarket"

enum mm_line_status
{
	MM_LINE_SUCCESS,
	MM_LINE_EOF,
	MM_LINE_IO_ERROR,
	MM_LINE_TOO_LONG
};

enum mm_format
{
	MM_FORMAT_COORDINATE,
	MM_FORMAT_ARRAY
};

enum mm_field
{
	MM_FIELD_REAL,
	MM_FIELD_INTEGER
};

struct mm_header
{
	enum mm_format format;
	enum mm_field field;
};

static int strings_equal_ignore_case(const char *left, const char *right)
{
	while (*left != '\0' && *right != '\0')
	{
		if (tolower((unsigned char)*left) != tolower((unsigned char)*right))
			return 0;

		left++;
		right++;
	}

	return *left == *right;
}

static enum mm_line_status mm_read_line(FILE *input, char line[MM_LINE_BUFFER_SIZE])
{
	if (fgets(line, MM_LINE_BUFFER_SIZE, input) == NULL)
		return ferror(input) ? MM_LINE_IO_ERROR : MM_LINE_EOF;

	size_t length = strlen(line);
	int has_newline = length > 0 && line[length - 1] == '\n';
	if (!has_newline && !feof(input))
		return MM_LINE_TOO_LONG;

	if (has_newline)
		line[--length] = '\0';
	if (length > 0 && line[length - 1] == '\r')
		line[--length] = '\0';

	return length > MM_MAX_LINE_LENGTH ? MM_LINE_TOO_LONG : MM_LINE_SUCCESS;
}

static int mm_is_blank_line(const char *line)
{
	while (isspace((unsigned char)*line))
		line++;

	return *line == '\0';
}

static enum mm_line_status mm_skip_blank_lines(FILE *input, char line[MM_LINE_BUFFER_SIZE])
{
	enum mm_line_status status;
	do
	{
		status = mm_read_line(input, line);
		if (status != MM_LINE_SUCCESS)
			return status;
	} while (mm_is_blank_line(line));

	return MM_LINE_SUCCESS;
}

static enum mm_line_status mm_skip_comments(FILE *input, char line[MM_LINE_BUFFER_SIZE])
{
	enum mm_line_status status;
	do
	{
		status = mm_skip_blank_lines(input, line);
		if (status != MM_LINE_SUCCESS)
			return status;
	} while (line[0] == '%');

	return MM_LINE_SUCCESS;
}

static enum mm_read_status mm_parse_header(const char *line, struct mm_header *header)
{
	size_t banner_length = sizeof(MM_BANNER) - 1;
	if (strlen(line) <= banner_length || strncmp(line, MM_BANNER, banner_length) != 0 || !isspace((unsigned char)line[banner_length]))
	{
		return MM_READ_INVALID_HEADER;
	}

	char banner[32];
	char object[32];
	char format[32];
	char field[32];
	char symmetry[32];
	char extra = '\0';
	int item_count = sscanf(line, "%31s %31s %31s %31s %31s %c", banner, object, format, field, symmetry, &extra);
	if (item_count != 5 || strcmp(banner, MM_BANNER) != 0)
		return MM_READ_INVALID_HEADER;

	if (!strings_equal_ignore_case(object, "matrix"))
		return MM_READ_UNSUPPORTED_TYPE;

	if (strings_equal_ignore_case(format, "coordinate"))
		header->format = MM_FORMAT_COORDINATE;
	else if (strings_equal_ignore_case(format, "array"))
		header->format = MM_FORMAT_ARRAY;
	else
		return MM_READ_UNSUPPORTED_TYPE;

	if (strings_equal_ignore_case(field, "real"))
		header->field = MM_FIELD_REAL;
	else if (strings_equal_ignore_case(field, "integer"))
		header->field = MM_FIELD_INTEGER;
	else
		return MM_READ_UNSUPPORTED_TYPE;

	if (!strings_equal_ignore_case(symmetry, "general"))
		return MM_READ_UNSUPPORTED_TYPE;

	return MM_READ_SUCCESS;
}

static int mm_parse_size_value(const char **cursor, size_t *value)
{
	while (isspace((unsigned char)**cursor))
		(*cursor)++;

	if (**cursor == '\0' || **cursor == '-')
		return 1;

	errno = 0;
	char *end_of_value = NULL;
	uintmax_t parsed_value = strtoumax(*cursor, &end_of_value, 10);
	if (end_of_value == *cursor || errno == ERANGE || parsed_value > SIZE_MAX)
		return 1;
	if (*end_of_value != '\0' && !isspace((unsigned char)*end_of_value))
		return 1;

	*cursor = end_of_value;
	*value = (size_t)parsed_value;
	return 0;
}

static enum mm_read_status
	mm_parse_size(const char *line, const struct mm_header *header, size_t *row_count, size_t *column_count, size_t *value_count)
{
	const char *cursor = line;
	if (mm_parse_size_value(&cursor, row_count) != 0 || mm_parse_size_value(&cursor, column_count) != 0 ||
		*row_count == 0 || *column_count == 0)
	{
		return MM_READ_INVALID_SIZE;
	}

	if (header->format == MM_FORMAT_COORDINATE)
	{
		if (mm_parse_size_value(&cursor, value_count) != 0)
			return MM_READ_INVALID_SIZE;
	}
	else
	{
		if (*row_count > SIZE_MAX / *column_count)
			return MM_READ_INVALID_SIZE;
		*value_count = *row_count * *column_count;
	}

	while (isspace((unsigned char)*cursor))
		cursor++;
	return *cursor == '\0' ? MM_READ_SUCCESS : MM_READ_INVALID_SIZE;
}

static int mm_parse_data_value(const char **cursor, enum mm_field field, float *value)
{
	while (isspace((unsigned char)**cursor))
		(*cursor)++;
	if (**cursor == '\0')
		return 1;

	errno = 0;
	char *end_of_value = NULL;
	if (field == MM_FIELD_REAL)
	{
		*value = strtof(*cursor, &end_of_value);
	}
	else
	{
		intmax_t integer_value = strtoimax(*cursor, &end_of_value, 10);
		if (errno != ERANGE)
			*value = (float)integer_value;
	}

	if (end_of_value == *cursor || errno == ERANGE || !isfinite(*value))
		return 1;
	if (*end_of_value != '\0' && !isspace((unsigned char)*end_of_value))
	{
		return 1;
	}

	*cursor = end_of_value;
	return 0;
}

static int mm_has_only_trailing_spaces(const char *cursor)
{
	while (isspace((unsigned char)*cursor))
		cursor++;
	return *cursor == '\0';
}

static int mm_parse_coordinate_element(const char *line, const struct mm_header *header, size_t row_count, size_t column_count, struct coo_element *element)
{
	const char *cursor = line;
	size_t row;
	size_t column;
	float value;
	if (mm_parse_size_value(&cursor, &row) != 0 || mm_parse_size_value(&cursor, &column) != 0 ||
		mm_parse_data_value(&cursor, header->field, &value) != 0 || !mm_has_only_trailing_spaces(cursor))
	{
		return 1;
	}

	if (row == 0 || row > row_count || column == 0 || column > column_count)
	{
		return 1;
	}

	*element = (struct coo_element){ row - 1, column - 1, value };
	return 0;
}

static int mm_parse_array_value(const char *line, const struct mm_header *header, float *value)
{
	const char *cursor = line;
	return mm_parse_data_value(&cursor, header->field, value) != 0 || !mm_has_only_trailing_spaces(cursor);
}

static enum mm_read_status mm_convert_line_status(enum mm_line_status status)
{
	switch (status)
	{
	case MM_LINE_SUCCESS:
		return MM_READ_SUCCESS;
	case MM_LINE_EOF:
		return MM_READ_UNEXPECTED_EOF;
	case MM_LINE_IO_ERROR:
		return MM_READ_IO_ERROR;
	case MM_LINE_TOO_LONG:
		return MM_READ_LINE_TOO_LONG;
	}

	return MM_READ_IO_ERROR;
}

static enum mm_read_status mm_read_header(FILE *input, struct mm_header *header)
{
	char line[MM_LINE_BUFFER_SIZE];
	enum mm_read_status status = mm_convert_line_status(mm_read_line(input, line));
	if (status != MM_READ_SUCCESS)
		return status;

	return mm_parse_header(line, header);
}

static enum mm_read_status
	mm_read_size(FILE *input, const struct mm_header *header, size_t *row_count, size_t *column_count, size_t *value_count)
{
	char line[MM_LINE_BUFFER_SIZE];
	enum mm_read_status status = mm_convert_line_status(mm_skip_comments(input, line));
	if (status != MM_READ_SUCCESS)
		return status;

	return mm_parse_size(line, header, row_count, column_count, value_count);
}

static enum mm_read_status
	mm_read_coordinate_data(FILE *input, const struct mm_header *header, size_t row_count, size_t column_count, size_t value_count, struct coo_buffer *buffer)
{
	if (coo_buffer_reserve(buffer, value_count) != 0)
		return MM_READ_OUT_OF_MEMORY;

	char line[MM_LINE_BUFFER_SIZE];
	for (size_t index = 0; index < value_count; index++)
	{
		enum mm_read_status status = mm_convert_line_status(mm_skip_blank_lines(input, line));
		if (status != MM_READ_SUCCESS)
			return status;

		struct coo_element element;
		if (mm_parse_coordinate_element(line, header, row_count, column_count, &element) != 0)
		{
			return MM_READ_INVALID_DATA;
		}

		if (element.value != 0.0F && coo_buffer_append(buffer, element) != 0)
		{
			return MM_READ_OUT_OF_MEMORY;
		}
	}

	return MM_READ_SUCCESS;
}

static enum mm_read_status
	mm_read_array_data(FILE *input, const struct mm_header *header, size_t row_count, size_t value_count, struct coo_buffer *buffer)
{
	char line[MM_LINE_BUFFER_SIZE];
	for (size_t index = 0; index < value_count; index++)
	{
		enum mm_read_status status = mm_convert_line_status(mm_skip_blank_lines(input, line));
		if (status != MM_READ_SUCCESS)
			return status;

		float value;
		if (mm_parse_array_value(line, header, &value) != 0)
			return MM_READ_INVALID_DATA;

		if (value != 0.0F)
		{
			struct coo_element element = { index % row_count, index / row_count, value };
			if (coo_buffer_append(buffer, element) != 0)
				return MM_READ_OUT_OF_MEMORY;
		}
	}

	return MM_READ_SUCCESS;
}

static enum mm_read_status mm_check_data_end(FILE *input)
{
	char line[MM_LINE_BUFFER_SIZE];
	enum mm_line_status status = mm_skip_blank_lines(input, line);
	if (status == MM_LINE_EOF)
		return MM_READ_SUCCESS;
	if (status == MM_LINE_SUCCESS)
		return MM_READ_INVALID_DATA;
	return mm_convert_line_status(status);
}

static enum mm_read_status
	mm_read_data(FILE *input, const struct mm_header *header, size_t row_count, size_t column_count, size_t value_count, struct coo_buffer *buffer)
{
	enum mm_read_status status;
	if (header->format == MM_FORMAT_COORDINATE)
	{
		status = mm_read_coordinate_data(input, header, row_count, column_count, value_count, buffer);
	}
	else
	{
		status = mm_read_array_data(input, header, row_count, value_count, buffer);
	}

	if (status != MM_READ_SUCCESS)
		return status;
	return mm_check_data_end(input);
}

static enum mm_read_status mm_convert_coo_to_dcsr_status(enum coo_to_dcsr_status status)
{
	switch (status)
	{
	case COO_TO_DCSR_SUCCESS:
		return MM_READ_SUCCESS;
	case COO_TO_DCSR_INVALID_INPUT:
		return MM_READ_INVALID_DATA;
	case COO_TO_DCSR_OUT_OF_MEMORY:
		return MM_READ_OUT_OF_MEMORY;
	}

	return MM_READ_INVALID_DATA;
}

static enum mm_read_status mm_read_file(FILE *input, struct matrix *matrix)
{
	struct mm_header header;
	enum mm_read_status status = mm_read_header(input, &header);
	if (status != MM_READ_SUCCESS)
		return status;

	size_t row_count;
	size_t column_count;
	size_t value_count;
	status = mm_read_size(input, &header, &row_count, &column_count, &value_count);
	if (status != MM_READ_SUCCESS)
		return status;

	struct coo_buffer buffer;
	coo_buffer_init(&buffer);
	status = mm_read_data(input, &header, row_count, column_count, value_count, &buffer);
	if (status != MM_READ_SUCCESS)
	{
		coo_buffer_free(&buffer);
		return status;
	}

	enum coo_to_dcsr_status conversion_status = coo_to_dcsr(&buffer, row_count, column_count, true, matrix);

	coo_buffer_free(&buffer);

	return mm_convert_coo_to_dcsr_status(conversion_status);
}

enum mm_read_status mm_read(const char *filename, struct matrix *matrix)
{
	FILE *input = fopen(filename, "r");
	if (input == NULL)
		return MM_READ_FILE_OPEN_ERROR;

	enum mm_read_status status = mm_read_file(input, matrix);
	if (fclose(input) != 0 && status == MM_READ_SUCCESS)
		status = MM_READ_IO_ERROR;
	return status;
}

const char *mm_read_status_message(enum mm_read_status status)
{
	switch (status)
	{
	case MM_READ_SUCCESS:
		return "success";
	case MM_READ_INVALID_HEADER:
		return "invalid Matrix Market header";
	case MM_READ_UNSUPPORTED_TYPE:
		return "unsupported Matrix Market type";
	case MM_READ_INVALID_SIZE:
		return "invalid matrix size";
	case MM_READ_INVALID_DATA:
		return "invalid matrix data";
	case MM_READ_OUT_OF_MEMORY:
		return "not enough memory";
	case MM_READ_FILE_OPEN_ERROR:
		return "cannot open file";
	case MM_READ_IO_ERROR:
		return "file input/output error";
	case MM_READ_LINE_TOO_LONG:
		return "Matrix Market line is longer than 1024 characters";
	case MM_READ_UNEXPECTED_EOF:
		return "unexpected end of Matrix Market file";
	default:
		return "unknown Matrix Market reader error";
	}
}
