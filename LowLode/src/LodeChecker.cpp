#include "LodeChecker.h"

#include "LodeAst.h"
#include "LodeDiagnostics.h"
#include "LodeEnvironment.h"
#include "LodeOpCodes.h"
#include "LodeScopes.h"
#include "LodeTypeId.h"
#include "LodeTypeTable.h"
#include "LodeTypes.h"
#include "LowMath.h"
#include "LowUtilAssert.h"
#include "LowUtilContainers.h"

#include "LodeLineMap.h"
#include "LodeOperators.h"

#include <utility>

namespace Lode {

  struct Checker
  {
    Low::Util::StringView code;
    const Ast &ast;
    const NameTable &names;
    Low::Util::List<Diagnostic> &diagnostics;

    TypeTable types;
    SymbolTable symbols;
    ScopeStack scopes;

    u32 continueable_level = 0;
    u32 breakable_level = 0;

    Low::Util::List<TypeId> node_types;
    Low::Util::List<SymbolId> node_symbols;
    Low::Util::List<FunctionId> node_functions;
    Low::Util::List<TypeId> node_conversions;
    Low::Util::List<u32> node_field_offsets;

    LineMap line_map;

    FunctionId current_function;

    u32 script_function_counter = 0;

    bool coerce(const NodeId p_NodeId, const TypeId p_TargetType)
    {
      const TypeId l_SourceType = node_types[p_NodeId.index];

      switch (find_conversion(l_SourceType, p_TargetType)) {
      case Conversion::None:
        return false;
      case Conversion::Identity:
        return true;
      case Conversion::IntToFloat:
        node_conversions[p_NodeId.index] = p_TargetType;
        return true;
      }
      return false;
    }

    NodeId value_node(const NodeId p_NodeId)
    {
      const Node &l_Node = ast.get(p_NodeId);
      if (l_Node.kind() != NodeKind::StmtBlock) {
        return p_NodeId;
      }

      const auto l_Statements =
          ast.get_children(l_Node.as<StmtBlock>().statements);
      if (l_Statements.empty()) {
        return p_NodeId;
      }

      const NodeId l_Last = l_Statements[l_Statements.size() - 1];
      // a block ending in a declaration or after a return has another
      // type
      if (ast.get(l_Last).kind() == NodeKind::VarDecl ||
          node_types[l_Last.index] != node_types[p_NodeId.index]) {
        return p_NodeId;
      }
      return l_Last;
    }

    inline bool is_condition(const TypeId p_TypeId)
    {
      return p_TypeId == g_TypeInt || p_TypeId == g_TypeBool ||
             p_TypeId == g_TypeError;
    }

    Checker(const Low::Util::StringView p_Code, const Ast &p_Ast,
            NameTable &p_NameTable,
            Low::Util::List<Diagnostic> &p_Diagnostics)
        : code(p_Code), ast(p_Ast), names(p_NameTable),
          diagnostics(p_Diagnostics), line_map(p_Code)
    {
      node_types.resize(p_Ast.nodes.size());
      node_symbols.resize(p_Ast.nodes.size());
      node_functions.resize(p_Ast.nodes.size());
      node_conversions.resize(p_Ast.nodes.size());
      node_field_offsets.resize(p_Ast.nodes.size());
    }

    TypeId resolve_type(const NodeId p_TypeNode)
    {
      if (ast.get(p_TypeNode).kind() == NodeKind::ErrorNode) {
        node_types[p_TypeNode.index] = g_TypeError;
        return g_TypeError;
      }

      const TypeRef &l_Type = ast.get(p_TypeNode).as<TypeRef>();

      const Low::Util::StringView l_Name =
          names.get_string(l_Type.name.id);

      TypeId l_TypeId = types.find(l_Name);

      if (!l_TypeId.is_valid()) {
        make_diagnostic(DiagnosticsCode::UnknownType, p_TypeNode);
        l_TypeId = g_TypeError;
      }

      node_types[p_TypeNode.index] = l_TypeId;

      return l_TypeId;
    }

    void collect_item(const NodeId p_NodeId)
    {
      const Node &l_Node = ast.get(p_NodeId);

      _LOW_ASSERT(l_Node.kind() == NodeKind::FuncDecl);

      const FuncDecl &l_Decl = l_Node.as<FuncDecl>();

      FunctionSignature l_Signature;
      l_Signature.name = l_Decl.name.id;
      l_Signature.declaration = p_NodeId;
      l_Signature.native = false;
      l_Signature.target_index = script_function_counter++;

      l_Signature.return_type = l_Decl.return_type.is_valid()
                                    ? resolve_type(l_Decl.return_type)
                                    : g_TypeVoid;

      for (const NodeId i_ParamNodeId :
           ast.get_children(l_Decl.parameters)) {
        const Node &i_Node = ast.get(i_ParamNodeId);
        const FuncParamDecl &i_ParamDecl = i_Node.as<FuncParamDecl>();
        TypeId i_TypeId = resolve_type(i_ParamDecl.type);
        if (i_TypeId == g_TypeVoid) {
          i_TypeId = g_TypeError;
          make_diagnostic(DiagnosticsCode::VoidValue,
                          i_ParamDecl.type);
        }
        l_Signature.parameters.push_back(i_TypeId);
      }

      const FunctionId l_ExistingId = symbols.find_function_exact(
          l_Signature.name, l_Signature.parameters);
      if (l_ExistingId.is_valid()) {
        make_diagnostic(DiagnosticsCode::DuplicateFunction, p_NodeId);
      }

      const FunctionId l_Id = symbols.add_function(l_Signature);
      node_functions[p_NodeId.index] = l_Id;
    }
    void collect_signatures()
    {
      const Node &l_Root = ast.get(ast.root);

      switch (l_Root.kind()) {
      case NodeKind::SourceFile: {
        const SourceFile &l_File = l_Root.as<SourceFile>();
        for (const NodeId i_Node : ast.get_children(l_File.items)) {
          if (ast.get(i_Node).kind() == NodeKind::FuncDecl) {
            collect_item(i_Node);
          }
        }
        break;
      }
      case NodeKind::FuncDecl: {
        collect_item(ast.root);
        break;
      }
      default:
        break;
      }
    }

    void check_function(const NodeId p_NodeId)
    {
      const FunctionId l_FunctionId = node_functions[p_NodeId.index];
      const Node &l_FunctionNode = ast.get(p_NodeId);
      const FuncDecl &l_Decl = l_FunctionNode.as<FuncDecl>();

      const FunctionId l_PreviousFunc = current_function;

      current_function = l_FunctionId;

      scopes.push();

      const FunctionSignature l_Signature =
          symbols.get_function(l_FunctionId);

      u32 index = 0;
      for (const NodeId i_ParamId :
           ast.get_children(l_Decl.parameters)) {
        const Node &i_ParamNode = ast.get(i_ParamId);
        const FuncParamDecl &i_ParamDecl =
            i_ParamNode.as<FuncParamDecl>();

        Symbol i_Symbol;
        i_Symbol.is_mutable = false;
        i_Symbol.kind = SymbolKind::Param;
        i_Symbol.declaration = i_ParamId;
        i_Symbol.name = i_ParamDecl.name.id;
        i_Symbol.type = l_Signature.parameters[index];

        const SymbolId i_SymbolId = symbols.add_symbol(i_Symbol);

        if (!scopes.declare(i_ParamDecl.name.id, i_SymbolId)) {
          make_diagnostic(DiagnosticsCode::DuplicateName, i_ParamId);
        }

        node_symbols[i_ParamId.index] = i_SymbolId;
        node_types[i_ParamId.index] = i_Symbol.type;

        ++index;
      }

      if (l_Decl.body.is_valid()) {
        check_block(l_Decl.body);

        if (l_Signature.return_type != g_TypeVoid &&
            l_Signature.return_type != g_TypeError &&
            node_types[l_Decl.body.index] != g_TypeNever) {
          make_diagnostic(DiagnosticsCode::MissingReturn, p_NodeId);
        }
      }

      current_function = l_PreviousFunc;

      scopes.pop();
    }

    TypeId check_expression(const NodeId p_NodeId)
    {
      const Node &l_Node = ast.get(p_NodeId);

      TypeId l_TypeId;

      switch (l_Node.kind()) {
      case NodeKind::IncExpr: {
        const IncExpr &l_Expr = l_Node.as<IncExpr>();
        const TypeId l_OperandType = check_expression(l_Expr.operand);

        const Node &l_OperandNode = ast.get(l_Expr.operand);

        if (l_OperandNode.kind() != NodeKind::IdentifierExpr) {
          make_diagnostic(DiagnosticsCode::NotAssignable,
                          l_Expr.operand);
          l_TypeId = g_TypeError;
          break;
        }
        if (l_OperandType != g_TypeInt &&
            l_OperandType != g_TypeFloat &&
            l_OperandType != g_TypeError) {
          make_diagnostic(DiagnosticsCode::OperatorNotDefined,
                          p_NodeId);
          l_TypeId = g_TypeError;
        }

        const SymbolId l_SymbolId =
            node_symbols[l_Expr.operand.index];
        if (!l_SymbolId.is_valid()) {
          l_TypeId = g_TypeError;
          break;
        }

        const Symbol &l_Symbol = symbols.get(l_SymbolId);
        if (!l_Symbol.is_mutable) {
          make_diagnostic(DiagnosticsCode::ImmutableAssign, p_NodeId);
          l_TypeId = l_OperandType;
          break;
        }

        l_TypeId = l_OperandType;
        break;
      }
      case NodeKind::AssignExpr: {
        const AssignExpr l_Expr = l_Node.as<AssignExpr>();

        const Node &l_TargetNode = ast.get(l_Expr.target);

        const TypeId l_TargetType = check_expression(l_Expr.target);
        const TypeId l_ValueType = check_expression(l_Expr.value);

        if (l_TargetNode.kind() != NodeKind::IdentifierExpr) {
          make_diagnostic(DiagnosticsCode::NotAssignable,
                          l_Expr.target);
          l_TypeId = g_TypeError;
          break;
        }

        if (l_Expr.op == AssignOp::Assign) {
          if (!coerce(l_Expr.value, l_TargetType)) {
            make_diagnostic(DiagnosticsCode::TypeMismatch,
                            l_Expr.value);
          }
        } else {
          const BinaryOp l_Op = to_binary_op(l_Expr.op);

          TypeId l_RightType = l_ValueType;

          TypeId l_OperandType = l_ValueType;
          if (l_TargetType == g_TypeFloat &&
              l_ValueType == g_TypeInt) {
            coerce(l_Expr.value, g_TypeFloat);
            l_OperandType = g_TypeFloat;
          }

          const BinaryOpEntry *l_Entry =
              find_binary_op(l_Op, l_TargetType, l_OperandType);

          if (!l_Entry) {
            l_RightType = g_TypeError;
            if (l_TargetType != g_TypeError &&
                l_ValueType != g_TypeError) {
              make_diagnostic(DiagnosticsCode::OperatorNotDefined,
                              p_NodeId);
            }
          } else {
            l_RightType = l_Entry->result;
          }

          if (!is_assignable(l_RightType, l_TargetType)) {
            make_diagnostic(DiagnosticsCode::TypeMismatch,
                            l_Expr.value);
          }
        }

        const IdentifierExpr l_Target =
            l_TargetNode.as<IdentifierExpr>();
        const SymbolId l_SymbolId = node_symbols[l_Expr.target.index];
        if (!l_SymbolId.is_valid()) {
          l_TypeId = g_TypeError;
          break;
        }
        if (!symbols.get(l_SymbolId).is_mutable) {
          make_diagnostic(DiagnosticsCode::ImmutableAssign,
                          l_Expr.target);
        }

        l_TypeId = l_TargetType;

        break;
      }
      case NodeKind::CallExpr: {
        const CallExpr l_Expr = l_Node.as<CallExpr>();

        Low::Util::List<TypeId> l_ArgumentTypes;

        for (const NodeId i_ArgNodeId :
             ast.get_children(l_Expr.arguments)) {
          l_ArgumentTypes.push_back(check_expression(i_ArgNodeId));
        }

        const Node &l_CalleeNode = ast.get(l_Expr.callee);

        if (l_CalleeNode.kind() != NodeKind::IdentifierExpr) {
          make_diagnostic(DiagnosticsCode::NotCallable,
                          l_Expr.callee);
          l_TypeId = g_TypeError;
          break;
        }

        const IdentifierExpr &l_CalleeExpr =
            l_CalleeNode.as<IdentifierExpr>();

        const TypeId l_CastType =
            types.find(names.get_string(l_CalleeExpr.name.id));

        if (l_CastType.is_valid() &&
            !symbols.has_function_with_name(l_CalleeExpr.name.id) &&
            !scopes.lookup(l_CalleeExpr.name.id).is_valid()) {
          if (l_ArgumentTypes.size() != 1) {
            make_diagnostic(DiagnosticsCode::NoMatchingFunction,
                            p_NodeId);
            l_TypeId = g_TypeError;
            break;
          }
          const CastEntry *l_Entry =
              find_cast(l_ArgumentTypes[0], l_CastType);
          if (!l_Entry) {
            if (l_ArgumentTypes[0] != g_TypeError) {
              make_diagnostic(DiagnosticsCode::InvalidCast, p_NodeId);
            }
            l_TypeId = g_TypeError;
            break;
          }

          l_TypeId = l_CastType;
          break;
        }

        bool l_Ambiguous = false;
        const FunctionId l_FunctionId = symbols.find_function(
            l_CalleeExpr.name.id, l_ArgumentTypes, &l_Ambiguous);
        node_functions[p_NodeId.index] = l_FunctionId;

        if (!l_FunctionId.is_valid()) {
          if (l_Ambiguous) {
            bool l_Report = true;
            for (const TypeId i_Arg : l_ArgumentTypes) {
              if (i_Arg == g_TypeError) {
                l_Report = false;
                break;
              }
            }

            if (l_Report) {
              make_diagnostic(DiagnosticsCode::AmbiguousCall,
                              p_NodeId);
            }
          } else if (symbols.has_function_with_name(
                         l_CalleeExpr.name.id)) {
            make_diagnostic(DiagnosticsCode::NoMatchingFunction,
                            p_NodeId);
          } else if (scopes.lookup(l_CalleeExpr.name.id).is_valid()) {
            make_diagnostic(DiagnosticsCode::NotCallable,
                            l_Expr.callee);
          } else {
            make_diagnostic(DiagnosticsCode::UnknownName,
                            l_Expr.callee);
          }
          l_TypeId = g_TypeError;
        } else {
          const FunctionSignature &l_Signature =
              symbols.get_function(l_FunctionId);
          l_TypeId = l_Signature.return_type;
          u32 i_Index = 0;
          for (const NodeId i_ArgNodeId :
               ast.get_children(l_Expr.arguments)) {
            coerce(i_ArgNodeId, l_Signature.parameters[i_Index++]);
          }
        }

        break;
      }
      case NodeKind::UnaryExpr: {
        const UnaryExpr l_Expr = l_Node.as<UnaryExpr>();
        const TypeId l_Operand = check_expression(l_Expr.operand);
        const UnaryOpEntry *l_Entry =
            find_unary_op(l_Expr.op, l_Operand);
        if (l_Entry != nullptr) {
          l_TypeId = l_Entry->result;
        } else {
          if (l_Operand != g_TypeError) {
            make_diagnostic(DiagnosticsCode::OperatorNotDefined,
                            p_NodeId);
          }

          l_TypeId = g_TypeError;
        }
        break;
      }
      case NodeKind::BinaryExpr: {
        const BinaryExpr l_Expr = l_Node.as<BinaryExpr>();
        TypeId l_Lhs = check_expression(l_Expr.lhs);
        TypeId l_Rhs = check_expression(l_Expr.rhs);
        if (l_Expr.op == BinaryOp::BoolAnd ||
            l_Expr.op == BinaryOp::BoolOr) {
          if (!is_condition(l_Lhs) || !is_condition(l_Rhs)) {
            l_TypeId = g_TypeError;
            make_diagnostic(DiagnosticsCode::OperatorNotDefined,
                            p_NodeId);
            break;
          }

          l_TypeId = g_TypeBool;
        } else {
          if (l_Lhs == g_TypeInt && l_Rhs == g_TypeFloat) {
            coerce(l_Expr.lhs, g_TypeFloat);
            l_Lhs = g_TypeFloat;
          } else if (l_Lhs == g_TypeFloat && l_Rhs == g_TypeInt) {
            coerce(l_Expr.rhs, g_TypeFloat);
            l_Rhs = g_TypeFloat;
          }
          const BinaryOpEntry *l_Entry =
              find_binary_op(l_Expr.op, l_Lhs, l_Rhs);
          if (l_Entry != nullptr) {
            l_TypeId = l_Entry->result;
          } else {
            if (l_Rhs != g_TypeError && l_Lhs != g_TypeError) {
              make_diagnostic(DiagnosticsCode::OperatorNotDefined,
                              p_NodeId);
            }

            l_TypeId = g_TypeError;
          }
        }
        break;
      }
      case NodeKind::IntLiteralExpr: {
        l_TypeId = g_TypeInt;
        const IntLiteralExpr l_Expr = l_Node.as<IntLiteralExpr>();
        const i64 l_Val = static_cast<i64>(l_Expr.value);
        if (l_Val > LOW_INT_MAX || l_Val < LOW_INT_MIN) {
          make_diagnostic(DiagnosticsCode::IntegerOutOfRange,
                          p_NodeId);
        }
        break;
      }
      case NodeKind::FloatLiteralExpr: {
        l_TypeId = g_TypeFloat;
        break;
      }
      case NodeKind::NameLiteralExpr: {
        l_TypeId = g_TypeName;
        break;
      }
      case NodeKind::BoolLiteralExpr: {
        l_TypeId = g_TypeBool;
        break;
      }
      case NodeKind::IdentifierExpr: {
        const IdentifierExpr l_Ident = l_Node.as<IdentifierExpr>();
        const SymbolId l_SymbolId = scopes.lookup(l_Ident.name.id);
        node_symbols[p_NodeId.index] = l_SymbolId;
        if (!l_SymbolId.is_valid()) {
          make_diagnostic(DiagnosticsCode::UnknownName, p_NodeId);
          l_TypeId = g_TypeError;
          break;
        }
        const Symbol &l_Symbol = symbols.get(l_SymbolId);
        l_TypeId = l_Symbol.type;
        break;
      }
      case NodeKind::MemberExpr: {
        const MemberExpr l_Expr = l_Node.as<MemberExpr>();
        const TypeId l_ObjectType = check_expression(l_Expr.object);

        if (l_ObjectType == g_TypeError) {
          l_TypeId = g_TypeError;
          break;
        }

        const TypeEntry &l_Entry = types.get(l_ObjectType);

        bool l_FoundField = false;
        for (const FieldEntry i_Field : l_Entry.fields) {
          if (i_Field.name == names.get_string(l_Expr.name.id)) {
            l_FoundField = true;

            node_field_offsets[p_NodeId.index] = i_Field.offset;

            l_TypeId = i_Field.type;
            break;
          }
        }
        if (!l_FoundField) {
          l_TypeId = g_TypeError;
          make_diagnostic(DiagnosticsCode::UnknownName, p_NodeId);
        }

        break;
      }
      case NodeKind::IfExpr: {
        const IfExpr l_Expr = l_Node.as<IfExpr>();
        scopes.push();

        if (l_Expr.condition.is_valid()) {
          const TypeId l_CondType =
              check_expression(l_Expr.condition);
          if (!is_condition(l_CondType)) {
            make_diagnostic(DiagnosticsCode::TypeMismatch,
                            l_Expr.condition);
          }
        }

        TypeId l_IfType = g_TypeVoid;

        if (l_Expr.block.is_valid()) {
          check_stmt_or_block(l_Expr.block);
          l_IfType = node_types[l_Expr.block.index];
        } else {
          l_IfType = g_TypeError;
        }

        if (l_Expr.else_block.is_valid()) {
          check_stmt_or_block(l_Expr.else_block);

          TypeId l_ElseType = node_types[l_Expr.else_block.index];

          if (l_IfType == g_TypeNever) {
            l_IfType = l_ElseType;
          } else if (l_IfType == g_TypeInt &&
                     l_ElseType == g_TypeFloat) {
            coerce(value_node(l_Expr.block), g_TypeFloat);
            l_IfType = g_TypeFloat;
          } else if (!coerce(value_node(l_Expr.else_block),
                             l_IfType)) {
            make_diagnostic(DiagnosticsCode::TypeMismatch,
                            l_Expr.else_block);
            l_IfType = g_TypeError;
          }

        } else if (l_IfType != g_TypeError) {
          l_IfType = g_TypeVoid;
        }

        scopes.pop();

        l_TypeId = l_IfType;
        break;
      }
      case NodeKind::ErrorNode:
        l_TypeId = g_TypeError;
        break;
      default:
        l_TypeId = g_TypeError;
        break;
      }

      node_types[p_NodeId.index] = l_TypeId;

      return l_TypeId;
    }

    void check_var_decl(const NodeId p_NodeId)
    {
      const Node &l_Node = ast.get(p_NodeId);
      const VarDecl l_Decl = l_Node.as<VarDecl>();

      const bool l_HasType = l_Decl.type.is_valid();
      const bool l_HasInitializer = l_Decl.initializer.is_valid();

      TypeId l_TypeId;
      if (l_HasType) {
        l_TypeId = resolve_type(l_Decl.type);

        if (l_TypeId == g_TypeVoid) {
          l_TypeId = g_TypeError;
          make_diagnostic(DiagnosticsCode::VoidValue, l_Decl.type);
        }
      }

      TypeId l_InitTypeId;
      if (l_HasInitializer) {
        l_InitTypeId = check_expression(l_Decl.initializer);

        if (l_InitTypeId == g_TypeVoid) {
          make_diagnostic(DiagnosticsCode::VoidValue,
                          l_Decl.initializer);
          l_InitTypeId = g_TypeError;
          node_types[l_Decl.initializer.index] = g_TypeError;
        }
      }

      Symbol l_Symbol;
      l_Symbol.kind = SymbolKind::Local;
      l_Symbol.is_mutable = l_Decl.kind == VarKind::Var;
      l_Symbol.declaration = p_NodeId;
      l_Symbol.name = l_Decl.name.id;

      if (l_HasType && l_HasInitializer) {
        if (!coerce(l_Decl.initializer, l_TypeId)) {
          make_diagnostic(DiagnosticsCode::TypeMismatch,
                          l_Decl.initializer);
        }
        l_Symbol.type = l_TypeId;
      } else if (l_HasType) {

        l_Symbol.type = l_TypeId;
        if (l_TypeId != g_TypeError) {
          const TypeEntry &l_TypeEntry = types.get(l_TypeId);
          if (!l_TypeEntry.has_default) {
            make_diagnostic(DiagnosticsCode::NoDefaultValue,
                            l_Decl.type);
          }
        }
      } else if (l_HasInitializer) {
        l_Symbol.type = l_InitTypeId;
      } else {
        l_Symbol.type = g_TypeError;
        make_diagnostic(DiagnosticsCode::CannotInferType, p_NodeId);
      }

      if (l_Decl.name.id.is_valid()) {
        const SymbolId l_SymbolId = symbols.add_symbol(l_Symbol);
        if (!scopes.declare(l_Decl.name.id, l_SymbolId)) {
          make_diagnostic(DiagnosticsCode::DuplicateName, p_NodeId);
        }

        node_symbols[p_NodeId.index] = l_SymbolId;
      }

      node_types[p_NodeId.index] = l_Symbol.type;
    }

    void check_while(const NodeId p_NodeId)
    {
      const Node &l_Node = ast.get(p_NodeId);

      const WhileStmt l_Stmt = l_Node.as<WhileStmt>();
      scopes.push();

      if (l_Stmt.condition.is_valid()) {
        const TypeId l_CondType = check_expression(l_Stmt.condition);
        if (!is_condition(l_CondType)) {
          make_diagnostic(DiagnosticsCode::TypeMismatch,
                          l_Stmt.condition);
        }
      }

      if (l_Stmt.block.is_valid()) {
        breakable_level++;
        continueable_level++;
        check_stmt_or_block(l_Stmt.block);
        breakable_level--;
        continueable_level--;
      }

      node_types[p_NodeId.index] = g_TypeVoid;
      scopes.pop();
    }

    void check_statement(const NodeId p_NodeId)
    {
      const Node &l_Node = ast.get(p_NodeId);

      switch (l_Node.kind()) {
      case NodeKind::VarDecl:
        check_var_decl(p_NodeId);
        break;
      case NodeKind::WhileStmt:
        check_while(p_NodeId);
        break;
      case NodeKind::BreakStmt:
        node_types[p_NodeId.index] = g_TypeNever;
        if (!breakable_level) {
          make_diagnostic(DiagnosticsCode::OutsideLoop, p_NodeId);
        }
        break;
      case NodeKind::ContinueStmt:
        if (!continueable_level) {
          make_diagnostic(DiagnosticsCode::OutsideLoop, p_NodeId);
        }
        node_types[p_NodeId.index] = g_TypeNever;
        break;
      case NodeKind::ReturnStmt: {
        const ReturnStmt l_Return = l_Node.as<ReturnStmt>();
        if (!current_function.is_valid()) {
          make_diagnostic(DiagnosticsCode::OutOfLineStatement,
                          p_NodeId);
          return;
        }
        const FunctionSignature &l_Signature =
            symbols.get_function(current_function);

        if (l_Return.value.is_valid()) {
          check_expression(l_Return.value);
          if (!coerce(l_Return.value, l_Signature.return_type)) {
            make_diagnostic(DiagnosticsCode::TypeMismatch,
                            l_Return.value);
          }
        } else {
          if (!is_assignable(g_TypeVoid, l_Signature.return_type)) {
            make_diagnostic(DiagnosticsCode::TypeMismatch, p_NodeId);
          }
        }
        node_types[p_NodeId.index] = g_TypeNever;
        break;
      }
      default:
        check_expression(p_NodeId);
        break;
      }
    }

    void check_block(const NodeId p_NodeId)
    {
      const Node &l_Node = ast.get(p_NodeId);
      const StmtBlock &l_Block = l_Node.as<StmtBlock>();

      scopes.push();

      Low::Util::Span<const NodeId> l_Statements =
          ast.get_children(l_Block.statements);

      TypeId l_TypeId;

      for (u32 i = 0; i < l_Statements.size(); ++i) {
        const NodeId i_NodeId = l_Statements[i];
        check_statement(i_NodeId);

        if (node_types[i_NodeId.index] == g_TypeNever) {
          l_TypeId = g_TypeNever;
        }

        if (!l_TypeId.is_valid() && i == l_Statements.size() - 1) {
          const Node &i_Node = ast.get(i_NodeId);
          if (i_Node.kind() != NodeKind::VarDecl) {
            l_TypeId = node_types[i_NodeId.index];
          }
        }
      }

      if (!l_TypeId.is_valid()) {
        l_TypeId = g_TypeVoid;
      }

      node_types[p_NodeId.index] = l_TypeId;

      scopes.pop();
    }

    void check_stmt_or_block(const NodeId p_NodeId)
    {
      const Node &l_Node = ast.get(p_NodeId);

      if (l_Node.kind() == NodeKind::StmtBlock) {
        check_block(p_NodeId);
      } else {
        check_statement(p_NodeId);
      }
    }

    void check_bodies()
    {
      const Node &l_Root = ast.get(ast.root);

      switch (l_Root.kind()) {
      case NodeKind::SourceFile: {
        const SourceFile &l_File = l_Root.as<SourceFile>();
        for (const NodeId i_Node : ast.get_children(l_File.items)) {
          if (ast.get(i_Node).kind() == NodeKind::FuncDecl) {
            check_function(i_Node);
          }
        }
        break;
      }
      case NodeKind::FuncDecl: {
        check_function(ast.root);
        break;
      }
      default:
        break;
      }
    }

    Diagnostic &
    make_diagnostic(const DiagnosticsCode p_Code, const u32 p_Start,
                    const u32 p_Length, const u32 p_Line,
                    const u32 p_Col,
                    const Severity p_Severity = Severity::Error)
    {
      Diagnostic l_Diagnostic;
      l_Diagnostic.reporter = DiagnosticReporter::TypeChecker;
      l_Diagnostic.line = p_Line;
      l_Diagnostic.col = p_Col;
      l_Diagnostic.severity = p_Severity;
      l_Diagnostic.code = p_Code;
      l_Diagnostic.start = p_Start;
      l_Diagnostic.length = p_Length;

      diagnostics.push_back(l_Diagnostic);

      return diagnostics.back();
    }

    Diagnostic &
    make_diagnostic(const DiagnosticsCode p_Code,
                    const NodeId p_NodeId,
                    const Severity p_Severity = Severity::Error)
    {
      const Node &l_Node = ast.get(p_NodeId);

      const LineCol l_LineCol = line_map.locate(l_Node.start);

      return make_diagnostic(p_Code, l_Node.start, l_Node.length,
                             l_LineCol.line, l_LineCol.col,
                             p_Severity);
    }
  };

  bool check(const Environment &p_Environment,
             const Low::Util::StringView p_Code, const Ast &p_Ast,
             NameTable &p_NameTable,
             Low::Util::List<Diagnostic> &p_Diagnostics,
             CheckResult &p_Result)
  {
    const u32 l_FirstNew = static_cast<u32>(p_Diagnostics.size());

    Checker l_Checker(p_Code, p_Ast, p_NameTable, p_Diagnostics);

    l_Checker.types = p_Environment.types;

    u32 l_Index = 0;
    for (const NativeEntry &i_Entry : p_Environment.functions) {
      FunctionSignature i_Signature;
      i_Signature.native = true;
      i_Signature.name = p_NameTable.insert(i_Entry.function.name);
      i_Signature.return_type = i_Entry.return_type;
      i_Signature.target_index = l_Index++;

      for (const TypeId i_Param : i_Entry.parameters) {
        i_Signature.parameters.push_back(i_Param);
      }

      l_Checker.symbols.add_function(i_Signature);
    }

    l_Checker.collect_signatures();
    l_Checker.check_bodies();

    p_Result.types = std::move(l_Checker.types);
    p_Result.symbols = std::move(l_Checker.symbols);
    p_Result.node_types = std::move(l_Checker.node_types);
    p_Result.node_symbols = std::move(l_Checker.node_symbols);
    p_Result.node_functions = std::move(l_Checker.node_functions);
    p_Result.node_conversions = std::move(l_Checker.node_conversions);
    p_Result.node_field_offsets =
        std::move(l_Checker.node_field_offsets);

    for (u32 i = l_FirstNew; i < p_Diagnostics.size(); ++i) {
      if (p_Diagnostics[i].severity == Severity::Error) {
        return false;
      }
    }

    return true;
  }

  u32 CheckResult::slots_of(const TypeId p_Type) const
  {
    return types.get(p_Type).slots;
  }

} // namespace Lode