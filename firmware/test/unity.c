#include "unity.h"
#include <stdlib.h>

static struct {
    int numberOfTests;
    int testFailures;
    int testIgnores;
    const char* currentTestName;
    int currentTestLine;
} Unity;

void UnityBegin(const char* filename) {
    Unity.numberOfTests = 0;
    Unity.testFailures = 0;
    Unity.testIgnores = 0;
    printf("\n=======================================================\n");
    printf("Running Host Unit Tests: %s\n", filename);
    printf("=======================================================\n");
}

int UnityEnd(void) {
    printf("-------------------------------------------------------\n");
    printf("%d Tests %d Failures %d Ignored\n",
           Unity.numberOfTests, Unity.testFailures, Unity.testIgnores);
    if (Unity.testFailures == 0) {
        printf("OK - ALL TESTS PASSED GREEN\n");
    } else {
        printf("FAIL - %d TESTS FAILED\n", Unity.testFailures);
    }
    printf("=======================================================\n\n");
    return Unity.testFailures;
}

extern void setUp(void);
extern void tearDown(void);

void UnityDefaultTestRun(UnityTestFunction Func, const char* FuncName, const int FuncLineNum) {
    Unity.numberOfTests++;
    Unity.currentTestName = FuncName;
    Unity.currentTestLine = FuncLineNum;
    int failuresBefore = Unity.testFailures;
    setUp();
    Func();
    tearDown();
    if (Unity.testFailures == failuresBefore) {
        printf("  [PASS] %s\n", FuncName);
    }
}

void UnityAssertTrue(bool condition, const char* msg, const int line) {
    if (!condition) {
        Unity.testFailures++;
        printf("  [FAIL] %s:%d: %s (Condition was FALSE)\n", Unity.currentTestName, line, msg ? msg : "");
    }
}

void UnityAssertEqualNumber(int64_t expected, int64_t actual, const char* msg, const int line) {
    if (expected != actual) {
        Unity.testFailures++;
        printf("  [FAIL] %s:%d: Expected %ld Was %ld %s\n",
               Unity.currentTestName, line, (long)expected, (long)actual, msg ? msg : "");
    }
}

void UnityAssertEqualFloat(float expected, float actual, float delta, const char* msg, const int line) {
    float diff = fabsf(expected - actual);
    if (diff > delta) {
        Unity.testFailures++;
        printf("  [FAIL] %s:%d: Expected %f Was %f (Diff %f > Delta %f) %s\n",
               Unity.currentTestName, line, (double)expected, (double)actual, (double)diff, (double)delta, msg ? msg : "");
    }
}

void UnityFail(const char* msg, const int line) {
    Unity.testFailures++;
    printf("  [FAIL] %s:%d: %s\n", Unity.currentTestName, line, msg ? msg : "Explicit failure");
}
