//===-- Queue.td - Queue definitions for Offload -----------*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file contains Offload API definitions related to the queue handle
//
//===----------------------------------------------------------------------===//

def olCreateQueue : Function {
    let desc = "Create a queue that can be used to submit work to a device.";
    let details = [
        "`olCreateQueue` creates a queue on `Device` and stores its handle in "
        "`Queue`.",
        "The queue belongs to the context passed as `Context`.",
        "`Device` must be one of the devices of `Context`.",
        "The queue can only be used with resources (memory allocations, "
        "programs) created in `Context`.",
        "The caller owns the returned queue and must release it with a "
        "subsequent call to `olDestroyQueue`.",
        "`Context` and `Device` must remain valid for the lifetime of the "
        "queue. If `Context` is destroyed first, the queue is left in an "
        "undefined state and must not be used.",
        "The new queue may reuse the backend resources of a queue that was "
        "destroyed earlier on the same device in the same context.",
        "`olCreateQueue` is thread safe."
    ];
    let params = [
        Param<"ol_context_handle_t", "Context", "context the queue belongs to", PARAM_IN>,
        Param<"ol_device_handle_t", "Device", "device the queue submits work to", PARAM_IN>,
        Param<"ol_queue_handle_t*", "Queue", "receives the handle of the created queue", PARAM_OUT>
    ];
    let returns = [
        Return<"OL_ERRC_INVALID_DEVICE", [
            "`Device` does not belong to `Context`"
        ]>,
        Return<"OL_ERRC_UNKNOWN", [
            "The queue being reused is in an error state"
        ]>
    ];
}

def olDestroyQueue : Function {
    let desc = "Destroy a queue.";
    let details = [
      "`olDestroyQueue` releases `Queue`. After a successful call the handle "
      "is invalid and must not be used.",
      "Work submitted before the call is not cancelled and runs to "
      "completion. `olDestroyQueue` does not wait for it.",
      "Events created from `Queue` remain valid and can still be passed to "
      "`olSyncEvent`, `olWaitEvents` and `olDestroyEvent`.",
      "Backend resources of a queue that still has work pending might be "
      "released later, at the latest when its associated context is destroyed.",
      "If `olDestroyQueue` fails, `Queue` is not released. It is left in an "
      "undefined state and must not be used, including in another call to "
      "`olDestroyQueue`.",
      "May be called concurrently with calls that operate on other queues. "
      "The caller must ensure that no other thread uses `Queue` during or "
      "after the call."
    ];
    let params = [
        Param<"ol_queue_handle_t", "Queue", "queue to destroy", PARAM_IN>
    ];
    let returns = [];
}

def olSyncQueue : Function {
    let desc = "Block the calling thread until the work submitted to a queue is complete.";
    let details = [
      "`olSyncQueue` blocks until all work submitted to `Queue` before the "
      "call is complete. It returns immediately if `Queue` has no pending "
      "work.",
      "Work submitted to `Queue` after the call started is not guaranteed to "
      "be complete when `olSyncQueue` returns. Work submitted to other queues "
      "is not waited for.",
      "After `olSyncQueue` returns, every event created from `Queue` before "
      "the call is complete.",
      "`Queue` is not released. It can be used to submit more work and passed "
      "to `olSyncQueue` again.",
      "If `olSyncQueue` fails, it is unspecified whether the work submitted "
      "to `Queue` is complete. `Queue` is left in an undefined state and must "
      "not be used.",
      "`olSyncQueue` is thread safe."
    ];
    let params = [
        Param<"ol_queue_handle_t", "Queue", "queue to wait for", PARAM_IN>
    ];
    let returns = [];
}

def olWaitEvents : Function {
    let desc = "Make a queue wait for events before it runs any later work.";
    let details = [
      "`olWaitEvents` makes all work submitted to `Queue` after the call wait "
      "until every event in `Events` is complete. Work submitted to `Queue` "
      "before the call is not affected.",
      "`olWaitEvents` does not block the calling thread. It returns without "
      "waiting for the events.",
      "`Events` must point to `NumEvents` event handles, none of which may be "
      "NULL. `NumEvents == 0` is accepted and has no effect.",
      "The events must have been created from queues of the context of "
      "`Queue`. They may belong to `Queue` itself or to any other queue of "
      "that context. Events that are already complete are accepted.",
      "`olWaitEvents` does not release the events. The caller keeps ownership "
      "of them and must not destroy an event before the work submitted to "
      "`Queue` after the call has completed.",
      "An event created from a queue that was later destroyed can still be "
      "passed to `olWaitEvents`.",
      "`Events` is not used after the call returns.",
      "If `olWaitEvents` fails, it is unspecified which events `Queue` waits "
      "for.",
      "`olWaitEvents` is thread safe."
    ];
    let params = [
        Param<"ol_queue_handle_t", "Queue", "queue that waits for the events", PARAM_IN>,
        Param<"ol_event_handle_t *", "Events", "events to wait for", PARAM_IN>,
        Param<"size_t", "NumEvents", "number of handles in `Events`", PARAM_IN>,
    ];
    let returns = [
      Return<"OL_ERRC_INVALID_NULL_HANDLE", ["An element of `Events` is NULL"]>,
    ];
}

def ol_queue_info_t : Enum {
  let desc = "Supported queue info.";
  let is_typed = 1;
  let etors = [
    TaggedEtor<"DEVICE", "ol_device_handle_t", "The device that was passed to `olCreateQueue`.">,
    TaggedEtor<"CONTEXT", "ol_context_handle_t", "The context that was passed to `olCreateQueue`.">,
    TaggedEtor<"EMPTY", "bool", "True if all work submitted to the queue has completed.">,
    TaggedEtor<"NATIVE_HANDLE", "void *", "The backend-native handle of the queue, reinterpreted as a void pointer. It is owned by the platform, must not be released by the caller, and is valid only while the queue exists.">,
  ];
}

def olGetQueueInfo : Function {
  let desc = "Query a property of a queue.";
  let details = [
    "`olGetQueueInfo` writes the value of the property `PropName` of `Queue` "
    "to `PropValue`.",
    "`PropSize` is the size in bytes of the storage pointed to by "
    "`PropValue`. It must be at least the number of bytes that "
    "`olGetQueueInfo` needs to store the value of `PropName`, which "
    "`olGetQueueInfoSize` reports. A larger `PropSize` is accepted.",
    "`ol_queue_info_t` describes each property.",
    "`olGetQueueInfo` is thread safe."
  ];
  let params = [
    Param<"ol_queue_handle_t", "Queue", "queue to query", PARAM_IN>,
    Param<"ol_queue_info_t", "PropName", "property to retrieve", PARAM_IN>,
    Param<"size_t", "PropSize", "size in bytes of the storage pointed to by `PropValue`", PARAM_IN>,
    TypeTaggedParam<"void*", "PropValue", "receives the property value", PARAM_OUT,
      TypeInfo<"PropName" , "PropSize">>
  ];
  let returns = [
    Return<"OL_ERRC_INVALID_SIZE", [
      "`PropSize == 0`",
      "`PropSize` is smaller than the size of the result"
    ]>,
    Return<"OL_ERRC_INVALID_ENUMERATION", [
      "`PropName` is not a valid `ol_queue_info_t` value"
    ]>,
    Return<"OL_ERRC_UNSUPPORTED", [
      "`PropName` is not supported by the platform"
    ]>
  ];
}

def olGetQueueInfoSize : Function {
  let desc = "Query the storage size of a queue property.";
  let details = [
    "`olGetQueueInfoSize` writes to `PropSizeRet` the number of bytes that "
    "`olGetQueueInfo` needs to return the property `PropName` of `Queue`.",
    "`olGetQueueInfoSize` is thread safe."
  ];
  let params = [
    Param<"ol_queue_handle_t", "Queue", "queue to query", PARAM_IN>,
    Param<"ol_queue_info_t", "PropName", "property to query", PARAM_IN>,
    Param<"size_t*", "PropSizeRet", "receives the required size in bytes", PARAM_OUT>
  ];
  let returns = [
    Return<"OL_ERRC_INVALID_ENUMERATION", [
      "`PropName` is not a valid `ol_queue_info_t` value"
    ]>,
    Return<"OL_ERRC_UNSUPPORTED", [
      "`PropName` is not supported by the platform"
    ]>
  ];
}

def ol_host_function_cb_t : FptrTypedef {
  let desc = "Host function for use by `olLaunchHostFunction`.";
  let params = [
    Param<"void *", "UserData", "value passed as `UserData` to `olLaunchHostFunction`", PARAM_IN>,
  ];
  let return = "void";
}

def olLaunchHostFunction : Function {
  let desc = "Enqueue a host function on a queue.";
  let details = [
    "`olLaunchHostFunction` submits `Callback` to `Queue`. `Callback` is "
    "called exactly once, in the process that called `olLaunchHostFunction`, "
    "with `UserData` as its argument.",
    "`Callback` is not called until all work submitted to `Queue` before the "
    "call is complete. Host functions submitted to the same queue are called "
    "in submission order.",
    "An event created from `Queue` after the call is not complete until "
    "`Callback` has returned.",
    "`olLaunchHostFunction` may return before `Callback` is called. `Callback` "
    "may run on any thread, including the calling thread.",
    "While `Callback` runs, host functions submitted to other queues may be "
    "delayed.",
    "`Callback` must not call any liboffload API function or any backend "
    "specific function (such as a CUDA or HSA library function).",
    "`UserData` is passed to `Callback` unchanged and is not accessed by "
    "`olLaunchHostFunction`. It may be NULL. The caller keeps ownership of "
    "the memory it points to, which must remain valid until `Callback` "
    "returns.",
    "Destroying `Queue` does not cancel `Callback`. It is still called.",
    "`olLaunchHostFunction` is thread safe. When called concurrently on the "
    "same `Queue`, the order in which the host functions are called is "
    "unspecified."
  ];
  let params = [
    Param<"ol_queue_handle_t", "Queue", "queue the host function is submitted to", PARAM_IN>,
    Param<"ol_host_function_cb_t", "Callback", "function to call on the host", PARAM_IN>,
    Param<"void *", "UserData", "passed unchanged to `Callback`", PARAM_IN_OPTIONAL>,
  ];
  let returns = [];
}

def olQueryQueue : Function {
    let desc = "Query for queue work completion in a non-blocking manner.";
    let details = [
      "The function checks if a queue work has completed enqueued work without blocking the calling thread."
    ];
    let params = [
        Param<"ol_queue_handle_t", "Queue", "handle of the queue", PARAM_IN>,
        Param<"bool *", "IsQueueWorkCompleted", " A flag indicating if the queue work has completed", PARAM_OUT_OPTIONAL>
    ];
    let returns = [];
}
