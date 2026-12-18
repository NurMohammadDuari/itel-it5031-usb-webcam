/* main.c - host test runner for the IT5031 UVC reference layer.
 * Links only uvc/ + fake HAL/camera. Run: make -C host_test run */
#include <stdio.h>

extern void test_descriptors(void);
extern void test_control(void);
extern void test_stream(void);

int test_failures = 0;

int main(void) {
    test_descriptors();
    test_control();
    test_stream();
    if (test_failures) {
        printf("\n%d FAILURE(S)\n", test_failures);
        return 1;
    }
    printf("\nALL TESTS PASSED\n");
    return 0;
}
