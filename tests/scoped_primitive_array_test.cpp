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

#include "nativehelper/scoped_primitive_array.h"

#include <gtest/gtest.h>
#include <string>
#include <vector>

// This is a test that scoped headers work independently.

void TestScopedPrimitiveArrayRO(JNIEnv* env, jbooleanArray array) {
    ScopedBooleanArrayRO sba(env, array);
    sba.reset(nullptr);
    sba.get();
    sba.size();
}

void TestCompilationRW(JNIEnv* env, jintArray array) {
    ScopedIntArrayRW sba(env, array);
    sba.reset(nullptr);
    sba.get();
    sba.size();
    sba[3] = 3;
}

void TestCompilationCriticalRO(JNIEnv* env, jfloatArray array) {
    ScopedFloatCriticalArrayRO sfa(env, array);
    sfa.reset(nullptr);
    sfa.get();
    sfa.size();
}

void TestCompilationCriticalRW(JNIEnv* env, jdoubleArray array) {
    ScopedDoubleCriticalArrayRW sda(env, array);
    sda.reset(nullptr);
    sda.get();
    sda.size();
    sda[3] = 3.0;
}

namespace {

struct MockArrayJniState {
    int get_critical_count = 0;
    int release_critical_count = 0;
    int get_array_length_count = 0;
    jint last_release_mode = -1;
    void* last_released_ptr = nullptr;
    int throw_npe_count = 0;
    bool return_null_critical = false;
    std::vector<std::string> call_order;
};

static MockArrayJniState gMockState;

JNINativeInterface CreateMockArrayInterface() {
    JNINativeInterface iface{};
    iface.ExceptionCheck = [](JNIEnv*) -> jboolean { return JNI_FALSE; };
    iface.ExceptionClear = [](JNIEnv*) {};
    iface.FindClass = [](JNIEnv*, const char*) -> jclass { return reinterpret_cast<jclass>(1); };
    iface.ThrowNew = [](JNIEnv*, jclass, const char*) -> jint {
        gMockState.throw_npe_count++;
        return 0;
    };
    iface.DeleteLocalRef = [](JNIEnv*, jobject) {};
    iface.GetArrayLength = [](JNIEnv*, jarray) -> jsize {
        gMockState.get_array_length_count++;
        gMockState.call_order.push_back("GetArrayLength");
        return 8;
    };
    iface.GetPrimitiveArrayCritical = [](JNIEnv*, jarray arr, jboolean*) -> void* {
        gMockState.get_critical_count++;
        gMockState.call_order.push_back("GetPrimitiveArrayCritical");
        if (gMockState.return_null_critical) {
            return nullptr;
        }
        return reinterpret_cast<void*>(arr);
    };
    iface.ReleasePrimitiveArrayCritical = [](JNIEnv*, jarray, void* ptr, jint mode) {
        gMockState.release_critical_count++;
        gMockState.call_order.push_back("ReleasePrimitiveArrayCritical");
        gMockState.last_released_ptr = ptr;
        gMockState.last_release_mode = mode;
    };
    return iface;
}

}  // namespace

TEST(ScopedPrimitiveArrayTest, ScopedCriticalArrayLifecycleAndReset) {
    gMockState = MockArrayJniState{};
    auto iface = CreateMockArrayInterface();
    JNIEnv env{&iface};

    jintArray arr1 = reinterpret_cast<jintArray>(0x1000);
    jintArray arr2 = reinterpret_cast<jintArray>(0x2000);

    {
        ScopedIntCriticalArrayRW sca(&env, arr1);
        EXPECT_EQ(gMockState.get_critical_count, 1);
        EXPECT_EQ(sca.size(), 8u);
        EXPECT_EQ(sca.get(), reinterpret_cast<jint*>(0x1000));
        ASSERT_GE(gMockState.call_order.size(), 2u);
        EXPECT_EQ(gMockState.call_order[0], "GetArrayLength");
        EXPECT_EQ(gMockState.call_order[1], "GetPrimitiveArrayCritical");

        gMockState.call_order.clear();

        // Reset with a new array releases previous critical region before acquiring
        sca.reset(arr2);
        EXPECT_EQ(gMockState.release_critical_count, 1);
        EXPECT_EQ(gMockState.last_released_ptr, reinterpret_cast<void*>(0x1000));
        EXPECT_EQ(gMockState.last_release_mode, 0);
        EXPECT_EQ(gMockState.get_critical_count, 2);
        EXPECT_EQ(sca.get(), reinterpret_cast<jint*>(0x2000));
        ASSERT_GE(gMockState.call_order.size(), 3u);
        EXPECT_EQ(gMockState.call_order[0], "ReleasePrimitiveArrayCritical");
        EXPECT_EQ(gMockState.call_order[1], "GetArrayLength");
        EXPECT_EQ(gMockState.call_order[2], "GetPrimitiveArrayCritical");

        // Reset with nullptr
        sca.reset(nullptr);
        EXPECT_EQ(gMockState.release_critical_count, 2);
        EXPECT_EQ(gMockState.last_released_ptr, reinterpret_cast<void*>(0x2000));
        EXPECT_EQ(sca.get(), nullptr);
        EXPECT_EQ(sca.size(), 0u);
    }
    // No additional release on destruction when reset to null
    EXPECT_EQ(gMockState.release_critical_count, 2);
}

TEST(ScopedPrimitiveArrayTest, ScopedCriticalArrayNullInitialization) {
    gMockState = MockArrayJniState{};
    auto iface = CreateMockArrayInterface();
    JNIEnv env{&iface};

    {
        ScopedIntCriticalArrayRO sca(&env, nullptr);
        EXPECT_EQ(gMockState.throw_npe_count, 1);
        EXPECT_EQ(sca.get(), nullptr);
        EXPECT_EQ(sca.size(), 0u);
    }
    EXPECT_EQ(gMockState.release_critical_count, 0);
}

TEST(ScopedPrimitiveArrayTest, ScopedCriticalArrayNullReturnOnCriticalAcquisition) {
    gMockState = MockArrayJniState{};
    gMockState.return_null_critical = true;
    auto iface = CreateMockArrayInterface();
    JNIEnv env{&iface};

    jintArray arr = reinterpret_cast<jintArray>(0x1000);
    {
        ScopedIntCriticalArrayRO sca(&env, arr);
        EXPECT_EQ(sca.get(), nullptr);
        EXPECT_EQ(sca.size(), 0u);
    }
}
