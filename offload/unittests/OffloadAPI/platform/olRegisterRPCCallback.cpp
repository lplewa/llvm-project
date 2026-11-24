//===------- Offload API tests - olRegisterRPCCallback --------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include <OffloadAPI.h>

#include "../common/Fixtures.hpp"

#include <thread>
#include <vector>

using olRegisterRPCCallbackTest = OffloadPlatformTest;
OFFLOAD_TESTS_INSTANTIATE_DEVICE_FIXTURE(olRegisterRPCCallbackTest);

// 0x1001 is RPC_UNHANDLED_OPCODE; the callbacks here are never invoked and
// decline every request.
static unsigned callback(void *Raw, unsigned NumLanes) { return 0x1001; }

template <int N> static unsigned numberedCallback(void *, unsigned) {
  return 0x1001;
}

TEST_P(olRegisterRPCCallbackTest, SuccessBackend) {
  ASSERT_SUCCESS(olPlatformRegisterRPCCallback(Platform, &callback));
}

TEST_P(olRegisterRPCCallbackTest, InvalidNullHandle) {
  ASSERT_ERROR(OL_ERRC_INVALID_NULL_HANDLE,
               olPlatformRegisterRPCCallback(nullptr, &callback));
}

TEST_P(olRegisterRPCCallbackTest, InvalidNullPointer) {
  ASSERT_ERROR(OL_ERRC_INVALID_NULL_POINTER,
               olPlatformRegisterRPCCallback(Platform, nullptr));
}

// Registering a callback that is already registered succeeds.
TEST_P(olRegisterRPCCallbackTest, SuccessRegisterTwice) {
  ASSERT_SUCCESS(olPlatformRegisterRPCCallback(Platform, &callback));
  ASSERT_SUCCESS(olPlatformRegisterRPCCallback(Platform, &callback));
}

// Several different callbacks can be registered for one platform.
TEST_P(olRegisterRPCCallbackTest, SuccessMultipleCallbacks) {
  ASSERT_SUCCESS(
      olPlatformRegisterRPCCallback(Platform, &numberedCallback<100>));
  ASSERT_SUCCESS(
      olPlatformRegisterRPCCallback(Platform, &numberedCallback<101>));
}

// olPlatformRegisterRPCCallback is thread safe and can be called while the
// devices of the platform are in use.
TEST_P(olRegisterRPCCallbackTest, ConcurrentRegistration) {
  ol_queue_handle_t Queue = nullptr;
  ASSERT_SUCCESS(olCreateQueue(Context, Device, &Queue));

  ol_platform_rpc_cb_t Callbacks[] = {
      &numberedCallback<0>, &numberedCallback<1>, &numberedCallback<2>,
      &numberedCallback<3>};
  constexpr size_t NumThreads = sizeof(Callbacks) / sizeof(Callbacks[0]);
  std::vector<ol_result_t> Results(NumThreads, nullptr);
  std::vector<std::thread> Threads;
  for (size_t I = 0; I < NumThreads; ++I)
    Threads.emplace_back([&, I] {
      for (int Iter = 0; Iter < 50; ++Iter) {
        Results[I] = olPlatformRegisterRPCCallback(Platform, Callbacks[I]);
        if (Results[I])
          return;
      }
    });
  for (std::thread &T : Threads)
    T.join();

  for (ol_result_t R : Results)
    ASSERT_SUCCESS(R);
  ASSERT_SUCCESS(olSyncQueue(Queue));
  ASSERT_SUCCESS(olDestroyQueue(Queue));
}
