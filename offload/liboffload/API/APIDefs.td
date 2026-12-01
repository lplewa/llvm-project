//===-- APIDefs.td - Base definitions for Offload tablegen -*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file contains the class definitions used to implement the Offload API,
// as well as helper functions used to help populate relevant records.
// See offload/API/README.md for more detailed documentation.
//
//===----------------------------------------------------------------------===//

// Prefix for API naming. This could be hard-coded in the future when a value
// is agreed upon.
defvar PREFIX = "OL";
defvar prefix = !tolower(PREFIX);

// Parameter flags
defvar PARAM_IN = 0x1;
defvar PARAM_OUT = 0x2;
defvar PARAM_OPTIONAL = 0x4;
defvar PARAM_IN_OPTIONAL = !or(PARAM_IN, PARAM_OPTIONAL);
defvar PARAM_OUT_OPTIONAL = !or(PARAM_OUT, PARAM_OPTIONAL);
// Host access to the object the parameter identifies must be externally
// synchronized, see ThreadSafety.
defvar PARAM_EXTERN_SYNC = 0x8;
defvar PARAM_IN_EXTERN_SYNC = !or(PARAM_IN, PARAM_EXTERN_SYNC);

// Does the type end with '_handle_t'?
class IsHandleType<string Type> {
  // size("_handle_t") == 9
  bit ret = !if(!lt(!size(Type), 9), 0,
                !ne(!find(Type, "_handle_t", !sub(!size(Type), 9)), -1));
}

// Does the type end with '_cb_t'?
class IsCallbackType<string Type> {
  // size("_cb_t") == 5
  bit ret = !if(!lt(!size(Type), 5), 0,
                !ne(!find(Type, "_cb_t", !sub(!size(Type), 5)), -1));
}

// Does the type end with '*'?
class IsPointerType<string Type> {
  bit ret = !ne(!find(Type, "*", !sub(!size(Type), 1)), -1);
}

// Describes the valid range of a pointer parameter that represents an array
class Range<string Begin, string End> {
  string begin = Begin;
  string end = End;
}

// Names the parameters that indicate the type and size of the data pointed to
// by an opaque pointer parameter
class TypeInfo<string TypeEnum, string TypeSize> {
  string enum = TypeEnum;
  string size = TypeSize;
}

class Param<string Type, string Name, string Desc, bits<4> Flags = 0> {
  string type = Type;
  string name = Name;
  string desc = Desc;
  bits<4> flags = Flags;
  Range range = Range<"", "">;
  TypeInfo type_info = TypeInfo<"", "">;
  bit IsHandle = IsHandleType<type>.ret;
  bit IsPointer = IsPointerType<type>.ret;
  bit IsCallback = IsCallbackType<type>.ret;
}

// A parameter whose range is described by other parameters in the function.
class RangedParam<string Type, string Name, string Desc, bits<4> Flags, Range ParamRange> : Param<Type, Name, Desc, Flags> {
  let range = ParamRange;
}

// A parameter (normally of type void*) which has its pointee type and size
// described by other parameters in the function.
class TypeTaggedParam<string Type, string Name, string Desc, bits<4> Flags, TypeInfo ParamTypeInfo> : Param<Type, Name, Desc, Flags> {
  let type_info = ParamTypeInfo;
}

class Return<string Value, list<string> Conditions = []> {
  string value = Value;
  list<string> conditions = Conditions;
}

class ShouldCheckHandle<Param P> {
  bit ret = !and(P.IsHandle, !eq(!and(PARAM_OPTIONAL, P.flags), 0));
}

class ShouldCheckPointer<Param P> {
  bit ret = !and(!or(P.IsPointer, P.IsCallback), !eq(!and(PARAM_OPTIONAL, P.flags), 0));
}

// For a list of returns that contains a specific return code, find and append
// new conditions to that return
class AppendConditionsToReturn<list<Return> Returns, string ReturnValue,
                               list<string> Conditions> {
  list<Return> ret =
      !foreach(Ret, Returns,
               !if(!eq(Ret.value, ReturnValue),
                   Return<Ret.value, Ret.conditions#Conditions>, Ret));
}

// Add null handle checks to a function's return value descriptions
class AddHandleChecksToReturns<list<Param> Params, list<Return> Returns> {
  list<string> handle_params =
      !foreach(P, Params, !if(ShouldCheckHandle<P>.ret, P.name, ""));
  list<string> handle_params_filt =
      !filter(param, handle_params, !ne(param, ""));
  list<string> handle_param_conds =
      !foreach(handle, handle_params_filt, "`NULL == "#handle#"`");

  // Does the list of returns already contain ERROR_INVALID_NULL_HANDLE?
  bit returns_has_inv_handle = !foldl(
      0, Returns, HasErr, Ret,
      !or(HasErr, !eq(Ret.value, PREFIX#"_ERRC_INVALID_NULL_HANDLE")));

  list<Return> returns_out = !if(returns_has_inv_handle,
        AppendConditionsToReturn<Returns, PREFIX # "_ERRC_INVALID_NULL_HANDLE", handle_param_conds>.ret,
        !if(!empty(handle_param_conds), Returns,
            !listconcat(Returns, [Return<PREFIX # "_ERRC_INVALID_NULL_HANDLE", handle_param_conds>]))
    );
}

// Add null pointer checks to a function's return value descriptions
class AddPointerChecksToReturns<list<Param> Params, list<Return> Returns> {
  list<string> ptr_params =
      !foreach(P, Params, !if(ShouldCheckPointer<P>.ret, P.name, ""));
  list<string> ptr_params_filt = !filter(param, ptr_params, !ne(param, ""));
  list<string> ptr_param_conds =
      !foreach(ptr, ptr_params_filt, "`NULL == "#ptr#"`");

  // Does the list of returns already contain ERROR_INVALID_NULL_POINTER?
  bit returns_has_inv_ptr = !foldl(
      0, Returns, HasErr, Ret,
      !or(HasErr, !eq(Ret.value, PREFIX#"_ERRC_INVALID_NULL_POINTER")));
  list<Return> returns_out = !if(returns_has_inv_ptr,
        AppendConditionsToReturn<Returns, PREFIX # "_ERRC_INVALID_NULL_POINTER", ptr_param_conds>.ret,
        !if(!empty(ptr_param_conds), Returns,
            !listconcat(Returns, [Return<PREFIX # "_ERRC_INVALID_NULL_POINTER", ptr_param_conds>]))
    );
}

// Returns every function has. A function may list one of these itself to
// replace the generic conditions with its own.
defvar DefaultReturns = [
    Return<PREFIX#"_SUCCESS", ["The call succeeded"]>,
    Return<PREFIX#"_ERRC_UNINITIALIZED", [
      "`olInit` has not been called, or the library has been shut down"
    ]>];

// Conditions that Returns lists for the return code Value.
class ConditionsFor<string Value, list<Return> Returns> {
  list<string> ret = !foldl([]<string>, Returns, Acc, R,
                            !if(!eq(R.value, Value),
                                !listconcat(Acc, R.conditions), Acc));
}

// Whether Returns contains the return code Value.
class HasReturn<string Value, list<Return> Returns> {
  bit ret = !foldl(0, Returns, Acc, R, !or(Acc, !eq(R.value, Value)));
}

class APIObject {
  string desc;
}

// A predefined paragraph of a function's documentation. A function gets it by
// declaring the contract the paragraph describes, see Lifetime and
// ThreadSafety, so that the same contract is worded the same everywhere.
//
// The predefined paragraphs of a function are emitted in ascending Order,
// which must be unique within the function: those with an order below 1000
// precede the function's details and the others follow them.
//
// In Text, {func} stands for the name of the function. A name in backticks
// must be a parameter of the function or a part of the API. If Label is set,
// it introduces the paragraph.
//
// Everything about these paragraphs is defined in this file. A new kind of
// contract needs a class like Lifetime that produces its paragraphs, a field
// for it in Function, and an entry in Function::paragraphs.
class DocParagraph<int Order, string Text, string Label = ""> {
  int order = Order;
  string text = Text;
  string label = Label;
}

// The lifetime contract of a function: what it does to the lifetime of an
// object. The details of the function must not repeat it.
class Lifetime {
  list<DocParagraph> paragraphs = [];
}

// The function neither creates nor releases an object.
def LifetimeNone : Lifetime;

// The function creates an object, described by the noun Object, and returns it
// to the caller, who owns it and releases it with the function Release.
// Context optionally refers to the context the object is created in and must
// not outlive, for example "`Context`" or "the context of `Queue`".
class Creates<string Object, string Release, string Context = ""> : Lifetime {
  let paragraphs = !listconcat(
      [DocParagraph<1100,
          "The caller owns the returned "#Object#" and must release it with a "
          "subsequent call to `"#Release#"`.">],
      !if(!empty(Context), []<DocParagraph>,
          [DocParagraph<1200,
              "If "#Context#" is destroyed first, the "#Object#" is left in "
              "an undefined state and must not be used.">]));
}

// The function releases the object that the handle parameter Param identifies.
// If the function fails, the object is left in an undefined state.
class Releases<string Param> : Lifetime {
  let paragraphs = [
      DocParagraph<100,
          "`{func}` releases `"#Param#"`. After a successful call the handle "
          "is invalid and must not be used.">,
      DocParagraph<1300,
          "If `{func}` fails, `"#Param#"` is not released. It is left in an "
          "undefined state and must not be used, including in another call to "
          "`{func}`.">];
}

// The host synchronization contract of a function: whether host threads may
// call it concurrently. It says nothing about object lifetime or about work
// that is still running on a device; those belong in the function's details.
class ThreadSafety {
  // Used when no parameter of the function is flagged PARAM_EXTERN_SYNC.
  list<DocParagraph> paragraphs = [];
  // Used otherwise. {params} stands for the flagged parameters.
  list<DocParagraph> extern_sync_paragraphs = [];
}

// The contract has not been established yet. Nothing is documented.
def ThreadSafetyUnspecified : ThreadSafety;

// The function may be called concurrently from multiple threads, with the same
// or with different arguments. The exception is every parameter flagged
// PARAM_EXTERN_SYNC: the caller must ensure that no other thread uses the
// object it identifies while the call is in progress.
def ThreadSafe : ThreadSafety {
  let paragraphs = [
      DocParagraph<1900, "This function is thread safe.",
                   "Host synchronization">];
  let extern_sync_paragraphs = [
      DocParagraph<1900,
          "This function is thread safe, except that host access to {params} "
          "must be externally synchronized.", "Host synchronization">];
}

// Joins Names as a list in prose: "A", "A and B", "A, B and C".
class ProseList<list<string> Names> {
  string ret = !cond(
      !empty(Names) : "",
      !eq(!size(Names), 1) : !head(Names),
      true : !interleave(!foreach(I, !range(!sub(!size(Names), 1)), Names[I]),
                         ", ")#" and "#Names[!sub(!size(Names), 1)]);
}

class Function : APIObject {
  list<Param> params;
  list<Return> returns;
  list<string> details = [];
  list<string> analogues = [];

  // Lifetime contract, see Lifetime.
  Lifetime lifetime = LifetimeNone;

  // Host synchronization contract. Parameters that the caller must synchronize
  // are flagged PARAM_EXTERN_SYNC in params.
  ThreadSafety thread_safety = ThreadSafetyUnspecified;

  // When set, the generated function declaration is marked with OL_NODISCARD
  // so the compiler warns if the returned result is ignored.
  bit nodiscard = 0;

  // The predefined paragraphs of the function's documentation.
  list<string> extern_sync_params = !foreach(P,
      !filter(P, params, !ne(!and(PARAM_EXTERN_SYNC, P.flags), 0)),
      "`"#P.name#"`");
  list<DocParagraph> paragraphs = !listconcat(
      lifetime.paragraphs,
      !if(!empty(extern_sync_params), thread_safety.paragraphs,
          !foreach(P, thread_safety.extern_sync_paragraphs,
                   DocParagraph<P.order,
                                !subst("{params}",
                                       ProseList<extern_sync_params>.ret,
                                       P.text),
                                P.label>)));

  list<Return> defaults_merged = !foreach(D, DefaultReturns,
      Return<D.value, !if(!empty(ConditionsFor<D.value, returns>.ret),
                          D.conditions, ConditionsFor<D.value, returns>.ret)>);
  list<Return> returns_own = !filter(R, returns,
      !not(HasReturn<R.value, DefaultReturns>.ret));
  list<Return> returns_with_def = !listconcat(defaults_merged, returns_own);
  list<Return> all_returns = AddPointerChecksToReturns<params,
        AddHandleChecksToReturns<params, returns_with_def>.returns_out>.returns_out;
}

class Etor<string Name, string Desc> {
  string name = Name;
  string desc = Desc;
  string tagged_type;
}

class TaggedEtor<string Name, string Type, string Desc> : Etor<Name, Desc> {
  let tagged_type = Type;
}

class Enum : APIObject {
  // This refers to whether the enumerator descriptions specify a return
  // type for functions where this enum may be used as an output type. If set,
  // all Etor values must be TaggedEtor records
  bit is_typed = 0;

  // This refers to whether the enumerator is used to name bits of a bit field,
  // where consecutive values are bit-shifted rather than incremented.
  bit is_bit_field = 0;

  // When set, the generated enum typedef is marked with OL_NODISCARD
  // so the compiler warns if the returned value is ignored.
  bit nodiscard = 0;

  list<Etor> etors = [];
}

class StructMember<string Type, string Name, string Desc> {
  string type = Type;
  string name = Name;
  string desc = Desc;
}

defvar DefaultPropStructMembers =
    [StructMember<prefix#"_structure_type_t", "stype",
                  "type of this structure">,
     StructMember<"void*", "pNext", "pointer to extension-specific structure">];

class StructHasInheritedMembers<string BaseClass> {
  bit ret = !or(!eq(BaseClass, prefix#"_base_properties_t"),
                !eq(BaseClass, prefix#"_base_desc_t"));
}

class Struct : APIObject {
  string base_class = "";

  // When set, the generated struct typedef is marked with OL_NODISCARD
  // so the compiler warns if the returned value is ignored.
  bit nodiscard = 0;

  list<StructMember> members;
  list<StructMember> all_members =
      !if(StructHasInheritedMembers<base_class>.ret,
          DefaultPropStructMembers, [])#members;
}

class Typedef : APIObject { string value; }

class FptrTypedef : APIObject {
  list<Param> params;
  string return;
}

class Macro : APIObject {
  string value;

  string condition;
  string alt_value;
}

class Handle : APIObject;
