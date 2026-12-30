#pragma once

#include "LowUtilContainers.h"

#include "LowMath.h"

#include "LodeNameTable.h"
#include "LowUtilAssert.h"

#include <type_traits>
#include <variant>

namespace Lode {
  struct NodeId
  {
    static constexpr u32 INVALID = 0xFFFFFFFF;

    u32 index = INVALID;

    bool is_valid() const
    {
      return index != INVALID;
    }

    bool operator==(const NodeId &p_Other) const
    {
      return index == p_Other.index;
    }

    bool operator!=(const NodeId &p_Other) const
    {
      return index != p_Other.index;
    }
  };

  enum class OperatorKind : u8
  {
    Assign,
    Binary
  };

  enum class BinaryOp : u8
  {
    Add,
    Sub,
    Mul,
    Div,
    Equals,
    NotEquals,
    Less,
    LessEqual,
    Greater,
    GreaterEqual,
    BoolOr,
    BoolAnd,
  };

  enum class UnaryOp : u8
  {
    Neg,
    Not
  };

  enum class AssignOp : u8
  {
    Assign,
    Add,
    Sub,
    Mul,
    Div
  };

  enum class VarKind : u8
  {
    Val,
    Var,
    Const
  };

  struct Name
  {
    NameId id;
    u32 start = 0;
    u32 length = 0;
  };

  struct Children
  {
    u32 start = 0;
    u32 length = 0;
  };

  struct StmtBlock
  {
    Children statements;
  };

  struct FuncParamDecl
  {
    Name name;
    NodeId type;
    NodeId default_value;
  };

  struct FuncDecl
  {
    Name name;
    Children parameters;
    NodeId return_type;
    NodeId body;
  };

  struct SourceFile
  {
    Children items;
  };

  struct TypeRef
  {
    Name name;
  };

  struct VarDecl
  {
    Name name;
    NodeId type;
    NodeId initializer;
    VarKind kind = VarKind::Val;
  };

  struct ReturnStmt
  {
    NodeId value;
  };

  struct FloatLiteralExpr
  {
    float value = 0.0f;
  };

  struct IntLiteralExpr
  {
    u64 value = 0;
  };

  struct NameLiteralExpr
  {
    u32 index;
  };

  struct BoolLiteralExpr
  {
    bool value = false;
  };

  struct IdentifierExpr
  {
    Name name;
  };

  struct MemberExpr
  {
    NodeId object;
    Name name;
  };

  struct UnaryExpr
  {
    UnaryOp op = UnaryOp::Neg;
    NodeId operand;
  };

  struct BinaryExpr
  {
    BinaryOp op = BinaryOp::Add;
    NodeId lhs;
    NodeId rhs;
  };

  struct IncExpr
  {
    bool dec = false;
    bool prefix = false;
    NodeId operand;
  };

  struct AssignExpr
  {
    AssignOp op = AssignOp::Assign;
    NodeId target;
    NodeId value;
  };

  struct CallExpr
  {
    NodeId callee;
    Children arguments;
  };

  struct IfExpr
  {
    NodeId condition;
    NodeId block;
    NodeId else_block;
  };

  struct WhileStmt
  {
    NodeId condition;
    NodeId block;
  };

  struct BreakStmt
  {};
  struct ContinueStmt
  {};

  struct ErrorNode
  {};

  enum class NodeKind : u8
  {
    StmtBlock,
    FuncParamDecl,
    FuncDecl,
    SourceFile,
    TypeRef,
    VarDecl,
    ReturnStmt,
    IntLiteralExpr,
    IdentifierExpr,
    UnaryExpr,
    BinaryExpr,
    CallExpr,
    ErrorNode,
    BoolLiteralExpr,
    IfExpr,
    WhileStmt,
    AssignExpr,
    IncExpr,
    BreakStmt,
    ContinueStmt,
    FloatLiteralExpr,
    NameLiteralExpr,
    MemberExpr,
    Count
  };

  using NodeDetail =
      std::variant<StmtBlock, FuncParamDecl, FuncDecl, SourceFile,
                   TypeRef, VarDecl, ReturnStmt, IntLiteralExpr,
                   IdentifierExpr, UnaryExpr, BinaryExpr, CallExpr,
                   ErrorNode, BoolLiteralExpr, IfExpr, WhileStmt,
                   AssignExpr, IncExpr, BreakStmt, ContinueStmt,
                   FloatLiteralExpr, NameLiteralExpr, MemberExpr>;

  template <NodeKind TKind>
  using NodeDetailAt =
      std::variant_alternative_t<static_cast<size_t>(TKind),
                                 NodeDetail>;

  static_assert(std::variant_size_v<NodeDetail> ==
                static_cast<size_t>(NodeKind::Count));
  static_assert(
      std::is_same_v<NodeDetailAt<NodeKind::StmtBlock>, StmtBlock>);
  static_assert(std::is_same_v<NodeDetailAt<NodeKind::FuncParamDecl>,
                               FuncParamDecl>);
  static_assert(
      std::is_same_v<NodeDetailAt<NodeKind::FuncDecl>, FuncDecl>);
  static_assert(
      std::is_same_v<NodeDetailAt<NodeKind::SourceFile>, SourceFile>);
  static_assert(
      std::is_same_v<NodeDetailAt<NodeKind::TypeRef>, TypeRef>);
  static_assert(
      std::is_same_v<NodeDetailAt<NodeKind::VarDecl>, VarDecl>);
  static_assert(
      std::is_same_v<NodeDetailAt<NodeKind::ReturnStmt>, ReturnStmt>);
  static_assert(std::is_same_v<NodeDetailAt<NodeKind::IntLiteralExpr>,
                               IntLiteralExpr>);
  static_assert(std::is_same_v<NodeDetailAt<NodeKind::IdentifierExpr>,
                               IdentifierExpr>);
  static_assert(
      std::is_same_v<NodeDetailAt<NodeKind::UnaryExpr>, UnaryExpr>);
  static_assert(
      std::is_same_v<NodeDetailAt<NodeKind::BinaryExpr>, BinaryExpr>);
  static_assert(
      std::is_same_v<NodeDetailAt<NodeKind::CallExpr>, CallExpr>);
  static_assert(
      std::is_same_v<NodeDetailAt<NodeKind::ErrorNode>, ErrorNode>);
  static_assert(
      std::is_same_v<NodeDetailAt<NodeKind::BoolLiteralExpr>,
                     BoolLiteralExpr>);
  static_assert(
      std::is_same_v<NodeDetailAt<NodeKind::AssignExpr>, AssignExpr>);
  static_assert(
      std::is_same_v<NodeDetailAt<NodeKind::FloatLiteralExpr>,
                     FloatLiteralExpr>);

  struct Node
  {
    u32 start = 0;
    u32 length = 0;

    NodeDetail detail;

    NodeKind kind() const
    {
      return static_cast<NodeKind>(detail.index());
    }

    u32 end() const
    {
      return start + length;
    }

    template <typename T> const T &as() const
    {
      const T *l_Detail = std::get_if<T>(&detail);
      _LOW_ASSERT(l_Detail);
      return *l_Detail;
    }

    template <typename T> T &as()
    {
      T *l_Detail = std::get_if<T>(&detail);
      _LOW_ASSERT(l_Detail);
      return *l_Detail;
    }
  };

  struct Ast
  {
    Low::Util::List<Node> nodes;
    Low::Util::List<NodeId> children;
    NodeId root;

    template <typename T>
    NodeId add(const u32 p_Start, const u32 p_Length,
               const T &p_Detail)
    {
      Node l_Node;
      l_Node.start = p_Start;
      l_Node.length = p_Length;
      l_Node.detail = p_Detail;

      nodes.push_back(l_Node);

      NodeId l_Id;
      l_Id.index = static_cast<u32>(nodes.size() - 1);
      return l_Id;
    }

    Children add_children(const NodeId *p_Ids, const u32 p_Count)
    {
      Children l_Children;
      l_Children.start = static_cast<u32>(children.size());
      l_Children.length = p_Count;

      for (u32 i = 0; i < p_Count; ++i) {
        children.push_back(p_Ids[i]);
      }

      return l_Children;
    }

    const Node &get(const NodeId p_Id) const
    {
      _LOW_ASSERT(p_Id.is_valid() && p_Id.index < nodes.size());
      return nodes[p_Id.index];
    }

    Node &get(const NodeId p_Id)
    {
      _LOW_ASSERT(p_Id.is_valid() && p_Id.index < nodes.size());
      return nodes[p_Id.index];
    }

    Low::Util::Span<const NodeId>
    get_children(const Children p_Children) const
    {
      _LOW_ASSERT(p_Children.start + p_Children.length <=
                  children.size());
      return Low::Util::Span<const NodeId>(
          children.data() + p_Children.start, p_Children.length);
    }

    NodeId member_base(NodeId p_Id) const
    {
      while (get(p_Id).kind() == NodeKind::MemberExpr) {
        p_Id = get(p_Id).as<MemberExpr>().object;
      }
      return p_Id;
    }
  };
} // namespace Lode