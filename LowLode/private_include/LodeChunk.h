#pragma once

#include "LowMath.h"
#include "LowUtilContainers.h"

#include "LodeOpCodes.h"
#include "LowUtilString.h"

#include <bit>

namespace Lode {
  inline float slot_to_float(const u64 p_Slot)
  {
    return std::bit_cast<float>(static_cast<u32>(p_Slot));
  }

  inline u64 float_to_slot(const float p_Value)
  {
    return std::bit_cast<u32>(p_Value);
  }

  struct LabelId
  {
    static constexpr u32 INVALID = 0xFFFFFFFF;

    u32 index = INVALID;

    bool is_valid() const
    {
      return index != INVALID;
    }

    bool operator==(const LabelId &p_Other) const
    {
      return index == p_Other.index;
    }

    bool operator!=(const LabelId &p_Other) const
    {
      return index != p_Other.index;
    }
  };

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

    u32 param_slots = 0;
    u32 return_slots = 0;

    u32 local_slots = 0;

    [[nodiscard]] u16 parse_u16(const u32 p_Offset) const;
    [[nodiscard]] i16 parse_i16(const u32 p_Offset) const;
  };

  struct ChunkBuilder
  {

    struct Label
    {
      u32 offset = 0;
      bool inserted = false;
      Low::Util::List<u32> patch_offsets;
    };

    [[nodiscard]] u16 add_constant(const u64 p_Value);

    ChunkBuilder &add_parameter_by_bytes(const u32 p_ByteCount);
    ChunkBuilder &add_parameter(const u32 p_SlotCount);

    ChunkBuilder &add_return_by_bytes(const u32 p_ByteCount);
    ChunkBuilder &add_return(const u32 p_SlotCount);

    ChunkBuilder &add_local(const u32 p_Count = 1);

    ChunkBuilder &emit_op(const Op p_Operation, const u32 p_Line,
                          const u32 p_Column);

    ChunkBuilder &emit_operand_u16(const u16 p_Value);
    ChunkBuilder &emit_operand_i16(const i16 p_Value);

    LabelId create_label();
    ChunkBuilder &emit_label_offset(const LabelId p_Label);
    ChunkBuilder &insert_label(const LabelId p_Label);

    [[nodiscard]] Chunk &build()
    {
      patch_labels();
      return m_Chunk;
    }

  private:
    Chunk m_Chunk;

    Low::Util::List<Label> m_Labels;

    void patch_labels();
  };

  void disassemble(const Chunk &p_Chunk,
                   Low::Util::StringBuilder &p_Out);

} // namespace Lode