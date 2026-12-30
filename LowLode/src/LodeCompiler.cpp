#include "LodeCompiler.h"

#include "LodeAst.h"
#include "LodeChecker.h"
#include "LodeChunk.h"
#include "LodeDiagnostics.h"
#include "LodeEnvironment.h"
#include "LodeLineMap.h"
#include "LodeOpCodes.h"
#include "LodeOperators.h"
#include "LodeScopes.h"
#include "LodeTypes.h"
#include "LodeVm.h"
#include "LowMath.h"
#include "LowUtilAssert.h"
#include "LowUtilContainers.h"

namespace Lode {

  struct Compiler
  {
    const Ast &ast;
    const CheckResult &check;
    Vm &vm;
    Low::Util::List<Diagnostic> &diagnostics;
    LineMap line_map;

    u32 first_chunk = 0;
    u32 first_native = 0;

    int pending_temporaries = 0;

    ChunkBuilder builder;
    Low::Util::List<u32> symbol_slots; // indexed by SymbolId.index
    u32 next_slot = 0;

    Low::Util::List<LabelId> break_labels;
    Low::Util::List<LabelId> continue_labels;

    Low::Util::List<int> pending_temps_stack;

    Compiler(const Low::Util::StringView p_Code, const Ast &p_Ast,
             const CheckResult &p_Check, Vm &p_Vm,
             Low::Util::List<Diagnostic> &p_Diagnostics)
        : ast(p_Ast), check(p_Check), vm(p_Vm),
          diagnostics(p_Diagnostics), line_map(p_Code),
          first_chunk(static_cast<u32>(p_Vm.chunks.size())),
          first_native(static_cast<u32>(p_Vm.natives.size()))
    {
    }

    void emit_load(const u32 p_Slot, const u32 p_Count,
                   const NodeId p_NodeId)
    {
      if (p_Count == 1) {
        emit(Op::LoadLocal, p_NodeId);
        builder.emit_operand_u16(static_cast<u16>(p_Slot));
      } else {
        emit(Op::LoadLocalMulti, p_NodeId);
        builder.emit_operand_u16(static_cast<u16>(p_Slot));
        builder.emit_operand_u16(static_cast<u16>(p_Count));
      }
    }
    void emit_store(const u32 p_Slot, const u32 p_Count,
                    const NodeId p_NodeId)
    {
      if (p_Count == 1) {
        emit(Op::StoreLocal, p_NodeId);
        builder.emit_operand_u16(static_cast<u16>(p_Slot));
      } else {
        emit(Op::StoreLocalMulti, p_NodeId);
        builder.emit_operand_u16(static_cast<u16>(p_Slot));
        builder.emit_operand_u16(static_cast<u16>(p_Count));
      }
    }

    TypeId final_type(const NodeId p_NodeId)
    {
      const TypeId l_Conversion =
          check.node_conversions[p_NodeId.index];
      return l_Conversion.is_valid()
                 ? l_Conversion
                 : check.node_types[p_NodeId.index];
    }

    u32 slots_of(const TypeId p_Type)
    {
      return check.slots_of(p_Type);
    }

    u32 slots_of(const NodeId p_NodeId)
    {
      return check.slots_of(check.node_types[p_NodeId.index]);
    }

    u32 field_offset(NodeId p_Id) const
    {
      u32 l_Offset = 0;
      while (ast.get(p_Id).kind() == NodeKind::MemberExpr) {
        l_Offset += check.node_field_offsets[p_Id.index];
        p_Id = ast.get(p_Id).as<MemberExpr>().object;
      }
      return l_Offset;
    }

    void emit(const Op p_Op, const NodeId p_NodeId)
    {
      const LineCol l_LineCol =
          line_map.locate(ast.get(p_NodeId).start);

      builder.emit_op(p_Op, l_LineCol.line, l_LineCol.col);
    }

    void compile_all()
    {
      const Node &l_Root = ast.get(ast.root);

      switch (l_Root.kind()) {
      case NodeKind::SourceFile: {
        const SourceFile &l_File = l_Root.as<SourceFile>();
        for (const NodeId i_Node : ast.get_children(l_File.items)) {
          if (ast.get(i_Node).kind() == NodeKind::FuncDecl) {
            compile_function(i_Node);
          } else {
            make_diagnostic(DiagnosticsCode::Unsupported, i_Node);
          }
        }
        break;
      }
      case NodeKind::FuncDecl: {
        compile_function(ast.root);
        break;
      }
      default:
        make_diagnostic(DiagnosticsCode::Unsupported, ast.root);
        break;
      }
    }

    void set_slot(const SymbolId p_SymbolId, const u32 p_Slot)
    {
      if (p_SymbolId.index >= symbol_slots.size()) {
        symbol_slots.resize(p_SymbolId.index + 1);
      }
      symbol_slots[p_SymbolId.index] = p_Slot;
    }

    u32 slot_of(const SymbolId p_SymbolId)
    {
      _LOW_ASSERT(p_SymbolId.index < symbol_slots.size());
      return symbol_slots[p_SymbolId.index];
    }

    u32 target_slot(const NodeId p_Target)
    {
      const NodeId l_Base = ast.member_base(p_Target);
      return slot_of(check.node_symbols[l_Base.index]) +
             field_offset(p_Target);
    }

    void compile_function(const NodeId p_NodeId)
    {
      // Resetting
      builder = ChunkBuilder();
      symbol_slots.clear();
      next_slot = 0;

      const Node &l_Node = ast.get(p_NodeId);
      const FuncDecl &l_Decl = l_Node.as<FuncDecl>();

      for (const NodeId i_ParamNodeId :
           ast.get_children(l_Decl.parameters)) {
        builder.add_parameter(
            slots_of(check.node_types[i_ParamNodeId.index]));
        const SymbolId i_SymbolId =
            check.node_symbols[i_ParamNodeId.index];
        set_slot(i_SymbolId, next_slot);
        next_slot += slots_of(check.node_types[i_ParamNodeId.index]);
      }

      const FunctionSignature &l_Signature =
          check.symbols.get_function(
              check.node_functions[p_NodeId.index]);

      if (l_Signature.return_type != g_TypeVoid) {
        builder.add_return(slots_of(l_Signature.return_type));
      }

      if (l_Decl.body.is_valid()) {
        compile_block(l_Decl.body);
      }

      emit(Op::Return, p_NodeId);

      _LOW_ASSERT(l_Signature.target_index ==
                  vm.chunks.size() - first_chunk);
      vm.chunks.push_back(builder.build());
    }

    void compile_body(const NodeId p_NodeId, const bool p_KeepValue)
    {
      const Node &l_Node = ast.get(p_NodeId);
      NodeId l_Last;

      if (l_Node.kind() == NodeKind::StmtBlock) {
        const StmtBlock &l_Block = l_Node.as<StmtBlock>();
        Low::Util::Span<const NodeId> l_Statements =
            ast.get_children(l_Block.statements);

        for (u32 i = 0; i + 1 < l_Statements.size(); ++i) {
          compile_statement(l_Statements[i]);
        }

        if (!l_Statements.empty()) {
          l_Last = l_Statements[l_Statements.size() - 1];
        }

      } else {
        l_Last = p_NodeId;
      }

      bool l_Statement = true;

      if (p_KeepValue && l_Last.is_valid()) {
        const Node &l_LastNode = ast.get(l_Last);
        if (l_LastNode.kind() != NodeKind::VarDecl &&
            check.node_types[l_Last.index] != g_TypeVoid &&
            check.node_types[l_Last.index] != g_TypeNever) {
          l_Statement = false;
          compile_expression(l_Last);
        }
      }

      if (l_Statement && l_Last.is_valid()) {
        compile_statement(l_Last);
      }
    }

    void compile_block(const NodeId p_NodeId)
    {
      const Node &l_Node = ast.get(p_NodeId);
      const StmtBlock &l_Block = l_Node.as<StmtBlock>();

      for (const NodeId i_NodeId :
           ast.get_children(l_Block.statements)) {
        compile_statement(i_NodeId);
      }
    }

    void compile_statement(const NodeId p_NodeId)
    {
      const Node &l_Node = ast.get(p_NodeId);

      switch (l_Node.kind()) {
      case NodeKind::ReturnStmt: {
        const ReturnStmt &l_Return = l_Node.as<ReturnStmt>();
        if (l_Return.value.is_valid()) {
          compile_expression(l_Return.value);
        }
        emit(Op::Return, p_NodeId);
        break;
      }
      case NodeKind::VarDecl: {
        const VarDecl &l_Decl = l_Node.as<VarDecl>();

        if (l_Decl.initializer.is_valid()) {
          compile_expression(l_Decl.initializer);
        } else {
          const u16 l_Constant =
              builder.add_constant(static_cast<u64>(0));
          for (u32 i = 0; i < slots_of(p_NodeId); ++i) {
            emit(Op::PushConst, p_NodeId);
            builder.emit_operand_u16(l_Constant);
          }
        }

        builder.add_local(slots_of(check.node_types[p_NodeId.index]));

        const u32 l_Slot = next_slot;
        const u32 l_SlotCount = slots_of(p_NodeId);
        next_slot += l_SlotCount;
        set_slot(check.node_symbols[p_NodeId.index], l_Slot);

        emit_store(l_Slot, l_SlotCount, p_NodeId);
      } break;
      case NodeKind::WhileStmt: {
        compile_while(p_NodeId);
        break;
      }
      case NodeKind::AssignExpr: {
        compile_assign(p_NodeId, false);
        break;
      }
      case NodeKind::IncExpr: {
        compile_inc(p_NodeId, false);
        break;
      }
      case NodeKind::BreakStmt: {
        _LOW_ASSERT(!break_labels.empty());
        _LOW_ASSERT(!pending_temps_stack.empty());
        for (int i = pending_temps_stack.back();
             i < pending_temporaries; ++i) {
          emit(Op::Pop, p_NodeId);
        }
        emit(Op::Jump, p_NodeId);
        builder.emit_label_offset(break_labels.back());
        break;
      }
      case NodeKind::ContinueStmt: {
        _LOW_ASSERT(!continue_labels.empty());
        _LOW_ASSERT(!pending_temps_stack.empty());
        for (int i = pending_temps_stack.back();
             i < pending_temporaries; ++i) {
          emit(Op::Pop, p_NodeId);
        }
        emit(Op::Jump, p_NodeId);
        builder.emit_label_offset(continue_labels.back());
        break;
      }
      default: {
        compile_expression(p_NodeId);
        for (u32 i = 0;
             i < slots_of(check.node_types[p_NodeId.index]); ++i) {
          emit(Op::Pop, p_NodeId);
        }
        break;
      }
      }
    }

    void compile_while(const NodeId p_NodeId)
    {
      const Node &l_Node = ast.get(p_NodeId);
      const WhileStmt &l_Stmt = l_Node.as<WhileStmt>();

      const LabelId l_StartLabel = builder.create_label();
      const LabelId l_EndLabel = builder.create_label();

      builder.insert_label(l_StartLabel);

      compile_expression(l_Stmt.condition);
      emit(Op::JumpZero, p_NodeId);
      builder.emit_label_offset(l_EndLabel);

      continue_labels.push_back(l_StartLabel);
      break_labels.push_back(l_EndLabel);

      pending_temps_stack.push_back(pending_temporaries);

      compile_body(l_Stmt.block, false);
      emit(Op::Jump, p_NodeId);
      builder.emit_label_offset(l_StartLabel);

      builder.insert_label(l_EndLabel);

      continue_labels.pop_back();
      break_labels.pop_back();

      pending_temps_stack.pop_back();
    }

    void compile_if(const NodeId p_NodeId)
    {
      const Node &l_Node = ast.get(p_NodeId);
      const IfExpr &l_Expr = l_Node.as<IfExpr>();

      const bool l_Keep =
          check.node_types[p_NodeId.index] != g_TypeVoid &&
          check.node_types[p_NodeId.index] != g_TypeNever;

      const LabelId l_ElseLabel = builder.create_label();

      compile_expression(l_Expr.condition);
      emit(Op::JumpZero, p_NodeId);
      builder.emit_label_offset(l_ElseLabel);

      compile_body(l_Expr.block, l_Keep);

      if (l_Expr.else_block.is_valid()) {
        const LabelId l_EndLabel = builder.create_label();
        emit(Op::Jump, l_Expr.else_block);
        builder.emit_label_offset(l_EndLabel);
        builder.insert_label(l_ElseLabel);
        compile_body(l_Expr.else_block, l_Keep);
        builder.insert_label(l_EndLabel);
      } else {
        builder.insert_label(l_ElseLabel);
      }
    }

    void compile_inc(const NodeId p_NodeId, const bool p_Keep)
    {
      const Node &l_Node = ast.get(p_NodeId);
      const IncExpr &l_Expr = l_Node.as<IncExpr>();

      const u16 l_LocalSlot =
          static_cast<u16>(target_slot(l_Expr.operand));

      if (p_Keep && !l_Expr.prefix) {
        emit(Op::LoadLocal, l_Expr.operand);
        builder.emit_operand_u16(l_LocalSlot);
      }

      emit(Op::LoadLocal, l_Expr.operand);
      builder.emit_operand_u16(l_LocalSlot);

      const TypeId l_OperandType =
          check.node_types[l_Expr.operand.index];

      if (l_OperandType == g_TypeInt) {
        const u16 l_Constant =
            builder.add_constant(static_cast<u64>(1));
        emit(Op::PushConst, p_NodeId);
        builder.emit_operand_u16(l_Constant);

        if (l_Expr.dec) {
          emit(Op::SubInt, p_NodeId);
        } else {
          emit(Op::AddInt, p_NodeId);
        }
      } else if (l_OperandType == g_TypeFloat) {
        const u16 l_Constant =
            builder.add_constant(float_to_slot(1.0f));
        emit(Op::PushConst, p_NodeId);
        builder.emit_operand_u16(l_Constant);

        if (l_Expr.dec) {
          emit(Op::SubFloat, p_NodeId);
        } else {
          emit(Op::AddFloat, p_NodeId);
        }

      } else {
        _LOW_ASSERT(false);
      }

      emit(Op::StoreLocal, l_Expr.operand);
      builder.emit_operand_u16(l_LocalSlot);

      if (p_Keep && l_Expr.prefix) {
        emit(Op::LoadLocal, l_Expr.operand);
        builder.emit_operand_u16(l_LocalSlot);
      }
    }

    void compile_assign(const NodeId p_NodeId, const bool p_Keep)
    {
      const Node &l_Node = ast.get(p_NodeId);
      const AssignExpr &l_Expr = l_Node.as<AssignExpr>();

      const bool l_IsCompound = l_Expr.op != AssignOp::Assign;

      const u16 l_LocalSlot =
          static_cast<u16>(target_slot(l_Expr.target));

      const u32 l_SlotCount = slots_of(l_Expr.target);

      if (l_IsCompound) {
        emit_load(l_LocalSlot, l_SlotCount, l_Expr.target);
        pending_temporaries += l_SlotCount;
      }

      compile_expression(l_Expr.value);

      if (l_IsCompound) {
        pending_temporaries -= l_SlotCount;

        const BinaryOp l_BinaryOp = to_binary_op(l_Expr.op);
        const BinaryOpEntry *l_Entry = find_binary_op(
            l_BinaryOp, check.node_types[l_Expr.target.index],
            final_type(l_Expr.value));
        emit(l_Entry->instruction, p_NodeId);
      }

      emit_store(l_LocalSlot, l_SlotCount, l_Expr.target);

      if (p_Keep) {
        emit_load(l_LocalSlot, l_SlotCount, l_Expr.target);
      }
    }

    void compile_expression(const NodeId p_NodeId)
    {
      compile_expression_value(p_NodeId);

      const TypeId l_Target = check.node_conversions[p_NodeId.index];
      if (!l_Target.is_valid()) {
        return;
      }

      switch (find_conversion(check.node_types[p_NodeId.index],
                              l_Target)) {
      case Conversion::IntToFloat:
        emit(Op::IntToFloat, p_NodeId);
        break;
      case Conversion::None:
      case Conversion::Identity:
        _LOW_ASSERT(false);
        break;
      }
    }

    void compile_expression_value(const NodeId p_NodeId)
    {
      const Node &l_Node = ast.get(p_NodeId);

      switch (l_Node.kind()) {
      case NodeKind::AssignExpr: {
        compile_assign(p_NodeId, true);
        break;
      }
      case NodeKind::IncExpr: {
        compile_inc(p_NodeId, true);
        break;
      }
      case NodeKind::IntLiteralExpr: {
        const IntLiteralExpr l_Expr = l_Node.as<IntLiteralExpr>();
        const u16 l_Constant =
            builder.add_constant(static_cast<u64>(l_Expr.value));
        emit(Op::PushConst, p_NodeId);
        builder.emit_operand_u16(l_Constant);
        break;
      }
      case NodeKind::NameLiteralExpr: {
        const NameLiteralExpr l_Expr = l_Node.as<NameLiteralExpr>();
        const u16 l_Constant =
            builder.add_constant(static_cast<u64>(l_Expr.index));
        emit(Op::PushConst, p_NodeId);
        builder.emit_operand_u16(l_Constant);
        break;
      }
      case NodeKind::FloatLiteralExpr: {
        const FloatLiteralExpr l_Expr = l_Node.as<FloatLiteralExpr>();
        const u16 l_Constant =
            builder.add_constant(float_to_slot(l_Expr.value));
        emit(Op::PushConst, p_NodeId);
        builder.emit_operand_u16(l_Constant);
        break;
      }
      case NodeKind::BoolLiteralExpr: {
        const BoolLiteralExpr l_Expr = l_Node.as<BoolLiteralExpr>();
        const u16 l_Constant =
            builder.add_constant(static_cast<u64>(l_Expr.value));
        emit(Op::PushConst, p_NodeId);
        builder.emit_operand_u16(l_Constant);
        break;
      }
      case NodeKind::IdentifierExpr: {
        const u32 l_SlotCount = slots_of(p_NodeId);
        emit_load(slot_of(check.node_symbols[p_NodeId.index]),
                  l_SlotCount, p_NodeId);
        break;
      }
      case NodeKind::MemberExpr: {
        NodeId l_Base = p_NodeId;
        u32 l_Offset = 0;
        while (ast.get(l_Base).kind() == NodeKind::MemberExpr) {
          l_Offset += check.node_field_offsets[l_Base.index];
          l_Base = ast.get(l_Base).as<MemberExpr>().object;
        }

        if (ast.get(l_Base).kind() == NodeKind::IdentifierExpr) {
          const u32 l_Slot =
              slot_of(check.node_symbols[l_Base.index]);
          emit_load(l_Slot + l_Offset, slots_of(p_NodeId), p_NodeId);
        } else {
          compile_expression(l_Base);

          emit(Op::Extract, p_NodeId);
          builder.emit_operand_u16(
              static_cast<u16>(slots_of(l_Base)));
          builder.emit_operand_u16(static_cast<u16>(l_Offset));
          builder.emit_operand_u16(
              static_cast<u16>(slots_of(p_NodeId)));
        }
        break;
      }
      case NodeKind::UnaryExpr: {
        const UnaryExpr l_Expr = l_Node.as<UnaryExpr>();
        compile_expression(l_Expr.operand);
        const UnaryOpEntry *l_Entry = find_unary_op(
            l_Expr.op, check.node_types[l_Expr.operand.index]);
        _LOW_ASSERT(l_Entry);

        emit(l_Entry->instruction, p_NodeId);
        break;
      }
      case NodeKind::BinaryExpr: {
        const BinaryExpr l_Expr = l_Node.as<BinaryExpr>();

        if (l_Expr.op == BinaryOp::BoolOr) {
          const LabelId l_After = builder.create_label();
          const LabelId l_Rhs = builder.create_label();
          compile_expression(l_Expr.lhs);
          emit(Op::JumpZero, p_NodeId);
          builder.emit_label_offset(l_Rhs);

          const u16 l_Constant =
              builder.add_constant(static_cast<u64>(1));
          emit(Op::PushConst, p_NodeId);
          builder.emit_operand_u16(l_Constant);

          emit(Op::Jump, p_NodeId);
          builder.emit_label_offset(l_After);

          builder.insert_label(l_Rhs);

          compile_expression(l_Expr.rhs);

          emit(Op::Not, p_NodeId);
          emit(Op::Not, p_NodeId);
          builder.insert_label(l_After);
        } else if (l_Expr.op == BinaryOp::BoolAnd) {
          const LabelId l_After = builder.create_label();
          const LabelId l_Rhs = builder.create_label();
          compile_expression(l_Expr.lhs);
          emit(Op::JumpZero, p_NodeId);
          builder.emit_label_offset(l_Rhs);
          compile_expression(l_Expr.rhs);

          emit(Op::Not, p_NodeId);
          emit(Op::Not, p_NodeId);

          emit(Op::Jump, p_NodeId);
          builder.emit_label_offset(l_After);
          builder.insert_label(l_Rhs);

          const u16 l_Constant =
              builder.add_constant(static_cast<u64>(0));
          emit(Op::PushConst, p_NodeId);
          builder.emit_operand_u16(l_Constant);

          builder.insert_label(l_After);
        } else {
          compile_expression(l_Expr.lhs);
          pending_temporaries += slots_of(final_type(l_Expr.lhs));
          compile_expression(l_Expr.rhs);
          pending_temporaries -= slots_of(final_type(l_Expr.lhs));

          const BinaryOpEntry *l_Entry =
              find_binary_op(l_Expr.op, final_type(l_Expr.lhs),
                             final_type(l_Expr.rhs));
          _LOW_ASSERT(l_Entry);

          emit(l_Entry->instruction, p_NodeId);
        }
        break;
      }
      case NodeKind::CallExpr: {
        const CallExpr l_Expr = l_Node.as<CallExpr>();
        for (const NodeId i_Arg :
             ast.get_children(l_Expr.arguments)) {
          compile_expression(i_Arg);
          pending_temporaries += slots_of(final_type(i_Arg));
        }

        for (const NodeId i_Arg :
             ast.get_children(l_Expr.arguments)) {
          pending_temporaries -= slots_of(final_type(i_Arg));
        }

        const FunctionId l_FunctionId =
            check.node_functions[p_NodeId.index];

        if (l_FunctionId.is_valid()) {

          const FunctionSignature &l_Signature =
              check.symbols.get_function(l_FunctionId);

          if (l_Signature.native) {
            emit(Op::NativeCall, p_NodeId);
            builder.emit_operand_u16(static_cast<u16>(
                first_native + l_Signature.target_index));
          } else {
            _LOW_ASSERT(first_chunk + l_Signature.target_index <
                        LOW_UINT16_MAX);
            emit(Op::Call, p_NodeId);
            builder.emit_operand_u16(static_cast<u16>(
                first_chunk + l_Signature.target_index));
          }
        } else {
          // Cast
          const CastEntry *l_Entry = find_cast(
              check.node_types
                  [ast.get_children(l_Expr.arguments).back().index],
              check.node_types[p_NodeId.index]);

          _LOW_ASSERT(l_Entry);

          if (l_Entry->has_instruction) {
            emit(l_Entry->instruction, p_NodeId);
          }
        }
        break;
      }
      case NodeKind::IfExpr: {
        compile_if(p_NodeId);
        break;
      }
      default:
        LOW_ASSERT(false, "Unsupported expression");
        break;
      }
    }

    Diagnostic &make_diagnostic(const DiagnosticsCode p_Code,
                                const NodeId p_NodeId)
    {
      const Node &l_Node = ast.get(p_NodeId);
      const LineCol l_LineCol = line_map.locate(l_Node.start);

      Diagnostic l_Diagnostic;
      l_Diagnostic.reporter = DiagnosticReporter::Codegen;
      l_Diagnostic.severity = Severity::Error;
      l_Diagnostic.code = p_Code;
      l_Diagnostic.start = l_Node.start;
      l_Diagnostic.length = l_Node.length;
      l_Diagnostic.line = l_LineCol.line;
      l_Diagnostic.col = l_LineCol.col;

      diagnostics.push_back(l_Diagnostic);

      return diagnostics.back();
    }
  };

  bool compile(const Environment &p_Environment,
               const Low::Util::StringView p_Code, const Ast &p_Ast,
               const CheckResult &p_Check, Vm &p_Vm,
               Low::Util::List<Diagnostic> &p_Diagnostics,
               CompileResult &p_Result)
  {
    const u32 l_FirstNew = static_cast<u32>(p_Diagnostics.size());

    Compiler l_Compiler(p_Code, p_Ast, p_Check, p_Vm, p_Diagnostics);

    for (const NativeEntry &i_Entry : p_Environment.functions) {
      p_Vm.natives.push_back(i_Entry.function);
    }

    l_Compiler.compile_all();

    p_Result.first_chunk = l_Compiler.first_chunk;

    for (u32 i = l_FirstNew; i < p_Diagnostics.size(); ++i) {
      if (p_Diagnostics[i].severity == Severity::Error) {
        return false;
      }
    }

    return true;
  }
} // namespace Lode
