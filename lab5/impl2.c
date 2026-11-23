#include <math.h>

double Derivative(double A, double deltaX) {
    if (deltaX == 0) {
        return NAN;
    }
    return (cos(A + deltaX) - cos(A - deltaX)) / (2. * deltaX);
}

double E(int x) {
    if (x < 0) {
        return NAN;
    }
    double sm = 1;
    double t = 1;
    for (int n = 1; n <= x; n++) {
        t /= n;
        sm += t;
        if (t == 0) break;
    }
    return sm;
}
