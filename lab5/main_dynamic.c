#include "input.h"

#include <dlfcn.h>
#include <stdbool.h>
#include <stdio.h>


typedef double (*DerivativeFn)(double, double);
typedef double (*EFn)(int);

int main(void) {
    const char* paths[] = {
        "./liblab5_impl1.dylib",
        "./liblab5_impl2.dylib"
    };

    int cur = 0;
    void* lib = dlopen(paths[cur], RTLD_NOW);
    if (!lib) {
        printf("%s\n", dlerror());
        return 1;
    }

    Command cmd;
    while (ReadCommand(&cmd)) {
        if (cmd.number == 0) {
            int next = 1 ^ cur;
            void* new_lib = dlopen(paths[next], RTLD_NOW);

            if (!new_lib) {
                printf("%s\n", dlerror());
                continue;
            }
            dlclose(lib);
            lib = new_lib;
            cur ^= 1;
            printf("Библиотека %d\n", cur + 1);
        } else if (cmd.number == 1) {
            DerivativeFn derivative = (DerivativeFn)dlsym(lib, "Derivative");
            if (!derivative) {
                printf("Функция Derivative не найдена\n");
                continue;
            }
            printf("%.8f\n", derivative(cmd.a, cmd.h));
        } else if (cmd.number == 2) {
            EFn e = (EFn)dlsym(lib, "E");
            if (!e) {
                printf("Функция E не найдена\n");
                continue;
            }
            printf("%.8f\n", e(cmd.x));
        } else {
            printf("Неизвестная команда: %d\n", cmd.number);
        }
    }
    dlclose(lib);
    return 0;
}
