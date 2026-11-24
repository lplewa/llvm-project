//===------- Offload API tests - olLaunchHostFunction ---------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "../common/Fixtures.hpp"
#include <OffloadAPI.h>
#include <atomic>
#include <gtest/gtest.h>
#include <mutex>
#include <thread>
#include <vector>

struct olLaunchHostFunctionTest : OffloadQueueTest {
  void SetUp() override { RETURN_ON_FATAL_FAILURE(OffloadQueueTest::SetUp()); }
};
OFFLOAD_TESTS_INSTANTIATE_DEVICE_FIXTURE(olLaunchHostFunctionTest);

struct olLaunchHostFunctionKernelTest : OffloadKernelTest {
  void SetUp() override { RETURN_ON_FATAL_FAILURE(OffloadKernelTest::SetUp()); }
};
OFFLOAD_TESTS_INSTANTIATE_DEVICE_FIXTURE(olLaunchHostFunctionKernelTest);

TEST_P(olLaunchHostFunctionTest, Success) {
  ASSERT_SUCCESS(olLaunchHostFunction(Queue, [](void *) {}, nullptr));
}

// Host functions submitted to one queue are called in submission order.
TEST_P(olLaunchHostFunctionTest, SuccessSequence) {
  uint32_t Buff[16] = {1, 1};

  for (auto BuffPtr = &Buff[2]; BuffPtr != &Buff[16]; BuffPtr++) {
    ASSERT_SUCCESS(olLaunchHostFunction(
        Queue,
        [](void *BuffPtr) {
          uint32_t *AsU32 = reinterpret_cast<uint32_t *>(BuffPtr);
          AsU32[0] = AsU32[-1] + AsU32[-2];
        },
        BuffPtr));
  }

  ASSERT_SUCCESS(olSyncQueue(Queue));

  for (uint32_t i = 2; i < 16; i++) {
    ASSERT_EQ(Buff[i], Buff[i - 1] + Buff[i - 2]);
  }
}

// Work submitted after a host function waits for it to return.
TEST_P(olLaunchHostFunctionKernelTest, SuccessBlocking) {
  SKIP_KNOWN_FAILURE(LevelZero{"driver issue"});
  SKIP_IF_FORCE_SYNC_OPS();

  // Verify that a host kernel can block execution - A host task is created that
  // only resolves when Block is set to false.
  ol_kernel_launch_size_args_t LaunchArgs;
  LaunchArgs.Dimensions = 1;
  LaunchArgs.GroupSize = {64, 1, 1};
  LaunchArgs.NumGroups = {1, 1, 1};
  LaunchArgs.DynSharedMemory = 0;

  ol_queue_handle_t Queue;
  ASSERT_SUCCESS(olCreateQueue(Context, Device, &Queue));

  void *Mem;
  ASSERT_SUCCESS(olMemAlloc(Context, Device, OL_ALLOC_TYPE_MANAGED,
                            LaunchArgs.GroupSize.x * sizeof(uint32_t), &Mem));

  uint32_t *Data = (uint32_t *)Mem;
  for (uint32_t i = 0; i < 64; i++) {
    Data[i] = 0;
  }

  volatile bool Block = true;
  ASSERT_SUCCESS(olLaunchHostFunction(
      Queue,
      [](void *Ptr) {
        volatile bool *Block =
            reinterpret_cast<volatile bool *>(reinterpret_cast<bool *>(Ptr));

        while (*Block)
          std::this_thread::yield();
      },
      const_cast<bool *>(&Block)));

  void *ArgPtrs[] = {&Mem};
  size_t ArgSizes[] = {sizeof(Mem)};
  ASSERT_SUCCESS(olLaunchKernel(Queue, Device, Kernel, &LaunchArgs, nullptr, 1,
                                ArgPtrs, ArgSizes));

  std::this_thread::sleep_for(std::chrono::milliseconds(500));
  for (uint32_t i = 0; i < 64; i++) {
    ASSERT_EQ(Data[i], 0);
  }

  Block = false;
  ASSERT_SUCCESS(olSyncQueue(Queue));

  for (uint32_t i = 0; i < 64; i++) {
    ASSERT_EQ(Data[i], i);
  }

  ASSERT_SUCCESS(olDestroyQueue(Queue));
  ASSERT_SUCCESS(olMemFree(Context, Mem));
}

// A NULL Callback is rejected.
TEST_P(olLaunchHostFunctionTest, InvalidNullCallback) {
  ASSERT_ERROR(OL_ERRC_INVALID_NULL_POINTER,
               olLaunchHostFunction(Queue, nullptr, nullptr));
}

TEST_P(olLaunchHostFunctionTest, InvalidNullQueue) {
  ASSERT_ERROR(OL_ERRC_INVALID_NULL_HANDLE,
               olLaunchHostFunction(nullptr, [](void *) {}, nullptr));
}

// Callback is called exactly once and receives UserData unchanged.
TEST_P(olLaunchHostFunctionTest, SuccessCalledOnceWithUserData) {
  struct Record {
    std::atomic<int> Calls{0};
    std::atomic<void *> Seen{nullptr};
  } State;
  void *Arg = &State;
  ASSERT_SUCCESS(olLaunchHostFunction(
      Queue,
      [](void *Data) {
        // The callback is handed the pointer to the record itself.
        auto *R = static_cast<Record *>(Data);
        R->Seen.store(Data);
        R->Calls.fetch_add(1);
      },
      Arg));
  ASSERT_SUCCESS(olSyncQueue(Queue));
  ASSERT_SUCCESS(olSyncQueue(Queue));
  EXPECT_EQ(State.Calls.load(), 1);
  EXPECT_EQ(State.Seen.load(), Arg);
}

// UserData may be NULL and is then passed to Callback as NULL.
TEST_P(olLaunchHostFunctionTest, SuccessNullUserData) {
  static std::atomic<int> Calls;
  static std::atomic<void *> Seen;
  Calls.store(0);
  Seen.store(&Calls);
  ASSERT_SUCCESS(olLaunchHostFunction(
      Queue,
      [](void *Data) {
        Seen.store(Data);
        Calls.fetch_add(1);
      },
      nullptr));
  ASSERT_SUCCESS(olSyncQueue(Queue));
  EXPECT_EQ(Calls.load(), 1);
  EXPECT_EQ(Seen.load(), nullptr);
}

// Callback is not called until the work submitted before it is complete, and
// an event created after it is not complete until it has returned.
TEST_P(olLaunchHostFunctionTest, SuccessOrderedAfterPreviousWork) {
  SKIP_IF_FORCE_SYNC_OPS();

  struct Probe {
    ManuallyTriggeredTask *Task;
    std::atomic<bool> TaskWasReleased{false};
  };
  ManuallyTriggeredTask Task;
  Probe State{&Task};
  ASSERT_SUCCESS(Task.enqueue(Queue));
  ASSERT_SUCCESS(olLaunchHostFunction(
      Queue,
      [](void *Data) {
        auto *P = static_cast<Probe *>(Data);
        std::lock_guard<std::mutex> Lock(P->Task->M);
        P->TaskWasReleased.store(P->Task->Flag);
      },
      &State));
  ol_event_handle_t Event = nullptr;
  ASSERT_SUCCESS(olCreateEvent(Queue, OL_EVENT_FLAGS_NONE, &Event));

  // The callback records whether the task was released when it ran. The
  // event is complete only after the callback has returned.
  Task.release();
  ASSERT_SUCCESS(olSyncEvent(Event));
  EXPECT_TRUE(State.TaskWasReleased.load());

  ASSERT_SUCCESS(olDestroyEvent(Event));
  ASSERT_SUCCESS(olDestroyEvent(Task.CompleteEvent));
}

// Destroying the queue does not cancel Callback.
TEST_P(olLaunchHostFunctionTest, SuccessCalledAfterDestroyQueue) {
  SKIP_IF_FORCE_SYNC_OPS();

  std::atomic<bool> Ran{false};
  ManuallyTriggeredTask Task;
  ASSERT_SUCCESS(Task.enqueue(Queue));
  ASSERT_SUCCESS(enqueueSetFlag(Queue, Ran));
  ol_event_handle_t Event = nullptr;
  ASSERT_SUCCESS(olCreateEvent(Queue, OL_EVENT_FLAGS_NONE, &Event));
  ASSERT_SUCCESS(olDestroyQueue(Queue));
  Queue = nullptr;
  EXPECT_FALSE(Ran.load());

  Task.release();
  ASSERT_SUCCESS(olSyncEvent(Event));
  EXPECT_TRUE(Ran.load());
  ASSERT_SUCCESS(olDestroyEvent(Event));
  ASSERT_SUCCESS(olDestroyEvent(Task.CompleteEvent));
}

// olLaunchHostFunction is thread safe, including concurrent calls on the same
// queue.
TEST_P(olLaunchHostFunctionTest, ConcurrentLaunchSameQueue) {
  constexpr size_t NumThreads = 4;
  constexpr int NumCalls = 25;
  std::atomic<int> Count{0};
  ASSERT_SUCCESS(olLaunchHostFunction(Queue, [](void *) {}, nullptr));
  ASSERT_SUCCESS(olSyncQueue(Queue));

  std::vector<ol_result_t> Results(NumThreads, nullptr);
  std::vector<std::thread> Threads;
  for (size_t I = 0; I < NumThreads; ++I)
    Threads.emplace_back([&, I] {
      for (int Iter = 0; Iter < NumCalls; ++Iter)
        if ((Results[I] = olLaunchHostFunction(
                 Queue,
                 [](void *Data) {
                   static_cast<std::atomic<int> *>(Data)->fetch_add(1);
                 },
                 &Count)))
          return;
    });
  for (std::thread &T : Threads)
    T.join();

  for (ol_result_t Status : Results)
    ASSERT_SUCCESS(Status);
  ASSERT_SUCCESS(olSyncQueue(Queue));
  EXPECT_EQ(Count.load(), static_cast<int>(NumThreads) * NumCalls);
}
