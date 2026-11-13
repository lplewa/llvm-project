//===--------------- Offload API tests - olMemAllocAligned ----------------===//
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
#include <limits>
#include <string>
#include <thread>
#include <vector>

using olMemAllocAlignedTest = OffloadDeviceTest;
OFFLOAD_TESTS_INSTANTIATE_DEVICE_FIXTURE(olMemAllocAlignedTest);

struct olMemAllocAlignedTypesTest
    : OffloadDeviceTestWithParam<ol_alloc_type_t> {
  ol_result_t allocateDeviceOrHost(size_t Size, size_t Alignment,
                                   void **Alloc) {
    ol_alloc_type_t AllocType = getTestParam();
    if (AllocType == OL_ALLOC_TYPE_HOST) {
      return olMemAllocAlignedHost(this->Context, this->Device, Size, Alignment,
                                   Alloc);
    }

    return olMemAllocAligned(this->Context, this->Device, AllocType, Size,
                             Alignment, Alloc);
  }
};

OFFLOAD_TESTS_INSTANTIATE_DEVICE_FIXTURE_WITH_PARAM(
    olMemAllocAlignedTypesTest, AllocTypes,
    defaultPrinterWithParam<ol_alloc_type_t>);

constexpr size_t DefaultAlignment = 16;

static void expectAligned(void *Alloc, size_t Alignment) {
  EXPECT_EQ(reinterpret_cast<uintptr_t>(Alloc) % Alignment, 0U);
}

TEST_P(olMemAllocAlignedTest, SuccessAllocMany) {
  std::vector<void *> Allocs;
  Allocs.reserve(TestAllocsNum);

  for (size_t I = 1; I < TestAllocsNum; I++) {
    void *Alloc = nullptr;
    ol_alloc_type_t AllocType = AllocTypes[I % 3];
    if (AllocType == OL_ALLOC_TYPE_HOST) {
      ASSERT_SUCCESS(olMemAllocAlignedHost(
          Context, Device, DefaultAllocSize * I, DefaultAlignment, &Alloc));
    } else {
      ASSERT_SUCCESS(olMemAllocAligned(Context, Device, AllocType,
                                       DefaultAllocSize * I, DefaultAlignment,
                                       &Alloc));
    }
    ASSERT_NE(Alloc, nullptr);

    Allocs.push_back(Alloc);
  }

  for (auto *A : Allocs) {
    olMemFree(Context, A);
  }
}

TEST_P(olMemAllocAlignedTest, InvalidNullDevice) {
  void *Alloc = nullptr;
  ASSERT_ERROR(OL_ERRC_INVALID_NULL_HANDLE,
               olMemAllocAligned(Context, nullptr, OL_ALLOC_TYPE_DEVICE, 1024,
                                 DefaultAlignment, &Alloc));
}

TEST_P(olMemAllocAlignedTest, InvalidNullOutPtr) {
  ASSERT_ERROR(OL_ERRC_INVALID_NULL_POINTER,
               olMemAllocAligned(Context, Device, OL_ALLOC_TYPE_DEVICE, 1024,
                                 DefaultAlignment, nullptr));
}

TEST_P(olMemAllocAlignedTest, InvalidAlignmentZero) {
  void *Alloc = nullptr;

  ASSERT_ERROR(OL_ERRC_INVALID_ARGUMENT,
               olMemAllocAligned(Context, Device, OL_ALLOC_TYPE_DEVICE, 1024, 0,
                                 &Alloc));
}

TEST_P(olMemAllocAlignedTest, InvalidAlignmentNotAPowerOfTwo) {
  void *Alloc = nullptr;

  ASSERT_ERROR(OL_ERRC_INVALID_ARGUMENT,
               olMemAllocAligned(Context, Device, OL_ALLOC_TYPE_DEVICE, 1024, 3,
                                 &Alloc));
}

TEST_P(olMemAllocAlignedTest, InvalidAlignmentMaxValue) {
  void *Alloc = nullptr;

  ASSERT_ERROR(OL_ERRC_INVALID_ARGUMENT,
               olMemAllocAligned(Context, Device, OL_ALLOC_TYPE_DEVICE, 1024,
                                 std::numeric_limits<uint32_t>::max(), &Alloc));
}

TEST_P(olMemAllocAlignedTest, InvalidHostType) {
  void *Alloc = nullptr;
  ASSERT_ERROR(OL_ERRC_INVALID_ENUMERATION,
               olMemAllocAligned(Context, Device, OL_ALLOC_TYPE_HOST, 1024,
                                 DefaultAlignment, &Alloc));
}

TEST_P(olMemAllocAlignedTest, CudaExceedDefaultAlignment) {
  if (getPlatformBackend() != OL_PLATFORM_BACKEND_CUDA) {
    GTEST_SKIP() << "Test inteded for CUDA backend";
  }

  void *Alloc = nullptr;
  // The default page size for cuda is 64 KB.
  ASSERT_ERROR(OL_ERRC_UNSUPPORTED,
               olMemAllocAligned(Context, Device, OL_ALLOC_TYPE_DEVICE, 1024,
                                 1024 * 64 * 64 * 64, &Alloc));
  ASSERT_EQ(Alloc, nullptr);
}

TEST_P(olMemAllocAlignedTypesTest, SuccessAllocDifferentAlignments) {
  void *Alloc = nullptr;
  size_t Alignments[] = {8, 16, 32, 64, 128, 256};
  size_t NumAlignments = sizeof(Alignments) / sizeof(Alignments[0]);
  size_t Alignment;

  for (size_t i = 0; i < NumAlignments; i++) {
    Alignment = Alignments[i];
    SCOPED_TRACE("alignment: " + std::to_string(Alignment));
    ASSERT_SUCCESS(allocateDeviceOrHost(DefaultAllocSize, Alignment, &Alloc));
    ASSERT_NE(Alloc, nullptr);
    expectAligned(Alloc, Alignment);
    olMemFree(Context, Alloc);
  }
}

TEST_P(olMemAllocAlignedTypesTest, SuccessAllocDifferentSizesAndAlignments) {
  const size_t Sizes[] = {8, 512, 2048};
  const size_t Alignments[] = {4, 8, 16, 32, 64};

  for (size_t Size : Sizes) {
    for (size_t Alignment : Alignments) {
      SCOPED_TRACE("size: " + std::to_string(Size) +
                   ", alignment: " + std::to_string(Alignment));

      void *Alloc = nullptr;
      std::vector<uint8_t> Input(Size, 42);
      std::vector<uint8_t> Output(Size, 0);

      ASSERT_SUCCESS(allocateDeviceOrHost(Size, Alignment, &Alloc));
      ASSERT_NE(Alloc, nullptr);
      expectAligned(Alloc, Alignment);

      ASSERT_SUCCESS(
          olMemcpy(nullptr, Alloc, Device, Input.data(), Host, Size));
      ASSERT_SUCCESS(
          olMemcpy(nullptr, Output.data(), Host, Alloc, Device, Size));
      EXPECT_EQ(Output, Input);

      ASSERT_SUCCESS(olMemFree(Context, Alloc));
    }
  }
}

TEST_P(olMemAllocAlignedTypesTest, SuccessAllocAboveMemoryManagerThreshold) {
  const size_t Size = 16 * 1024;
  const size_t Alignment = 64;
  std::vector<uint8_t> Input(Size, 42);
  std::vector<uint8_t> Output(Size, 0);
  void *Alloc = nullptr;

  ASSERT_SUCCESS(allocateDeviceOrHost(Size, Alignment, &Alloc));
  ASSERT_NE(Alloc, nullptr);
  expectAligned(Alloc, Alignment);

  ASSERT_SUCCESS(olMemcpy(nullptr, Alloc, Device, Input.data(), Host, Size));
  ASSERT_SUCCESS(olMemcpy(nullptr, Output.data(), Host, Alloc, Device, Size));
  EXPECT_EQ(Output, Input);

  ASSERT_SUCCESS(olMemFree(Context, Alloc));
}

TEST_P(olMemAllocAlignedTypesTest, SuccessMemcpyDiferentAlignments) {
  void *Alloc;
  std::vector<uint8_t> Input(DefaultAllocSize, 42);
  std::vector<uint8_t> Output(DefaultAllocSize, 0);

  size_t NumAlignments = 6;
  size_t Alignments[] = {8, 16, 32, 64, 128, 256};
  size_t Alignment;
  for (size_t i = 0; i < NumAlignments; i++) {
    Alignment = Alignments[i];
    SCOPED_TRACE("alignment: " + std::to_string(Alignment));
    ASSERT_SUCCESS(allocateDeviceOrHost(DefaultAllocSize, Alignment, &Alloc));
    ASSERT_NE(Alloc, nullptr);
    expectAligned(Alloc, Alignment);
    // memcpy is synchronous when queue is unspecified.
    ASSERT_SUCCESS(
        olMemcpy(nullptr, Alloc, Device, Input.data(), Host, DefaultAllocSize));
    ASSERT_SUCCESS(olMemcpy(nullptr, Output.data(), Host, Alloc, Device,
                            DefaultAllocSize));

    for (uint8_t Val : Output) {
      ASSERT_EQ(Val, 42);
    }

    ASSERT_SUCCESS(olMemFree(Context, Alloc));
  }
}

// `Size == 0` is rejected by both aligned allocators.
TEST_P(olMemAllocAlignedTest, InvalidSizeZero) {
  void *Alloc = nullptr;
  ASSERT_ERROR(OL_ERRC_INVALID_SIZE,
               olMemAllocAligned(Context, Device, OL_ALLOC_TYPE_DEVICE, 0,
                                 DefaultAlignment, &Alloc));
  ASSERT_ERROR(
      OL_ERRC_INVALID_SIZE,
      olMemAllocAlignedHost(Context, Device, 0, DefaultAlignment, &Alloc));
}

// A device that does not belong to the context is rejected. The host device
// is never part of the contexts created by the fixture.
TEST_P(olMemAllocAlignedTest, InvalidDeviceNotInContext) {
  void *Alloc = nullptr;
  ASSERT_ERROR(OL_ERRC_INVALID_DEVICE,
               olMemAllocAligned(Context, Host, OL_ALLOC_TYPE_DEVICE, 1024,
                                 DefaultAlignment, &Alloc));
  ASSERT_ERROR(
      OL_ERRC_INVALID_DEVICE,
      olMemAllocAlignedHost(Context, Host, 1024, DefaultAlignment, &Alloc));
}

// `Alignment` must be non-zero for the host variant as well.
TEST_P(olMemAllocAlignedTest, InvalidAlignmentZeroHost) {
  void *Alloc = nullptr;
  ASSERT_ERROR(OL_ERRC_INVALID_ARGUMENT,
               olMemAllocAlignedHost(Context, Device, 1024, 0, &Alloc));
}

// `Alignment` must be a power of two for the host variant as well.
TEST_P(olMemAllocAlignedTest, InvalidAlignmentNotAPowerOfTwoHost) {
  void *Alloc = nullptr;
  ASSERT_ERROR(OL_ERRC_INVALID_ARGUMENT,
               olMemAllocAlignedHost(Context, Device, 1024, 3, &Alloc));
}

// The returned address is a multiple of `Alignment`, for sizes served from
// the pool and for sizes above the pool threshold, unless the backend reports
// the alignment as unsupported.
TEST_P(olMemAllocAlignedTypesTest, SuccessAlignmentBelowAndAboveThreshold) {
  for (size_t Size : {size_t(100), size_t(64 * 1024)}) {
    for (size_t Alignment : {size_t(16), size_t(256), size_t(4096)}) {
      SCOPED_TRACE("size: " + std::to_string(Size) +
                   ", alignment: " + std::to_string(Alignment));
      void *Alloc = nullptr;
      ol_result_t Status = allocateDeviceOrHost(Size, Alignment, &Alloc);
      // A backend may reject an alignment it cannot provide; CUDA does so for
      // 4096.
      if (Status && Status->Code == OL_ERRC_UNSUPPORTED)
        continue;
      ASSERT_SUCCESS(Status);
      ASSERT_NE(Alloc, nullptr);
      expectAligned(Alloc, Alignment);
      ASSERT_SUCCESS(olMemFree(Context, Alloc));
    }
  }
}

// olMemAllocAligned and olMemAllocAlignedHost are thread safe: threads
// allocate and free on one shared context, below and above the pool threshold.
TEST_P(olMemAllocAlignedTypesTest, ConcurrentAllocFree) {
  constexpr size_t NumThreads = 4;
  struct Result {
    ol_result_t Status = nullptr;
    bool BadAlloc = false;
  };
  std::vector<Result> Results(NumThreads);
  std::vector<std::thread> Threads;
  for (size_t I = 0; I < NumThreads; ++I)
    Threads.emplace_back([&, I] {
      Result &R = Results[I];
      for (size_t Iter = 0; Iter < 25; ++Iter) {
        size_t Size = (Iter % 2) ? 64 * 1024 : 256;
        void *Alloc = nullptr;
        if ((R.Status = allocateDeviceOrHost(Size, 64, &Alloc)))
          return;
        if (!Alloc || reinterpret_cast<uintptr_t>(Alloc) % 64 != 0) {
          R.BadAlloc = true;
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
    ASSERT_FALSE(R.BadAlloc);
  }
}
