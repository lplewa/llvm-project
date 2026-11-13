//===------- Offload API tests - olMemAlloc -------------------------------===//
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

using olMemAllocTest = OffloadDeviceTest;
OFFLOAD_TESTS_INSTANTIATE_DEVICE_FIXTURE(olMemAllocTest);

struct olMemAllocAllocTypesTest : OffloadDeviceTestWithParam<ol_alloc_type_t> {
  ol_result_t allocateDeviceOrHost(size_t Size, void **Alloc) {
    ol_alloc_type_t AllocType = getTestParam();
    if (AllocType == OL_ALLOC_TYPE_HOST) {
      return olMemAllocHost(this->Context, this->Device, Size, Alloc);
    }

    return olMemAlloc(this->Context, this->Device, AllocType, Size, Alloc);
  }
};

OFFLOAD_TESTS_INSTANTIATE_DEVICE_FIXTURE_WITH_PARAM(
    olMemAllocAllocTypesTest, AllocTypes,
    defaultPrinterWithParam<ol_alloc_type_t>); // printerMine);

TEST_P(olMemAllocAllocTypesTest, Success) {
  void *Alloc = nullptr;
  ASSERT_SUCCESS(allocateDeviceOrHost(DefaultAllocSize, &Alloc));
  ASSERT_NE(Alloc, nullptr);
  olMemFree(Context, Alloc);
}

TEST_P(olMemAllocAllocTypesTest, SuccessSmallSizesMaxAlignment) {
  const std::vector<size_t> Sizes = {1, 2, 3, 4, 5, 6, 7, 8, 14};
  std::vector<void *> Allocs;
  Allocs.reserve(Sizes.size());

  for (size_t Size : Sizes) {
    SCOPED_TRACE("size: " + std::to_string(Size));
    void *Alloc = nullptr;
    ASSERT_SUCCESS(allocateDeviceOrHost(Size, &Alloc));
    ASSERT_NE(Alloc, nullptr);

    // Check max alignment without requesting explicit alignment.
    EXPECT_EQ(reinterpret_cast<uintptr_t>(Alloc) % alignof(std::max_align_t),
              0U);

    Allocs.push_back(Alloc);
  }

  for (auto *A : Allocs) {
    ASSERT_SUCCESS(olMemFree(Context, A));
  }
}

TEST_P(olMemAllocTest, SuccessAllocMany) {
  std::vector<void *> Allocs;
  Allocs.reserve(TestAllocsNum);

  for (size_t I = 1; I < TestAllocsNum; I++) {
    void *Alloc = nullptr;
    ol_alloc_type_t AllocType = AllocTypes[I % 3];
    if (AllocType == OL_ALLOC_TYPE_HOST) {
      ASSERT_SUCCESS(
          olMemAllocHost(Context, Device, DefaultAllocSize * I, &Alloc));
    } else {
      ASSERT_SUCCESS(
          olMemAlloc(Context, Device, AllocType, DefaultAllocSize * I, &Alloc));
    }
    ASSERT_NE(Alloc, nullptr);

    Allocs.push_back(Alloc);
  }

  for (auto *A : Allocs) {
    olMemFree(Context, A);
  }
}

TEST_P(olMemAllocTest, InvalidNullDevice) {
  void *Alloc = nullptr;
  ASSERT_ERROR(
      OL_ERRC_INVALID_NULL_HANDLE,
      olMemAlloc(Context, nullptr, OL_ALLOC_TYPE_DEVICE, 1024, &Alloc));
}

TEST_P(olMemAllocTest, InvalidNullDeviceHost) {
  void *Alloc = nullptr;
  ASSERT_ERROR(OL_ERRC_INVALID_NULL_HANDLE,
               olMemAllocHost(Context, nullptr, 1024, &Alloc));
}

TEST_P(olMemAllocTest, InvalidNullOutPtr) {
  ASSERT_ERROR(
      OL_ERRC_INVALID_NULL_POINTER,
      olMemAlloc(Context, Device, OL_ALLOC_TYPE_DEVICE, 1024, nullptr));
}

TEST_P(olMemAllocTest, InvalidNullOutPtrHost) {
  ASSERT_ERROR(OL_ERRC_INVALID_NULL_POINTER,
               olMemAllocHost(Context, Device, 1024, nullptr));
}

TEST_P(olMemAllocTest, InvalidHostType) {
  void *Alloc = nullptr;
  ASSERT_ERROR(OL_ERRC_INVALID_ENUMERATION,
               olMemAlloc(Context, Device, OL_ALLOC_TYPE_HOST, 1024, &Alloc));
}

// `Size == 0` is rejected by all allocators.
TEST_P(olMemAllocTest, InvalidSizeZero) {
  void *Alloc = nullptr;
  ASSERT_ERROR(OL_ERRC_INVALID_SIZE,
               olMemAlloc(Context, Device, OL_ALLOC_TYPE_DEVICE, 0, &Alloc));
  ASSERT_ERROR(OL_ERRC_INVALID_SIZE,
               olMemAllocHost(Context, Device, 0, &Alloc));
}

// A device that does not belong to the context is rejected. The host device
// is never part of the contexts created by the fixture.
TEST_P(olMemAllocTest, InvalidDeviceNotInContext) {
  void *Alloc = nullptr;
  ASSERT_ERROR(OL_ERRC_INVALID_DEVICE,
               olMemAlloc(Context, Host, OL_ALLOC_TYPE_DEVICE, 1024, &Alloc));
  ASSERT_ERROR(OL_ERRC_INVALID_DEVICE,
               olMemAllocHost(Context, Host, 1024, &Alloc));
}

// An allocation is usable for its whole size and distinct allocations do not
// overlap. Contents are written and read back through olMemcpy. Sizes cover
// allocations below and above the pool threshold.
TEST_P(olMemAllocAllocTypesTest, SuccessIndependentAllocations) {
  for (size_t Size : {size_t(64), size_t(1024), size_t(64 * 1024)}) {
    SCOPED_TRACE("size: " + std::to_string(Size));
    void *A = nullptr;
    void *B = nullptr;
    ASSERT_SUCCESS(allocateDeviceOrHost(Size, &A));
    ASSERT_SUCCESS(allocateDeviceOrHost(Size, &B));
    ASSERT_NE(A, nullptr);
    ASSERT_NE(B, nullptr);
    ASSERT_NE(A, B);

    std::vector<uint8_t> InA(Size, 0x11), InB(Size, 0x22);
    std::vector<uint8_t> OutA(Size, 0), OutB(Size, 0);
    ASSERT_SUCCESS(olMemcpy(nullptr, A, Device, InA.data(), Host, Size));
    ASSERT_SUCCESS(olMemcpy(nullptr, B, Device, InB.data(), Host, Size));
    ASSERT_SUCCESS(olMemcpy(nullptr, OutA.data(), Host, A, Device, Size));
    ASSERT_SUCCESS(olMemcpy(nullptr, OutB.data(), Host, B, Device, Size));
    EXPECT_EQ(OutA, InA);
    EXPECT_EQ(OutB, InB);

    ASSERT_SUCCESS(olMemFree(Context, A));
    ASSERT_SUCCESS(olMemFree(Context, B));
  }
}

// olMemAlloc and olMemAllocHost are thread safe: threads allocate and free
// on one shared context, below and above the pool threshold.
TEST_P(olMemAllocAllocTypesTest, ConcurrentAllocFree) {
  constexpr size_t NumThreads = 4;
  struct Result {
    ol_result_t Status = nullptr;
    bool NullAlloc = false;
  };
  std::vector<Result> Results(NumThreads);
  std::vector<std::thread> Threads;
  for (size_t I = 0; I < NumThreads; ++I)
    Threads.emplace_back([&, I] {
      Result &R = Results[I];
      for (size_t Iter = 0; Iter < 25; ++Iter) {
        size_t Size = (Iter % 2) ? 64 * 1024 : 256;
        void *Alloc = nullptr;
        if ((R.Status = allocateDeviceOrHost(Size, &Alloc)))
          return;
        if (!Alloc) {
          R.NullAlloc = true;
          return;
        }
        if ((R.Status = olMemFree(Context, Alloc)))
          return;
      }
    });
  for (std::thread &T : Threads)
    T.join();

  for (const Result &R : Results) {
    ASSERT_SUCCESS(R.Status);
    ASSERT_FALSE(R.NullAlloc);
  }
}
