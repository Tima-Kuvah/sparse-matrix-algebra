#ifndef MATRIX_ALGEBRA_H
#define MATRIX_ALGEBRA_H

#include "matrix.h"

enum matrix_algebra_status
{
	MATRIX_ALGEBRA_SUCCESS,
	MATRIX_ALGEBRA_INVALID_ARGUMENT,
	MATRIX_ALGEBRA_INCOMPATIBLE_SIZE,
	MATRIX_ALGEBRA_OUT_OF_MEMORY
};

enum matrix_algebra_status matrix_add(const struct matrix *left, const struct matrix *right, struct matrix *result);

enum matrix_algebra_status matrix_subtract(const struct matrix *left, const struct matrix *right, struct matrix *result);

enum matrix_algebra_status matrix_rotation(const struct matrix *matrix, int side, struct matrix *result);

enum matrix_algebra_status matrix_multiply(const struct matrix *left, const struct matrix *right, struct matrix *result);

enum matrix_algebra_status matrix_power(const struct matrix *matrix, size_t exponent, struct matrix *result);

enum matrix_algebra_status matrix_det(const struct matrix *matrix, double *result);

#endif
