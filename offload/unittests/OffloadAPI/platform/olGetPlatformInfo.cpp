//===------- Offload API tests - olGetPlatformInfo -------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include <OffloadAPI.h>

#include "../common/Properties.hpp"

#include <cstring>
#include <set>
#include <string>
#include <thread>
#include <vector>

using olGetPlatformInfoTest = OffloadPlatformTest;
OFFLOAD_TESTS_INSTANTIATE_DEVICE_FIXTURE(olGetPlatformInfoTest);

using olGetPlatformInfoNamesTest =
    OffloadPlatformTestWithParam<ol_platform_info_t>;
OFFLOAD_TESTS_INSTANTIATE_DEVICE_FIXTURE_WITH_PARAM(
    olGetPlatformInfoNamesTest, PlatformInfoNames,
    defaultPrinterWithParam<ol_platform_info_t>);

TEST_P(olGetPlatformInfoNamesTest, SuccessName) {
  size_t Size = 0;
  ASSERT_SUCCESS(olGetPlatformInfoSize(Platform, getTestParam(), &Size));
  ASSERT_GT(Size, 0ul);
  std::vector<char> Name;
  Name.resize(Size);
  ASSERT_SUCCESS(
      olGetPlatformInfo(Platform, getTestParam(), Size, Name.data()));
  ASSERT_EQ(std::strlen(Name.data()), Size - 1);
}

TEST_P(olGetPlatformInfoTest, SuccessBackend) {
  ol_platform_backend_t Backend;
  ASSERT_SUCCESS(olGetPlatformInfo(Platform, OL_PLATFORM_INFO_BACKEND,
                                   sizeof(ol_platform_backend_t), &Backend));
}

TEST_P(olGetPlatformInfoTest, SuccessActive) {
  // The fixture obtained a device from this platform, so it must be active.
  bool Active = false;
  ASSERT_SUCCESS(olGetPlatformInfo(Platform, OL_PLATFORM_INFO_ACTIVE,
                                   sizeof(Active), &Active));
  ASSERT_TRUE(Active);
}

TEST_P(olGetPlatformInfoTest, InvalidNullHandle) {
  ol_platform_backend_t Backend;
  ASSERT_ERROR(OL_ERRC_INVALID_NULL_HANDLE,
               olGetPlatformInfo(nullptr, OL_PLATFORM_INFO_BACKEND,
                                 sizeof(Backend), &Backend));
}

TEST_P(olGetPlatformInfoTest, InvalidPlatformInfoEnumeration) {
  ol_platform_backend_t Backend;
  ASSERT_ERROR(OL_ERRC_INVALID_ENUMERATION,
               olGetPlatformInfo(Platform, OL_PLATFORM_INFO_FORCE_UINT32,
                                 sizeof(Backend), &Backend));
}

TEST_P(olGetPlatformInfoTest, InvalidSizeZero) {
  ol_platform_backend_t Backend;
  ASSERT_ERROR(
      OL_ERRC_INVALID_SIZE,
      olGetPlatformInfo(Platform, OL_PLATFORM_INFO_BACKEND, 0, &Backend));
}

TEST_P(olGetPlatformInfoTest, InvalidSizeSmall) {
  ol_platform_backend_t Backend;
  ASSERT_ERROR(OL_ERRC_INVALID_SIZE,
               olGetPlatformInfo(Platform, OL_PLATFORM_INFO_BACKEND,
                                 sizeof(Backend) - 1, &Backend));
}

TEST_P(olGetPlatformInfoTest, InvalidNullPointerPropValue) {
  ol_platform_backend_t Backend;
  ASSERT_ERROR(OL_ERRC_INVALID_NULL_POINTER,
               olGetPlatformInfo(Platform, OL_PLATFORM_INFO_BACKEND,
                                 sizeof(Backend), nullptr));
}

TEST_P(olGetPlatformInfoTest, InvalidSizeSmallString) {
  size_t Size = 0;
  ASSERT_SUCCESS(olGetPlatformInfoSize(Platform, OL_PLATFORM_INFO_NAME, &Size));
  std::vector<char> Name(Size);
  ASSERT_ERROR(OL_ERRC_INVALID_SIZE,
               olGetPlatformInfo(Platform, OL_PLATFORM_INFO_NAME, Size - 1,
                                 Name.data()));
}

// The size reported by olGetPlatformInfoSize and any larger size are accepted
// by olGetPlatformInfo and one byte less is rejected, for every property.
TEST_P(olGetPlatformInfoTest, SizeRoundTrip) {
  for (ol_platform_info_t Prop :
       {OL_PLATFORM_INFO_NAME, OL_PLATFORM_INFO_VENDOR_NAME,
        OL_PLATFORM_INFO_VERSION, OL_PLATFORM_INFO_BACKEND,
        OL_PLATFORM_INFO_ACTIVE}) {
    SCOPED_TRACE(Prop);
    size_t Size = 0;
    ASSERT_SUCCESS(olGetPlatformInfoSize(Platform, Prop, &Size));
    ASSERT_GT(Size, 0u);

    std::vector<char> Buffer(Size + 1);
    ASSERT_SUCCESS(olGetPlatformInfo(Platform, Prop, Size, Buffer.data()));
    ASSERT_SUCCESS(olGetPlatformInfo(Platform, Prop, Size + 1, Buffer.data()));
    ASSERT_ERROR(OL_ERRC_INVALID_SIZE,
                 olGetPlatformInfo(Platform, Prop, Size - 1, Buffer.data()));
  }
}

// String properties are NUL-terminated and the reported size includes the
// terminator, also when the buffer is larger than required.
TEST_P(olGetPlatformInfoNamesTest, StringTerminatedInLargerBuffer) {
  size_t Size = 0;
  ASSERT_SUCCESS(olGetPlatformInfoSize(Platform, getTestParam(), &Size));
  std::vector<char> Value(Size + 8, 'x');
  ASSERT_SUCCESS(
      olGetPlatformInfo(Platform, getTestParam(), Value.size(), Value.data()));
  ASSERT_EQ(std::strlen(Value.data()), Size - 1);
}

// The string properties and BACKEND do not change over the lifetime of the
// platform.
TEST_P(olGetPlatformInfoTest, PropertiesStable) {
  for (ol_platform_info_t Prop :
       {OL_PLATFORM_INFO_NAME, OL_PLATFORM_INFO_VENDOR_NAME,
        OL_PLATFORM_INFO_VERSION}) {
    SCOPED_TRACE(Prop);
    size_t Size = 0;
    ASSERT_SUCCESS(olGetPlatformInfoSize(Platform, Prop, &Size));
    std::vector<char> First(Size);
    std::vector<char> Second(Size);
    ASSERT_SUCCESS(olGetPlatformInfo(Platform, Prop, Size, First.data()));
    ASSERT_SUCCESS(olGetPlatformInfo(Platform, Prop, Size, Second.data()));
    ASSERT_EQ(First, Second);
  }

  ol_platform_backend_t First;
  ol_platform_backend_t Second;
  ASSERT_SUCCESS(olGetPlatformInfo(Platform, OL_PLATFORM_INFO_BACKEND,
                                   sizeof(First), &First));
  ASSERT_SUCCESS(olGetPlatformInfo(Platform, OL_PLATFORM_INFO_BACKEND,
                                   sizeof(Second), &Second));
  ASSERT_EQ(First, Second);
}

// ACTIVE stays true once the platform has been initialized.
TEST_P(olGetPlatformInfoTest, ActiveStaysTrue) {
  for (int I = 0; I < 3; ++I) {
    bool Active = false;
    ASSERT_SUCCESS(olGetPlatformInfo(Platform, OL_PLATFORM_INFO_ACTIVE,
                                     sizeof(Active), &Active));
    ASSERT_TRUE(Active);
  }
}

// The platform of the host device reports the host backend.
TEST_F(OffloadTest, olGetPlatformInfoBackendHost) {
  ol_platform_handle_t HostPlatform = nullptr;
  ASSERT_SUCCESS(olGetDeviceInfo(Host, OL_DEVICE_INFO_PLATFORM,
                                 sizeof(HostPlatform), &HostPlatform));
  ol_platform_backend_t Backend = OL_PLATFORM_BACKEND_UNKNOWN;
  ASSERT_SUCCESS(olGetPlatformInfo(HostPlatform, OL_PLATFORM_INFO_BACKEND,
                                   sizeof(Backend), &Backend));
  ASSERT_EQ(Backend, OL_PLATFORM_BACKEND_HOST);
}

// Every platform supports every property.
TEST_F(OffloadTest, olGetPlatformInfoAllPlatformsAllProperties) {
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
      std::vector<char> Buffer(Size);
      ASSERT_SUCCESS(olGetPlatformInfo(P, Prop, Size, Buffer.data()));
    }
  }
}

// The platform handle of a device is the one that olIteratePlatforms reports
// and stays valid across a balanced olInit / olShutDown pair.
TEST_P(olGetPlatformInfoTest, HandleValidWhileLibraryInitialized) {
  std::set<ol_platform_handle_t> Platforms;
  ASSERT_SUCCESS(olIteratePlatforms(
      [](ol_platform_handle_t P, void *Data) {
        static_cast<std::set<ol_platform_handle_t> *>(Data)->insert(P);
        return true;
      },
      &Platforms));
  ASSERT_EQ(Platforms.count(Platform), 1u);

  ASSERT_SUCCESS(olInit(nullptr));
  ASSERT_SUCCESS(olShutDown());

  ol_platform_backend_t Backend;
  ASSERT_SUCCESS(olGetPlatformInfo(Platform, OL_PLATFORM_INFO_BACKEND,
                                   sizeof(Backend), &Backend));
}

// olGetPlatformInfo is thread safe; concurrent queries return consistent
// values.
TEST_P(olGetPlatformInfoTest, ConcurrentQueries) {
  constexpr size_t NumThreads = 4;
  struct Result {
    ol_result_t BackendRes = nullptr;
    ol_result_t ActiveRes = nullptr;
    ol_platform_backend_t Backend = OL_PLATFORM_BACKEND_UNKNOWN;
    bool Active = false;
  };
  std::vector<Result> Results(NumThreads);
  std::vector<std::thread> Threads;
  for (size_t I = 0; I < NumThreads; ++I)
    Threads.emplace_back([&, I] {
      Result &R = Results[I];
      for (int Iter = 0; Iter < 100; ++Iter) {
        R.BackendRes = olGetPlatformInfo(Platform, OL_PLATFORM_INFO_BACKEND,
                                         sizeof(R.Backend), &R.Backend);
        if (R.BackendRes)
          return;
        R.ActiveRes = olGetPlatformInfo(Platform, OL_PLATFORM_INFO_ACTIVE,
                                        sizeof(R.Active), &R.Active);
        if (R.ActiveRes)
          return;
      }
    });
  for (std::thread &T : Threads)
    T.join();

  ol_platform_backend_t Expected;
  ASSERT_SUCCESS(olGetPlatformInfo(Platform, OL_PLATFORM_INFO_BACKEND,
                                   sizeof(Expected), &Expected));
  for (const Result &R : Results) {
    ASSERT_SUCCESS(R.BackendRes);
    ASSERT_SUCCESS(R.ActiveRes);
    ASSERT_EQ(R.Backend, Expected);
    ASSERT_TRUE(R.Active);
  }
}
