// RUN: %offload-tblgen -gen-doc -I %S/../../../liboffload/API %s | %fcheck-generic --check-prefix=CHECK-DOC
// RUN: %offload-tblgen -gen-api -I %S/../../../liboffload/API %s | %fcheck-generic --check-prefix=CHECK-API
// RUN: %not %offload-tblgen -gen-doc -I %S/../../../liboffload/API -DERR_UNSPECIFIED %s 2>&1 | %fcheck-generic --check-prefix=CHECK-ERR-UNSPECIFIED
// RUN: %not %offload-tblgen -gen-doc -I %S/../../../liboffload/API -DERR_OUT %s 2>&1 | %fcheck-generic --check-prefix=CHECK-ERR-OUT
// RUN: %not %offload-tblgen -gen-doc -I %S/../../../liboffload/API -DERR_VALUE %s 2>&1 | %fcheck-generic --check-prefix=CHECK-ERR-VALUE

// Check that the host synchronization contract of a function is generated from
// its thread_safety field and its externally synchronized parameters.

include "APIDefs.td"

def ol_foo_handle_t : Handle {
    let desc = "Example handle type";
}

// No contract: nothing is documented.
def FunctionA : Function {
    let desc = "A description";
    let params = [
        Param<"ol_foo_handle_t", "Foo", "A handle parameter", PARAM_IN>
    ];
    let returns = [];
}

def FunctionB : Function {
    let desc = "B description";
    let thread_safety = ThreadSafe;
    let params = [
        Param<"ol_foo_handle_t", "Foo", "A handle parameter", PARAM_IN>
    ];
    let returns = [];
}

def FunctionC : Function {
    let desc = "C description";
    let thread_safety = ThreadSafe;
    let params = [
        Param<"ol_foo_handle_t", "Foo", "A handle parameter", PARAM_IN_EXTERN_SYNC>,
        Param<"uint32_t", "Value", "A value parameter", PARAM_IN>
    ];
    let returns = [];
}

def FunctionD : Function {
    let desc = "D description";
    let thread_safety = ThreadSafe;
    let params = [
        Param<"ol_foo_handle_t", "Foo", "A handle parameter", PARAM_IN_EXTERN_SYNC>,
        Param<"void*", "Address", "A pointer parameter", PARAM_IN_EXTERN_SYNC>,
        Param<"ol_foo_handle_t", "Bar", "A handle parameter",
              !or(PARAM_IN_OPTIONAL, PARAM_EXTERN_SYNC)>
    ];
    let returns = [];
}

#ifdef ERR_UNSPECIFIED
def FunctionErrUnspecified : Function {
    let desc = "Error description";
    let params = [
        Param<"ol_foo_handle_t", "Foo", "A handle parameter", PARAM_IN_EXTERN_SYNC>
    ];
    let returns = [];
}
#endif

#ifdef ERR_OUT
def FunctionErrOut : Function {
    let desc = "Error description";
    let thread_safety = ThreadSafe;
    let params = [
        Param<"ol_foo_handle_t*", "Foo", "An output parameter",
              !or(PARAM_OUT, PARAM_EXTERN_SYNC)>
    ];
    let returns = [];
}
#endif

#ifdef ERR_VALUE
def FunctionErrValue : Function {
    let desc = "Error description";
    let thread_safety = ThreadSafe;
    let params = [
        Param<"uint32_t", "Value", "A value parameter", PARAM_IN_EXTERN_SYNC>
    ];
    let returns = [];
}
#endif

// The library-wide model is emitted once, ahead of the functions.
// CHECK-DOC: .. _host-synchronization:
// CHECK-DOC: Host Synchronization
// CHECK-DOC: Functions
// CHECK-DOC-NOT: _host-synchronization:

// CHECK-DOC: c:function:: ol_result_t FunctionA(
// CHECK-DOC-NOT: Host synchronization
// CHECK-DOC: c:function:: ol_result_t FunctionB(
// CHECK-DOC: :ref:`Host synchronization <host-synchronization>`: This function is thread safe.
// CHECK-DOC: c:function:: ol_result_t FunctionC(
// CHECK-DOC: :ref:`Host synchronization <host-synchronization>`: This function is thread safe, except that host access to `Foo` must be externally synchronized.
// CHECK-DOC: c:function:: ol_result_t FunctionD(
// CHECK-DOC: This function is thread safe, except that host access to `Foo`, `Address` and `Bar` must be externally synchronized.

// CHECK-API: /// @brief A description
// CHECK-API-NOT: Host synchronization
// CHECK-API: /// @brief B description
// CHECK-API: ///    Host synchronization: This function is thread safe.
// CHECK-API: // [in] A handle parameter
// CHECK-API: /// @brief C description
// CHECK-API: ///    Host synchronization: This function is thread safe, except that host access to `Foo` must be externally synchronized.
// CHECK-API: // [in][externsync] A handle parameter
// CHECK-API: // [in] A value parameter
// CHECK-API: /// @brief D description
// CHECK-API: // [in][optional][externsync] A handle parameter

// CHECK-ERR-UNSPECIFIED: error: parameter 'Foo' of 'FunctionErrUnspecified' is externally synchronized, but the function does not specify thread_safety
// CHECK-ERR-OUT: error: output parameter 'Foo' of 'FunctionErrOut' cannot be externally synchronized
// CHECK-ERR-VALUE: error: parameter 'Value' of 'FunctionErrValue' is externally synchronized, but is neither a handle nor a pointer
