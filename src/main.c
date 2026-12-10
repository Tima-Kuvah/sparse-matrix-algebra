#include "matrix_algebra.h"
#include "matrix_market.h"
#include "matrix_market_writer.h"

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#ifdef __MINGW32__
int _dowildcard = 0;
#endif

static int parse_exponent(FILE *input, size_t *result)
{
	int character = fgetc(input);
	while (character != EOF && isspace((unsigned char)character))
		character = fgetc(input);

	if (character == '+')
		character = fgetc(input);
	if (character == EOF || !isdigit((unsigned char)character))
		return 1;

	size_t value = 0;
	while (character != EOF && isdigit((unsigned char)character))
	{
		size_t digit = (size_t)(character - '0');
		if (value > (SIZE_MAX - digit) / 10)
			return 1;
		value = value * 10 + digit;
		character = fgetc(input);
	}

	while (character != EOF)
	{
		if (!isspace((unsigned char)character))
			return 1;
		character = fgetc(input);
	}
	if (ferror(input))
		return 1;

	*result = value;
	return 0;
}

static int read_exponent(const char *filename, size_t *result)
{
	if (filename == NULL || result == NULL)
		return 1;

	FILE *input = fopen(filename, "r");
	if (input == NULL)
		return 1;

	int status = parse_exponent(input, result);
	if (fclose(input) != 0)
		status = 1;
	return status;
}

int main(int argc, char **argv)
{
	if (argc < 2)
	{
		fprintf(stderr, "Invalid number of arguments\n");
		return EXIT_FAILURE;
	}

	if (argv[1][0] == '\0' || argv[1][1] != '\0')
	{
		fprintf(stderr, "Operation must contain exactly one character\n");
		return EXIT_FAILURE;
	}

	char operation = argv[1][0];
	int expected_argc = 0;

	switch (operation)
	{
	case '-':
	case '*':
	case '^':
	case '+':
		expected_argc = 5;
		break;
	case '|':
	case '1':
	case '2':
		expected_argc = 4;
		break;
	default:
		fprintf(stderr, "Unexpected operator\n");
		return EXIT_FAILURE;
	}

	if (argc != expected_argc)
	{
		fprintf(stderr, "Invalid number of arguments\n");
		return EXIT_FAILURE;
	}

	size_t exponent = 0;
	if (operation == '^' && read_exponent(argv[4], &exponent) != 0)
	{
		fprintf(stderr, "Cannot read exponent from %s\n", argv[4]);
		return EXIT_FAILURE;
	}
	int error_code = EXIT_SUCCESS;
	struct matrix first_matrix = { 0 };
	struct matrix second_matrix = { 0 };
	struct matrix result_matrix = { 0 };
	double determinant = 0.0;

	enum mm_read_status status = mm_read(argv[3], &first_matrix);
	if (status != MM_READ_SUCCESS)
	{
		fprintf(stderr, "Cannot read matrix from %s: %s\n", argv[3], mm_read_status_message(status));
		error_code = EXIT_FAILURE;
		goto cleanup;
	}

	if (operation != '|' && operation != '^' && operation != '1' && operation != '2')
	{
		status = mm_read(argv[4], &second_matrix);
		if (status != MM_READ_SUCCESS)
		{
			fprintf(stderr, "Cannot read matrix from %s: %s\n", argv[4], mm_read_status_message(status));
			error_code = EXIT_FAILURE;
			goto cleanup;
		}
	}

	enum matrix_algebra_status algebra_status = MATRIX_ALGEBRA_SUCCESS;
	switch (operation)
	{
	case '+':
		algebra_status = matrix_add(&first_matrix, &second_matrix, &result_matrix);
		break;
	case '-':
		algebra_status = matrix_subtract(&first_matrix, &second_matrix, &result_matrix);
		break;
	case '*':
		algebra_status = matrix_multiply(&first_matrix, &second_matrix, &result_matrix);
		break;
	case '^':
		algebra_status = matrix_power(&first_matrix, exponent, &result_matrix);
		break;
	case '|':
		algebra_status = matrix_det(&first_matrix, &determinant);
		break;
	case '1':
		algebra_status = matrix_rotation(&first_matrix, 1, &result_matrix);
		break;
	case '2':
		algebra_status = matrix_rotation(&first_matrix, -1, &result_matrix);
		break;
	}

	enum mm_write_status write_status;
	if (algebra_status == MATRIX_ALGEBRA_INCOMPATIBLE_SIZE)
		write_status = mm_write_no_solution(argv[2]);
	else if (algebra_status != MATRIX_ALGEBRA_SUCCESS)
	{
		fprintf(stderr, "Cannot calculate result\n");
		error_code = EXIT_FAILURE;
		goto cleanup;
	}
	else if (operation == '|')
		write_status = mm_write_number(argv[2], determinant);
	else
		write_status = mm_write(argv[2], &result_matrix);

	if (write_status != MM_WRITE_SUCCESS)
	{
		fprintf(stderr, "Cannot write result to %s: %s\n", argv[2], mm_write_status_message(write_status));
		error_code = EXIT_FAILURE;
		goto cleanup;
	}

cleanup:
	matrix_free(&first_matrix);
	matrix_free(&second_matrix);
	matrix_free(&result_matrix);
	return error_code;
}
