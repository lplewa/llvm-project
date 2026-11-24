//===------- Offload API tests - olGetPlatformInfoSize ---------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include <OffloadAPI.h>

#include "../common/Properties.hpp"

#include <cstring>
#include <thread>
#include <vector>

using olGetPlatformInfoSizeTest = OffloadPlatformTest;
OFFLOAD_TESTS_INSTANTIATE_DEVICE_FIXTURE(olGetPlatformInfoSizeTest);

using olGetPlatformInfoSizeNameTest =
    OffloadPlatformTestWithParam<ol_platform_info_t>;
OFFLOAD_TESTS_INSTANTIATE_DEVICE_FIXTURE_WITH_PARAM(
    olGetPlatformInfoSizeNameTest, PlatformInfoNames,
    defaultPrinterWithParam<ol_platform_info_t>);

TEST_P(olGetPlatformInfoSizeNameTest, Success) {
  size_t Size = 0;
  ASSERT_SUCCESS(olGetPlatformInfoSize(Platform, getTestParam(), &Size));
  ASSERT_NE(Size, 0ul);
}

TEST_P(olGetPlatformInfoSizeTest, SuccessBackend) {
  size_t Size = 0;
  ASSERT_SUCCESS(
      olGetPlatformInfoSize(Platform, OL_PLATFORM_INFO_BACKEND, &Size));
  ASSERT_EQ(Size, sizeof(ol_platform_backend_t));
}

TEST_P(olGetPlatformInfoSizeTest, SuccessActive) {
  size_t Size = 0;
  ASSERT_SUCCESS(
      olGetPlatformInfoSize(Platform, OL_PLATFORM_INFO_ACTIVE, &Size));
  ASSERT_EQ(Size, sizeof(bool));
}

TEST_P(olGetPlatformInfoSizeTest, InvalidNullHandle) {
  size_t Size = 0;
  ASSERT_ERROR(OL_ERRC_INVALID_NULL_HANDLE,
               olGetPlatformInfoSize(nullptr, OL_PLATFORM_INFO_BACKEND, &Size));
}

TEST_P(olGetPlatformInfoSizeTest, InvalidPlatformInfoEnumeration) {
  size_t Size = 0;
  ASSERT_ERROR(
      OL_ERRC_INVALID_ENUMERATION,
      olGetPlatformInfoSize(Platform, OL_PLATFORM_INFO_FORCE_UINT32, &Size));
}

TEST_P(olGetPlatformInfoSizeTest, InvalidNullPointer) {
  ASSERT_ERROR(
      OL_ERRC_INVALID_NULL_POINTER,
      olGetPlatformInfoSize(Platform, OL_PLATFORM_INFO_BACKEND, nullptr));
}

// The size of a string property includes the NUL terminator.
TEST_P(olGetPlatformInfoSizeNameTest, SizeIncludesTerminator) {
  size_t Size = 0;
  ASSERT_SUCCESS(olGetPlatformInfoSize(Platform, getTestParam(), &Size));
  std::vector<char> Value(Size);
  ASSERT_SUCCESS(
      olGetPlatformInfo(Platform, getTestParam(), Size, Value.data()));
  ASSERT_EQ(std::strlen(Value.data()) + 1, Size);
}

// Every platform supports every property.
TEST_F(OffloadTest, olGetPlatformInfoSizeAllPlatformsAllProperties) {
  std::vector<ol_platform_handle_t> Platforms;
  ASSERT_SUCCESS(olIteratePlatforms(
      [](ol_platform_handle_t P, void *Data) {
        static_cast<std::vector<ol_platform_handle_t> *>(Data)->push_back(P);
        return true;
      },
      &Platforms));
  ASSERT_FALSE(Platforms.empty());

  for (ol_platform_handle_t P : Platforms) {
    for (ol_platform_info_t Prop :
         {OL_PLATFORM_INFO_NAME, OL_PLATFORM_INFO_VENDOR_NAME,
          OL_PLATFORM_INFO_VERSION, OL_PLATFORM_INFO_BACKEND,
          OL_PLATFORM_INFO_ACTIVE}) {
      SCOPED_TRACE(Prop);
      size_t Size = 0;
      ASSERT_SUCCESS(olGetPlatformInfoSize(P, Prop, &Size));
      ASSERT_GT(Size, 0u);
    }
  }
}

// olGetPlatformInfoSize is thread safe; concurrent queries return the same
// sizes.
TEST_P(olGetPlatformInfoSizeTest, ConcurrentQueries) {
  constexpr size_t NumThreads = 4;
  struct Result {
    ol_result_t Res = nullptr;
    size_t NameSize = 0;
    size_t BackendSize = 0;
    size_t ActiveSize = 0;
  };
  std::vector<Result> Results(NumThreads);
  std::vector<std::thread> Threads;
  for (size_t I = 0; I < NumThreads; ++I)
    Threads.emplace_back([&, I] {
      Result &R = Results[I];
      for (int Iter = 0; Iter < 100; ++Iter) {
        R.Res =
            olGetPlatformInfoSize(Platform, OL_PLATFORM_INFO_NAME, &R.NameSize);
        if (R.Res)
          return;
        R.Res = olGetPlatformInfoSize(Platform, OL_PLATFORM_INFO_BACKEND,
                                      &R.BackendSize);
        if (R.Res)
          return;
        R.Res = olGetPlatformInfoSize(Platform, OL_PLATFORM_INFO_ACTIVE,
                                      &R.ActiveSize);
        if (R.Res)
          return;
      }
    });
  for (std::thread &T : Threads)
    T.join();

  size_t Expected = 0;
  ASSERT_SUCCESS(
      olGetPlatformInfoSize(Platform, OL_PLATFORM_INFO_NAME, &Expected));
  for (const Result &R : Results) {
    ASSERT_SUCCESS(R.Res);
    ASSERT_EQ(R.NameSize, Expected);
    ASSERT_EQ(R.BackendSize, sizeof(ol_platform_backend_t));
    ASSERT_EQ(R.ActiveSize, sizeof(bool));
  }
}
