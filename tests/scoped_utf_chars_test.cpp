/*
 * Copyright (C) 2020 The Android Open Source Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "nativehelper/scoped_utf_chars.h"

#include <gtest/gtest.h>

// This is a test that scoped headers work independently.

void TestCompilationScopedUtfChars(JNIEnv* env, jstring s) {
    ScopedUtfChars suc(env, s);
    suc.c_str();
}

namespace {

struct MockUtfJniState {
    int throw_npe_count = 0;
    int release_string_utf_count = 0;
};

static MockUtfJniState gMockUtfState;

JNINativeInterface CreateMockUtfInterface() {
    JNINativeInterface iface{};
    iface.ExceptionCheck = [](JNIEnv*) -> jboolean { return JNI_FALSE; };
    iface.ExceptionClear = [](JNIEnv*) {};
    iface.FindClass = [](JNIEnv*, const char*) -> jclass { return reinterpret_cast<jclass>(1); };
    iface.ThrowNew = [](JNIEnv*, jclass, const char*) -> jint {
        gMockUtfState.throw_npe_count++;
        return 0;
    };
    iface.DeleteLocalRef = [](JNIEnv*, jobject) {};
    iface.GetStringUTFChars = [](JNIEnv*, jstring, jboolean*) -> const char* {
        return "hello";
    };
    iface.ReleaseStringUTFChars = [](JNIEnv*, jstring, const char*) {
        gMockUtfState.release_string_utf_count++;
    };
    return iface;
}

}  // namespace

TEST(ScopedUtfCharsTest, NullStringSafety) {
    gMockUtfState = MockUtfJniState{};
    auto iface = CreateMockUtfInterface();
    JNIEnv env{&iface};

    {
        ScopedUtfChars suc(&env, nullptr);
        EXPECT_EQ(gMockUtfState.throw_npe_count, 1);
        EXPECT_EQ(suc.c_str(), nullptr);
        EXPECT_EQ(suc.size(), 0u);
        std::string_view sv = suc;
        EXPECT_TRUE(sv.empty());
    }
    EXPECT_EQ(gMockUtfState.release_string_utf_count, 0);
}

TEST(ScopedUtfCharsTest, ValidStringOperations) {
    gMockUtfState = MockUtfJniState{};
    auto iface = CreateMockUtfInterface();
    JNIEnv env{&iface};

    jstring dummy = reinterpret_cast<jstring>(0x1234);
    {
        ScopedUtfChars suc(&env, dummy);
        EXPECT_STREQ(suc.c_str(), "hello");
        EXPECT_EQ(suc.size(), 5u);
        std::string_view sv = suc;
        EXPECT_EQ(sv, "hello");
    }
    EXPECT_EQ(gMockUtfState.release_string_utf_count, 1);
}