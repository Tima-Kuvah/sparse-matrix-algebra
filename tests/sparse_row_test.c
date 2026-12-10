#undef NDEBUG
#include <assert.h>

#include "sparse_row.h"

int main(void)
{
	struct sparse_row pivot = { 0 };
	struct sparse_row target = { 0 };
	assert(sparse_row_append(&pivot, 0, 2) == 0);
	assert(sparse_row_append(&pivot, 2, -3) == 0);
	assert(sparse_row_append(&pivot, 3, 1) == 0);
	assert(sparse_row_append(&target, 0, 4) == 0);
	assert(sparse_row_append(&target, 1, 5) == 0);
	assert(sparse_row_append(&target, 3, 2) == 0);

	/* target - 2 * pivot removes columns 0 and 3 and introduces column 2. */
	assert(sparse_row_eliminate(&target, &pivot, 0, 2) == 0);
	assert(target.count == 2);
	assert(target.elements[0].column == 1 && target.elements[0].value == 5);
	assert(target.elements[1].column == 2 && target.elements[1].value == 6);

	sparse_row_free(&target);
	sparse_row_free(&pivot);
	return 0;
}
