#pragma once
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <math.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*UnityTestFunction)(void);

void UnityBegin(const char* filename);
int  UnityEnd(void);
void UnityDefaultTestRun(UnityTestFunction Func, const char* FuncName, const int FuncLineNum);

void UnityAssertEqualNumber(int64_t expected, int64_t actual, const char* msg, const int line);
void UnityAssertEqualFloat(float expected, float actual, float delta, const char* msg, const int line);
void UnityAssertTrue(bool condition, const char* msg, const int line);
void UnityFail(const char* msg, const int line);

#define RUN_TEST(func) UnityDefaultTestRun(func, #func, __LINE__)
#define TEST_ASSERT(condition) UnityAssertTrue((condition), "" #condition, __LINE__)
#define TEST_ASSERT_TRUE(condition) UnityAssertTrue((condition), " Expected TRUE Was FALSE", __LINE__)
#define TEST_ASSERT_FALSE(condition) UnityAssertTrue(!(condition), " Expected FALSE Was TRUE", __LINE__)
#define TEST_ASSERT_EQUAL_INT(expected, actual) UnityAssertEqualNumber((int64_t)(expected), (int64_t)(actual), NULL, __LINE__)
#define TEST_ASSERT_EQUAL_UINT8(expected, actual) UnityAssertEqualNumber((int64_t)(expected), (int64_t)(actual), NULL, __LINE__)
#define TEST_ASSERT_FLOAT_WITHIN(delta, expected, actual) UnityAssertEqualFloat((float)(expected), (float)(actual), (float)(delta), NULL, __LINE__)
#define TEST_FAIL_MESSAGE(msg) UnityFail((msg), __LINE__)

#ifdef __cplusplus
}
#endif
