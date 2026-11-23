// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

// The Squirrel API types IScriptVM (public/vscript/ivscript.h) holds and names in its members,
// without squirrel.h's macros.

module;

#include "squirrel.h"

export module ks.vscript.squirrel;

export
{
using ::SQInteger;
using ::SQChar;
using ::SQUserPointer;
using ::SQRELEASEHOOK;
using ::SQObjectType;
using ::SQObjectValue;
using ::tagSQObject;
using ::SQObject;
using ::HSQOBJECT;
using ::HSQUIRRELVM;
using ::SQVM;
using ::SQTable;
using ::SQArray;
using ::SQClass;
using ::SQInstance;
using ::SQGenerator;
using ::SQClosure;
using ::SQNativeClosure;
using ::SQUserData;
using ::SQFunctionProto;
using ::SQWeakRef;
}
