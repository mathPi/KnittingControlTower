#include <unity.h>

#include <cstdio>
#include <cstring>

#include "app_info.h"

void setUp() {}
void tearDown() {}

static void test_version_string_matches_constants() {
    char expected[16];
    std::snprintf(expected, sizeof(expected), "%d.%d.%d", app_info::kVersionMajor,
                  app_info::kVersionMinor, app_info::kVersionPatch);
    TEST_ASSERT_EQUAL_STRING(expected, app_info::versionString());
}

static void test_product_name_is_not_empty() {
    TEST_ASSERT_TRUE(std::strlen(app_info::productName()) > 0);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_version_string_matches_constants);
    RUN_TEST(test_product_name_is_not_empty);
    return UNITY_END();
}
