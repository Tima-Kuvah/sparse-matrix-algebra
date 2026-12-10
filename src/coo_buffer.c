#include "coo_buffer.h"

#include <stdint.h>
#include <stdlib.h>

#define COO_BUFFER_INITIAL_CAPACITY 16

static int compare_coo_element(const void *left, const void *right)
{
	const struct coo_element *left_element = left;
	const struct coo_element *right_element = right;

	if (left_element->row < right_element->row)
		return -1;
	if (left_element->row > right_element->row)
		return 1;
	if (left_element->column < right_element->column)
		return -1;
	if (left_element->column > right_element->column)
		return 1;
	return 0;
}

void coo_buffer_init(struct coo_buffer *buffer)
{
	if (buffer == NULL)
		return;

	*buffer = (struct coo_buffer){ 0 };
}

int coo_buffer_reserve(struct coo_buffer *buffer, size_t capacity)
{
	if (buffer == NULL)
		return 1;
	if (capacity <= buffer->capacity)
		return 0;
	if (capacity > SIZE_MAX / sizeof(*buffer->elements))
		return 1;

	struct coo_element *new_elements = realloc(buffer->elements, capacity * sizeof(*buffer->elements));
	if (new_elements == NULL)
		return 1;

	buffer->elements = new_elements;
	buffer->capacity = capacity;
	return 0;
}

int coo_buffer_append(struct coo_buffer *buffer, struct coo_element element)
{
	if (buffer == NULL)
		return 1;

	if (buffer->count == buffer->capacity)
	{
		size_t new_capacity = COO_BUFFER_INITIAL_CAPACITY;
		if (buffer->capacity != 0)
		{
			if (buffer->capacity > SIZE_MAX / 2)
				return 1;
			new_capacity = buffer->capacity * 2;
		}

		if (coo_buffer_reserve(buffer, new_capacity) != 0)
			return 1;
	}

	buffer->elements[buffer->count++] = element;
	return 0;
}

void coo_buffer_sort(struct coo_buffer *buffer)
{
	if (buffer == NULL || buffer->count == 0)
		return;

	qsort(buffer->elements, buffer->count, sizeof(*buffer->elements), compare_coo_element);
}

void coo_buffer_free(struct coo_buffer *buffer)
{
	if (buffer == NULL)
		return;

	free(buffer->elements);
	*buffer = (struct coo_buffer){ 0 };
}
