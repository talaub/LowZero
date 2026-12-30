#include "LodeChunk.h"
#include "LowMath.h"

#include "LowUtilAssert.h"
#include "LowUtilString.h"

namespace Lode {

  ChunkBuilder &
  ChunkBuilder::add_parameter_by_bytes(const u32 p_ByteCount)
  {
    u32 l_SlotCount = p_ByteCount / static_cast<u32>(sizeof(u64));
    if (p_ByteCount % static_cast<u32>(sizeof(u64))) {
      l_SlotCount++;
    }
    return add_parameter(l_SlotCount);
  }
  ChunkBuilder &ChunkBuilder::add_parameter(const u32 p_SlotCount)
  {
    m_Chunk.param_slots += p_SlotCount;
    m_Chunk.local_slots += p_SlotCount;
    return *this;
  }

  ChunkBuilder &
  ChunkBuilder::add_return_by_bytes(const u32 p_ByteCount)
  {
    u32 l_SlotCount = p_ByteCount / static_cast<u32>(sizeof(u64));
    if (p_ByteCount % static_cast<u32>(sizeof(u64))) {
      l_SlotCount++;
    }
    return add_return(l_SlotCount);
  }
  ChunkBuilder &ChunkBuilder::add_return(const u32 p_SlotCount)
  {
    m_Chunk.return_slots += p_SlotCount;
    return *this;
  }

  LabelId ChunkBuilder::create_label()
  {
    LabelId l_Id;
    l_Id.index = m_Labels.size();

    m_Labels.emplace_back();

    return l_Id;
  }

  ChunkBuilder &ChunkBuilder::insert_label(const LabelId p_LabelId)
  {
    _LOW_ASSERT(p_LabelId.is_valid());

    Label &l_Label = m_Labels[p_LabelId.index];
    _LOW_ASSERT(!l_Label.inserted);
    l_Label.inserted = true;
    l_Label.offset = m_Chunk.code.size();

    return *this;
  }

  ChunkBuilder &
  ChunkBuilder::emit_label_offset(const LabelId p_LabelId)
  {
    _LOW_ASSERT(p_LabelId.is_valid());

    Label &l_Label = m_Labels[p_LabelId.index];
    l_Label.patch_offsets.push_back(m_Chunk.code.size());

    emit_operand_i16(0);

    return *this;
  }

  void ChunkBuilder::patch_labels()
  {
    for (const Label &i_Label : m_Labels) {
      if (i_Label.patch_offsets.empty()) {
        continue;
      }
      _LOW_ASSERT(i_Label.inserted);
      for (const u32 i_PatchOffset : i_Label.patch_offsets) {
        const i32 i_Offset32 =
            static_cast<i32>(i_Label.offset - (i_PatchOffset + 2));

        _LOW_ASSERT(i_Offset32 <= LOW_INT16_MAX &&
                    i_Offset32 >= LOW_INT16_MIN);

        const i16 i_Offset = static_cast<i16>(i_Offset32);

        u8 low = static_cast<u8>(i_Offset & 0xFF);
        u8 high = static_cast<u8>(i_Offset >> 8);

        m_Chunk.code[i_PatchOffset] = high;
        m_Chunk.code[i_PatchOffset + 1] = low;
      }
    }
  }

  u16 Chunk::parse_u16(const u32 p_Offset) const
  {
    _LOW_ASSERT(p_Offset <= static_cast<u32>(code.size() - 2));

    const u8 high = code[p_Offset];
    const u8 low = code[p_Offset + 1];

    return (u16{high} << 8) | low;
  }

  i16 Chunk::parse_i16(const u32 p_Offset) const
  {
    _LOW_ASSERT(p_Offset <= static_cast<u32>(code.size() - 2));

    const u8 high = code[p_Offset];
    const u8 low = code[p_Offset + 1];

    const u16 l_Value = (u16{high} << 8) | low;

    return static_cast<i16>(l_Value);
  }

  ChunkBuilder &ChunkBuilder::add_local(const u32 p_Count)
  {
    m_Chunk.local_slots += p_Count;
    return *this;
  }

  u16 ChunkBuilder::add_constant(const u64 p_Value)
  {
    _LOW_ASSERT(m_Chunk.constants.size() < LOW_UINT16_MAX);
    m_Chunk.constants.push_back(p_Value);
    return static_cast<u16>(m_Chunk.constants.size() - 1);
  }

  ChunkBuilder &ChunkBuilder::emit_op(const Op p_Operation,
                                      const u32 p_Line,
                                      const u32 p_Column)
  {
    m_Chunk.code.push_back(static_cast<u8>(p_Operation));

    Chunk::InstInfo l_Info;
    l_Info.start_offset = static_cast<u32>(m_Chunk.code.size() - 1);
    l_Info.line = p_Line;
    l_Info.col = p_Column;

    if (m_Chunk.infos.empty()) {
      m_Chunk.infos.push_back(l_Info);
    } else if (m_Chunk.infos[m_Chunk.infos.size() - 1].line !=
                   l_Info.line ||
               m_Chunk.infos[m_Chunk.infos.size() - 1].col !=
                   l_Info.col) {
      m_Chunk.infos.push_back(l_Info);
    }

    return *this;
  }

  ChunkBuilder &ChunkBuilder::emit_operand_u16(const u16 p_Value)
  {
    u8 low = static_cast<u8>(p_Value & 0xFF);
    u8 high = static_cast<u8>(p_Value >> 8);

    m_Chunk.code.push_back(high);
    m_Chunk.code.push_back(low);

    return *this;
  }

  ChunkBuilder &ChunkBuilder::emit_operand_i16(const i16 p_Value)
  {
    u8 low = static_cast<u8>(p_Value & 0xFF);
    u8 high = static_cast<u8>(p_Value >> 8);

    m_Chunk.code.push_back(high);
    m_Chunk.code.push_back(low);

    return *this;
  }

  static void write_offset(const u32 p_Offset,
                           Low::Util::StringBuilder &p_Out)
  {
    const Low::Util::String l_NumString = LOW_TO_STRING(p_Offset);

    for (int i = 0; i < 5 - static_cast<int>(l_NumString.size());
         ++i) {
      p_Out.append("0");
    }
    p_Out.append(l_NumString);
  }

  void disassemble(const Chunk &p_Chunk,
                   Low::Util::StringBuilder &p_Out)
  {
    static Low::Util::String l_Separator = "  ";
    for (u32 i = 0; i < p_Chunk.code.size();) {
      const Op i_Op = static_cast<Op>(p_Chunk.code[i]);

      write_offset(i, p_Out);

      p_Out.append(l_Separator);

      switch (i_Op) {
      case Op::PushConst: {
        p_Out.append("PushConst");
        ++i;
        p_Out.append(" ");
        const u16 i_Idx = p_Chunk.parse_u16(i);
        p_Out.append(i_Idx);
        i += 2;

        p_Out.append(l_Separator);
        p_Out.append("; ").append(p_Chunk.constants[i_Idx]);
        break;
      }
      case Op::LessInt: {
        p_Out.append("LessInt");
        ++i;
        break;
      }
      case Op::AddInt: {
        p_Out.append("AddInt");
        ++i;
        break;
      }
      case Op::SubInt: {
        p_Out.append("SubInt");
        ++i;
        break;
      }
      case Op::MulInt: {
        p_Out.append("MulInt");
        ++i;
        break;
      }
      case Op::DivInt: {
        p_Out.append("DivInt");
        ++i;
        break;
      }
      case Op::LessEqInt: {
        p_Out.append("LessEqInt");
        ++i;
        break;
      }
      case Op::GreaterInt: {
        p_Out.append("GreaterInt");
        ++i;
        break;
      }
      case Op::GreaterEqInt: {
        p_Out.append("GreaterEqInt");
        ++i;
        break;
      }
      case Op::EqSlot: {
        p_Out.append("EqSlot");
        ++i;
        break;
      }
      case Op::NEqSlot: {
        p_Out.append("NEqSlot");
        ++i;
        break;
      }
      case Op::IntToFloat: {
        p_Out.append("IntToFloat");
        ++i;
        break;
      }
      case Op::FloatToInt: {
        p_Out.append("FloatToInt");
        ++i;
        break;
      }
      case Op::NegInt: {
        p_Out.append("NegInt");
        ++i;
        break;
      }
      case Op::NegFloat: {
        p_Out.append("NegFloat");
        ++i;
        break;
      }
      case Op::EqFloat: {
        p_Out.append("EqFloat");
        ++i;
        break;
      }
      case Op::NEqFloat: {
        p_Out.append("NEqFloat");
        ++i;
        break;
      }
      case Op::LessFloat: {
        p_Out.append("LessFloat");
        ++i;
        break;
      }
      case Op::AddFloat: {
        p_Out.append("AddFloat");
        ++i;
        break;
      }
      case Op::SubFloat: {
        p_Out.append("SubFloat");
        ++i;
        break;
      }
      case Op::MulFloat: {
        p_Out.append("MulFloat");
        ++i;
        break;
      }
      case Op::DivFloat: {
        p_Out.append("DivFloat");
        ++i;
        break;
      }
      case Op::LessEqFloat: {
        p_Out.append("LessEqFloat");
        ++i;
        break;
      }
      case Op::GreaterFloat: {
        p_Out.append("GreaterFloat");
        ++i;
        break;
      }
      case Op::GreaterEqFloat: {
        p_Out.append("GreaterEqFloat");
        ++i;
        break;
      }
      case Op::Not: {
        p_Out.append("Not");
        ++i;
        break;
      }
      case Op::Pop: {
        p_Out.append("Pop");
        ++i;
        break;
      }
      case Op::Return: {
        p_Out.append("Return");
        ++i;
        break;
      }
      case Op::LoadLocal: {
        p_Out.append("LoadLocal");
        ++i;
        p_Out.append(" ");
        const u16 i_Idx = p_Chunk.parse_u16(i);
        p_Out.append(i_Idx);
        i += 2;
        break;
      }
      case Op::StoreLocal: {
        p_Out.append("StoreLocal");
        ++i;
        p_Out.append(" ");
        const u16 i_Idx = p_Chunk.parse_u16(i);
        p_Out.append(i_Idx);
        i += 2;
        break;
      }
      case Op::LoadLocalMulti: {
        p_Out.append("LoadLocalMulti");
        ++i;
        p_Out.append(" ");
        const u16 i_Idx = p_Chunk.parse_u16(i);
        p_Out.append(i_Idx);
        i += 2;
        p_Out.append(" ");
        const u16 i_Count = p_Chunk.parse_u16(i);
        p_Out.append(i_Count);
        i += 2;
        break;
      }
      case Op::StoreLocalMulti: {
        p_Out.append("StoreLocalMulti");
        ++i;
        p_Out.append(" ");
        const u16 i_Idx = p_Chunk.parse_u16(i);
        p_Out.append(i_Idx);
        i += 2;
        p_Out.append(" ");
        const u16 i_Count = p_Chunk.parse_u16(i);
        p_Out.append(i_Count);
        i += 2;
        break;
      }
      case Op::Extract: {
        p_Out.append("Extract");
        ++i;
        p_Out.append(" ");
        const u16 i_Total = p_Chunk.parse_u16(i);
        p_Out.append(i_Total);
        i += 2;
        p_Out.append(" ");
        const u16 i_Offset = p_Chunk.parse_u16(i);
        p_Out.append(i_Offset);
        i += 2;
        p_Out.append(" ");
        const u16 i_Count = p_Chunk.parse_u16(i);
        p_Out.append(i_Count);
        i += 2;
        break;
      }
      case Op::Jump: {
        p_Out.append("Jump");
        ++i;
        p_Out.append(" ");
        const i16 i_Offset = p_Chunk.parse_i16(i);
        i += 2;
        p_Out.append(i_Offset);
        p_Out.append(l_Separator);
        p_Out.append("; ");
        write_offset(i + i_Offset, p_Out);
        break;
      }
      case Op::JumpZero: {
        p_Out.append("JumpZero");
        ++i;
        p_Out.append(" ");
        const i16 i_Offset = p_Chunk.parse_i16(i);
        i += 2;
        p_Out.append(i_Offset);
        p_Out.append(l_Separator);
        p_Out.append("; ");
        write_offset(i + i_Offset, p_Out);
        break;
      }
      case Op::Call: {
        p_Out.append("Call");
        ++i;
        p_Out.append(" ");
        const u16 i_Idx = p_Chunk.parse_u16(i);
        p_Out.append(i_Idx);
        i += 2;
        break;
      }
      case Op::NativeCall: {
        p_Out.append("NativeCall");
        ++i;
        p_Out.append(" ");
        const u16 i_Idx = p_Chunk.parse_u16(i);
        p_Out.append(i_Idx);
        i += 2;
        break;
      }
      default: {
        _LOW_ASSERT(false);
      }
      }
      p_Out.endl();
    }
  }
} // namespace Lode