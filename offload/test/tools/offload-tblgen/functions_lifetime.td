// RUN: %offload-tblgen -gen-doc -I %S/../../../liboffload/API %s | %fcheck-generic --check-prefix=CHECK-DOC
// RUN: %offload-tblgen -gen-api -I %S/../../../liboffload/API %s | %fcheck-generic --check-prefix=CHECK-API
// RUN: %not %offload-tblgen -gen-doc -I %S/../../../liboffload/API -DERR_PARAM %s 2>&1 | %fcheck-generic --check-prefix=CHECK-ERR-PARAM
// RUN: %not %offload-tblgen -gen-doc -I %S/../../../liboffload/API -DERR_RELEASE %s 2>&1 | %fcheck-generic --check-prefix=CHECK-ERR-RELEASE
// RUN: %not %offload-tblgen -gen-doc -I %S/../../../liboffload/API -DERR_ORDER %s 2>&1 | %fcheck-generic --check-prefix=CHECK-ERR-ORDER

// Check the predefined paragraphs that document the lifetime contract of a
// function: they are generated from its lifetime field and placed around its
// details according to their order.

include "APIDefs.td"

def ol_foo_handle_t : Handle {
    let desc = "Example handle type";
}

// A contract defined here, to check that the order of a paragraph alone
// decides where it goes.
class Custom<string Param> : Lifetime {
    let paragraphs = [
        DocParagraph<1950, "Last paragraph about `"#Param#"`.">,
        DocParagraph<50, "First paragraph about `"#Param#"`.">,
        DocParagraph<999, "Second paragraph of `{func}`.", "Custom label">];
}

// Created in a context that is passed directly.
def FunctionA : Function {
    let desc = "A description";
    let details = [ "A details" ];
    let lifetime = Creates<"foo", "FunctionD", "`Context`">;
    let params = [
        Param<"ol_foo_handle_t", "Context", "A context", PARAM_IN>,
        Param<"ol_foo_handle_t*", "Foo", "The created foo", PARAM_OUT>
    ];
    let returns = [];
}

// Created in the context of another object.
def FunctionB : Function {
    let desc = "B description";
    let lifetime = Creates<"foo", "FunctionD", "the context of `Parent`">;
    let params = [
        Param<"ol_foo_handle_t", "Parent", "A parent", PARAM_IN>,
        Param<"ol_foo_handle_t*", "Foo", "The created foo", PARAM_OUT>
    ];
    let returns = [];
}

// Not created in a context.
def FunctionC : Function {
    let desc = "C description";
    let lifetime = Creates<"foo", "FunctionD">;
    let params = [
        Param<"ol_foo_handle_t*", "Foo", "The created foo", PARAM_OUT>
    ];
    let returns = [];
}

def FunctionD : Function {
    let desc = "D description";
    let details = [ "D details" ];
    let lifetime = Releases<"Foo">;
    let params = [
        Param<"ol_foo_handle_t", "Foo", "The foo to release", PARAM_IN>
    ];
    let returns = [];
}

// No lifetime contract: nothing is generated.
def FunctionE : Function {
    let desc = "E description";
    let details = [ "E details" ];
    let params = [
        Param<"ol_foo_handle_t", "Foo", "A foo", PARAM_IN>
    ];
    let returns = [];
}

def FunctionF : Function {
    let desc = "F description";
    let details = [ "F details" ];
    let lifetime = Custom<"Foo">;
    let thread_safety = ThreadSafe;
    let params = [
        Param<"ol_foo_handle_t", "Foo", "A foo", PARAM_IN>
    ];
    let returns = [];
}

#ifdef ERR_PARAM
def FunctionErr : Function {
    let desc = "Error description";
    let lifetime = Releases<"Bar">;
    let params = [
        Param<"ol_foo_handle_t", "Foo", "A foo", PARAM_IN>
    ];
    let returns = [];
}
#endif

#ifdef ERR_RELEASE
def FunctionErr : Function {
    let desc = "Error description";
    let lifetime = Creates<"foo", "FunctionMissing">;
    let params = [
        Param<"ol_foo_handle_t*", "Foo", "The created foo", PARAM_OUT>
    ];
    let returns = [];
}
#endif

#ifdef ERR_ORDER
def SameOrder : Lifetime {
    let paragraphs = [DocParagraph<1900, "Same order as ThreadSafe.">];
}

def FunctionErr : Function {
    let desc = "Error description";
    let lifetime = SameOrder;
    let thread_safety = ThreadSafe;
    let params = [
        Param<"ol_foo_handle_t", "Foo", "A foo", PARAM_IN>
    ];
    let returns = [];
}
#endif

// CHECK-DOC: c:function:: ol_result_t FunctionA(
// CHECK-DOC: A details
// CHECK-DOC: The caller owns the returned foo and must release it with a subsequent call to `FunctionD`.
// CHECK-DOC: If `Context` is destroyed first, the foo is left in an undefined state and must not be used.
// CHECK-DOC: c:function:: ol_result_t FunctionB(
// CHECK-DOC: The caller owns the returned foo and must release it with a subsequent call to `FunctionD`.
// CHECK-DOC: If the context of `Parent` is destroyed first, the foo is left in an undefined state and must not be used.
// CHECK-DOC: c:function:: ol_result_t FunctionC(
// CHECK-DOC: The caller owns the returned foo and must release it with a subsequent call to `FunctionD`.
// CHECK-DOC-NOT: destroyed first
// CHECK-DOC: c:function:: ol_result_t FunctionD(
// CHECK-DOC: `FunctionD` releases `Foo`. After a successful call the handle is invalid and must not be used.
// CHECK-DOC: D details
// CHECK-DOC: If `FunctionD` fails, `Foo` is not released. It is left in an undefined state and must not be used, including in another call to `FunctionD`.
// CHECK-DOC: c:function:: ol_result_t FunctionE(
// CHECK-DOC: E details
// CHECK-DOC-NOT: releases
// CHECK-DOC-NOT: The caller owns
// CHECK-DOC: c:function:: ol_result_t FunctionF(
// CHECK-DOC: First paragraph about `Foo`.
// CHECK-DOC: :ref:`Custom label <custom-label>`: Second paragraph of `FunctionF`.
// CHECK-DOC: F details
// CHECK-DOC: :ref:`Host synchronization <host-synchronization>`: This function is thread safe.
// CHECK-DOC: Last paragraph about `Foo`.

// CHECK-API: /// @brief A description
// CHECK-API: ///    A details
// CHECK-API-NEXT: ///
// CHECK-API-NEXT: ///    The caller owns the returned foo and must release it with a subsequent call to `FunctionD`.
// CHECK-API-NEXT: ///
// CHECK-API-NEXT: ///    If `Context` is destroyed first, the foo is left in an undefined state and must not be used.
// CHECK-API: /// @brief D description
// CHECK-API: ///    `FunctionD` releases `Foo`. After a successful call the handle is invalid and must not be used.
// CHECK-API-NEXT: ///
// CHECK-API-NEXT: ///    D details
// CHECK-API-NEXT: ///
// CHECK-API-NEXT: ///    If `FunctionD` fails, `Foo` is not released.
// CHECK-API: /// @brief F description
// CHECK-API: ///    First paragraph about `Foo`.
// CHECK-API-NEXT: ///
// CHECK-API-NEXT: ///    Custom label: Second paragraph of `FunctionF`.
// CHECK-API-NEXT: ///
// CHECK-API-NEXT: ///    F details
// CHECK-API-NEXT: ///
// CHECK-API-NEXT: ///    Host synchronization: This function is thread safe.
// CHECK-API-NEXT: ///
// CHECK-API-NEXT: ///    Last paragraph about `Foo`.

// CHECK-ERR-PARAM: error: documentation of 'FunctionErr' refers to 'Bar', which is neither one of its parameters nor a part of the API
// CHECK-ERR-RELEASE: error: documentation of 'FunctionErr' refers to 'FunctionMissing', which is neither one of its parameters nor a part of the API
// CHECK-ERR-ORDER: error: 'FunctionErr' has several documentation paragraphs with the order 1900
