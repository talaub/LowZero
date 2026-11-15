#include "LowEditorBase.h"

#include "LowUtilContainers.h"
#include "LowUtilVariant.h"
#include "imgui.h"

#include "LowEditorGui.h"
#include "LowEditorPropertyEditors.h"

#include "LowGui.h"

namespace Low {
  namespace Editor {
    namespace Base {
      bool Vector3Edit(const char *p_Label, Math::Vector3 *p_Vector3,
                       float p_MaxWidth)
      {
        Math::Vector3 l_Vec = *p_Vector3;
        bool l_Edited = false;
        if (Gui::Vector3Edit(l_Vec, p_MaxWidth)) {
          *p_Vector3 = l_Vec;
          l_Edited = true;
        }
        return l_Edited;
      }

      bool ConciseFloatEdit(const char *p_Label, float *p_Val,
                            float p_Min, float p_Max, float p_Step)
      {
        return ImGui::DragFloat(p_Label, p_Val, p_Step, p_Min, p_Max,
                                "%.1f");
      }

      bool FloatEdit(const char *p_Label, float *p_Val, float p_Min,
                     float p_Max, float p_Step)
      {
        return Gui::DragFloatWithButtons(p_Label, p_Val, p_Step,
                                         p_Min, p_Max, "%.1f");
      }

      bool IntEdit(const char *p_Label, int *p_Val, int p_Min,
                   int p_Max, int p_Step)
      {
        return Gui::DragIntWithButtons(p_Label, p_Val, p_Step, p_Min,
                                       p_Max);
      }

      bool UInt32Edit(const char *p_Label, u32 *p_Val, u32 p_Max,
                      u32 p_Step)
      {
        return Gui::DragIntWithButtons(p_Label, (int *)p_Val, p_Step,
                                       0, p_Max);
      }

      bool StringEdit(const char *p_Label, Util::String *p_String)
      {
        Util::String l_String = *p_String;

        char l_Buffer[255];
        uint32_t l_StringLength = strlen(l_String.c_str());
        memcpy(l_Buffer, l_String.c_str(), l_StringLength);
        l_Buffer[l_StringLength] = '\0';

        if (Gui::InputText(p_Label, l_Buffer, 255,
                           ImGuiInputTextFlags_EnterReturnsTrue)) {
          *p_String = l_Buffer;

          return true;
        }

        return false;
      }

      bool NameEdit(const char *p_Label, Util::Name *p_Name)
      {
        Util::Name l_Name = *p_Name;

        char l_Buffer[255];
        if (l_Name.is_valid()) {
          uint32_t l_NameLength = strlen(l_Name.c_str());
          memcpy(l_Buffer, l_Name.c_str(), l_NameLength);
          l_Buffer[l_NameLength] = '\0';
        } else {
          const char *l_Content = "None";
          uint32_t l_NameLength = 4;
          memcpy(l_Buffer, l_Content, l_NameLength);
          l_Buffer[l_NameLength] = '\0';
        }

        if (Gui::InputText(p_Label, l_Buffer, 255,
                           ImGuiInputTextFlags_EnterReturnsTrue)) {
          p_Name->m_Index = LOW_NAME(l_Buffer).m_Index;

          return true;
        }

        return false;
      }

      bool BoolEdit(const char *p_Label, bool *p_Bool)
      {
        return Gui::Checkbox(p_Label, p_Bool);
      }

      bool VariantEdit(const char *p_Label, Util::Variant &p_Variant,
                       bool p_Concise)
      {
        Util::String l_Label = p_Label;
        switch (p_Variant.get_type()) {
        case (Util::VariantType::Float): {
          return PropertyEditors::render_float_editor(
              l_Label, *static_cast<float *>(p_Variant.get_data()),
              false);
        }
        case (Util::VariantType::Int32): {
          return PropertyEditors::render_int_editor(
              l_Label, *static_cast<int32_t *>(p_Variant.get_data()),
              false);
        }
        case (Util::VariantType::UInt32): {
          return PropertyEditors::render_uint32_editor(
              l_Label, *static_cast<uint32_t *>(p_Variant.get_data()),
              false);
        }
        case (Util::VariantType::Bool):
          return BoolEdit(p_Label,
                          static_cast<bool *>(p_Variant.get_data()));
        case (Util::VariantType::Vector3):
          return Vector3Edit(
              p_Label,
              static_cast<Math::Vector3 *>(p_Variant.get_data()));
        case (Util::VariantType::Name):
          return NameEdit(
              p_Label, static_cast<Util::Name *>(p_Variant.get_data()));
        case (Util::VariantType::String): {
          Util::String l_Str = p_Variant.as_string();

          if (StringEdit(p_Label, &l_Str)) {
            p_Variant = l_Str;
            return true;
          }
          return false;
        }
        default:
          break;
        }
        return false;
      }
    } // namespace Base
  } // namespace Editor
} // namespace Low
