#include "matrix_algebra.h"

#include "coo_buffer.h"
#include "coo_to_dcsr.h"
#include "sparse_row.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define DET_PIVOT_THRESHOLD 0.1

static enum matrix_algebra_status convert_coo_to_dcsr_status(enum coo_to_dcsr_status status)
{
	switch (status)
	{
	case COO_TO_DCSR_SUCCESS:
		return MATRIX_ALGEBRA_SUCCESS;
	case COO_TO_DCSR_INVALID_INPUT:
		return MATRIX_ALGEBRA_INVALID_ARGUMENT;
	case COO_TO_DCSR_OUT_OF_MEMORY:
		return MATRIX_ALGEBRA_OUT_OF_MEMORY;
	}

	return MATRIX_ALGEBRA_INVALID_ARGUMENT;
}

static enum matrix_algebra_status append_coo_element(struct coo_buffer *result, size_t row, size_t column, float value)
{
	if (value == 0.0F)
		return MATRIX_ALGEBRA_SUCCESS;

	struct coo_element element = { .row = row, .column = column, .value = value };
	return coo_buffer_append(result, element) == 0 ? MATRIX_ALGEBRA_SUCCESS : MATRIX_ALGEBRA_OUT_OF_MEMORY;
}

static enum matrix_algebra_status
	append_matrix_row_to_coo(const struct matrix *matrix, size_t nonempty_row_index, float coefficient, struct coo_buffer *result)
{
	size_t row = matrix->row_indices[nonempty_row_index];
	size_t row_end = matrix->row_offsets[nonempty_row_index + 1];
	for (size_t value_index = matrix->row_offsets[nonempty_row_index]; value_index < row_end; value_index++)
	{
		enum matrix_algebra_status status =
			append_coo_element(result, row, matrix->column_indices[value_index], coefficient * matrix->values[value_index]);
		if (status != MATRIX_ALGEBRA_SUCCESS)
			return status;
	}

	return MATRIX_ALGEBRA_SUCCESS;
}

static enum matrix_algebra_status append_shared_matrix_row_to_coo(
	const struct matrix *left,
	size_t left_nonempty_row_index,
	const struct matrix *right,
	size_t right_nonempty_row_index,
	float right_coefficient,
	struct coo_buffer *result)
{
	size_t row = left->row_indices[left_nonempty_row_index];
	size_t left_value_index = left->row_offsets[left_nonempty_row_index];
	size_t left_row_end = left->row_offsets[left_nonempty_row_index + 1];
	size_t right_value_index = right->row_offsets[right_nonempty_row_index];
	size_t right_row_end = right->row_offsets[right_nonempty_row_index + 1];

	while (left_value_index < left_row_end || right_value_index < right_row_end)
	{
		size_t column;
		float value;
		if (right_value_index == right_row_end ||
			(left_value_index < left_row_end && left->column_indices[left_value_index] < right->column_indices[right_value_index]))
		{
			column = left->column_indices[left_value_index];
			value = left->values[left_value_index];
			left_value_index++;
		}
		else if (left_value_index == left_row_end || right->column_indices[right_value_index] < left->column_indices[left_value_index])
		{
			column = right->column_indices[right_value_index];
			value = right_coefficient * right->values[right_value_index];
			right_value_index++;
		}
		else
		{
			column = left->column_indices[left_value_index];
			value = left->values[left_value_index] + right_coefficient * right->values[right_value_index];
			left_value_index++;
			right_value_index++;
		}

		enum matrix_algebra_status status = append_coo_element(result, row, column, value);
		if (status != MATRIX_ALGEBRA_SUCCESS)
			return status;
	}

	return MATRIX_ALGEBRA_SUCCESS;
}

static enum matrix_algebra_status
	matrix_add_to_coo(const struct matrix *left, const struct matrix *right, float right_coefficient, struct coo_buffer *result)
{
	size_t left_nonempty_row_index = 0;
	size_t right_nonempty_row_index = 0;
	while (left_nonempty_row_index < left->nonempty_row_count || right_nonempty_row_index < right->nonempty_row_count)
	{
		enum matrix_algebra_status status;
		if (left_nonempty_row_index == left->nonempty_row_count)
		{
			status = append_matrix_row_to_coo(right, right_nonempty_row_index, right_coefficient, result);
			right_nonempty_row_index++;
		}
		else if (right_nonempty_row_index == right->nonempty_row_count)
		{
			status = append_matrix_row_to_coo(left, left_nonempty_row_index, 1.0F, result);
			left_nonempty_row_index++;
		}
		else
		{
			size_t left_row = left->row_indices[left_nonempty_row_index];
			size_t right_row = right->row_indices[right_nonempty_row_index];
			if (left_row < right_row)
			{
				status = append_matrix_row_to_coo(left, left_nonempty_row_index, 1.0F, result);
				left_nonempty_row_index++;
			}
			else if (left_row > right_row)
			{
				status = append_matrix_row_to_coo(right, right_nonempty_row_index, right_coefficient, result);
				right_nonempty_row_index++;
			}
			else
			{
				status = append_shared_matrix_row_to_coo(left, left_nonempty_row_index, right, right_nonempty_row_index, right_coefficient, result);
				left_nonempty_row_index++;
				right_nonempty_row_index++;
			}
		}

		if (status != MATRIX_ALGEBRA_SUCCESS)
			return status;
	}

	return MATRIX_ALGEBRA_SUCCESS;
}

static enum matrix_algebra_status
	matrix_add_with_right_coefficient(const struct matrix *left, const struct matrix *right, float right_coefficient, struct matrix *result)
{
	if (left == NULL || right == NULL || result == NULL)
		return MATRIX_ALGEBRA_INVALID_ARGUMENT;
	if (left->column_count != right->column_count || left->row_count != right->row_count)
		return MATRIX_ALGEBRA_INCOMPATIBLE_SIZE;

	struct coo_buffer temporary;
	coo_buffer_init(&temporary);
	enum matrix_algebra_status status = matrix_add_to_coo(left, right, right_coefficient, &temporary);
	if (status == MATRIX_ALGEBRA_SUCCESS)
	{
		enum coo_to_dcsr_status conversion_status = coo_to_dcsr(&temporary, left->row_count, left->column_count, false, result);
		status = convert_coo_to_dcsr_status(conversion_status);
	}
	coo_buffer_free(&temporary);

	return status;
}

enum matrix_algebra_status matrix_add(const struct matrix *left, const struct matrix *right, struct matrix *result)
{
	return matrix_add_with_right_coefficient(left, right, 1.0F, result);
}

enum matrix_algebra_status matrix_subtract(const struct matrix *left, const struct matrix *right, struct matrix *result)
{
	return matrix_add_with_right_coefficient(left, right, -1.0F, result);
}

enum matrix_algebra_status matrix_rotation(const struct matrix *matrix, const int side, struct matrix *result)
{
	if (matrix == NULL || result == NULL || (side != 1 && side != -1))
		return MATRIX_ALGEBRA_INVALID_ARGUMENT;

	struct coo_buffer temporary;
	coo_buffer_init(&temporary);
	enum matrix_algebra_status status = MATRIX_ALGEBRA_SUCCESS;

	for (size_t nonempty_row_index = 0; nonempty_row_index < matrix->nonempty_row_count; nonempty_row_index++)
	{
		size_t row = matrix->row_indices[nonempty_row_index];
		size_t row_end = matrix->row_offsets[nonempty_row_index + 1];
		for (size_t element_index = matrix->row_offsets[nonempty_row_index]; element_index < row_end; element_index++)
		{
			size_t column = matrix->column_indices[element_index];
			float value = matrix->values[element_index];
			struct coo_element element = { .row = 0, .column = 0, .value = 0 };
			if (side == 1)
				element = (struct coo_element){ .row = column, .column = matrix->row_count - (row + 1), .value = value };
			else if (side == -1)
				element = (struct coo_element){ .row = matrix->column_count - (column + 1), .column = row, .value = value };
			else
			{
				status = MATRIX_ALGEBRA_INVALID_ARGUMENT;
				goto cleanup;
			}
			if (coo_buffer_append(&temporary, element) != 0)
			{
				status = MATRIX_ALGEBRA_OUT_OF_MEMORY;
				goto cleanup;
			}
		}
	}

	status = convert_coo_to_dcsr_status(coo_to_dcsr(&temporary, matrix->column_count, matrix->row_count, true, result));

cleanup:
	coo_buffer_free(&temporary);
	return status;
}

static size_t find_nonempty_row_index(const struct matrix *matrix, size_t row)
{
	size_t row_begin = 0;
	size_t row_end = matrix->nonempty_row_count;
	while (row_begin < row_end)
	{
		size_t middle = row_begin + (row_end - row_begin) / 2;
		if (matrix->row_indices[middle] < row)
			row_begin = middle + 1;
		else
			row_end = middle;
	}

	if (row_begin == matrix->nonempty_row_count || matrix->row_indices[row_begin] != row)
		return matrix->nonempty_row_count;
	return row_begin;
}

static enum matrix_algebra_status
	collect_product_row(const struct matrix *left, size_t left_nonempty_row_index, const struct matrix *right, struct coo_buffer *row_products)

{
	size_t result_row = left->row_indices[left_nonempty_row_index];
	for (size_t left_value_index = left->row_offsets[left_nonempty_row_index];
		 left_value_index < left->row_offsets[left_nonempty_row_index + 1];
		 left_value_index++)
	{
		size_t shared_index = left->column_indices[left_value_index];
		size_t right_row_index = find_nonempty_row_index(right, shared_index);
		if (right_row_index == right->nonempty_row_count)
			continue;

		for (size_t right_value_index = right->row_offsets[right_row_index];
			 right_value_index < right->row_offsets[right_row_index + 1];
			 right_value_index++)
		{
			float value = left->values[left_value_index] * right->values[right_value_index];
			if (value == 0.0F)
				continue;

			struct coo_element product = { .row = result_row, .column = right->column_indices[right_value_index], .value = value };
			if (coo_buffer_append(row_products, product) != 0)
				return MATRIX_ALGEBRA_OUT_OF_MEMORY;
		}
	}

	return MATRIX_ALGEBRA_SUCCESS;
}

static enum matrix_algebra_status append_product_row(struct coo_buffer *row_products, struct coo_buffer *result)
{
	coo_buffer_sort(row_products);
	for (size_t product_index = 0; product_index < row_products->count;)
	{
		size_t row = row_products->elements[product_index].row;
		size_t column = row_products->elements[product_index].column;
		double value = 0.0;
		do
		{
			value += row_products->elements[product_index].value;
			product_index++;
		} while (product_index < row_products->count && row_products->elements[product_index].column == column);

		float result_value = (float)value;
		if (result_value == 0.0F)
			continue;

		struct coo_element element = { .row = row, .column = column, .value = result_value };
		if (coo_buffer_append(result, element) != 0)
			return MATRIX_ALGEBRA_OUT_OF_MEMORY;
	}

	return MATRIX_ALGEBRA_SUCCESS;
}

enum matrix_algebra_status matrix_multiply(const struct matrix *left, const struct matrix *right, struct matrix *result)
{
	if (left == NULL || right == NULL || result == NULL)
		return MATRIX_ALGEBRA_INVALID_ARGUMENT;
	if (left->column_count != right->row_count)
		return MATRIX_ALGEBRA_INCOMPATIBLE_SIZE;

	struct coo_buffer result_buffer;
	struct coo_buffer row_products;
	coo_buffer_init(&result_buffer);
	coo_buffer_init(&row_products);
	enum matrix_algebra_status status = MATRIX_ALGEBRA_SUCCESS;

	for (size_t left_row_index = 0; left_row_index < left->nonempty_row_count; left_row_index++)
	{
		row_products.count = 0;
		status = collect_product_row(left, left_row_index, right, &row_products);
		if (status != MATRIX_ALGEBRA_SUCCESS)
			goto cleanup;

		status = append_product_row(&row_products, &result_buffer);
		if (status != MATRIX_ALGEBRA_SUCCESS)
			goto cleanup;
	}

	status = convert_coo_to_dcsr_status(coo_to_dcsr(&result_buffer, left->row_count, right->column_count, false, result));

cleanup:
	coo_buffer_free(&row_products);
	coo_buffer_free(&result_buffer);
	return status;
}

static enum matrix_algebra_status create_identity_matrix(size_t size, struct matrix *result)
{
	struct coo_buffer identity_buffer;
	coo_buffer_init(&identity_buffer);
	enum matrix_algebra_status status = MATRIX_ALGEBRA_SUCCESS;

	for (size_t diagonal = 0; diagonal < size; diagonal++)
	{
		struct coo_element identity_element = { .row = diagonal, .column = diagonal, .value = 1.0F };
		if (coo_buffer_append(&identity_buffer, identity_element) != 0)
		{
			status = MATRIX_ALGEBRA_OUT_OF_MEMORY;
			goto cleanup;
		}
	}

	status = convert_coo_to_dcsr_status(coo_to_dcsr(&identity_buffer, size, size, false, result));

cleanup:
	coo_buffer_free(&identity_buffer);
	return status;
}

static enum matrix_algebra_status replace_with_product(const struct matrix *left, const struct matrix *right, struct matrix *result)
{
	struct matrix product;
	matrix_init(&product);
	enum matrix_algebra_status status = matrix_multiply(left, right, &product);
	if (status != MATRIX_ALGEBRA_SUCCESS)
	{
		matrix_free(&product);
		return status;
	}

	matrix_free(result);
	*result = product;
	return MATRIX_ALGEBRA_SUCCESS;
}

static enum matrix_algebra_status copy_matrix(const struct matrix *source, struct matrix *result)
{
	struct matrix temporary = {
		.row_count = source->row_count,
		.column_count = source->column_count,
		.nonzero_count = source->nonzero_count,
		.nonempty_row_count = source->nonempty_row_count
	};

	temporary.row_offsets = malloc((source->nonempty_row_count + 1) * sizeof(*temporary.row_offsets));
	if (source->nonempty_row_count > 0)
		temporary.row_indices = malloc(source->nonempty_row_count * sizeof(*temporary.row_indices));
	if (source->nonzero_count > 0)
	{
		temporary.column_indices = malloc(source->nonzero_count * sizeof(*temporary.column_indices));
		temporary.values = malloc(source->nonzero_count * sizeof(*temporary.values));
	}

	if (temporary.row_offsets == NULL || (source->nonempty_row_count > 0 && temporary.row_indices == NULL) ||
		(source->nonzero_count > 0 && (temporary.column_indices == NULL || temporary.values == NULL)))
	{
		matrix_free(&temporary);
		return MATRIX_ALGEBRA_OUT_OF_MEMORY;
	}

	memcpy(temporary.row_offsets, source->row_offsets, (source->nonempty_row_count + 1) * sizeof(*temporary.row_offsets));
	if (source->nonempty_row_count > 0)
		memcpy(temporary.row_indices, source->row_indices, source->nonempty_row_count * sizeof(*temporary.row_indices));
	if (source->nonzero_count > 0)
	{
		memcpy(temporary.column_indices, source->column_indices, source->nonzero_count * sizeof(*temporary.column_indices));
		memcpy(temporary.values, source->values, source->nonzero_count * sizeof(*temporary.values));
	}

	*result = temporary;
	return MATRIX_ALGEBRA_SUCCESS;
}

enum matrix_algebra_status matrix_power(const struct matrix *matrix, size_t exponent, struct matrix *result)
{
	if (matrix == NULL || result == NULL)
		return MATRIX_ALGEBRA_INVALID_ARGUMENT;
	if (exponent == 1)
		return copy_matrix(matrix, result);
	if (matrix->row_count != matrix->column_count)
		return MATRIX_ALGEBRA_INCOMPATIBLE_SIZE;

	struct matrix accumulated;
	struct matrix owned_base;
	matrix_init(&accumulated);
	matrix_init(&owned_base);
	enum matrix_algebra_status status = create_identity_matrix(matrix->row_count, &accumulated);
	if (status != MATRIX_ALGEBRA_SUCCESS)
		goto cleanup;

	const struct matrix *base = matrix;
	size_t remaining_exponent = exponent;
	while (remaining_exponent != 0)
	{
		if (remaining_exponent % 2 != 0)
		{
			status = replace_with_product(&accumulated, base, &accumulated);
			if (status != MATRIX_ALGEBRA_SUCCESS)
				goto cleanup;
		}

		remaining_exponent /= 2;
		if (remaining_exponent == 0)
			break;

		status = replace_with_product(base, base, &owned_base);
		if (status != MATRIX_ALGEBRA_SUCCESS)
			goto cleanup;

		base = &owned_base;
	}

	*result = accumulated;
	matrix_init(&accumulated);

cleanup:
	matrix_free(&owned_base);
	matrix_free(&accumulated);
	return status;
}

static int matrix_is_square(const struct matrix *matrix)
{
	return matrix->row_count == matrix->column_count;
}

static int det_is_zero(const struct matrix *matrix)
{
	return matrix->nonempty_row_count < matrix->row_count;
}

static int det_pivot_is_stable(double value, double column_max_abs)
{
	return column_max_abs > 0.0 && fabs(value) >= DET_PIVOT_THRESHOLD * column_max_abs;
}

static void calculate_det_column_statistics(
	const struct sparse_row *rows,
	size_t matrix_size,
	size_t step,
	const size_t *physical_to_logical_column,
	size_t *column_nonzero_count,
	double *column_max_abs)
{
	for (size_t column = 0; column < matrix_size; column++)
	{
		column_nonzero_count[column] = 0;
		column_max_abs[column] = 0.0;
	}

	for (size_t row = step; row < matrix_size; row++)
	{
		for (size_t element_index = 0; element_index < rows[row].count; element_index++)
		{
			const struct sparse_row_element *element = &rows[row].elements[element_index];
			if (physical_to_logical_column[element->column] < step)
				continue;

			column_nonzero_count[element->column]++;
			double absolute_value = fabs(element->value);
			if (absolute_value > column_max_abs[element->column])
				column_max_abs[element->column] = absolute_value;
		}
	}
}

/* поиск будущего ведущего элемента в текущей подматрицы.
   Приоритет отбора:
   1) вычисления достаточно стабильные
   2) цена Марковица (fill-in)
   3) при равной цене выбирается число с наибольшим модулем */
static int find_det_pivot(
	const struct sparse_row *rows,
	size_t matrix_size,
	size_t step,
	const size_t *physical_to_logical_column,
	size_t *column_nonzero_count,
	double *column_max_abs,
	size_t *pivot_row_result,
	size_t *pivot_column_result)
{
	calculate_det_column_statistics(rows, matrix_size, step, physical_to_logical_column, column_nonzero_count, column_max_abs);

	int pivot_found = 0;
	size_t best_markowitz_cost = 0;
	double best_absolute_value = 0.0;
	for (size_t row = step; row < matrix_size; row++)
	{
		for (size_t element_index = 0; element_index < rows[row].count; element_index++)
		{
			const struct sparse_row_element *element = &rows[row].elements[element_index];
			size_t column = element->column;
			// элемент пропускается при условии, если его столбец уже отработан или при условии что он является излишне
			// маленьким, что влечет за собой высокую неустойчивость дальнейших вычислений
			if (physical_to_logical_column[column] < step || !det_pivot_is_stable(element->value, column_max_abs[column]))
				continue;

			size_t markowitz_cost = (rows[row].count - 1) * (column_nonzero_count[column] - 1);
			double absolute_value = fabs(element->value);
			if (!pivot_found || markowitz_cost < best_markowitz_cost ||
				(markowitz_cost == best_markowitz_cost && absolute_value > best_absolute_value))
			{
				pivot_found = 1;
				best_markowitz_cost = markowitz_cost;
				best_absolute_value = absolute_value;
				*pivot_row_result = row;
				*pivot_column_result = column;
			}
		}
	}

	return pivot_found ? 0 : 1;
}

static void
	place_det_pivot(struct sparse_row *rows, size_t step, size_t pivot_row, size_t pivot_column, size_t *logical_to_physical_column, size_t *physical_to_logical_column, int *sign)
{
	if (pivot_row != step)
	{
		struct sparse_row temporary = rows[step];
		rows[step] = rows[pivot_row];
		rows[pivot_row] = temporary;
		*sign = -*sign;
	}

	size_t pivot_column_position = physical_to_logical_column[pivot_column];
	if (pivot_column_position != step)
	{
		size_t displaced_column = logical_to_physical_column[step];
		logical_to_physical_column[step] = pivot_column;
		logical_to_physical_column[pivot_column_position] = displaced_column;
		physical_to_logical_column[pivot_column] = step;
		physical_to_logical_column[displaced_column] = pivot_column_position;
		*sign = -*sign;
	}
}

static enum matrix_algebra_status eliminate_det_pivot_column(struct sparse_row *rows, size_t matrix_size, size_t step, size_t pivot_column)
{
	double pivot_value = 0.0;
	int pivot_found = 0;
	for (size_t element_index = 0; element_index < rows[step].count; element_index++)
	{
		const struct sparse_row_element *element = &rows[step].elements[element_index];
		if (element->column < pivot_column)
			continue;
		if (element->column > pivot_column)
			break;

		pivot_value = element->value;
		pivot_found = 1;
		break;
	}
	if (!pivot_found)
		return MATRIX_ALGEBRA_INVALID_ARGUMENT;

	for (size_t row = step + 1; row < matrix_size; row++)
	{
		for (size_t element_index = 0; element_index < rows[row].count; element_index++)
		{
			const struct sparse_row_element *element = &rows[row].elements[element_index];
			if (element->column < pivot_column)
				continue;
			if (element->column > pivot_column)
				break;

			double factor = element->value / pivot_value;
			if (sparse_row_eliminate(&rows[row], &rows[step], pivot_column, factor) != 0)
				return MATRIX_ALGEBRA_OUT_OF_MEMORY;
			break;
		}
	}

	return MATRIX_ALGEBRA_SUCCESS;
}

/*
перевод dcsr -> spares row для удобной работой со вставкой элементов (fill-in)
выделение памяти для массивов перестановок и массивов предподсчета статистики матрицы
статистика - максимальные модули и количесвто ненулевых элементов*/
static enum matrix_algebra_status prepare_det_data(
	const struct matrix *matrix,
	struct sparse_row **rows_result,
	size_t **logical_to_physical_column_result,
	size_t **physical_to_logical_column_result,
	size_t **column_nonzero_count_result,
	double **column_max_abs_result)
{
	*rows_result = NULL;
	*logical_to_physical_column_result = NULL;
	*physical_to_logical_column_result = NULL;
	*column_nonzero_count_result = NULL;
	*column_max_abs_result = NULL;

	if (dcsr_to_sparse_rows(matrix, rows_result) != 0)
		return MATRIX_ALGEBRA_OUT_OF_MEMORY;
	if (matrix->column_count > SIZE_MAX / sizeof(size_t) || matrix->column_count > SIZE_MAX / sizeof(double))
		return MATRIX_ALGEBRA_OUT_OF_MEMORY;

	*logical_to_physical_column_result = malloc(matrix->column_count * sizeof(**logical_to_physical_column_result));
	*physical_to_logical_column_result = malloc(matrix->column_count * sizeof(**physical_to_logical_column_result));
	*column_nonzero_count_result = malloc(matrix->column_count * sizeof(**column_nonzero_count_result));
	*column_max_abs_result = malloc(matrix->column_count * sizeof(**column_max_abs_result));
	if (*logical_to_physical_column_result == NULL || *physical_to_logical_column_result == NULL ||
		*column_nonzero_count_result == NULL || *column_max_abs_result == NULL)
		return MATRIX_ALGEBRA_OUT_OF_MEMORY;

	for (size_t column = 0; column < matrix->column_count; column++)
	{
		(*logical_to_physical_column_result)[column] = column;
		(*physical_to_logical_column_result)[column] = column;
	}

	return MATRIX_ALGEBRA_SUCCESS;
}

enum matrix_algebra_status matrix_det(const struct matrix *matrix, double *result)
{
	if (matrix == NULL || result == NULL)
		return MATRIX_ALGEBRA_INVALID_ARGUMENT;
	if (!matrix_is_square(matrix))
		return MATRIX_ALGEBRA_INCOMPATIBLE_SIZE;
	if (matrix->row_count == 0)
	{
		*result = 1.0;
		return MATRIX_ALGEBRA_SUCCESS;
	}
	if (det_is_zero(matrix))
	{
		*result = 0.0;
		return MATRIX_ALGEBRA_SUCCESS;
	}

	struct sparse_row *rows = NULL;
	size_t *logical_to_physical_column = NULL;
	size_t *physical_to_logical_column = NULL;
	size_t *column_nonzero_count = NULL;
	double *column_max_abs = NULL;
	enum matrix_algebra_status status =
		prepare_det_data(matrix, &rows, &logical_to_physical_column, &physical_to_logical_column, &column_nonzero_count, &column_max_abs);
	if (status != MATRIX_ALGEBRA_SUCCESS)
		goto cleanup;

	int sign = 1;
	for (size_t step = 0; step + 1 < matrix->row_count; step++)
	{
		size_t pivot_row;
		size_t pivot_column;
		if (find_det_pivot(rows, matrix->row_count, step, physical_to_logical_column, column_nonzero_count, column_max_abs, &pivot_row, &pivot_column) != 0)
		{
			*result = 0.0;
			status = MATRIX_ALGEBRA_SUCCESS;
			goto cleanup;
		}

		place_det_pivot(rows, step, pivot_row, pivot_column, logical_to_physical_column, physical_to_logical_column, &sign);
		enum matrix_algebra_status elimination_status = eliminate_det_pivot_column(rows, matrix->row_count, step, pivot_column);
		if (elimination_status != MATRIX_ALGEBRA_SUCCESS)
		{
			status = elimination_status;
			goto cleanup;
		}
	}

	// произведение диагональный элементов
	double determinant = (double)sign;
	for (size_t logical_column = 0; logical_column < matrix->column_count; logical_column++)
	{
		size_t physical_column = logical_to_physical_column[logical_column];
		int diagonal_element_found = 0;
		for (size_t element_index = 0; element_index < rows[logical_column].count; element_index++)
		{
			const struct sparse_row_element *element = &rows[logical_column].elements[element_index];
			if (element->column < physical_column)
				continue;
			if (element->column > physical_column)
				break;

			determinant *= element->value;
			diagonal_element_found = 1;
			break;
		}

		if (!diagonal_element_found)
		{
			determinant = 0.0;
			break;
		}
	}

	*result = determinant;
	status = MATRIX_ALGEBRA_SUCCESS;

cleanup:
	free(column_max_abs);
	free(column_nonzero_count);
	free(physical_to_logical_column);
	free(logical_to_physical_column);
	sparse_rows_free(rows, matrix->row_count);
	return status;
}
