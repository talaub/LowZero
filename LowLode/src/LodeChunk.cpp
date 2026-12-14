#include "LodeChunk.h"
#include "LowMath.h"

#include "LowUtilAssert.h"
#include "LowUtilString.h"

namespace Lode {
  u16 Chunk::parse_u16(const u32 p_Offset) const
  {
    _LOW_ASSERT(p_Offset <= static_cast<u32>(code.size() - 2));

    const u8 high = code[p_Offset];
    const u8 low = code[p_Offset + 1];

    return (u16{high} << 8) | low;
  }

  u16 ChunkBuilder::add_constant(const u64 p_Value)
  {
    _LOW_ASSERT(m_Chunk.constants.size() < LOW_UINT16_MAX);
    m_Chunk.constants.push_back(p_Value);
    return static_cast<u16>(m_Chunk.constants.size() - 1);
  }

  void ChunkBuilder::emit_op(const Op p_Operation, const u32 p_Line,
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
  }

  void ChunkBuilder::emit_operand_16(const u16 p_Value)
  {
    u8 low = static_cast<u8>(p_Value & 0xFF);
    u8 high = static_cast<u8>(p_Value >> 8);

    m_Chunk.code.push_back(high);
    m_Chunk.code.push_back(low);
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
      case Op::Return: {
        p_Out.append("Return");
        ++i;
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