//===------- Offload API tests - olMemFree --------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "../common/Properties.hpp"
#include <OffloadAPI.h>
#include <cstdint>
#include <gtest/gtest.h>
#include <string>
#include <thread>
#include <vector>

using olMemFreeTest = OffloadDeviceTest;
OFFLOAD_TESTS_INSTANTIATE_DEVICE_FIXTURE(olMemFreeTest);

using olMemFreeAllocTypesTest = OffloadDeviceTestWithParam<ol_alloc_type_t>;
OFFLOAD_TESTS_INSTANTIATE_DEVICE_FIXTURE_WITH_PARAM(
    olMemFreeAllocTypesTest, AllocTypes,
    defaultPrinterWithParam<ol_alloc_type_t>);

TEST_P(olMemFreeAllocTypesTest, Success) {
  void *Alloc = nullptr;
  ol_alloc_type_t AllocType = getTestParam();
  if (AllocType == OL_ALLOC_TYPE_HOST) {
    ASSERT_SUCCESS(olMemAllocHost(Context, Device, 1024, &Alloc));
  } else {
    ASSERT_SUCCESS(olMemAlloc(Context, Device, AllocType, 1024, &Alloc));
  }
  ASSERT_SUCCESS(olMemFree(Context, Alloc));
}

TEST_P(olMemFreeTest, InvalidNullPtr) {
  void *Alloc = nullptr;
  ASSERT_SUCCESS(
      olMemAlloc(Context, Device, OL_ALLOC_TYPE_DEVICE, 1024, &Alloc));
  ASSERT_ERROR(OL_ERRC_INVALID_NULL_POINTER, olMemFree(Context, nullptr));
  ASSERT_SUCCESS(olMemFree(Context, Alloc));
}

// An address that was never allocated through liboffload is reported as
// not found.
TEST_P(olMemFreeTest, InvalidNotFound) {
  ASSERT_ERROR(OL_ERRC_NOT_FOUND,
               olMemFree(Context, reinterpret_cast<void *>(0x1234)));
}

// An allocation may be freed by a thread other than the one that made it.
TEST_P(olMemFreeAllocTypesTest, SuccessFreeOnOtherThread) {
  void *Alloc = nullptr;
  ol_alloc_type_t AllocType = getTestParam();
  if (AllocType == OL_ALLOC_TYPE_HOST) {
    ASSERT_SUCCESS(olMemAllocHost(Context, Device, 1024, &Alloc));
  } else {
    ASSERT_SUCCESS(olMemAlloc(Context, Device, AllocType, 1024, &Alloc));
  }

  ol_result_t Status = nullptr;
  std::thread([&] { Status = olMemFree(Context, Alloc); }).join();
  ASSERT_SUCCESS(Status);
}

// The context remains usable after a free: new allocations succeed.
TEST_P(olMemFreeTest, SuccessContextUsableAfterFree) {
  for (size_t Size : {size_t(1024), size_t(64 * 1024)}) {
    SCOPED_TRACE("size: " + std::to_string(Size));
    void *First = nullptr;
    ASSERT_SUCCESS(
        olMemAlloc(Context, Device, OL_ALLOC_TYPE_DEVICE, Size, &First));
    ASSERT_SUCCESS(olMemFree(Context, First));

    void *Second = nullptr;
    ASSERT_SUCCESS(
        olMemAlloc(Context, Device, OL_ALLOC_TYPE_DEVICE, Size, &Second));
    ASSERT_NE(Second, nullptr);
    ASSERT_SUCCESS(olMemFree(Context, Second));
  }
}

// Allocations of every kind, freed before the context is destroyed, do not
// prevent a clean olDestroyContext (the test destroys its own context
// explicitly).
TEST_P(olMemFreeTest, SuccessFreeThenDestroyContext) {
  ol_context_handle_t Ctx = nullptr;
  ASSERT_SUCCESS(olCreateContext(Devices.size(), Devices.data(), &Ctx));
  void *Allocs[3] = {};
  ASSERT_SUCCESS(
      olMemAlloc(Ctx, Device, OL_ALLOC_TYPE_DEVICE, 1024, &Allocs[0]));
  ASSERT_SUCCESS(olMemAllocHost(Ctx, Device, 64 * 1024, &Allocs[1]));
  ASSERT_SUCCESS(
      olMemAlloc(Ctx, Device, OL_ALLOC_TYPE_MANAGED, 64 * 1024, &Allocs[2]));
  for (void *Alloc : Allocs)
    ASSERT_SUCCESS(olMemFree(Ctx, Alloc));
  ASSERT_SUCCESS(olDestroyContext(Ctx));
}

// olMemFree may run concurrently on distinct allocations of one context,
// below and above the pool threshold.
TEST_P(olMemFreeTest, ConcurrentFreeDistinctAllocations) {
  constexpr size_t NumThreads = 4;
  constexpr size_t PerThread = 8;
  std::vector<void *> Allocs(NumThreads * PerThread, nullptr);
  for (size_t I = 0; I < Allocs.size(); ++I)
    ASSERT_SUCCESS(olMemAlloc(Context, Device, OL_ALLOC_TYPE_DEVICE,
                              (I % 2) ? 64 * 1024 : 256, &Allocs[I]));

  std::vector<ol_result_t> Results(NumThreads, nullptr);
  std::vector<std::thread> Threads;
  for (size_t I = 0; I < NumThreads; ++I)
    Threads.emplace_back([&, I] {
      for (size_t J = 0; J < PerThread; ++J)
        if ((Results[I] = olMemFree(Context, Allocs[I * PerThread + J])))
          return;
    });
  for (std::thread &T : Threads)
    T.join();

  for (ol_result_t Status : Results)
    ASSERT_SUCCESS(Status);
}
