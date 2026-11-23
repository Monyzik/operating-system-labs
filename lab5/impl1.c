#include <math.h>

double Derivative(double A, double deltaX) {
    if (deltaX == 0) {
        return NAN;
    }
    return (cos(A + deltaX) - cos(A)) / deltaX;
}

double E(int x) {
    if (x < 1) {
        return NAN;
    }
    return pow(1.0 + 1.0 / x, x);
}
