//===-- Platform.td - Platform definitions for Offload -----*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file contains Offload API definitions related to the Platform handle
//
//===----------------------------------------------------------------------===//

def ol_platform_info_t : Enum {
  let desc = "Supported platform info.";
  let is_typed = 1;
  let etors = [
    TaggedEtor<"NAME", "char[]", "The name of the platform as a NUL-terminated string. The size of the property includes the terminator and is reported by `olGetPlatformInfoSize`.">,
    TaggedEtor<"VENDOR_NAME", "char[]", "The name of the vendor of the platform as a NUL-terminated string. The size of the property includes the terminator and is reported by `olGetPlatformInfoSize`.">,
    TaggedEtor<"VERSION", "char[]", "The version of the platform as a NUL-terminated string. The format is unspecified. The size of the property includes the terminator and is reported by `olGetPlatformInfoSize`.">,
    TaggedEtor<"BACKEND", "ol_platform_backend_t", "The backend of the platform.">,
    TaggedEtor<"ACTIVE", "bool", "True if the platform has been initialized and has at least one device. A platform is initialized the first time its devices are accessed, for example by `olIterateDevices`. Querying this property does not initialize the platform. The value can change from false to true while the library is initialized.">
  ];
}

def ol_platform_backend_t : Enum {
  let desc = "Identifies the native backend of the platform.";
  let etors =[
    Etor<"UNKNOWN", "The backend is none of the other values">,
    Etor<"CUDA", "The backend is CUDA">,
    Etor<"AMDGPU", "The backend is AMDGPU">,
    Etor<"LEVEL_ZERO", "The backend is Level Zero">,
    Etor<"HOST", "The backend is the host">,
  ];
}

def olGetPlatformInfo : Function {
  let desc = "Query a property of a platform.";
  let details = [
    "`olGetPlatformInfo` writes the value of the property `PropName` of "
    "`Platform` to `PropValue`.",
    "`PropSize` is the size in bytes of the storage pointed to by "
    "`PropValue`. It must be at least the number of bytes that "
    "`olGetPlatformInfo` needs to store the value of `PropName`, which "
    "`olGetPlatformInfoSize` reports. A larger `PropSize` is accepted.",
    "`ol_platform_info_t` describes each property.",
    "Every property is supported by every platform. `olGetPlatformInfo` does "
    "not initialize `Platform`.",
    "`Platform` is owned by the library and remains valid until the final "
    "call to `olShutDown`.",
    "`olGetPlatformInfo` is thread safe."
  ];
  let params = [
    Param<"ol_platform_handle_t", "Platform", "platform to query", PARAM_IN>,
    Param<"ol_platform_info_t", "PropName", "property to retrieve", PARAM_IN>,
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
      "`PropName` is not a valid `ol_platform_info_t` value"
    ]>
  ];
}

def olGetPlatformInfoSize : Function {
  let desc = "Query the storage size of a platform property.";
  let details = [
    "`olGetPlatformInfoSize` writes to `PropSizeRet` the number of bytes that "
    "`olGetPlatformInfo` needs to return the property `PropName` of "
    "`Platform`.",
    "`olGetPlatformInfoSize` does not initialize `Platform`.",
    "`olGetPlatformInfoSize` is thread safe."
  ];
  let params = [
    Param<"ol_platform_handle_t", "Platform", "platform to query", PARAM_IN>,
    Param<"ol_platform_info_t", "PropName", "property to query", PARAM_IN>,
    Param<"size_t*", "PropSizeRet", "receives the required size in bytes", PARAM_OUT>
  ];
  let returns = [
    Return<"OL_ERRC_INVALID_ENUMERATION", [
      "`PropName` is not a valid `ol_platform_info_t` value"
    ]>
  ];
}

def ol_platform_rpc_cb_t : FptrTypedef {
  let desc = "User-provided callback that handles RPC requests from device code.";
  let params = [Param<"void*", "Port",
                      "opaque pointer to the RPC server port, valid only for "
                      "the duration of the call",
                      PARAM_IN>,
                Param<"unsigned", "NumLanes",
                      "number of lanes handled in a single call", PARAM_IN>];
  let return = "unsigned";
}

def olPlatformRegisterRPCCallback : Function {
  let desc = "Register an RPC server callback for a platform.";
  let details = [
    "`olPlatformRegisterRPCCallback` adds `Callback` to the callbacks that "
    "handle RPC requests issued by device code running on the devices of "
    "`Platform`.",
    "`olPlatformRegisterRPCCallback` initializes `Platform` if it is not yet "
    "initialized. `Platform` must have at least one device.",
    "For each request, the registered callbacks are called in the order they "
    "were registered, before the default handling, until one returns a value "
    "other than `RPC_UNHANDLED_OPCODE`. A callback that does not handle the "
    "request returns `RPC_UNHANDLED_OPCODE`. A callback that handles it "
    "returns `RPC_SUCCESS`. Any other value is treated as a failure. If every "
    "callback returns `RPC_UNHANDLED_OPCODE`, the default handling runs. "
    "`RPC_SUCCESS` and `RPC_UNHANDLED_OPCODE` are defined by `shared/rpc.h`.",
    "A callback may be called from any thread, including a thread owned by "
    "the library. A callback must not call any liboffload API functions or "
    "any backend specific functions (such as Cuda or HSA library functions).",
    "Registering a callback that is already registered has no effect. A "
    "callback cannot be unregistered. `Callback` must remain valid until the "
    "final call to `olShutDown`.",
    "A platform whose devices do not run an RPC server accepts callbacks but "
    "never calls them.",
    "`olPlatformRegisterRPCCallback` is thread safe. It may be called while "
    "the devices of `Platform` are in use."
  ];
  let params = [Param<"ol_platform_handle_t", "Platform",
                      "platform whose RPC requests the callback handles",
                      PARAM_IN>,
                Param<"ol_platform_rpc_cb_t", "Callback",
                      "function to call for each RPC request", PARAM_IN>];
  let returns = [];
}

def ol_platform_iterate_cb_t : FptrTypedef {
  let desc = "User-provided function to be used with `olIteratePlatforms`";
  let params = [
    Param<"ol_platform_handle_t", "Platform", "the platform handle of the current iteration", PARAM_IN>,
    Param<"void*", "UserData", "optional user data", PARAM_IN_OPTIONAL>
  ];
  let return = "bool";
}

def olIteratePlatforms : Function {
  let desc = "Iterates over all available platforms, calling the callback for each platform.";
  let details = [
    "If the user-provided callback returns `false`, the iteration is stopped."
  ];
  let params = [
    Param<"ol_platform_iterate_cb_t", "Callback", "User-provided function called for each available platform", PARAM_IN>,
    Param<"void*", "UserData", "Optional user data to pass to the callback", PARAM_IN_OPTIONAL>
  ];
  let returns = [
    Return<"OL_ERRC_INVALID_PLATFORM">
  ];
}
