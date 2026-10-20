#include "matrix.h"

#include <stdio.h>
#include <stdlib.h>

Matrix CreateMatrix(size_t rows, size_t cols) {
    Matrix matrix = {0};
    if (!rows || !cols) {
        return matrix;
    }
    matrix.data = calloc(rows, sizeof(double*));
    matrix.rows = rows;
    matrix.cols = cols;
    if (!matrix.data) {
        return (Matrix){0};
    }
    for (size_t i = 0; i < rows; i++) {
        matrix.data[i] = calloc(cols, sizeof(double));
        if (!matrix.data[i]) {
            MatrixFree(&matrix);
            return matrix;
        }
    }
    return matrix;
}


Matrix Read(void) {
    size_t rows, cols;
    if (scanf("%zu %zu", &rows, &cols) != 2) {
        return (Matrix){0};
    }
    Matrix matrix = CreateMatrix(rows, cols);
    if (!matrix.data) {
        return matrix;
    }
    for (size_t i = 0; i < rows; i++) {
        for (size_t j = 0; j < cols; j++) {
            if (scanf("%lf", &matrix.data[i][j]) != 1) {
                MatrixFree(&matrix);
                return matrix;
            }
        }
    }
    return matrix;
}

void MatrixPrint(const Matrix* matrix) {
    for (size_t i = 0; i < matrix->rows; i++) {
        for (size_t j = 0; j < matrix->cols; j++) {
            printf("%.6g ", matrix->data[i][j]);
        }
        printf("\n");
    }
}

void MatrixFree(Matrix* matrix) {
    if (matrix->data) {
        for (size_t i = 0; i < matrix->rows; i++) {
            free(matrix->data[i]);
        }
        free(matrix->data);
    }
    *matrix = (Matrix){0};
}
