#ifndef COO_BUFFER_H
#define COO_BUFFER_H

#include <stddef.h>

struct coo_element
{
	size_t row;
	size_t column;
	float value;
};

struct coo_buffer
{
	struct coo_element *elements;
	size_t count;
	size_t capacity;
};

void coo_buffer_init(struct coo_buffer *buffer);
int coo_buffer_reserve(struct coo_buffer *buffer, size_t capacity);
int coo_buffer_append(struct coo_buffer *buffer, struct coo_element element);
void coo_buffer_sort(struct coo_buffer *buffer);
void coo_buffer_free(struct coo_buffer *buffer);

#endif
