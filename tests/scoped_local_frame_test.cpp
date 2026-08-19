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

#include "nativehelper/scoped_local_frame.h"

#include <gtest/gtest.h>

// This is a test that scoped headers work independently.

void TestScopedLocalFrame(JNIEnv* env) {
    ScopedLocalFrame slf(env);
}

namespace {

struct MockFrameJniState {
    int push_count = 0;
    int pop_count = 0;
    jint push_return_value = 0;
};

static MockFrameJniState gMockFrameState;

JNINativeInterface CreateMockFrameInterface() {
    JNINativeInterface iface{};
    iface.PushLocalFrame = [](JNIEnv*, jint) -> jint {
        gMockFrameState.push_count++;
        return gMockFrameState.push_return_value;
    };
    iface.PopLocalFrame = [](JNIEnv*, jobject res) -> jobject {
        gMockFrameState.pop_count++;
        return res;
    };
    return iface;
}

}  // namespace

TEST(ScopedLocalFrameTest, PushSuccessPopsFrame) {
    gMockFrameState = MockFrameJniState{};
    gMockFrameState.push_return_value = 0;
    auto iface = CreateMockFrameInterface();
    JNIEnv env{&iface};

    {
        ScopedLocalFrame frame(&env);
        EXPECT_EQ(gMockFrameState.push_count, 1);
        EXPECT_EQ(gMockFrameState.pop_count, 0);
    }
    EXPECT_EQ(gMockFrameState.pop_count, 1);
}

TEST(ScopedLocalFrameTest, PushFailureDoesNotPopFrame) {
    gMockFrameState = MockFrameJniState{};
    gMockFrameState.push_return_value = -1;  // Simulating OOM / failure
    auto iface = CreateMockFrameInterface();
    JNIEnv env{&iface};

    {
        ScopedLocalFrame frame(&env);
        EXPECT_EQ(gMockFrameState.push_count, 1);
        EXPECT_EQ(gMockFrameState.pop_count, 0);
    }
    EXPECT_EQ(gMockFrameState.pop_count, 0);
}
