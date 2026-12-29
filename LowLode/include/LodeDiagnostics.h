#pragma once

#include "LowMath.h"
#include "LowUtilContainers.h"

#include "LowUtilString.h"

namespace Lode {
  enum class DiagnosticReporter
  {
    Lexer,
    Parser,
    TypeChecker,
    Codegen
  };

  enum class Severity : u8
  {
    Error,
    Warning,
    Hint
  };

  enum class DiagnosticsCode
  {
    UnterminatedBlockComment,
    UnrecognizedToken,
    UnexpectedToken,
    ExpectedExpression,
    ExpectedName,
    ExpectedType,
    ExpectedBlock,
    ExpectedDeclaration,
    UnknownType,
    DuplicateName,
    UnknownName,
    TypeMismatch,
    OutOfLineStatement,
    CannotInferType,
    NoDefaultValue,
    OperatorNotDefined,
    NotCallable,
    NoMatchingFunction,
    DuplicateFunction,
    MissingReturn,
    IntegerOutOfRange,
    FloatOutOfRange,
    Unsupported,
    VoidValue,
    NotAssignable,
    ImmutableAssign,
    OutsideLoop,
    AmbiguousCall,
    InvalidCast,
    UnterminatedName
  };

  struct Diagnostic
  {
    DiagnosticReporter reporter = DiagnosticReporter::Lexer;
    Severity severity = Severity::Error;

    DiagnosticsCode code = DiagnosticsCode::UnrecognizedToken;

    u32 start = 0;
    u32 length = 0;

    u32 col = 1;
    u32 line = 1;

    Low::Util::StringBuilder message;
  };
} // namespace Lode