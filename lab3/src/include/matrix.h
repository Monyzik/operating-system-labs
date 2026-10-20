#ifndef OPERATING_SYSTEM_LABS_MATRIX_H
#define OPERATING_SYSTEM_LABS_MATRIX_H
#include <stddef.h>

typedef struct matrix {
    size_t rows, cols;
    double** data;
} Matrix;

Matrix CreateMatrix(size_t rows, size_t cols);
Matrix Read(void);
void MatrixPrint(const Matrix* matrix);
void MatrixFree(Matrix* matrix);

int ApplyFilters(Matrix* erosion, Matrix* dilation, size_t repeats, size_t window, size_t threads, size_t block);


#endif //OPERATING_SYSTEM_LABS_MATRIX_H
