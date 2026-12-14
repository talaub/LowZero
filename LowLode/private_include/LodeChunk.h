#pragma once

#include "LowMath.h"
#include "LowUtilContainers.h"

#include "LodeOpCodes.h"
#include "LowUtilString.h"

namespace Lode {
  struct Chunk
  {
    struct InstInfo
    {
      u32 start_offset;
      u32 line;
      u32 col;
    };

    Low::Util::List<u64> constants;
    Low::Util::List<u8> code;
    Low::Util::List<InstInfo> infos;

    [[nodiscard]] u16 parse_u16(const u32 p_Offset) const;
  };

  struct ChunkBuilder
  {
    [[nodiscard]] u16 add_constant(const u64 p_Value);

    void emit_op(const Op p_Operation, const u32 p_Line,
                 const u32 p_Column);

    void emit_operand_16(const u16 p_Value);

    [[nodiscard]] Chunk &build()
    {
      return m_Chunk;
    }

  private:
    Chunk m_Chunk;
  };

  void disassemble(const Chunk &p_Chunk,
                   Low::Util::StringBuilder &p_Out);

} // namespace Lode