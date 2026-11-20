#include "LowEditorVisualScripting.h"
#include "LowCoreScriptAsset.h"
#include "LowCoreScripting.h"
#include "LowEditorVisualScriptEditor.h"
#include "LowEditorVisualScriptNodes.h"

#include "LowGui.h"
#include "LowGuiIcons.h"
#include "LowGuiFonts.h"
#include "LowGuiButtons.h"

#include "LowEditor.h"
#include "LowEditorGui.h"
#include "LowEditorMetadata.h"
#include "LowEditorPropertyEditors.h"
#include "LowUtil.h"
#include "LowUtilAssert.h"
#include "LowUtilAssetManager.h"
#include "LowUtilContainers.h"
#include "LowUtilFileIO.h"
#include "LowUtilFileSystem.h"
#include "LowUtilHandle.h"
#include "LowUtilHashing.h"
#include "LowUtilLogger.h"
#include "LowUtilString.h"

#include <cfloat>
#include <cstring>
#include <cstdio>
#include <imgui.h>
#include <imgui_internal.h>

namespace Low {
  namespace Editor {
    namespace VisualScript {
      namespace Registry {
        struct Entry
        {
          u64 unique_id;
          Core::ScriptAsset script;
          Util::Name name;
          Util::String path;
          bool missing = false;
        };

        Util::Map<u64, Entry> g_Entries;

        Util::Queue<u64> g_PendingIds;

        static const char *g_DiscoverySuffix = ".flode.yaml";

        void add_pending(const u64 p_Id)
        {
          // TODO: dupe check
          g_PendingIds.push(p_Id);
        }

        void tick()
        {
          if (g_PendingIds.empty()) {
            return;
          }
          const u64 l_Id = g_PendingIds.front();
          g_PendingIds.pop();

          Document l_Document;
          LOW_EXPECT(l_Document.load_by_unique_id(l_Id))
              << "Failed to load visual script document by id"
              << LOW_LOG_END;

          LOW_EXPECT(l_Document.compile_and_write())
              << "Failed to compile and write visual script document"
              << LOW_LOG_END;
        }

        const u64
        find_unique_id_by_script(const Core::ScriptAsset p_Script)
        {

          for (const auto [i_Id, i_Entry] : g_Entries) {
            if (i_Entry.script == p_Script) {
              return i_Id;
            }
          }

          LOW_EXPECT(false)
              << "Could not find visual script for code script"
              << LOW_LOG_END;

          return 0;
        }

        static Entry *find_entry_by_unique_id(const u64 p_UniqueId)
        {
          auto l_Pos = g_Entries.find(p_UniqueId);

          if (l_Pos == g_Entries.end()) {
            LOW_EXPECT(false)
                << "Did not find visual script entry by unique id"
                << LOW_LOG_END;
            return nullptr;
          }

          return &l_Pos->second;
        }

        Core::ScriptAsset find_script_asset(const u64 p_UniqueId)
        {
          Entry *l_Entry = find_entry_by_unique_id(p_UniqueId);

          if (l_Entry) {
            return l_Entry->script;
          }

          return Util::Handle::DEAD;
        }

        const Util::String find_path(const u64 p_UniqueId)
        {
          Entry *l_Entry = find_entry_by_unique_id(p_UniqueId);

          if (l_Entry) {
            return l_Entry->path;
          }

          return "";
        }

        static bool has_discovery_suffix(const Util::String &p_Path)
        {
          const Util::String l_Suffix = g_DiscoverySuffix;

          return p_Path.size() >= l_Suffix.size() &&
                 p_Path.substr(p_Path.size() - l_Suffix.size()) ==
                     l_Suffix;
        }

        static Util::String name_from_path(const Util::String &p_Path)
        {
          const Util::String l_Path =
              Util::PathHelper::normalize(p_Path);

          const size_t l_Slash = l_Path.find_last_of('/');
          Util::String l_Name = l_Slash == Util::String::npos
                                    ? l_Path
                                    : l_Path.substr(l_Slash + 1);

          if (has_discovery_suffix(l_Name)) {
            l_Name = l_Name.substr(
                0, l_Name.size() -
                       Util::String(g_DiscoverySuffix).size());
          }

          return l_Name;
        }

        Util::String payload_path_for(const u64 p_UniqueId)
        {
          return Util::project_asset_cache_path(
              Util::hash_to_string(p_UniqueId) +
              ".flodepayload.yaml");
        }

        static bool same_path(const Util::String &p_A,
                              const Util::String &p_B)
        {
          return Util::PathHelper::normalize(p_A) ==
                 Util::PathHelper::normalize(p_B);
        }

        static bool read_discovery(const Util::String &p_Path,
                                   Util::Serial::Node &p_Node,
                                   u64 &p_UniqueId,
                                   Util::String &p_OutputPath)
        {
          if (!Util::FileIO::file_exists_sync(p_Path.c_str())) {
            return false;
          }

          p_Node = Util::Serial::load_yaml_file(p_Path.c_str());

          if (!p_Node["unique_id"]) {
            return false;
          }

          p_UniqueId = p_Node["unique_id"].as<Util::U64Id>().val;
          p_OutputPath = "";
          if (p_Node["output_path"]) {
            p_OutputPath = p_Node["output_path"].as<Util::String>();
          }

          return p_UniqueId != 0ull;
        }

        static Core::ScriptAsset
        find_script_for_output(const Util::String &p_OutputPath)
        {
          if (p_OutputPath.empty()) {
            return Util::Handle::DEAD;
          }

          return Util::AssetManager::find_by_path<Core::ScriptAsset>(
              Util::from_project_relative_path(p_OutputPath));
        }

        // The graph and its payload belong to the script's bundle.
        // The graph is the primary file, the generated script is
        // derived
        static void attach_to_script(const Entry &p_Entry)
        {
          if (!p_Entry.script.is_alive() ||
              !Util::AssetManager::has_bundle(
                  p_Entry.script.get_id())) {
            return;
          }

          Util::AssetManager::BundleFileDesc l_Graph;
          l_Graph.path = p_Entry.path;
          l_Graph.role = N(graph);
          l_Graph.onMissing =
              Util::AssetManager::OnMissingPolicy::DeleteBundle;

          Util::AssetManager::BundleFileDesc l_Payload;
          l_Payload.path = payload_path_for(p_Entry.unique_id);
          l_Payload.role = N(payload);
          l_Payload.onMissing =
              Util::AssetManager::OnMissingPolicy::DeleteBundle;

          Util::AssetManager::add_bundle_file_by_handle(
              p_Entry.script.get_id(), l_Graph);
          Util::AssetManager::add_bundle_file_by_handle(
              p_Entry.script.get_id(), l_Payload);
        }

        static u64 give_copy_new_identity(const Util::String &p_Path,
                                          Util::Serial::Node &p_Node,
                                          const u64 p_OriginalId)
        {
          const u64 l_NewId = Util::generate_unique_id();

          p_Node["unique_id"] = Util::U64Id{l_NewId};
          p_Node["output_path"] = "";
          Util::Serial::write_yaml_file(p_Path.c_str(), p_Node);

          const Util::String l_OriginalPayload =
              payload_path_for(p_OriginalId);
          if (Util::FileIO::file_exists_sync(
                  l_OriginalPayload.c_str())) {
            Util::Serial::Node l_Payload =
                Util::Serial::load_yaml_file(
                    l_OriginalPayload.c_str());
            l_Payload["output_path"] = "";
            Util::Serial::write_yaml_file(
                payload_path_for(l_NewId).c_str(), l_Payload);
          }

          return l_NewId;
        }

        bool register_file(const Util::String &p_Path)
        {
          if (!has_discovery_suffix(p_Path)) {
            return false;
          }

          Util::Serial::Node l_Node;
          u64 l_UniqueId = 0ull;
          Util::String l_OutputPath;
          if (!read_discovery(p_Path, l_Node, l_UniqueId,
                              l_OutputPath)) {
            return false;
          }

          auto l_Pos = g_Entries.find(l_UniqueId);

          if (l_Pos != g_Entries.end() &&
              !same_path(l_Pos->second.path, p_Path) &&
              !l_Pos->second.missing &&
              Util::FileIO::file_exists_sync(
                  l_Pos->second.path.c_str())) {
            // Both files exist, so this one is a copy
            l_UniqueId =
                give_copy_new_identity(p_Path, l_Node, l_UniqueId);
            l_OutputPath = "";
            l_Pos = g_Entries.end();
          }

          if (l_Pos == g_Entries.end()) {
            Entry l_Entry;
            l_Entry.unique_id = l_UniqueId;
            g_Entries[l_UniqueId] = l_Entry;
            l_Pos = g_Entries.find(l_UniqueId);
          }

          // Same unique id at another path, and the old one is gone:
          // the file was moved or renamed
          Entry &l_Entry = l_Pos->second;
          l_Entry.path = p_Path;
          l_Entry.name = Util::Name(name_from_path(p_Path).c_str());
          l_Entry.script = find_script_for_output(l_OutputPath);
          l_Entry.missing = false;

          attach_to_script(l_Entry);

          return true;
        }

        u64 find_unique_id_by_path(const Util::String &p_Path)
        {
          for (const auto &[i_UniqueId, i_Entry] : g_Entries) {
            if (same_path(i_Entry.path, p_Path)) {
              return i_UniqueId;
            }
          }

          return 0ull;
        }

        bool contains(const u64 p_UniqueId)
        {
          return g_Entries.find(p_UniqueId) != g_Entries.end();
        }

        static void scan_all()
        {
          Util::List<Util::String> l_Files;
          Util::FileSystem::collect_files_with_suffix(
              Util::get_project().dataPath.c_str(), g_DiscoverySuffix,
              l_Files, true);

          for (const Util::String &i_Path : l_Files) {
            register_file(i_Path);
          }
        }

        void initialize()
        {
          static bool l_Subscribed = false;
          if (!l_Subscribed) {
            Util::AssetManager::subscribe_file_events(
                [](const Util::List<Util::FileSystem::Watcher::Event>
                       &p_Events) { process_file_events(p_Events); });
            l_Subscribed = true;
          }

          g_Entries.clear();
          scan_all();
        }

        static void mark_missing(const Util::String &p_Path)
        {
          const u64 l_UniqueId = find_unique_id_by_path(p_Path);

          if (l_UniqueId == 0ull) {
            return;
          }

          g_Entries[l_UniqueId].missing = true;
        }

        void process_file_events(
            const Util::List<Util::FileSystem::Watcher::Event>
                &p_Events)
        {
          using EventType = Util::FileSystem::Watcher::EventType;

          const Util::String l_Root = Util::get_project().dataPath;

          for (const auto &i_Event : p_Events) {
            if (i_Event.type == EventType::Overflow) {
              scan_all();
              continue;
            }

            const Util::String i_Path =
                l_Root + "/" + i_Event.path.generic_string().c_str();

            switch (i_Event.type) {
            case EventType::Added:
            case EventType::Modified: {
              register_file(i_Path);
              break;
            }
            case EventType::Removed: {
              mark_missing(i_Path);
              break;
            }
            case EventType::Renamed: {
              if (i_Event.oldPath.has_value()) {
                mark_missing(
                    l_Root + "/" +
                    i_Event.oldPath->generic_string().c_str());
              }
              register_file(i_Path);
              break;
            }
            default: {
              break;
            }
            }
          }
        }
      } // namespace Registry
      namespace {

        struct HandleListDefaultSerialization
        {
          static void serialize(Util::Serial::Node &p_Node,
                                const u64 &p_Value,
                                Util::TypeIdentifier)
          {
            Util::Serial::serialize_handle(p_Node,
                                           Util::Handle(p_Value));
          }

          static u64 deserialize(Util::Serial::Node &p_Node,
                                 Util::TypeIdentifier)
          {
            return Util::Serial::deserialize_handle(p_Node).get_id();
          }
        };

        struct EnumListDefaultSerialization
        {
          static void serialize(Util::Serial::Node &p_Node,
                                const int &p_Value,
                                Util::TypeIdentifier p_Type)
          {
            if (p_Value < 0 || p_Value > 255) {
              throw std::runtime_error(
                  "Enum list default is out of range");
            }
            Util::Serial::serialize_enum(
                p_Node, Util::get_enum_id(p_Type), (u8)p_Value);
          }

          static int deserialize(Util::Serial::Node &p_Node,
                                 Util::TypeIdentifier p_Type)
          {
            // deserialize_enum needs an identifier to resolve the
            // enum.
            if (!p_Node["enum_identifier"]) {
              p_Node["enum_identifier"] = (Util::String)p_Type;
            }
            return (int)Util::Serial::deserialize_enum(p_Node);
          }
        };

        static bool pin_type_is_execution(PinType p_PinType)
        {
          return p_PinType == PinType::Execution;
        }

        static bool pin_type_is_dynamic(PinType p_PinType)
        {
          return p_PinType == PinType::Dynamic;
        }

        static bool pin_types_are_compatible(PinType p_Left,
                                             PinType p_Right)
        {
          if (p_Left == p_Right) {
            return true;
          }

          if (pin_type_is_dynamic(p_Left) ||
              pin_type_is_dynamic(p_Right)) {
            return true;
          }

          return false;
        }

        static bool pin_metadata_are_compatible(const Pin &p_Left,
                                                const Pin &p_Right)
        {
          if (p_Left.container_type != p_Right.container_type) {
            return false;
          }

          if (pin_type_is_dynamic(p_Left.type) ||
              pin_type_is_dynamic(p_Right.type)) {
            return true;
          }

          if (p_Left.type != p_Right.type) {
            return false;
          }

          if (p_Left.type == PinType::String) {
            return true;
          }

          if (p_Left.type == PinType::Number) {
            return true;
          }

          if (p_Left.type == PinType::Handle ||
              p_Left.type == PinType::Struct ||
              p_Left.type == PinType::Enum) {
            return ((u64)p_Left.handle_type ==
                    (u64)p_Right.handle_type) ||
                   !((u64)p_Left.handle_type) ||
                   !((u64)p_Right.handle_type);
          }

          return true;
        }

        static ImU32 get_pin_color(const Pin *p_PinMetadata)
        {
          if (!p_PinMetadata) {
            return IM_COL32(180, 180, 190, 255);
          }

          switch (p_PinMetadata->type) {
          case PinType::Execution:
            return IM_COL32(255, 255, 255, 255);
          case PinType::Bool:
            return IM_COL32(220, 48, 48, 255);
          case PinType::Number:
            return IM_COL32(147, 226, 74, 255);
          case PinType::String:
            return IM_COL32(124, 21, 153, 255);
          case PinType::Handle:
            return IM_COL32(51, 150, 215, 255);
          case PinType::Struct:
            return IM_COL32(189, 128, 53, 255);
          case PinType::Enum:
            return IM_COL32(150, 100, 200, 255);
          case PinType::Vector2:
            return IM_COL32(68, 150, 126, 255);
          case PinType::Vector3:
            return IM_COL32(68, 201, 156, 255);
          case PinType::Vector4:
          case PinType::Quaternion:
            return IM_COL32(76, 200, 196, 255);
          case PinType::Delegate:
            return IM_COL32(240, 180, 40, 255);
          case PinType::Dynamic:
            return IM_COL32(120, 120, 120, 255);
          }

          return IM_COL32(180, 180, 190, 255);
        }

        static void add_scaled_text(ImDrawList *p_DrawList,
                                    ImFont *p_Font, float p_Size,
                                    const ImVec2 &p_Position,
                                    ImU32 p_Color, const char *p_Text)
        {
          if (!p_DrawList || !p_Text || !p_Text[0]) {
            return;
          }

          ImFont *l_Font = p_Font ? p_Font : ImGui::GetFont();
          const float l_Size =
              p_Size > 0.0f ? p_Size : ImGui::GetFontSize();
          p_DrawList->AddText(l_Font, l_Size, p_Position, p_Color,
                              p_Text);
        }

        static ImVec2 calc_scaled_text_size(ImFont *p_Font,
                                            float p_Size,
                                            const char *p_Text)
        {
          if (!p_Text || !p_Text[0]) {
            return ImVec2(0.0f, 0.0f);
          }

          ImFont *l_Font = p_Font ? p_Font : ImGui::GetFont();
          const float l_Size =
              p_Size > 0.0f ? p_Size : ImGui::GetFontSize();
          return l_Font->CalcTextSizeA(l_Size, FLT_MAX, 0.0f, p_Text);
        }

        static void draw_execution_pin(ImDrawList *p_DrawList,
                                       const ImVec2 &p_Anchor,
                                       bool p_IsInput, float p_Size,
                                       ImU32 p_Color, bool p_Hovered)
        {
          const float l_HalfWidth = p_Size * 0.65f;
          const float l_HalfHeight = p_Size * 0.72f;
          const float l_HoverExpand =
              p_Hovered ? p_Size * 0.18f : 0.0f;

          ImVec2 l_Left =
              ImVec2(p_Anchor.x - l_HalfWidth - l_HoverExpand,
                     p_Anchor.y - l_HalfHeight - l_HoverExpand);
          ImVec2 l_Right =
              ImVec2(p_Anchor.x + l_HalfWidth + l_HoverExpand,
                     p_Anchor.y + l_HalfHeight + l_HoverExpand);

          if (false && p_IsInput) {
            p_DrawList->AddTriangleFilled(
                ImVec2(l_Left.x, p_Anchor.y),
                ImVec2(l_Right.x, l_Left.y),
                ImVec2(l_Right.x, l_Right.y), p_Color);
            return;
          }

          p_DrawList->AddTriangleFilled(ImVec2(l_Right.x, p_Anchor.y),
                                        ImVec2(l_Left.x, l_Left.y),
                                        ImVec2(l_Left.x, l_Right.y),
                                        p_Color);
        }

        static void draw_data_pin(ImDrawList *p_DrawList,
                                  const ImVec2 &p_Anchor,
                                  float p_Radius, ImU32 p_Color,
                                  bool p_Hovered)
        {
          const float l_Radius =
              p_Hovered ? p_Radius + 1.5f : p_Radius;
          p_DrawList->AddCircleFilled(p_Anchor, l_Radius, p_Color);
          p_DrawList->AddCircle(p_Anchor, l_Radius,
                                IM_COL32(22, 22, 27, 255), 0, 1.5f);
        }

        static void draw_array_pin(ImDrawList *p_DrawList,
                                   const ImVec2 &p_Anchor,
                                   float p_Radius, ImU32 p_Color,
                                   bool p_Hovered)
        {
          const float l_Half = p_Hovered ? p_Radius + 1.5f : p_Radius;
          const float l_DotRadius = l_Half * 0.3f;
          const float l_Step = l_Half * 0.9f;

          for (int i_Row = -1; i_Row <= 1; ++i_Row) {
            for (int i_Col = -1; i_Col <= 1; ++i_Col) {
              const ImVec2 l_DotCenter(
                  p_Anchor.x + (float)i_Col * l_Step,
                  p_Anchor.y + (float)i_Row * l_Step);
              p_DrawList->AddCircleFilled(l_DotCenter, l_DotRadius,
                                          p_Color);
            }
          }
        }

        static Util::String
        escape_script_string(const Util::String &p_Value)
        {
          Util::String l_Result;

          for (char i_Char : p_Value) {
            switch (i_Char) {
            case '\\':
              l_Result += "\\\\";
              break;
            case '\"':
              l_Result += "\\\"";
              break;
            case '\n':
              l_Result += "\\n";
              break;
            case '\r':
              l_Result += "\\r";
              break;
            case '\t':
              l_Result += "\\t";
              break;
            default:
              l_Result += i_Char;
              break;
            }
          }

          return l_Result;
        }

        static Util::String
        make_script_identifier(const Util::String &p_Value,
                               const Util::String &p_Fallback)
        {
          Util::String l_Result;

          for (char i_Char : p_Value) {
            const bool l_IsAlpha = (i_Char >= 'a' && i_Char <= 'z') ||
                                   (i_Char >= 'A' && i_Char <= 'Z');
            const bool l_IsDigit = i_Char >= '0' && i_Char <= '9';
            const bool l_IsUnderscore = i_Char == '_';

            if (l_IsAlpha || l_IsDigit || l_IsUnderscore) {
              l_Result += i_Char;
            } else if (!l_Result.empty() &&
                       l_Result[l_Result.size() - 1] != '_') {
              l_Result += '_';
            }
          }

          if (l_Result.empty()) {
            l_Result = p_Fallback;
          }

          if (l_Result[0] >= '0' && l_Result[0] <= '9') {
            l_Result = Util::String("_") + l_Result;
          }

          return l_Result;
        }

        static void append_default_value_expression(
            const Pin &p_PinMetadata,
            CompileContext &p_CompileContext)
        {
          switch (p_PinMetadata.type) {
          case PinType::Bool:
            p_CompileContext.main_code.append(
                p_PinMetadata.default_value.as_bool() ? "true"
                                                      : "false");
            return;
          case PinType::Number:
            switch (p_PinMetadata.number_subtype) {
            case NumberSubtype::Int32:
              p_CompileContext.main_code.append(
                  (int)((int32_t)p_PinMetadata.default_value));
              return;
            case NumberSubtype::UInt32:
              p_CompileContext.main_code.append(
                  p_PinMetadata.default_value.as_u32());
              return;
            case NumberSubtype::UInt64:
              p_CompileContext.main_code.append(
                  p_PinMetadata.default_value.as_u64());
              return;
            case NumberSubtype::Float:
            default:
              p_CompileContext.main_code.append(
                  p_PinMetadata.default_value.as_float());
              return;
            }
          case PinType::String: {
            if (p_PinMetadata.string_subtype == StringSubtype::Name) {
              p_CompileContext.main_code.append(
                  "Low::Util::Name::from_string(\"");
              p_CompileContext.main_code.append(escape_script_string(
                  p_PinMetadata.default_value.as_name().c_str()));
              p_CompileContext.main_code.append("\")");
            } else {
              p_CompileContext.main_code.append("\"");
              p_CompileContext.main_code.append(escape_script_string(
                  p_PinMetadata.default_value.as_string()));
              p_CompileContext.main_code.append("\"");
            }
            return;
          }
          case PinType::Enum:
            if ((u64)p_PinMetadata.handle_type != 0) {
              const Core::Scripting::EnumInfo &l_ScriptingEnumInfo =
                  Core::Scripting::find_registered_enum_checked(
                      p_PinMetadata.handle_type);
              Util::RTTI::EnumInfo &l_EnumInfo =
                  Util::get_enum_info(p_PinMetadata.handle_type);
              const u8 l_Value =
                  (u8)p_PinMetadata.default_value.as_u32();

              if (!l_ScriptingEnumInfo.bind_namespace.empty()) {
                p_CompileContext.main_code.append(
                    l_ScriptingEnumInfo.bind_namespace);
                p_CompileContext.main_code.append("::");
              }
              p_CompileContext.main_code.append(
                  l_ScriptingEnumInfo.bind_name);
              p_CompileContext.main_code.append("::");
              p_CompileContext.main_code.append(
                  l_EnumInfo.entry_name(l_Value));
              return;
            }
            p_CompileContext.main_code.append("0");
            return;
          case PinType::Vector2: {
            const Math::Vector2 l_Value = p_PinMetadata.default_value;
            p_CompileContext.main_code.append("Vector2(");
            p_CompileContext.main_code.append(l_Value.x);
            p_CompileContext.main_code.append(", ");
            p_CompileContext.main_code.append(l_Value.y);
            p_CompileContext.main_code.append(")");
            return;
          }
          case PinType::Vector3: {
            const Math::Vector3 l_Value = p_PinMetadata.default_value;
            p_CompileContext.main_code.append("Vector3(");
            p_CompileContext.main_code.append(l_Value.x);
            p_CompileContext.main_code.append(", ");
            p_CompileContext.main_code.append(l_Value.y);
            p_CompileContext.main_code.append(", ");
            p_CompileContext.main_code.append(l_Value.z);
            p_CompileContext.main_code.append(")");
            return;
          }
          case PinType::Vector4: {
            const Math::Vector4 l_Value = p_PinMetadata.default_value;
            p_CompileContext.main_code.append("Vector4(");
            p_CompileContext.main_code.append(l_Value.x);
            p_CompileContext.main_code.append(", ");
            p_CompileContext.main_code.append(l_Value.y);
            p_CompileContext.main_code.append(", ");
            p_CompileContext.main_code.append(l_Value.z);
            p_CompileContext.main_code.append(", ");
            p_CompileContext.main_code.append(l_Value.w);
            p_CompileContext.main_code.append(")");
            return;
          }
          case PinType::Quaternion: {
            const Math::Quaternion l_Value =
                p_PinMetadata.default_value;
            p_CompileContext.main_code.append("Quaternion(");
            p_CompileContext.main_code.append(l_Value.x);
            p_CompileContext.main_code.append(", ");
            p_CompileContext.main_code.append(l_Value.y);
            p_CompileContext.main_code.append(", ");
            p_CompileContext.main_code.append(l_Value.z);
            p_CompileContext.main_code.append(", ");
            p_CompileContext.main_code.append(l_Value.w);
            p_CompileContext.main_code.append(")");
            return;
          }
          case PinType::Delegate:
            p_CompileContext.main_code.append("Delegate()");
            return;
          default:
            p_CompileContext.main_code.append("0");
            return;
          }
        }

        static bool variable_is_supported(const Variable &p_Variable)
        {
          return p_Variable.is_valid();
        }

        static bool
        variable_has_default_expression(const Variable &p_Variable)
        {
          switch (p_Variable.type) {
          case PinType::Bool:
          case PinType::Number:
          case PinType::String:
          case PinType::Vector2:
          case PinType::Vector3:
          case PinType::Vector4:
          case PinType::Quaternion:
            return true;
          case PinType::Enum:
            return (u64)p_Variable.handle_type != 0;
          default:
            return false;
          }
        }

        static const char *g_GetVariableSpawnPrefix =
            "vs_spawn_syntax_get_variable_";
        static const char *g_SetVariableSpawnPrefix =
            "vs_spawn_syntax_set_variable_";

        static bool string_starts_with(const char *p_Value,
                                       const char *p_Prefix)
        {
          if (!p_Value || !p_Prefix) {
            return false;
          }

          while (*p_Prefix) {
            if (*p_Value != *p_Prefix) {
              return false;
            }
            ++p_Value;
            ++p_Prefix;
          }

          return true;
        }

        static Util::String
        get_variable_name_from_spawn_id(Util::Name p_Id,
                                        const char *p_Prefix)
        {
          const char *l_Value = p_Id.c_str();
          if (!string_starts_with(l_Value, p_Prefix)) {
            return "";
          }

          return Util::String(l_Value + strlen(p_Prefix));
        }

        static void serialize_pin(const Pin &p_Pin,
                                  Util::Serial::Node &p_Node)
        {
          p_Node["display_name"] = p_Pin.display_name;
          p_Node["type"] = pin_type_to_string(p_Pin.type);
          p_Node["string_subtype"] =
              p_Pin.string_subtype == StringSubtype::Name ? "Name"
                                                          : "String";

          switch (p_Pin.number_subtype) {
          case NumberSubtype::Int32:
            p_Node["number_subtype"] = "Int32";
            break;
          case NumberSubtype::UInt32:
            p_Node["number_subtype"] = "UInt32";
            break;
          case NumberSubtype::UInt64:
            p_Node["number_subtype"] = "UInt64";
            break;
          case NumberSubtype::Float:
          default:
            p_Node["number_subtype"] = "Float";
            break;
          }

          p_Node["container_type"] =
              p_Pin.container_type == PinContainerType::List ? "List"
                                                             : "None";
          p_Node["widget"] = p_Pin.widget == PinWidget::DefaultValue
                                 ? "DefaultValue"
                                 : "None";
          p_Node["show_default_value_when_unlinked"] =
              p_Pin.show_default_value_when_unlinked;

          if ((u64)p_Pin.handle_type != 0) {
            p_Node["handle_type"] = (Util::String)p_Pin.handle_type;
          }

          Util::Serial::serialize_variant(p_Node["default_value"],
                                          p_Pin.default_value);
        }

        static void deserialize_pin(Util::Serial::Node &p_Node,
                                    Pin &p_Pin)
        {
          if (p_Node["display_name"]) {
            p_Pin.display_name =
                p_Node["display_name"].as<Util::String>();
          }
          if (p_Node["type"]) {
            p_Pin.type =
                string_to_pin_type(p_Node["type"].as<Util::String>());
          }
          if (p_Node["string_subtype"]) {
            p_Pin.string_subtype =
                p_Node["string_subtype"].as<Util::String>() == "Name"
                    ? StringSubtype::Name
                    : StringSubtype::String;
          }
          if (p_Node["number_subtype"]) {
            const Util::String l_Subtype =
                p_Node["number_subtype"].as<Util::String>();
            if (l_Subtype == "Int32") {
              p_Pin.number_subtype = NumberSubtype::Int32;
            } else if (l_Subtype == "UInt32") {
              p_Pin.number_subtype = NumberSubtype::UInt32;
            } else if (l_Subtype == "UInt64") {
              p_Pin.number_subtype = NumberSubtype::UInt64;
            } else {
              p_Pin.number_subtype = NumberSubtype::Float;
            }
          }
          if (p_Node["container_type"]) {
            p_Pin.container_type =
                p_Node["container_type"].as<Util::String>() == "List"
                    ? PinContainerType::List
                    : PinContainerType::None;
          }
          if (p_Node["widget"]) {
            p_Pin.widget =
                p_Node["widget"].as<Util::String>() == "DefaultValue"
                    ? PinWidget::DefaultValue
                    : PinWidget::None;
          }
          if (p_Node["show_default_value_when_unlinked"]) {
            p_Pin.show_default_value_when_unlinked =
                p_Node["show_default_value_when_unlinked"].as<bool>();
          }
          if (p_Node["handle_type"]) {
            p_Pin.handle_type = Util::TypeIdentifier::from_string(
                p_Node["handle_type"].as<Util::String>());
          }
          if (p_Node["default_value"]) {
            p_Pin.default_value = Util::Serial::deserialize_variant(
                p_Node["default_value"]);
          }
        }

        static void serialize_variable(const Variable &p_Variable,
                                       Util::Serial::Node &p_Node)
        {
          p_Node["name"] = p_Variable.name;
          p_Node["type"] = pin_type_to_string(p_Variable.type);
          p_Node["string_subtype"] =
              p_Variable.string_subtype == StringSubtype::Name
                  ? "Name"
                  : "String";
          switch (p_Variable.number_subtype) {
          case NumberSubtype::Int32:
            p_Node["number_subtype"] = "Int32";
            break;
          case NumberSubtype::UInt32:
            p_Node["number_subtype"] = "UInt32";
            break;
          case NumberSubtype::UInt64:
            p_Node["number_subtype"] = "UInt64";
            break;
          case NumberSubtype::Float:
          default:
            p_Node["number_subtype"] = "Float";
            break;
          }
          p_Node["container_type"] =
              p_Variable.container_type == PinContainerType::List
                  ? "List"
                  : "None";
          if ((u64)p_Variable.handle_type != 0) {
            p_Node["handle_type"] =
                (Util::String)p_Variable.handle_type;
          }
          Util::Serial::serialize_variant(p_Node["default_value"],
                                          p_Variable.default_value);

          if (p_Variable.container_type == PinContainerType::List) {
            p_Variable.list_default_value.serialize(
                p_Node["list_default_value"]);
          }

          if (p_Variable.user_data) {
            p_Variable.user_data->serialize(p_Node["user_data"]);
          }
        }

        static void deserialize_variable(Util::Serial::Node &p_Node,
                                         Variable &p_Variable)
        {
          p_Variable.name = p_Node["name"].as<Util::String>();
          p_Variable.type =
              string_to_pin_type(p_Node["type"].as<Util::String>());
          if (p_Node["string_subtype"]) {
            p_Variable.string_subtype =
                p_Node["string_subtype"].as<Util::String>() == "Name"
                    ? StringSubtype::Name
                    : StringSubtype::String;
          }
          if (p_Node["number_subtype"]) {
            const Util::String l_Subtype =
                p_Node["number_subtype"].as<Util::String>();
            if (l_Subtype == "Int32") {
              p_Variable.number_subtype = NumberSubtype::Int32;
            } else if (l_Subtype == "UInt32") {
              p_Variable.number_subtype = NumberSubtype::UInt32;
            } else if (l_Subtype == "UInt64") {
              p_Variable.number_subtype = NumberSubtype::UInt64;
            } else {
              p_Variable.number_subtype = NumberSubtype::Float;
            }
          }
          if (p_Node["container_type"]) {
            p_Variable.container_type =
                p_Node["container_type"].as<Util::String>() == "List"
                    ? PinContainerType::List
                    : PinContainerType::None;
          }
          if (p_Node["handle_type"]) {
            p_Variable.handle_type =
                Util::TypeIdentifier::from_string(
                    p_Node["handle_type"].as<Util::String>());
          }
          if (p_Node["default_value"]) {
            p_Variable.default_value =
                Util::Serial::deserialize_variant(
                    p_Node["default_value"]);
          }
          p_Variable.list_default_value.reset();
          if (p_Variable.container_type == PinContainerType::List) {
            p_Variable.list_default_value =
                make_variable_list_default(p_Variable.type,
                                           p_Variable.number_subtype,
                                           p_Variable.string_subtype,
                                           p_Variable.handle_type);
            if (p_Variable.list_default_value) {
              // Missing defaults in older documents load as empty
              // lists.
              p_Variable.list_default_value.deserialize(
                  p_Node["list_default_value"]);
            }
          }

          if (p_Node["user_data"]) {
            if (p_Variable.user_data) {
              p_Variable.user_data->deserialize(p_Node["user_data"]);
            }
          }
        }
      } // namespace

      void register_common_node_libraries(Graph &p_Graph)
      {
        BoolNodes::register_nodes(p_Graph);
        CastNodes::register_nodes(p_Graph);
        DebugNodes::register_nodes(p_Graph);
        HandleNodes::register_nodes(p_Graph);
        MathNodes::register_nodes(p_Graph);
        OperatorNodes::register_nodes(p_Graph);
        SyntaxNodes::register_nodes(p_Graph);
        FunctionNodes::register_nodes(p_Graph);
        EnumNodes::register_nodes(p_Graph);
        StructNodes::register_nodes(p_Graph);
        ArrayNodes::register_nodes(p_Graph);
        DelegateNodes::register_nodes(p_Graph);
      }

      ScriptContextRegistry &get_script_context_registry()
      {
        static ScriptContextRegistry l_Registry = [] {
          ScriptContextRegistry l_Result;
          l_Result.register_context({N(vs_context_default),
                                     N(vs_compile_default),
                                     register_common_node_libraries,
                                     {}});
          l_Result.register_context(
              {N(vs_context_ui_controller),
               N(cp_ui_controller),
               [](Graph &p_Graph) {
                 register_common_node_libraries(p_Graph);
                 UiControllerNodes::register_nodes(p_Graph);
               },
               {}});
          l_Result.register_context(
              {N(vs_context_gameplay_system), N(cp_gameplay_system),
               [](Graph &p_Graph) {
                 register_common_node_libraries(p_Graph);
                 GameplaySystemNodes::register_nodes(p_Graph);
               },
               []() -> Util::SharedPtr<VariableUserData> {
                 return Util::make_shared<
                     GameplaySystemVariableUserData>();
               }});
          return l_Result;
        }();
        return l_Registry;
      }

      void ScriptContextRegistry::register_context(
          const ScriptContextDefinition &p_Context)
      {
        contexts[p_Context.name] = p_Context;
      }

      const ScriptContextDefinition *
      ScriptContextRegistry::find_context(
          Util::Name p_ContextName) const
      {
        auto it = contexts.find(p_ContextName);
        return it != contexts.end() ? &it->second : nullptr;
      }

      CompileProfileRegistry &get_compile_profile_registry()
      {
        static CompileProfileRegistry l_Registry = [] {
          CompileProfileRegistry l_Result;
          register_builtin_compile_profiles(l_Result);
          return l_Result;
        }();
        return l_Registry;
      }

      void
      Graph::apply_context(const ScriptContextDefinition &p_Context)
      {
        variable_user_data_factory =
            p_Context.create_variable_user_data;
        if (p_Context.register_node_libraries) {
          p_Context.register_node_libraries(*this);
        }
        for (Variable &i_Variable : variables) {
          if (!i_Variable.user_data && variable_user_data_factory) {
            i_Variable.user_data = variable_user_data_factory();
          }
        }
      }

      void GameplaySystemVariableUserData::serialize(
          Util::Serial::Node &p_Node) const
      {
        p_Node["gamemode_exposed"] = gamemode_exposed;
      }
      void GameplaySystemVariableUserData::deserialize(
          const Util::Serial::Node &p_Node)
      {
        if (p_Node["gamemode_exposed"]) {
          gamemode_exposed = p_Node["gamemode_exposed"].as<bool>();
        }
      }

      void CompileContext::append_indent()
      {
        for (u32 i = 0; i < indentation; ++i) {
          main_code.append("  ");
        }
      }

      void CompileContext::append_line(const Util::String &p_Line)
      {
        append_indent();
        main_code.append(p_Line);
        main_code.append("\n");
      }

      void CompileContext::begin_block(const Util::String &p_Line)
      {
        append_indent();
        main_code.append(p_Line);
        main_code.append("\n");
        append_indent();
        main_code.append("{\n");
        ++indentation;
      }

      void CompileContext::end_block(const Util::String &p_Line)
      {
        if (indentation > 0) {
          --indentation;
        }

        append_indent();
        main_code.append("}");
        if (!p_Line.empty()) {
          main_code.append(p_Line);
        }
        main_code.append("\n");
      }

      static PinId find_execution_output_pin(Graph &p_Graph,
                                             NodeId p_Node)
      {
        for (const Low::Editor::Pin *i_Pin :
             p_Graph.graph.get_node_pins(p_Node)) {
          const Pin *l_Metadata = p_Graph.find_pin(i_Pin->id);
          if (l_Metadata && l_Metadata->type == PinType::Execution &&
              i_Pin->direction == PinDirection::Output) {
            return i_Pin->id;
          }
        }
        return {};
      }

      static void
      emit_compiled_entry_point(Graph &p_Graph,
                                const CompileEntryPoint &p_Entry,
                                CompileContext &p_Context)
      {
        if (!p_Entry.is_valid()) {
          return;
        }

        Util::String l_Signature = p_Entry.function_signature;
        if (l_Signature.empty()) {
          l_Signature =
              Util::String("void ") + p_Entry.function_name + "()";
        }

        p_Context.begin_block(l_Signature);
        p_Graph.continue_compilation(p_Entry.execution_output_pin,
                                     p_Context);
        p_Context.end_block();
        p_Context.main_code.append("\n");
      }

      static void serialize_class_name(const Util::String &p_Name,
                                       Util::Serial::Node &p_Node)
      {
        p_Node["class_name"] = p_Name;
      }

      static void
      deserialize_class_name(const Util::Serial::Node &p_Node,
                             Util::String &p_Name)
      {
        if (p_Node["class_name"]) {
          p_Name = p_Node["class_name"].as<Util::String>();
        }
      }

      template <typename Settings>
      static Util::String
      get_compile_class_name(const Document &p_Document,
                             const char *p_Fallback)
      {
        const Settings *l_Settings =
            p_Document.get_compile_settings<Settings>();
        return l_Settings && !l_Settings->class_name.empty()
                   ? l_Settings->class_name
                   : Util::String(p_Fallback);
      }

      static void begin_script_class(const Util::String &p_Name,
                                     const char *p_Fallback,
                                     const char *p_BaseClass,
                                     CompileContext &p_Context)
      {
        const Util::String l_ClassName =
            make_script_identifier(p_Name, p_Fallback);
        p_Context.begin_block(Util::String("class ") + l_ClassName +
                              ": " + p_BaseClass);
      }

      static void compile_user_functions(Document &p_Document,
                                         CompileContext &p_Context)
      {
        for (FunctionGraph &i_Func : p_Document.functions) {
          if (i_Func.name.empty()) {
            continue;
          }

          const Util::String l_FuncName =
              make_script_identifier(i_Func.name, "function");
          p_Context.begin_block(Util::String("void ") + l_FuncName +
                                "()");

          for (auto &l_NodeObject : i_Func.graph.graph.nodes) {
            const Low::Editor::Node &i_Node = *l_NodeObject;
            const Node *l_Meta = i_Func.graph.find_node(i_Node.id);
            if (!l_Meta ||
                l_Meta->get_name() != N(vs_function_entry)) {
              continue;
            }
            const PinId l_Output =
                find_execution_output_pin(i_Func.graph, i_Node.id);
            if (l_Output.is_valid()) {
              i_Func.graph.continue_compilation(l_Output, p_Context);
            }
            break;
          }

          p_Context.end_block();
          p_Context.main_code.append("\n");
        }
      }

      static void finish_script_class(Document &p_Document,
                                      CompileContext &p_Context)
      {
        compile_user_functions(p_Document, p_Context);
        p_Context.end_block(";");
      }

      void UiControllerCompileProfileSettings::serialize(
          Util::Serial::Node &p_Node) const
      {
        serialize_class_name(class_name, p_Node);
      }

      void UiControllerCompileProfileSettings::deserialize(
          const Util::Serial::Node &p_Node)
      {
        deserialize_class_name(p_Node, class_name);
      }

      std::unique_ptr<CompileProfileSettings>
      UiControllerCompileProfile::create_settings() const
      {
        return std::make_unique<UiControllerCompileProfileSettings>();
      }

      Util::String UiControllerCompileProfile::get_class_name(
          const Document &p_Document) const
      {
        return get_compile_class_name<
            UiControllerCompileProfileSettings>(
            p_Document, "VisualScriptUiController");
      }

      void UiControllerCompileProfile::emit_prelude(
          Graph &p_Graph, CompileContext &p_Context) const
      {
      }

      static void emit_variable_member(const Variable &p_Variable,
                                       CompileContext &p_Context)
      {
        if (!p_Variable.is_valid()) {
          return;
        }

        Util::String l_TypeStr = pin_type_to_script_type_string(
            p_Variable.type, p_Variable.number_subtype,
            p_Variable.string_subtype, p_Variable.handle_type);

        if (l_TypeStr.empty()) {
          return;
        }

        const bool l_IsList =
            p_Variable.container_type == PinContainerType::List;
        if (l_IsList) {
          l_TypeStr = "array<" + l_TypeStr + ">";
        }

        p_Context.append_indent();
        p_Context.main_code.append(l_TypeStr + " " + p_Variable.name);

        if (!l_IsList &&
            variable_has_default_expression(p_Variable)) {
          p_Context.main_code.append(" = ");
          Pin l_DefaultPin;
          l_DefaultPin.type = p_Variable.type;
          l_DefaultPin.string_subtype = p_Variable.string_subtype;
          l_DefaultPin.number_subtype = p_Variable.number_subtype;
          l_DefaultPin.handle_type = p_Variable.handle_type;
          l_DefaultPin.default_value = p_Variable.default_value;
          append_default_value_expression(l_DefaultPin, p_Context);
        } else if (l_IsList) {
        }

        p_Context.main_code.append(";\n");
      }

      static void emit_variable_members(Graph &p_Graph,
                                        CompileContext &p_Context)
      {
        for (const Variable &i_Variable : p_Graph.variables) {
          emit_variable_member(i_Variable, p_Context);
        }
      }

      void UiControllerCompileProfile::emit_members(
          Graph &p_Graph, CompileContext &p_Context) const
      {
        emit_variable_members(p_Graph, p_Context);
      }

      void UiControllerCompileProfile::collect_entry_points(
          Graph &p_Graph,
          Util::List<CompileEntryPoint> &p_EntryPoints) const
      {
        u32 l_EntryIndex = 0;

        for (auto &l_NodeObject : p_Graph.graph.nodes) {
          const Low::Editor::Node &i_Node = *l_NodeObject;
          const Node *l_NodeMetadata = p_Graph.find_node(i_Node.id);
          if (!l_NodeMetadata ||
              l_NodeMetadata->get_name() !=
                  N(vs_uicontroller_element_event)) {
            continue;
          }

          const UiControllerNodes::ElementEventNode *l_Data =
              p_Graph
                  .find_node_as<UiControllerNodes::ElementEventNode>(
                      i_Node.id);

          const PinId l_ExecutionOutputPin =
              find_execution_output_pin(p_Graph, i_Node.id);

          if (!l_ExecutionOutputPin.is_valid()) {
            continue;
          }

          Util::String l_InteractionPrefix = "on_click";
          if (l_Data) {
            switch (l_Data->interaction_type) {
            case UiControllerNodes::InteractionType::MouseEnter:
              l_InteractionPrefix = "on_mouse_enter";
              break;
            case UiControllerNodes::InteractionType::MouseExit:
              l_InteractionPrefix = "on_mouse_exit";
              break;
            case UiControllerNodes::InteractionType::Click:
            default:
              l_InteractionPrefix = "on_click";
              break;
            }
          }

          Util::String l_ElementName =
              l_Data && l_Data->element_name.is_valid()
                  ? Util::String(l_Data->element_name.c_str())
                  : Util::String("element");
          Util::String l_FunctionName = make_script_identifier(
              l_InteractionPrefix + Util::String("_") + l_ElementName,
              Util::String("on_click_element"));

          if (l_Data && l_Data->element_local_id != 0) {
            l_FunctionName += "_";
            l_FunctionName += LOW_TO_STRING(l_Data->element_local_id);
          } else if (l_EntryIndex > 0) {
            l_FunctionName += "_";
            l_FunctionName += LOW_TO_STRING(l_EntryIndex);
          }

          CompileEntryPoint l_Entry;
          l_Entry.node = i_Node.id;
          l_Entry.execution_output_pin = l_ExecutionOutputPin;
          l_Entry.function_name = l_FunctionName;
          l_Entry.function_signature = Util::String("void ") +
                                       l_FunctionName +
                                       "(UI::Element element)";
          p_EntryPoints.push_back(l_Entry);
          ++l_EntryIndex;
        }
      }

      void UiControllerCompileProfile::emit_entry_point(
          Graph &p_Graph, const CompileEntryPoint &p_Entry,
          CompileContext &p_Context) const
      {
        emit_compiled_entry_point(p_Graph, p_Entry, p_Context);
      }

      void UiControllerCompileProfile::compile(
          Document &p_Document, CompileContext &p_Context) const
      {
        Graph &p_Graph = p_Document.graph;
        emit_prelude(p_Graph, p_Context);

        begin_script_class(get_class_name(p_Document), "VisualScript",
                           "UiController", p_Context);
        emit_members(p_Graph, p_Context);

        Util::List<CompileEntryPoint> l_EntryPoints;
        collect_entry_points(p_Graph, l_EntryPoints);
        LOW_LOG_DEBUG << "EP: " << l_EntryPoints.size()
                      << LOW_LOG_END;
        for (int i = 0; i < l_EntryPoints.size(); ++i) {
          LOW_LOG_DEBUG << "Entry: " << l_EntryPoints[i].function_name
                        << LOW_LOG_END;
        }

        for (const CompileEntryPoint &i_Entry : l_EntryPoints) {
          emit_entry_point(p_Graph, i_Entry, p_Context);
        }

        auto l_EmitInteractionDispatcher =
            [&](const char *p_MethodName,
                UiControllerNodes::InteractionType
                    p_InteractionType) {
              p_Context.begin_block(Util::String("void ") +
                                    p_MethodName +
                                    "(UI::Element element)");

              for (const CompileEntryPoint &i_Entry : l_EntryPoints) {
                const UiControllerNodes::ElementEventNode *l_Data =
                    p_Graph.find_node_as<
                        UiControllerNodes::ElementEventNode>(
                        i_Entry.node);
                if (!l_Data ||
                    l_Data->interaction_type != p_InteractionType) {
                  continue;
                }

                if (l_Data->element_local_id != 0) {
                  p_Context.begin_block(
                      Util::String("if (element.local_id == ") +
                      LOW_TO_STRING(l_Data->element_local_id) + ")");
                  p_Context.append_line(i_Entry.function_name +
                                        "(element);");
                  p_Context.end_block();
                } else {
                  p_Context.append_line(i_Entry.function_name +
                                        "(element);");
                }
              }

              p_Context.end_block();
              p_Context.main_code.append("\n");
            };

        l_EmitInteractionDispatcher(
            "on_click", UiControllerNodes::InteractionType::Click);
        l_EmitInteractionDispatcher(
            "on_mouse_enter",
            UiControllerNodes::InteractionType::MouseEnter);
        l_EmitInteractionDispatcher(
            "on_mouse_exit",
            UiControllerNodes::InteractionType::MouseExit);

        finish_script_class(p_Document, p_Context);
      }

      Util::Name DefaultCompileProfile::get_name() const
      {
        return N(vs_compile_default);
      }

      std::unique_ptr<CompileProfileSettings>
      DefaultCompileProfile::create_settings() const
      {
        return std::make_unique<DefaultCompileProfileSettings>();
      }

      void DefaultCompileProfile::collect_entry_points(
          Graph &p_Graph,
          Util::List<CompileEntryPoint> &p_EntryPoints) const
      {
        u32 l_EntryIndex = 0;

        for (auto &l_NodeObject : p_Graph.graph.nodes) {
          const Low::Editor::Node &i_Node = *l_NodeObject;
          Util::List<Low::Editor::Pin *> l_NodePins =
              p_Graph.graph.get_node_pins(i_Node.id);

          bool l_HasExecutionInput = false;
          PinId l_ExecutionOutputPin;

          for (const Low::Editor::Pin *i_Pin : l_NodePins) {
            const Pin *l_PinMetadata = p_Graph.find_pin(i_Pin->id);
            if (!l_PinMetadata ||
                l_PinMetadata->type != PinType::Execution) {
              continue;
            }

            if (i_Pin->direction == PinDirection::Input) {
              l_HasExecutionInput = true;
            } else if (!l_ExecutionOutputPin.is_valid()) {
              l_ExecutionOutputPin = i_Pin->id;
            }
          }

          if (l_HasExecutionInput ||
              !l_ExecutionOutputPin.is_valid()) {
            continue;
          }

          const Node *l_NodeMetadata = p_Graph.find_node(i_Node.id);
          Util::String l_FunctionName = "Entry";
          if (l_NodeMetadata) {
            l_FunctionName = make_script_identifier(
                l_NodeMetadata->get_title(p_Graph),
                Util::String("Entry"));
          }

          if (l_EntryIndex > 0) {
            l_FunctionName += "_";
            l_FunctionName += l_EntryIndex;
          }

          CompileEntryPoint l_Entry;
          l_Entry.node = i_Node.id;
          l_Entry.execution_output_pin = l_ExecutionOutputPin;
          l_Entry.function_name = l_FunctionName;
          l_Entry.function_signature =
              Util::String("void ") + l_FunctionName + "()";
          p_EntryPoints.push_back(l_Entry);
          ++l_EntryIndex;
        }
      }

      void
      DefaultCompileProfile::compile(Document &p_Document,
                                     CompileContext &p_Context) const
      {
        Graph &p_Graph = p_Document.graph;
        p_Context.begin_block("class VisualScript");

        Util::List<CompileEntryPoint> l_EntryPoints;
        collect_entry_points(p_Graph, l_EntryPoints);

        for (const CompileEntryPoint &i_Entry : l_EntryPoints) {
          emit_compiled_entry_point(p_Graph, i_Entry, p_Context);
        }

        finish_script_class(p_Document, p_Context);
      }

      void CompileProfileRegistry::register_profile(
          CompileProfile &p_Profile)
      {
        profiles[p_Profile.get_name()] = &p_Profile;
      }

      CompileProfile *
      CompileProfileRegistry::find_profile(Util::Name p_ProfileName)
      {
        auto it = profiles.find(p_ProfileName);
        if (it == profiles.end()) {
          return nullptr;
        }
        return it->second;
      }

      const CompileProfile *CompileProfileRegistry::find_profile(
          Util::Name p_ProfileName) const
      {
        auto it = profiles.find(p_ProfileName);
        if (it == profiles.end()) {
          return nullptr;
        }
        return it->second;
      }

      void GameplaySystemCompileProfileSettings::serialize(
          Util::Serial::Node &p_Node) const
      {
        serialize_class_name(class_name, p_Node);
      }

      void GameplaySystemCompileProfileSettings::deserialize(
          const Util::Serial::Node &p_Node)
      {
        deserialize_class_name(p_Node, class_name);
      }

      std::unique_ptr<CompileProfileSettings>
      GameplaySystemCompileProfile::create_settings() const
      {
        return std::make_unique<
            GameplaySystemCompileProfileSettings>();
      }

      Util::String GameplaySystemCompileProfile::get_class_name(
          const Document &p_Document) const
      {
        return get_compile_class_name<
            GameplaySystemCompileProfileSettings>(
            p_Document, "VisualScriptGameplaySystem");
      }

      Util::String pin_type_to_script_type_string(
          PinType p_Type, NumberSubtype,
          StringSubtype p_StringSubtype,
          Util::TypeIdentifier p_HandleType)
      {
        switch (p_Type) {
        case PinType::Bool:
          return "bool";
        case PinType::Number:
          return "float";
        case PinType::String:
          return p_StringSubtype == StringSubtype::Name ? "Name"
                                                        : "string";
        case PinType::Vector2:
          return "Vector2";
        case PinType::Vector3:
          return "Vector3";
        case PinType::Vector4:
          return "Vector4";
        case PinType::Quaternion:
          return "Quaternion";
        case PinType::Delegate:
          return "Delegate";
        case PinType::Handle:
          if ((u64)p_HandleType != 0 &&
              Util::Handle::is_registered_type(p_HandleType)) {
            const TypeMetadata &l_Meta = get_type_metadata(
                Util::Handle::type_id(p_HandleType));
            return !l_Meta.fullScriptingTypeString.empty()
                       ? l_Meta.fullScriptingTypeString
                       : l_Meta.fullTypeString;
          }
          return "";
        case PinType::Struct: {
          if ((u64)p_HandleType == 0) {
            return "";
          }
          const Core::Scripting::StructInfo &l_StructInfo =
              Core::Scripting::find_registered_struct_checked(
                  p_HandleType);
          Util::String l_Type;
          if (!l_StructInfo.bind_namespace.empty()) {
            l_Type += l_StructInfo.bind_namespace;
            l_Type += "::";
          }
          l_Type += l_StructInfo.bind_name.c_str();
          return l_Type;
        }
        case PinType::Enum: {
          if ((u64)p_HandleType == 0) {
            return "";
          }
          const Core::Scripting::EnumInfo &l_EnumInfo =
              Core::Scripting::find_registered_enum_checked(
                  p_HandleType);
          Util::String l_Type;
          if (!l_EnumInfo.bind_namespace.empty()) {
            l_Type += l_EnumInfo.bind_namespace;
            l_Type += "::";
          }
          l_Type += l_EnumInfo.bind_name.c_str();
          return l_Type;
        }
        default:
          return "";
        }
      }

      void GameplaySystemCompileProfile::emit_members(
          Graph &p_Graph, CompileContext &p_Context) const
      {
        for (const Variable &i_Variable : p_Graph.variables) {
          const GameplaySystemVariableUserData *i_UserData =
              (GameplaySystemVariableUserData *)
                  i_Variable.user_data.get();
          if (i_UserData->gamemode_exposed) {
            p_Context.append_line("[GameModeExposed]");
          }
          emit_variable_member(i_Variable, p_Context);
        }
      }

      void GameplaySystemCompileProfile::collect_entry_points(
          Graph &p_Graph,
          Util::List<CompileEntryPoint> &p_EntryPoints) const
      {
        for (auto &l_NodeObject : p_Graph.graph.nodes) {
          const Low::Editor::Node &i_Node = *l_NodeObject;
          const Node *l_NodeMetadata = p_Graph.find_node(i_Node.id);
          if (!l_NodeMetadata) {
            continue;
          }

          Util::String l_FunctionName;
          Util::String l_FunctionSignature;

          if (l_NodeMetadata->get_name() ==
              N(vs_gameplay_system_mount)) {
            l_FunctionName = "mount";
            l_FunctionSignature = "void mount()";
          } else if (l_NodeMetadata->get_name() ==
                     N(vs_gameplay_system_tick)) {
            l_FunctionName = "tick";
            l_FunctionSignature = "void tick(float p_Delta)";
          } else if (l_NodeMetadata->get_name() ==
                     N(vs_gameplay_system_unmount)) {
            l_FunctionName = "unmount";
            l_FunctionSignature = "void unmount()";
          } else if (l_NodeMetadata->get_name() ==
                     N(vs_gameplay_system_resume)) {
            l_FunctionName = "resume";
            l_FunctionSignature = "void resume()";
          } else if (l_NodeMetadata->get_name() ==
                     N(vs_gameplay_system_suspend)) {
            l_FunctionName = "suspend";
            l_FunctionSignature = "void suspend()";
          } else {
            continue;
          }

          const PinId l_ExecutionOutputPin =
              find_execution_output_pin(p_Graph, i_Node.id);

          if (!l_ExecutionOutputPin.is_valid()) {
            continue;
          }

          CompileEntryPoint l_Entry;
          l_Entry.node = i_Node.id;
          l_Entry.execution_output_pin = l_ExecutionOutputPin;
          l_Entry.function_name = l_FunctionName;
          l_Entry.function_signature = l_FunctionSignature;
          p_EntryPoints.push_back(l_Entry);
        }
      }

      void GameplaySystemCompileProfile::compile(
          Document &p_Document, CompileContext &p_Context) const
      {
        Graph &p_Graph = p_Document.graph;

        p_Context.main_code.append("[DisplayName=\"")
            .append(Util::PathHelper::get_base_name_no_ext(
                Registry::find_path(p_Document.unique_id)))
            .append("\"]")
            .endl();
        begin_script_class(get_class_name(p_Document),
                           "VisualScriptGameplaySystem",
                           "GameplaySystem", p_Context);
        emit_members(p_Graph, p_Context);

        Util::List<CompileEntryPoint> l_EntryPoints;
        collect_entry_points(p_Graph, l_EntryPoints);

        bool l_HasMount = false;
        bool l_HasUnmount = false;
        bool l_HasResume = false;
        bool l_HasSuspend = false;
        bool l_HasTick = false;

        for (const CompileEntryPoint &i_Entry : l_EntryPoints) {
          if (!i_Entry.is_valid()) {
            continue;
          }

          if (i_Entry.function_name == "mount") {
            l_HasMount = true;
          } else if (i_Entry.function_name == "tick") {
            l_HasTick = true;
          } else if (i_Entry.function_name == "unmount") {
            l_HasUnmount = true;
          } else if (i_Entry.function_name == "resume") {
            l_HasResume = true;
          } else if (i_Entry.function_name == "suspend") {
            l_HasSuspend = true;
          }

          emit_compiled_entry_point(p_Graph, i_Entry, p_Context);
        }

        if (!l_HasMount) {
          p_Context.begin_block("void mount()");
          p_Context.end_block();
          p_Context.main_code.append("\n");
        }
        if (!l_HasUnmount) {
          p_Context.begin_block("void unmount()");
          p_Context.end_block();
          p_Context.main_code.append("\n");
        }
        if (!l_HasResume) {
          p_Context.begin_block("void resume()");
          p_Context.end_block();
          p_Context.main_code.append("\n");
        }
        if (!l_HasSuspend) {
          p_Context.begin_block("void suspend()");
          p_Context.end_block();
          p_Context.main_code.append("\n");
        }
        if (!l_HasTick) {
          p_Context.begin_block("void tick(float p_Delta)");
          p_Context.end_block();
          p_Context.main_code.append("\n");
        }

        finish_script_class(p_Document, p_Context);
      }

      void register_builtin_compile_profiles(
          CompileProfileRegistry &p_ProfileRegistry)
      {
        static DefaultCompileProfile g_DefaultCompileProfile;
        static UiControllerCompileProfile
            g_UiControllerCompileProfile;
        static GameplaySystemCompileProfile
            g_GameplaySystemCompileProfile;
        p_ProfileRegistry.register_profile(g_DefaultCompileProfile);
        p_ProfileRegistry.register_profile(
            g_UiControllerCompileProfile);
        p_ProfileRegistry.register_profile(
            g_GameplaySystemCompileProfile);
      }

      std::unique_ptr<Low::Editor::Node> Node::clone() const
      {
        LOW_ASSERT(m_Factory,
                   "Node is missing its registered factory");
        auto l_Copy = m_Factory();
        l_Copy->m_Factory = m_Factory;
        l_Copy->id = id;
        l_Copy->position = position;
        l_Copy->spawn_entry = spawn_entry;
        Util::Serial::Node l_Data;
        serialize(l_Data);
        l_Copy->deserialize(l_Data);
        return l_Copy;
      }

      void TypedNode::serialize(Util::Serial::Node &p_Data) const
      {
        if ((u64)handle_type != 0) {
          p_Data["handle_type"] = (Util::String)handle_type;
        }
        if (member_name.is_valid()) {
          p_Data["member_name"] = member_name;
        }
      }
      void TypedNode::deserialize(const Util::Serial::Node &p_Data)
      {
        if (p_Data["handle_type"]) {
          handle_type = Util::TypeIdentifier::from_string(
              p_Data["handle_type"].as<Util::String>());
        }
        if (p_Data["member_name"]) {
          member_name = p_Data["member_name"].as<Util::Name>();
        }
      }
      void VariableNode::serialize(Util::Serial::Node &p_Data) const
      {
        p_Data["variable_name"] = variable_name;
      }
      void VariableNode::deserialize(const Util::Serial::Node &p_Data)
      {
        if (p_Data["variable_name"]) {
          variable_name = p_Data["variable_name"].as<Util::String>();
        }
      }

      NodeGraphMutationResult<Node>
      Graph::add_node(std::unique_ptr<Node> p_Node,
                      const NodeGraphSchema *p_Schema)
      {
        NodeGraphMutationResult<Node> l_Result;
        const auto *l_Type =
            p_Node ? find_node_type(p_Node->get_name()) : nullptr;
        if (!l_Type) {
          l_Result.validation_result =
              NodeGraphValidationResult::InvalidNode;
          return l_Result;
        }
        p_Node->m_Factory = l_Type->create;
        auto l_Base = graph.add_node(std::move(p_Node), p_Schema);
        return {l_Base.validation_result,
                static_cast<Node *>(l_Base.value)};
      }

      NodeGraphMutationResult<Pin>
      Graph::add_pin(const Pin &p_Pin,
                     const NodeGraphSchema *p_Schema)
      {
        Pin l_Pin = p_Pin;
        if (l_Pin.type != PinType::Execution &&
            l_Pin.type != PinType::Dynamic &&
            l_Pin.type != PinType::Delegate &&
            l_Pin.default_value.get_type() !=
                pin_to_variant_type(l_Pin)) {
          l_Pin.default_value = default_value_for_pin(l_Pin);
        }
        auto l_BaseResult = graph.add_pin(l_Pin, p_Schema);
        return {l_BaseResult.validation_result,
                static_cast<Pin *>(l_BaseResult.value)};
      }

      NodeGraphMutationResult<Low::Editor::Link>
      Graph::add_link(const Low::Editor::Link &p_Link,
                      const NodeGraphSchema *p_Schema)
      {
        NodeGraphMutationResult<Low::Editor::Link> l_Result =
            graph.add_link(p_Link, p_Schema);

        if (!l_Result.succeeded()) {
          return l_Result;
        }

        const Low::Editor::Pin *l_StartPin =
            graph.find_pin(p_Link.start_pin);
        const Low::Editor::Pin *l_EndPin =
            graph.find_pin(p_Link.end_pin);

        if (l_StartPin) {
          const Node *l_NodeMetadata = find_node(l_StartPin->node);
          const Node *l_NodeInstance = l_NodeMetadata;
          if (l_NodeInstance) {
            l_NodeInstance->on_pin_connected(*this, l_StartPin->id,
                                             p_Link.end_pin);
          }
        }

        if (l_EndPin) {
          const Node *l_NodeMetadata = find_node(l_EndPin->node);
          const Node *l_NodeInstance = l_NodeMetadata;
          if (l_NodeInstance) {
            l_NodeInstance->on_pin_connected(*this, l_EndPin->id,
                                             p_Link.start_pin);
          }
        }

        return l_Result;
      }

      bool Graph::remove_node(NodeId p_NodeId)
      {
        const Node *l_NodeMeta = find_node(p_NodeId);
        if (l_NodeMeta) {
          const Node *l_NodeInstance = l_NodeMeta;
          if (l_NodeInstance &&
              !l_NodeInstance->is_deletable(*this)) {
            return false;
          }
        }

        return graph.remove_node(p_NodeId);
      }

      bool Graph::remove_pin(PinId p_PinId)
      {
        return graph.remove_pin(p_PinId);
      }

      bool Graph::remove_link(LinkId p_LinkId)
      {
        return graph.remove_link(p_LinkId);
      }

      Node *Graph::find_node(NodeId p_NodeId)
      {
        return dynamic_cast<Node *>(graph.find_node(p_NodeId));
      }

      const Node *Graph::find_node(NodeId p_NodeId) const
      {
        return dynamic_cast<const Node *>(graph.find_node(p_NodeId));
      }

      Node *Graph::find_node_checked(NodeId p_NodeId)
      {
        Node *l_Node = find_node(p_NodeId);
        LOW_ASSERT(l_Node,
                   "Could not find visual scripting node by id");
        return l_Node;
      }

      const Node *Graph::find_node_checked(NodeId p_NodeId) const
      {
        const Node *l_Node = find_node(p_NodeId);
        LOW_ASSERT(l_Node,
                   "Could not find visual scripting node by id");
        return l_Node;
      }

      Pin *Graph::find_pin(PinId p_PinId)
      {
        return dynamic_cast<Pin *>(graph.find_pin(p_PinId));
      }

      const Pin *Graph::find_pin(PinId p_PinId) const
      {
        return dynamic_cast<const Pin *>(graph.find_pin(p_PinId));
      }

      Pin *Graph::find_pin_checked(PinId p_PinId)
      {
        Pin *l_Pin = find_pin(p_PinId);
        LOW_ASSERT(l_Pin,
                   "Could not find visual scripting pin by id");
        return l_Pin;
      }

      const Pin *Graph::find_pin_checked(PinId p_PinId) const
      {
        const Pin *l_Pin = find_pin(p_PinId);
        LOW_ASSERT(l_Pin,
                   "Could not find visual scripting pin by id");
        return l_Pin;
      }

      Util::List<Pin *> Graph::get_node_pins(NodeId p_NodeId)
      {
        Util::List<Pin *> l_Result;
        for (Low::Editor::Pin *i_Pin :
             graph.get_node_pins(p_NodeId)) {
          Pin *l_PinMetadata = dynamic_cast<Pin *>(i_Pin);
          if (l_PinMetadata) {
            l_Result.push_back(l_PinMetadata);
          }
        }
        return l_Result;
      }

      Util::List<const Pin *>
      Graph::get_node_pins(NodeId p_NodeId) const
      {
        Util::List<const Pin *> l_Result;
        for (const Low::Editor::Pin *i_Pin :
             graph.get_node_pins(p_NodeId)) {
          const Pin *l_PinMetadata = dynamic_cast<const Pin *>(i_Pin);
          if (l_PinMetadata) {
            l_Result.push_back(l_PinMetadata);
          }
        }
        return l_Result;
      }

      Util::List<Pin *> Graph::get_input_pins(NodeId p_NodeId)
      {
        Util::List<Pin *> l_Result;
        for (Low::Editor::Pin *i_Pin :
             graph.get_input_pins(p_NodeId)) {
          Pin *l_PinMetadata = dynamic_cast<Pin *>(i_Pin);
          if (l_PinMetadata) {
            l_Result.push_back(l_PinMetadata);
          }
        }
        return l_Result;
      }

      Util::List<const Pin *>
      Graph::get_input_pins(NodeId p_NodeId) const
      {
        Util::List<const Pin *> l_Result;
        for (const Low::Editor::Pin *i_Pin :
             graph.get_input_pins(p_NodeId)) {
          const Pin *l_PinMetadata = dynamic_cast<const Pin *>(i_Pin);
          if (l_PinMetadata) {
            l_Result.push_back(l_PinMetadata);
          }
        }
        return l_Result;
      }

      Util::List<Pin *> Graph::get_output_pins(NodeId p_NodeId)
      {
        Util::List<Pin *> l_Result;
        for (Low::Editor::Pin *i_Pin :
             graph.get_output_pins(p_NodeId)) {
          Pin *l_PinMetadata = dynamic_cast<Pin *>(i_Pin);
          if (l_PinMetadata) {
            l_Result.push_back(l_PinMetadata);
          }
        }
        return l_Result;
      }

      Util::List<const Pin *>
      Graph::get_output_pins(NodeId p_NodeId) const
      {
        Util::List<const Pin *> l_Result;
        for (const Low::Editor::Pin *i_Pin :
             graph.get_output_pins(p_NodeId)) {
          const Pin *l_PinMetadata = dynamic_cast<const Pin *>(i_Pin);
          if (l_PinMetadata) {
            l_Result.push_back(l_PinMetadata);
          }
        }
        return l_Result;
      }

      Pin *Graph::find_input_pin(NodeId p_NodeId,
                                 const Util::String &p_DisplayName)
      {
        for (Low::Editor::Pin *i_Pin :
             graph.get_input_pins(p_NodeId)) {
          Pin *l_PinMetadata = dynamic_cast<Pin *>(i_Pin);
          if (l_PinMetadata &&
              l_PinMetadata->display_name == p_DisplayName) {
            return l_PinMetadata;
          }
        }

        return nullptr;
      }

      const Pin *
      Graph::find_input_pin(NodeId p_NodeId,
                            const Util::String &p_DisplayName) const
      {
        for (const Low::Editor::Pin *i_Pin :
             graph.get_input_pins(p_NodeId)) {
          const Pin *l_PinMetadata = dynamic_cast<const Pin *>(i_Pin);
          if (l_PinMetadata &&
              l_PinMetadata->display_name == p_DisplayName) {
            return l_PinMetadata;
          }
        }

        return nullptr;
      }

      Pin *Graph::find_output_pin(NodeId p_NodeId,
                                  const Util::String &p_DisplayName)
      {
        for (Low::Editor::Pin *i_Pin :
             graph.get_output_pins(p_NodeId)) {
          Pin *l_PinMetadata = dynamic_cast<Pin *>(i_Pin);
          if (l_PinMetadata &&
              l_PinMetadata->display_name == p_DisplayName) {
            return l_PinMetadata;
          }
        }

        return nullptr;
      }

      const Pin *
      Graph::find_output_pin(NodeId p_NodeId,
                             const Util::String &p_DisplayName) const
      {
        for (const Low::Editor::Pin *i_Pin :
             graph.get_output_pins(p_NodeId)) {
          const Pin *l_PinMetadata = dynamic_cast<const Pin *>(i_Pin);
          if (l_PinMetadata &&
              l_PinMetadata->display_name == p_DisplayName) {
            return l_PinMetadata;
          }
        }

        return nullptr;
      }

      Pin *
      Graph::find_input_pin_checked(NodeId p_NodeId,
                                    const Util::String &p_DisplayName)
      {
        Pin *l_Pin = find_input_pin(p_NodeId, p_DisplayName);
        LOW_ASSERT(l_Pin,
                   "Could not find visual scripting input pin");
        return l_Pin;
      }

      const Pin *Graph::find_input_pin_checked(
          NodeId p_NodeId, const Util::String &p_DisplayName) const
      {
        const Pin *l_Pin = find_input_pin(p_NodeId, p_DisplayName);
        LOW_ASSERT(l_Pin,
                   "Could not find visual scripting input pin");
        return l_Pin;
      }

      Pin *Graph::find_output_pin_checked(
          NodeId p_NodeId, const Util::String &p_DisplayName)
      {
        Pin *l_Pin = find_output_pin(p_NodeId, p_DisplayName);
        LOW_ASSERT(l_Pin,
                   "Could not find visual scripting output pin");
        return l_Pin;
      }

      const Pin *Graph::find_output_pin_checked(
          NodeId p_NodeId, const Util::String &p_DisplayName) const
      {
        const Pin *l_Pin = find_output_pin(p_NodeId, p_DisplayName);
        LOW_ASSERT(l_Pin,
                   "Could not find visual scripting output pin");
        return l_Pin;
      }

      bool Graph::add_variable(const Variable &p_Variable)
      {
        if (!variable_is_supported(p_Variable) ||
            find_variable(p_Variable.name)) {
          return false;
        }

        Variable l_Variable = p_Variable;
        if (!l_Variable.user_data && variable_user_data_factory) {
          l_Variable.user_data = variable_user_data_factory();
        }
        variables.push_back(l_Variable);
        return true;
      }

      bool Graph::remove_variable(const Util::String &p_Name)
      {
        for (auto it = variables.begin(); it != variables.end();
             ++it) {
          if (it->name == p_Name) {
            variables.erase(it);
            return true;
          }
        }

        return false;
      }

      Variable *Graph::find_variable(const Util::String &p_Name)
      {
        for (Variable &i_Variable : variables) {
          if (i_Variable.name == p_Name) {
            return &i_Variable;
          }
        }

        return nullptr;
      }

      const Variable *
      Graph::find_variable(const Util::String &p_Name) const
      {
        for (const Variable &i_Variable : variables) {
          if (i_Variable.name == p_Name) {
            return &i_Variable;
          }
        }

        return nullptr;
      }

      void
      Graph::register_spawn_entry(const NodeSpawnEntry &p_SpawnEntry)
      {
        spawn_entries[p_SpawnEntry.id] = p_SpawnEntry;
      }

      const NodeTypeDefinition *
      Graph::find_node_type(Util::Name p_Name) const
      {
        auto it = node_types.find(p_Name);
        return it != node_types.end() ? &it->second : nullptr;
      }

      NodeSpawnEntry *
      Graph::find_spawn_entry(Util::Name p_SpawnEntryId)
      {
        auto it = spawn_entries.find(p_SpawnEntryId);
        return it != spawn_entries.end() ? &it->second : nullptr;
      }

      const NodeSpawnEntry *
      Graph::find_spawn_entry(Util::Name p_SpawnEntryId) const
      {
        auto it = spawn_entries.find(p_SpawnEntryId);
        return it != spawn_entries.end() ? &it->second : nullptr;
      }

      Util::List<const NodeSpawnEntry *>
      Graph::get_spawn_entries() const
      {
        Util::List<const NodeSpawnEntry *> l_Entries;

        for (auto it = spawn_entries.begin();
             it != spawn_entries.end(); ++it) {
          l_Entries.push_back(&it->second);
        }

        return l_Entries;
      }

      NodeGraphMutationResult<Node> Graph::create_node(
          Util::Name p_NodeType, const Math::Vector2 &p_Position,
          const NodeGraphSchema *p_Schema,
          const std::function<void(Node &)> &p_Initialize)
      {
        NodeGraphMutationResult<Node> l_Result;
        const auto *l_Type = find_node_type(p_NodeType);
        if (!l_Type || !l_Type->create) {
          l_Result.validation_result =
              NodeGraphValidationResult::InvalidNode;
          return l_Result;
        }
        auto l_Node = l_Type->create();
        l_Node->id = allocate_node_id();
        l_Node->position = p_Position;
        if (p_Initialize) {
          p_Initialize(*l_Node);
        }
        l_Result = add_node(std::move(l_Node), p_Schema);
        if (l_Result.succeeded()) {
          l_Result.value->setup_default_pins(*this, p_Schema);
        }
        return l_Result;
      }

      NodeGraphMutationResult<Node>
      Graph::create_node_from_spawn_entry(
          Util::Name p_SpawnEntryId, const Math::Vector2 &p_Position,
          const NodeGraphSchema *p_Schema)
      {
        const auto *l_Entry = find_spawn_entry(p_SpawnEntryId);
        if (!l_Entry || !l_Entry->is_valid()) {
          return {NodeGraphValidationResult::InvalidNode, nullptr};
        }
        return create_node(l_Entry->node_type, p_Position, p_Schema,
                           [this, l_Entry](Node &p_Node) {
                             p_Node.spawn_entry = l_Entry->id;
                             if (l_Entry->initialize_node) {
                               l_Entry->initialize_node(*this,
                                                        p_Node);
                             }
                           });
      }

      bool Graph::is_pin_connected(PinId p_PinId) const
      {
        for (const Low::Editor::Link &i_Link : graph.links) {
          if (i_Link.start_pin == p_PinId ||
              i_Link.end_pin == p_PinId) {
            return true;
          }
        }

        return false;
      }

      PinId Graph::get_connected_pin(PinId p_PinId) const
      {
        for (const Low::Editor::Link &i_Link : graph.links) {
          if (i_Link.start_pin == p_PinId) {
            return i_Link.end_pin;
          }
          if (i_Link.end_pin == p_PinId) {
            return i_Link.start_pin;
          }
        }

        return {};
      }

      Util::List<PinId> Graph::get_connected_pins(PinId p_PinId) const
      {
        Util::List<PinId> l_Result;

        for (const Low::Editor::Link &i_Link : graph.links) {
          if (i_Link.start_pin == p_PinId) {
            l_Result.push_back(i_Link.end_pin);
          } else if (i_Link.end_pin == p_PinId) {
            l_Result.push_back(i_Link.start_pin);
          }
        }

        return l_Result;
      }

      void Graph::compile_node(NodeId p_NodeId,
                               CompileContext &p_CompileContext) const
      {
        const Node *l_NodeMetadata = find_node(p_NodeId);
        if (!l_NodeMetadata) {
          return;
        }

        const Node *l_NodeInstance = l_NodeMetadata;
        if (!l_NodeInstance) {
          return;
        }

        l_NodeInstance->compile(*const_cast<Graph *>(this),
                                p_CompileContext);
      }

      void Graph::continue_compilation(
          PinId p_ExecutionOutputPinId,
          CompileContext &p_CompileContext) const
      {
        const Low::Editor::Pin *l_OutputPin =
            graph.find_pin(p_ExecutionOutputPinId);
        const Pin *l_OutputPinMetadata =
            find_pin(p_ExecutionOutputPinId);

        if (!l_OutputPin || !l_OutputPinMetadata ||
            l_OutputPin->direction != PinDirection::Output ||
            l_OutputPinMetadata->type != PinType::Execution) {
          return;
        }

        for (PinId i_ConnectedPinId :
             get_connected_pins(p_ExecutionOutputPinId)) {
          const Low::Editor::Pin *l_ConnectedPin =
              graph.find_pin(i_ConnectedPinId);
          if (!l_ConnectedPin) {
            continue;
          }

          compile_node(l_ConnectedPin->node, p_CompileContext);
        }
      }

      void
      Graph::compile_input_pin(PinId p_InputPinId,
                               CompileContext &p_CompileContext) const
      {
        const Low::Editor::Pin *l_InputPin =
            graph.find_pin(p_InputPinId);
        const Pin *l_InputPinMetadata = find_pin(p_InputPinId);

        if (!l_InputPin || !l_InputPinMetadata ||
            l_InputPin->direction != PinDirection::Input) {
          return;
        }

        if (is_pin_connected(p_InputPinId)) {
          const PinId l_ConnectedPinId =
              get_connected_pin(p_InputPinId);
          const Low::Editor::Pin *l_ConnectedPin =
              graph.find_pin(l_ConnectedPinId);

          if (!l_ConnectedPin) {
            append_default_value_expression(*l_InputPinMetadata,
                                            p_CompileContext);
            return;
          }

          const Node *l_ConnectedNodeMetadata =
              find_node(l_ConnectedPin->node);
          if (!l_ConnectedNodeMetadata) {
            append_default_value_expression(*l_InputPinMetadata,
                                            p_CompileContext);
            return;
          }

          const Node *l_ConnectedNodeInstance =
              l_ConnectedNodeMetadata;
          if (!l_ConnectedNodeInstance) {
            append_default_value_expression(*l_InputPinMetadata,
                                            p_CompileContext);
            return;
          }

          const Pin *l_ConnectedPinMetadata =
              find_pin(l_ConnectedPinId);
          if (l_ConnectedPinMetadata &&
              l_InputPinMetadata->type == PinType::String &&
              l_ConnectedPinMetadata->type == PinType::String &&
              l_InputPinMetadata->string_subtype !=
                  l_ConnectedPinMetadata->string_subtype) {
            if (l_InputPinMetadata->string_subtype ==
                    StringSubtype::String &&
                l_ConnectedPinMetadata->string_subtype ==
                    StringSubtype::Name) {
              p_CompileContext.main_code.append("Low::Util::String(");
              l_ConnectedNodeInstance->compile_output_pin(
                  *const_cast<Graph *>(this), l_ConnectedPinId,
                  p_CompileContext);
              p_CompileContext.main_code.append(".c_str())");
              return;
            }

            if (l_InputPinMetadata->string_subtype ==
                    StringSubtype::Name &&
                l_ConnectedPinMetadata->string_subtype ==
                    StringSubtype::String) {
              p_CompileContext.main_code.append(
                  "Low::Util::Name::from_string(");
              l_ConnectedNodeInstance->compile_output_pin(
                  *const_cast<Graph *>(this), l_ConnectedPinId,
                  p_CompileContext);
              p_CompileContext.main_code.append(")");
              return;
            }
          }

          l_ConnectedNodeInstance->compile_output_pin(
              *const_cast<Graph *>(this), l_ConnectedPinId,
              p_CompileContext);
          return;
        }

        append_default_value_expression(*l_InputPinMetadata,
                                        p_CompileContext);
      }

      void Graph::serialize(Util::Serial::Node &p_Node) const
      {
        p_Node["id_counter"] = Util::U64Id{id_counter};

        for (const Variable &i_Variable : variables) {
          Util::Serial::Node i_VariableNode;
          serialize_variable(i_Variable, i_VariableNode);
          p_Node["variables"].push_back(i_VariableNode);
        }

        for (auto &l_NodeObject : graph.nodes) {
          const Low::Editor::Node &i_Node = *l_NodeObject;
          const Node *l_NodeMetadata = find_node(i_Node.id);
          if (!l_NodeMetadata) {
            continue;
          }

          Util::Serial::Node i_NodeNode;
          i_NodeNode["id"] = Util::U64Id{i_Node.id.value};
          i_NodeNode["position"] = i_Node.position;
          i_NodeNode["node_class"] = l_NodeMetadata->get_name();

          if (l_NodeMetadata->spawn_entry.is_valid()) {
            i_NodeNode["spawn_entry"] = l_NodeMetadata->spawn_entry;
          }
          l_NodeMetadata->serialize(i_NodeNode["node_data"]);

          for (const Low::Editor::Pin *i_Pin :
               graph.get_node_pins(i_Node.id)) {
            const Pin *l_PinMetadata = find_pin(i_Pin->id);
            if (!l_PinMetadata) {
              continue;
            }

            Util::Serial::Node i_PinNode;
            i_PinNode["id"] = Util::U64Id{i_Pin->id.value};
            i_PinNode["direction"] =
                i_Pin->direction == PinDirection::Input ? "Input"
                                                        : "Output";
            serialize_pin(*l_PinMetadata, i_PinNode);
            i_NodeNode["pins"].push_back(i_PinNode);
          }

          p_Node["nodes"].push_back(i_NodeNode);
        }

        for (const Low::Editor::Link &i_Link : graph.links) {
          Util::Serial::Node i_LinkNode;
          i_LinkNode["id"] = Util::U64Id{i_Link.id.value};
          i_LinkNode["start_pin"] =
              Util::U64Id{i_Link.start_pin.value};
          i_LinkNode["end_pin"] = Util::U64Id{i_Link.end_pin.value};
          p_Node["links"].push_back(i_LinkNode);
        }
      }

      void Graph::deserialize(Util::Serial::Node &p_Node)
      {
        graph.nodes.clear();
        graph.pins.clear();
        graph.links.clear();
        variables.clear();

        id_counter = p_Node["id_counter"]
                         ? (u64)p_Node["id_counter"].as<Util::U64Id>()
                         : 1ull;

        if (p_Node["variables"]) {
          for (auto [_, i_VariableNode] : p_Node["variables"]) {
            Variable i_Variable;
            if (variable_user_data_factory) {
              i_Variable.user_data = variable_user_data_factory();
            }
            deserialize_variable(i_VariableNode, i_Variable);

            add_variable(i_Variable);
          }
        }

        u64 l_MaxId = 0;

        if (p_Node["nodes"]) {
          for (auto [_, i_NodeNode] : p_Node["nodes"]) {
            if (i_NodeNode["id"]) {
              l_MaxId = LOW_MATH_MAX(
                  l_MaxId, (u64)i_NodeNode["id"].as<Util::U64Id>());
            }

            if (i_NodeNode["pins"]) {
              for (auto [_, i_PinNode] : i_NodeNode["pins"]) {
                if (i_PinNode["id"]) {
                  l_MaxId = LOW_MATH_MAX(
                      l_MaxId,
                      (u64)i_PinNode["id"].as<Util::U64Id>());
                }
              }
            }
          }
        }

        if (p_Node["links"]) {
          for (auto [_, i_LinkNode] : p_Node["links"]) {
            if (i_LinkNode["id"]) {
              l_MaxId = LOW_MATH_MAX(
                  l_MaxId, (u64)i_LinkNode["id"].as<Util::U64Id>());
            }
            if (i_LinkNode["start_pin"]) {
              l_MaxId = LOW_MATH_MAX(
                  l_MaxId,
                  (u64)i_LinkNode["start_pin"].as<Util::U64Id>());
            }
            if (i_LinkNode["end_pin"]) {
              l_MaxId = LOW_MATH_MAX(
                  l_MaxId,
                  (u64)i_LinkNode["end_pin"].as<Util::U64Id>());
            }
          }
        }

        id_counter = LOW_MATH_MAX(id_counter, l_MaxId + 1);

        if (p_Node["nodes"]) {
          for (auto [_, i_NodeNode] : p_Node["nodes"]) {
            const Util::Name l_NodeTypeName =
                i_NodeNode["node_class"].as<Util::Name>();
            const auto *l_Type = find_node_type(l_NodeTypeName);
            LOW_ASSERT(l_Type && l_Type->create,
                       "Could not find node type during VisualScript "
                       "deserialization");
            if (!l_Type || !l_Type->create) {
              continue;
            }
            auto l_Instance = l_Type->create();
            l_Instance->id =
                NodeId{(u64)i_NodeNode["id"].as<Util::U64Id>()};
            l_Instance->position =
                i_NodeNode["position"].as<Math::Vector2>();
            if (i_NodeNode["spawn_entry"]) {
              l_Instance->spawn_entry =
                  i_NodeNode["spawn_entry"].as<Util::Name>();
            }
            // Older files stored these selections beside structural
            // fields.
            Util::Serial::Node l_Data = i_NodeNode["node_data"];
            for (const char *i_Key :
                 {"variable_name", "function_name", "handle_type",
                  "member_name"}) {
              if (i_NodeNode[i_Key] && !l_Data[i_Key]) {
                l_Data[i_Key] = i_NodeNode[i_Key];
              }
            }
            l_Instance->deserialize(l_Data);
            Node *l_NodePointer = l_Instance.get();
            auto l_AddNodeResult =
                add_node(std::move(l_Instance), nullptr);
            if (!l_AddNodeResult.succeeded()) {
              LOW_LOG_ERROR
                  << "Failed to restore visual script node: "
                  << l_NodeTypeName << LOW_LOG_END;
              continue;
            }
            Node &l_Node = *l_NodePointer;
            l_MaxId = LOW_MATH_MAX(l_MaxId, l_Node.id.value);

            if (i_NodeNode["pins"] && i_NodeNode["pins"].size() > 0) {
              for (auto [_, i_PinNode] : i_NodeNode["pins"]) {
                Pin l_Pin;
                l_Pin.id =
                    PinId{(u64)i_PinNode["id"].as<Util::U64Id>()};
                l_Pin.node = l_Node.id;
                l_Pin.direction =
                    i_PinNode["direction"].as<Util::String>() ==
                            "Input"
                        ? PinDirection::Input
                        : PinDirection::Output;

                deserialize_pin(i_PinNode, l_Pin);

                NodeGraphMutationResult<Pin> l_AddPinResult =
                    add_pin(l_Pin, nullptr);
                LOW_ASSERT(l_AddPinResult.succeeded(),
                           "Could not add serialized pin during "
                           "VisualScript "
                           "graph deserialization");
                if (!l_AddPinResult.succeeded()) {
                  LOW_LOG_ERROR
                      << "[VisualScript::deserialize] Failed to add "
                         "pin "
                      << "id=" << Util::hash_to_string(l_Pin.id.value)
                      << " node="
                      << Util::hash_to_string(l_Node.id.value)
                      << " validation="
                      << node_graph_validation_result_to_string(
                             l_AddPinResult.validation_result)
                      << LOW_LOG_END;
                }

                l_MaxId = LOW_MATH_MAX(l_MaxId, l_Pin.id.value);
              }
            } else {
              l_Node.setup_default_pins(*this, nullptr);
            }
          }
        }

        if (p_Node["links"]) {
          for (auto [_, i_LinkNode] : p_Node["links"]) {
            Low::Editor::Link l_Link;
            l_Link.id =
                LinkId{(u64)i_LinkNode["id"].as<Util::U64Id>()};
            l_Link.start_pin =
                PinId{(u64)i_LinkNode["start_pin"].as<Util::U64Id>()};
            l_Link.end_pin =
                PinId{(u64)i_LinkNode["end_pin"].as<Util::U64Id>()};
            NodeGraphMutationResult<Low::Editor::Link>
                l_AddLinkResult = graph.add_link(l_Link, nullptr);
            l_MaxId = LOW_MATH_MAX(l_MaxId, l_Link.id.value);
          }
        }

        id_counter = LOW_MATH_MAX(id_counter, l_MaxId + 1);
      }

      NodeId Graph::allocate_node_id()
      {
        return NodeId{id_counter++};
      }

      PinId Graph::allocate_pin_id()
      {
        return PinId{id_counter++};
      }

      Util::String Node::get_title(const Graph &p_Graph) const
      {
        (void)p_Graph;
        return Util::StringHelper::prettify_name(get_name());
      }

      Util::String Node::get_subtitle(const Graph &p_Graph) const
      {
        (void)p_Graph;
        return "";
      }

      Util::String Node::get_category(const Graph &p_Graph) const
      {
        (void)p_Graph;
        return "";
      }

      Util::String Node::get_icon(const Graph &p_Graph) const
      {
        (void)p_Graph;
        return LOW_GUI_ICON_ELEMENT;
      }

      ImU32 Node::get_color(const Graph &p_Graph) const
      {
        (void)p_Graph;
        return IM_COL32(92, 96, 112, 255);
      }

      void
      Node::compile_input_pin(Graph &p_Graph, PinId p_PinId,
                              CompileContext &p_CompileContext) const
      {
        p_Graph.compile_input_pin(p_PinId, p_CompileContext);
      }

      NodeGraphValidationResult
      Schema::can_create_pin(const NodeGraph &p_Graph,
                             const Low::Editor::Pin &p_Pin) const
      {
        return NodeGraphSchema::can_create_pin(p_Graph, p_Pin);
      }

      NodeGraphValidationResult
      Schema::validate_link(const NodeGraph &p_Graph,
                            const Low::Editor::Pin &p_StartPin,
                            const Low::Editor::Pin &p_EndPin) const
      {
        const Graph *l_Graph = get_graph(p_Graph);
        if (!l_Graph) {
          return NodeGraphValidationResult::InvalidPin;
        }

        const Pin *l_StartPinMetadata =
            l_Graph->find_pin(p_StartPin.id);
        const Pin *l_EndPinMetadata = l_Graph->find_pin(p_EndPin.id);

        if (!l_StartPinMetadata || !l_EndPinMetadata) {
          return NodeGraphValidationResult::InvalidPin;
        }

        const bool l_StartIsExecution =
            pin_type_is_execution(l_StartPinMetadata->type);
        const bool l_EndIsExecution =
            pin_type_is_execution(l_EndPinMetadata->type);

        if (l_StartIsExecution != l_EndIsExecution) {
          return NodeGraphValidationResult::CustomRejected;
        }

        if (!pin_types_are_compatible(l_StartPinMetadata->type,
                                      l_EndPinMetadata->type) ||
            !pin_metadata_are_compatible(*l_StartPinMetadata,
                                         *l_EndPinMetadata)) {
          return NodeGraphValidationResult::CustomRejected;
        }

        const Node *l_StartNodeMetadata =
            l_Graph->find_node(p_StartPin.node);
        const Node *l_EndNodeMetadata =
            l_Graph->find_node(p_EndPin.node);
        const Node *l_StartNodeInstance = l_StartNodeMetadata;
        const Node *l_EndNodeInstance = l_EndNodeMetadata;

        if (l_StartNodeInstance &&
            !l_StartNodeInstance->can_connect_pin(
                *const_cast<Graph *>(l_Graph), p_StartPin.id,
                *l_StartPinMetadata, *l_EndPinMetadata)) {
          return NodeGraphValidationResult::CustomRejected;
        }

        if (l_EndNodeInstance &&
            !l_EndNodeInstance->can_connect_pin(
                *const_cast<Graph *>(l_Graph), p_EndPin.id,
                *l_EndPinMetadata, *l_StartPinMetadata)) {
          return NodeGraphValidationResult::CustomRejected;
        }

        return NodeGraphValidationResult::Allowed;
      }

      bool Schema::allows_multiple_links_per_pin(
          const NodeGraph &p_Graph,
          const Low::Editor::Pin &p_Pin) const
      {
        const Graph *l_Graph = get_graph(p_Graph);
        if (!l_Graph) {
          return true;
        }

        const Pin *l_PinMetadata = l_Graph->find_pin(p_Pin.id);
        if (!l_PinMetadata) {
          return true;
        }

        if (pin_type_is_execution(l_PinMetadata->type)) {
          return p_Pin.direction == PinDirection::Output;
        }

        return p_Pin.direction == PinDirection::Output;
      }

      const Graph *Schema::get_graph(const NodeGraph &p_Graph) const
      {
        if (!graph) {
          return nullptr;
        }

        return &graph->graph == &p_Graph ? graph : nullptr;
      }

      Math::Vector2 NodeRenderer::get_node_size(
          const NodeGraphEditorContext &p_Context,
          const Low::Editor::Node &p_Node) const
      {
        (void)p_Context;

        if (!graph) {
          return default_node_size;
        }

        u32 l_InputCount = 0;
        u32 l_OutputCount = 0;
        Util::List<Low::Editor::Pin *> l_NodePins =
            graph->graph.get_node_pins(p_Node.id);

        for (Low::Editor::Pin *i_Pin : l_NodePins) {
          if (i_Pin->direction == PinDirection::Input) {
            ++l_InputCount;
          } else {
            ++l_OutputCount;
          }
        }

        const u32 l_MaxPins =
            LOW_MATH_MAX(l_InputCount, l_OutputCount);
        const Node *l_Metadata =
            graph ? graph->find_node(p_Node.id) : nullptr;
        const Node *l_NodeInstance = l_Metadata;
        const float l_ExtraContentHeight =
            l_NodeInstance
                ? l_NodeInstance->get_above_pins_height(*graph) +
                      l_NodeInstance->get_below_pins_height(*graph)
                : 0.0f;
        if (l_NodeInstance && l_NodeInstance->is_compact(*graph)) {
          return Math::Vector2(
              196.0f, LOW_MATH_MAX(60.0f, 10.0f + l_MaxPins * 34.0f) +
                          l_ExtraContentHeight);
        }
        return Math::Vector2(default_node_size.x,
                             LOW_MATH_MAX(default_node_size.y,
                                          82.0f + l_MaxPins * 32.0f) +
                                 l_ExtraContentHeight);
      }

      void
      NodeRenderer::render_node(NodeGraphEditorContext &p_Context,
                                Low::Editor::Node &p_Node,
                                const ImVec2 &p_ScreenMin,
                                const ImVec2 &p_ScreenMax)
      {
        if (!p_Context.draw_list) {
          return;
        }

        const Node *l_Metadata =
            graph ? graph->find_node(p_Node.id) : nullptr;
        const Node *l_NodeInstance = l_Metadata;
        const bool l_Selected =
            p_Context.state &&
            p_Context.state->is_node_selected(p_Node.id);
        const bool l_Hovered =
            p_Context.state &&
            p_Context.state->hovered_node == p_Node.id;
        const ImU32 l_NodeColor =
            l_NodeInstance ? l_NodeInstance->get_color(*graph)
                           : IM_COL32(92, 96, 112, 255);
        const ImU32 l_BackgroundColor = IM_COL32(34, 35, 41, 255);
        const ImU32 l_HeaderBackgroundColor =
            IM_COL32(38, 39, 46, 255);
        const ImU32 l_HeaderDividerColor = IM_COL32(58, 60, 69, 255);
        const ImU32 l_BorderColor =
            l_Selected ? IM_COL32(215, 220, 236, 255)
                       : (l_Hovered ? IM_COL32(130, 136, 154, 255)
                                    : IM_COL32(76, 79, 91, 255));
        const ImU32 l_TextColor = IM_COL32(232, 233, 239, 255);
        const ImU32 l_SubTextColor = IM_COL32(171, 173, 187, 255);
        const ImU32 l_ValueBackgroundColor =
            IM_COL32(52, 49, 80, 255);
        const bool l_Compact =
            l_NodeInstance && l_NodeInstance->is_compact(*graph);

        const float l_ViewZoom = p_Context.get_view_zoom();
        const bool l_ShowPinNames = l_ViewZoom >= pin_names_min_zoom;
        const bool l_ShowDefaultEditors =
            l_ViewZoom >= default_editors_min_zoom;

        const float l_HeaderHeight =
            l_Compact ? 8.0f : title_height + 24.0f;
        const float l_AccentHeight = l_Compact ? 4.0f : 7.0f;
        const float l_IconBoxSize = 36.0f;
        const float l_HeaderPaddingX = l_Compact ? 8.0f : 14.0f;
        const float l_HeaderPaddingY = l_Compact ? 8.0f : 14.0f;
        const float l_PinTextOffset = 18.0f;
        const float l_DefaultValueWidth = 78.0f;
        const float l_TitleFontSize = 18.0f;
        const float l_SubtitleFontSize = 13.0f;
        const float l_PinFontSize = 17.0f;
        const float l_DefaultFontSize = 15.0f;
        const float l_IconFontSize = 30.0f;
        ImFont *l_TitleFont =
            Gui::Fonts::UI(18.0f, Gui::Fonts::Weight::Medium);
        ImFont *l_SubtitleFont =
            Gui::Fonts::UI(13.0f, Gui::Fonts::Weight::Light);
        ImFont *l_PinFont =
            Gui::Fonts::UI(17.0f, Gui::Fonts::Weight::Regular);
        ImFont *l_DefaultFont =
            Gui::Fonts::UI(15.0f, Gui::Fonts::Weight::Regular);
        ImFont *l_IconFont =
            Gui::Fonts::UI(22.0f, Gui::Fonts::Weight::Regular);

        Util::String l_TitleString =
            l_Metadata ? l_Metadata->get_title(*graph)
                       : Util::String("Visual Script Node");
        Util::String l_SubtitleString =
            l_Metadata ? l_Metadata->get_subtitle(*graph)
                       : Util::String("");
        Util::String l_IconString =
            l_NodeInstance ? l_NodeInstance->get_icon(*graph)
                           : Util::String("");

        if (l_Compact) {
          p_Context.draw_list->AddRectFilled(p_ScreenMin, p_ScreenMax,
                                             l_BackgroundColor,
                                             border_rounding);
          p_Context.draw_list->AddRectFilled(
              p_ScreenMin,
              ImVec2(p_ScreenMax.x, p_ScreenMin.y + l_AccentHeight),
              l_NodeColor, border_rounding,
              ImDrawFlags_RoundCornersTop);
          p_Context.draw_list->AddRect(p_ScreenMin, p_ScreenMax,
                                       l_BorderColor, border_rounding,
                                       0, l_Selected ? 2.0f : 1.0f);

          const Util::String l_CompactText =
              l_NodeInstance
                  ? l_NodeInstance->get_compact_title(*graph)
                  : l_TitleString;
          ImFont *l_CompactFont =
              Gui::Fonts::UI(19.0f, Gui::Fonts::Weight::Medium);
          const float l_CompactFontSize = 19.0f;
          const ImVec2 l_CompactTextSize =
              calc_scaled_text_size(l_CompactFont, l_CompactFontSize,
                                    l_CompactText.c_str());
          const float l_TagPaddingX = 7.0f;
          const float l_TagPaddingY = 3.0f;
          const float l_CompactTabInset = 7.0f;
          const ImVec2 l_CompactBadgeMin = ImVec2(
              p_ScreenMin.x + l_CompactTabInset,
              p_ScreenMin.y -
                  (l_CompactTextSize.y + l_TagPaddingY * 2.0f) +
                  l_AccentHeight + 1.0f);
          const ImVec2 l_CompactBadgeMax =
              ImVec2(l_CompactBadgeMin.x + l_CompactTextSize.x +
                         l_TagPaddingX * 2.0f,
                     p_ScreenMin.y + l_AccentHeight - 2);
          const float l_CompactBadgeRounding = 8.0f;
          const ImU32 l_CompactBadgeBackground = l_NodeColor;

          p_Context.draw_list->AddRectFilled(
              l_CompactBadgeMin, l_CompactBadgeMax,
              l_CompactBadgeBackground, l_CompactBadgeRounding,
              ImDrawFlags_RoundCornersTop);
          /*
          p_Context.draw_list->AddRect(
              l_CompactBadgeMin, l_CompactBadgeMax, l_BorderColor,
              l_CompactBadgeRounding, 0, 1.0f);
              */
          p_Context.draw_list->AddLine(
              ImVec2(l_CompactBadgeMin.x + 1.0f, l_CompactBadgeMax.y),
              ImVec2(l_CompactBadgeMax.x - 1.0f, l_CompactBadgeMax.y),
              l_NodeColor, 2.0f);
          add_scaled_text(
              p_Context.draw_list, l_CompactFont, l_CompactFontSize,
              ImVec2(l_CompactBadgeMin.x + l_TagPaddingX,
                     l_CompactBadgeMin.y + l_TagPaddingY),
              IM_COL32(232, 233, 239, 220), l_CompactText.c_str());
        } else {
          p_Context.draw_list->AddRectFilled(p_ScreenMin, p_ScreenMax,
                                             l_BackgroundColor,
                                             border_rounding);
          const ImVec2 l_IconBoxMin =
              ImVec2(p_ScreenMin.x + l_HeaderPaddingX,
                     p_ScreenMin.y + l_HeaderPaddingY + 1.0f);
          p_Context.draw_list->AddRectFilled(
              p_ScreenMin,
              ImVec2(p_ScreenMax.x, p_ScreenMin.y + l_HeaderHeight),
              l_HeaderBackgroundColor, border_rounding,
              ImDrawFlags_RoundCornersTop);
          p_Context.draw_list->AddRectFilled(
              p_ScreenMin,
              ImVec2(p_ScreenMax.x, p_ScreenMin.y + l_AccentHeight),
              l_NodeColor, border_rounding,
              ImDrawFlags_RoundCornersTop);
          p_Context.draw_list->AddLine(
              ImVec2(p_ScreenMin.x, p_ScreenMin.y + l_HeaderHeight),
              ImVec2(p_ScreenMax.x, p_ScreenMin.y + l_HeaderHeight),
              l_HeaderDividerColor, 1.0f);
          p_Context.draw_list->AddRect(p_ScreenMin, p_ScreenMax,
                                       l_BorderColor, border_rounding,
                                       0, l_Selected ? 2.0f : 1.0f);
          const ImVec2 l_HeaderTextPos = ImVec2(
              p_ScreenMin.x + l_HeaderPaddingX +
                  (l_IconString.empty() ? 0.0f
                                        : (l_IconBoxSize + 10.0f)),
              p_ScreenMin.y + l_HeaderPaddingY + 1.0f);

          if (!l_IconString.empty()) {
            add_scaled_text(
                p_Context.draw_list, l_IconFont, l_IconFontSize,
                ImVec2(l_IconBoxMin.x, l_IconBoxMin.y + 1.0f),
                l_TextColor, l_IconString.c_str());
          }

          add_scaled_text(p_Context.draw_list, l_TitleFont,
                          l_TitleFontSize, l_HeaderTextPos,
                          l_TextColor, l_TitleString.c_str());
          if (!l_SubtitleString.empty()) {
            add_scaled_text(
                p_Context.draw_list, l_SubtitleFont,
                l_SubtitleFontSize,
                ImVec2(l_HeaderTextPos.x, l_HeaderTextPos.y + 22.0f),
                l_SubTextColor, l_SubtitleString.c_str());
          }
        }

        if (graph && l_NodeInstance) {
          const float l_AbovePinsHeight =
              l_NodeInstance->get_above_pins_height(*graph);
          if (l_AbovePinsHeight > 0.0f) {
            l_NodeInstance->render_above_pins(
                *graph, p_Context,
                ImVec2(p_ScreenMin.x, p_ScreenMin.y + l_HeaderHeight),
                ImVec2(p_ScreenMax.x, p_ScreenMin.y + l_HeaderHeight +
                                          l_AbovePinsHeight));
          }
        }

        Util::List<Low::Editor::Pin *> l_NodePins =
            graph ? graph->graph.get_node_pins(p_Node.id)
                  : Util::List<Low::Editor::Pin *>();

        for (Low::Editor::Pin *i_Pin : l_NodePins) {
          Pin *l_PinMetadata =
              graph ? graph->find_pin(i_Pin->id) : nullptr;
          ImVec2 l_PinAnchor;
          if (!get_pin_anchor(p_Context, p_Node, *i_Pin, p_ScreenMin,
                              p_ScreenMax, l_PinAnchor)) {
            continue;
          }

          const ImU32 l_PinColor = get_pin_color(l_PinMetadata);
          const bool l_PinHovered =
              p_Context.state &&
              p_Context.state->hovered_pin == i_Pin->id;
          const float l_Radius = pin_radius;

          if (!i_Pin->connectable) {
            // Not rendered as a connector at all - this pin only
            // exists to carry an inline value editor on the node.
          } else if (l_PinMetadata &&
                     l_PinMetadata->type == PinType::Execution) {
            draw_execution_pin(p_Context.draw_list, l_PinAnchor,
                               i_Pin->is_input(), l_Radius * 1.45f,
                               l_PinColor, l_PinHovered);
          } else if (l_PinMetadata && l_PinMetadata->container_type ==
                                          PinContainerType::List) {
            draw_array_pin(p_Context.draw_list, l_PinAnchor, l_Radius,
                           l_PinColor, l_PinHovered);
          } else {
            draw_data_pin(p_Context.draw_list, l_PinAnchor, l_Radius,
                          l_PinColor, l_PinHovered);
          }

          Util::String l_PinLabelString;
          if (l_PinMetadata && !l_PinMetadata->display_name.empty()) {
            l_PinLabelString =
                prettify_name(l_PinMetadata->display_name);
          }
          const ImVec2 l_LabelSize = calc_scaled_text_size(
              l_PinFont, l_PinFontSize, l_PinLabelString.c_str());
          const ImVec2 l_TextPos =
              i_Pin->direction == PinDirection::Input
                  ? ImVec2(l_PinAnchor.x + l_PinTextOffset,
                           l_PinAnchor.y - l_LabelSize.y * 0.5f)
                  : ImVec2(l_PinAnchor.x - l_PinTextOffset -
                               l_LabelSize.x,
                           l_PinAnchor.y - l_LabelSize.y * 0.5f);

          if (l_ShowPinNames && !l_Compact &&
              !l_PinLabelString.empty()) {
            add_scaled_text(p_Context.draw_list, l_PinFont,
                            l_PinFontSize, l_TextPos, l_TextColor,
                            l_PinLabelString.c_str());
          }

          if (l_ShowDefaultEditors && l_PinMetadata &&
              l_PinMetadata->show_default_value_when_unlinked &&
              i_Pin->direction == PinDirection::Input &&
              p_Context.graph.get_link_count(i_Pin->id) == 0 &&
              l_PinMetadata->type != PinType::Execution &&
              l_PinMetadata->type != PinType::Handle &&
              l_PinMetadata->type != PinType::Struct &&
              l_PinMetadata->type != PinType::Dynamic &&
              l_PinMetadata->container_type ==
                  PinContainerType::None) {
            const float l_WidgetStartX =
                l_Compact ? p_ScreenMin.x + 28.0f
                          : l_TextPos.x + l_LabelSize.x + 16.0f;
            const float l_WidgetEndX = l_Compact
                                           ? p_ScreenMax.x - 22.0f
                                           : p_ScreenMax.x - 16.0f;
            const float l_WidgetWidth =
                l_Compact
                    ? LOW_MATH_MAX(
                          38.0f,
                          LOW_MATH_MIN(104.0f,
                                       l_WidgetEndX - l_WidgetStartX))
                    : LOW_MATH_MAX(44.0f,
                                   l_WidgetEndX - l_WidgetStartX);
            const ImVec2 l_ValueMin =
                ImVec2(l_WidgetStartX, l_PinAnchor.y - 11.0f);
            const ImVec2 l_ValueMax =
                ImVec2(l_WidgetStartX + l_WidgetWidth,
                       l_PinAnchor.y + 11.0f);
            bool l_RenderedWidget = false;

            ImGui::PushID((int)i_Pin->id.value);
            if (l_PinMetadata->type == PinType::String &&
                l_PinMetadata->string_subtype ==
                    StringSubtype::String) {
              char l_TextBuffer[256];
              snprintf(
                  l_TextBuffer, sizeof(l_TextBuffer), "%s",
                  l_PinMetadata->default_value.as_string().c_str());

              ImGui::SetCursorScreenPos(
                  ImVec2(l_ValueMin.x, l_PinAnchor.y - 13.0f));
              ImGui::PushItemWidth(l_ValueMax.x - l_ValueMin.x);
              if (Gui::InputText("defaultvalue", l_TextBuffer,
                                 sizeof(l_TextBuffer))) {
                l_PinMetadata->default_value =
                    Util::String(l_TextBuffer);
              }
              if (p_Context.state &&
                  (ImGui::IsItemHovered() || ImGui::IsItemActive())) {
                p_Context.state->interacting_with_widget = true;
              }
              ImGui::PopItemWidth();
              l_RenderedWidget = true;
            } else if (l_PinMetadata->type == PinType::String &&
                       l_PinMetadata->string_subtype ==
                           StringSubtype::Name) {
              Util::Name l_Value =
                  l_PinMetadata->default_value.as_name();

              ImGui::SetCursorScreenPos(
                  ImVec2(l_ValueMin.x, l_PinAnchor.y - 13.0f));
              ImGui::PushItemWidth(l_ValueMax.x - l_ValueMin.x);
              if (Gui::NameInput("defaultvalue", l_Value, 256)) {
                l_PinMetadata->default_value = Util::Variant(l_Value);
              }
              if (p_Context.state &&
                  (ImGui::IsItemHovered() || ImGui::IsItemActive())) {
                p_Context.state->interacting_with_widget = true;
              }
              ImGui::PopItemWidth();
              l_RenderedWidget = true;
            } else if (l_PinMetadata->type == PinType::Bool) {
              bool l_Value = l_PinMetadata->default_value.as_bool();
              ImGui::SetCursorScreenPos(
                  ImVec2(l_ValueMin.x, l_PinAnchor.y - 9.0f));
              if (Gui::Checkbox("##defaultvalue", &l_Value)) {
                l_PinMetadata->default_value = l_Value;
              }

              if (p_Context.state &&
                  (ImGui::IsItemHovered() || ImGui::IsItemActive())) {
                p_Context.state->interacting_with_widget = true;
              }
              l_RenderedWidget = true;
            }

            else if (l_PinMetadata->type == PinType::Enum &&
                     (u64)l_PinMetadata->handle_type != 0) {
              int l_Value =
                  (int)l_PinMetadata->default_value.as_u32();
              ImGui::SetCursorScreenPos(
                  ImVec2(l_ValueMin.x, l_PinAnchor.y - 13.0f));
              ImGui::PushItemWidth(l_ValueMax.x - l_ValueMin.x);
              if (PropertyEditors::render_enum_selector(
                      l_PinMetadata->handle_type, &l_Value,
                      "defaultvalue", false, &p_Context)) {
                l_PinMetadata->default_value =
                    Util::Variant((u32)l_Value);
              }
              ImGui::PopItemWidth();
              l_RenderedWidget = true;
            }

            else if (l_PinMetadata->type == PinType::Number) {
              ImGui::SetCursorScreenPos(ImVec2(
                  l_ValueMin.x,
                  l_PinAnchor.y - (l_Compact ? 10.0f : 13.0f)));
              ImGui::PushItemWidth(l_ValueMax.x - l_ValueMin.x);
              if (l_PinMetadata->number_subtype ==
                  NumberSubtype::Float) {
                float l_Value =
                    l_PinMetadata->default_value.as_float();

                if (Gui::DragFloatWithButtons(
                        "defaultvalue", &l_Value, 1.0f, 0.0f, 0.0f,
                        "%.3f", l_Compact ? 0.82f : 1.0f)) {
                  l_PinMetadata->default_value = l_Value;
                }
              } else {
                int l_Value = (int32_t)l_PinMetadata->default_value;

                if (Gui::DragIntWithButtons(
                        "defaultvalue", &l_Value, 1, 0, 2000, "%d",
                        l_Compact ? 0.82f : 1.0f)) {
                  l_PinMetadata->default_value = l_Value;
                }
              }

              if (p_Context.state &&
                  (ImGui::IsItemHovered() || ImGui::IsItemActive())) {
                p_Context.state->interacting_with_widget = true;
              }
              ImGui::PopItemWidth();
              l_RenderedWidget = true;
            }
            ImGui::PopID();
          }
        }

        if (graph && l_NodeInstance) {
          const float l_BelowPinsHeight =
              l_NodeInstance->get_below_pins_height(*graph);
          if (l_BelowPinsHeight > 0.0f) {
            const float l_ContentBottom =
                p_ScreenMax.y - (l_Compact ? 14.0f : 14.0f);
            l_NodeInstance->render_below_pins(
                *graph, p_Context,
                ImVec2(p_ScreenMin.x,
                       l_ContentBottom - l_BelowPinsHeight),
                ImVec2(p_ScreenMax.x, l_ContentBottom));
          }
        }
      }

      bool NodeRenderer::get_pin_anchor(
          const NodeGraphEditorContext &p_Context,
          const Low::Editor::Node &p_Node,
          const Low::Editor::Pin &p_Pin, const ImVec2 &p_ScreenMin,
          const ImVec2 &p_ScreenMax, ImVec2 &p_Anchor) const
      {
        if (!graph) {
          return false;
        }

        const Node *l_Metadata =
            graph ? graph->find_node(p_Node.id) : nullptr;
        const Node *l_NodeInstance = l_Metadata;
        const bool l_Compact =
            l_NodeInstance && l_NodeInstance->is_compact(*graph);

        Util::List<Low::Editor::Pin *> l_NodePins =
            graph->graph.get_node_pins(p_Pin.node);

        u32 l_SideIndex = 0;
        u32 l_SideCount = 0;
        u32 l_InputCount = 0;
        u32 l_OutputCount = 0;

        for (Low::Editor::Pin *i_Pin : l_NodePins) {
          if (i_Pin->direction == PinDirection::Input) {
            ++l_InputCount;
          } else {
            ++l_OutputCount;
          }

          if (i_Pin->direction == p_Pin.direction) {
            if (i_Pin->id == p_Pin.id) {
              l_SideIndex = l_SideCount;
            }
            ++l_SideCount;
          }
        }

        if (l_SideCount == 0) {
          return false;
        }

        const float l_HeaderHeight =
            l_Compact ? 8.0f : title_height + 12.0f;
        const float l_AbovePinsHeight =
            l_NodeInstance
                ? l_NodeInstance->get_above_pins_height(*graph)
                : 0.0f;
        const float l_BelowPinsHeight =
            l_NodeInstance
                ? l_NodeInstance->get_below_pins_height(*graph)
                : 0.0f;
        const float l_ContentTop = p_ScreenMin.y + l_HeaderHeight +
                                   (l_Compact ? 14.0f : 4.0f) +
                                   l_AbovePinsHeight;
        const float l_ContentBottom = p_ScreenMax.y -
                                      (l_Compact ? 14.0f : 14.0f) -
                                      l_BelowPinsHeight;
        const u32 l_RowCount =
            LOW_MATH_MAX(l_InputCount, l_OutputCount);
        float l_Y = (l_ContentTop + l_ContentBottom) * 0.5f;
        if (l_Compact) {
          if (l_SideCount == 1) {
            l_Y = (l_ContentTop + l_ContentBottom) * 0.5f;
          } else {
            const float l_CompactStep = 20.0f;
            const float l_ClusterHeight =
                l_CompactStep * (float)(l_SideCount - 1);
            const float l_ClusterTop =
                ((l_ContentTop + l_ContentBottom) * 0.5f) -
                (l_ClusterHeight * 0.5f);
            l_Y = l_ClusterTop + l_CompactStep * (float)l_SideIndex;
          }
        } else {
          const float l_Step = (l_ContentBottom - l_ContentTop) /
                               (float)(l_RowCount + 1);
          l_Y = l_ContentTop + l_Step * (float)(l_SideIndex + 1);
        }
        const float l_X =
            p_Pin.is_input() ? p_ScreenMin.x : p_ScreenMax.x;

        p_Anchor = ImVec2(l_X, l_Y);
        return true;
      }

      NodeGraphNodeRenderer *GraphRenderer::get_node_renderer(
          NodeGraphEditorContext &p_Context,
          Low::Editor::Node &p_Node)
      {
        (void)p_Context;
        (void)p_Node;
        return graph ? &node_renderer : nullptr;
      }

      NodeGraphSpawner *
      GraphRenderer::get_spawner(NodeGraphEditorContext &p_Context)
      {
        (void)p_Context;
        return graph ? &spawn_adapter : nullptr;
      }

      NodeGraphMutationResult<Low::Editor::Link>
      GraphRenderer::create_link(NodeGraphEditorContext &p_Context,
                                 const Low::Editor::Link &p_Link)
      {
        if (!graph) {
          NodeGraphMutationResult<Low::Editor::Link> l_Result;
          l_Result.validation_result =
              NodeGraphValidationResult::InvalidLink;
          return l_Result;
        }

        return graph->add_link(p_Link, p_Context.schema);
      }

      Util::List<NodeGraphSpawnEntry>
      GraphRenderer::SpawnAdapter::get_spawn_entries(
          NodeGraphEditorContext &p_Context) const
      {
        (void)p_Context;

        Util::List<NodeGraphSpawnEntry> l_Entries;
        if (!graph) {
          return l_Entries;
        }

        for (const NodeSpawnEntry *i_Entry :
             graph->get_spawn_entries()) {
          if (!i_Entry || !i_Entry->is_valid()) {
            continue;
          }

          NodeGraphSpawnEntry l_Entry;
          l_Entry.id = i_Entry->id;
          l_Entry.category = i_Entry->category;
          l_Entry.title = i_Entry->title;
          l_Entry.subtitle = i_Entry->subtitle;
          l_Entry.search_text = i_Entry->search_text;
          l_Entries.push_back(l_Entry);
        }

        if (graph->find_node_type(N(vs_syntax_get_variable))) {
          for (const Variable &i_Variable : graph->variables) {
            if (!i_Variable.is_valid()) {
              continue;
            }

            NodeGraphSpawnEntry l_Entry;
            l_Entry.id =
                LOW_NAME((Util::String(g_GetVariableSpawnPrefix) +
                          i_Variable.name)
                             .c_str());
            l_Entry.category = "Syntax";
            l_Entry.title = Util::String("Get ") + i_Variable.name;
            l_Entry.subtitle = "Variable";
            l_Entry.search_text =
                Util::String("get variable ") + i_Variable.name;
            l_Entries.push_back(l_Entry);
          }
        }

        if (graph->find_node_type(N(vs_syntax_set_variable))) {
          for (const Variable &i_Variable : graph->variables) {
            if (!i_Variable.is_valid()) {
              continue;
            }

            NodeGraphSpawnEntry l_Entry;
            l_Entry.id =
                LOW_NAME((Util::String(g_SetVariableSpawnPrefix) +
                          i_Variable.name)
                             .c_str());
            l_Entry.category = "Syntax";
            l_Entry.title = Util::String("Set ") + i_Variable.name;
            l_Entry.subtitle = "Variable";
            l_Entry.search_text =
                Util::String("set variable ") + i_Variable.name;
            l_Entries.push_back(l_Entry);
          }
        }

        return l_Entries;
      }

      bool GraphRenderer::SpawnAdapter::spawn_entry(
          NodeGraphEditorContext &p_Context, Util::Name p_EntryId,
          const Math::Vector2 &p_Position)
      {
        if (!graph) {
          return false;
        }

        Util::String l_GetVariableName =
            get_variable_name_from_spawn_id(p_EntryId,
                                            g_GetVariableSpawnPrefix);
        if (!l_GetVariableName.empty()) {
          return graph
              ->create_node(N(vs_syntax_get_variable), p_Position,
                            p_Context.schema,
                            [&l_GetVariableName](Node &p_Node) {
                              static_cast<VariableNode &>(p_Node)
                                  .variable_name = l_GetVariableName;
                            })
              .succeeded();
        }

        Util::String l_SetVariableName =
            get_variable_name_from_spawn_id(p_EntryId,
                                            g_SetVariableSpawnPrefix);
        if (!l_SetVariableName.empty()) {
          return graph
              ->create_node(N(vs_syntax_set_variable), p_Position,
                            p_Context.schema,
                            [&l_SetVariableName](Node &p_Node) {
                              static_cast<VariableNode &>(p_Node)
                                  .variable_name = l_SetVariableName;
                            })
              .succeeded();
        }

        return graph
            ->create_node_from_spawn_entry(p_EntryId, p_Position,
                                           p_Context.schema)
            .succeeded();
      }

      void GraphRenderer::render_node_context_menu(
          NodeGraphEditorContext &p_Context,
          Low::Editor::Node &p_Node)
      {
        (void)p_Context;

        const Node *l_NodeMetadata =
            graph ? graph->find_node(p_Node.id) : nullptr;
        Util::String l_Title = l_NodeMetadata
                                   ? l_NodeMetadata->get_title(*graph)
                                   : Util::String("Node");

        ImGui::TextDisabled("%s", l_Title.c_str());
        ImGui::Separator();

        if (ImGui::MenuItem("Delete")) {
          graph->remove_node(p_Node.id);
        }
      }

      void GraphRenderer::render_pin_context_menu(
          NodeGraphEditorContext &p_Context, Low::Editor::Pin &p_Pin)
      {
        (void)p_Context;

        const Pin *l_PinMetadata =
            graph ? graph->find_pin(p_Pin.id) : nullptr;
        Util::String l_Label =
            l_PinMetadata && !l_PinMetadata->display_name.empty()
                ? l_PinMetadata->display_name
                : Util::String("Pin");

        ImGui::TextDisabled("%s", l_Label.c_str());
        ImGui::Separator();

        const bool l_PinHasLinks =
            graph->graph.get_link_count(p_Pin.id) > 0;

        if (ImGui::MenuItem("Break all links", NULL, false,
                            l_PinHasLinks)) {
          graph->graph.clear_links_for_pin(p_Pin.id);
        }
      }

      const char *pin_type_to_string(PinType p_Type)
      {
        switch (p_Type) {
        case PinType::Execution:
          return "Execution";
        case PinType::Bool:
          return "Bool";
        case PinType::Number:
          return "Number";
        case PinType::Vector2:
          return "Vector2";
        case PinType::Vector3:
          return "Vector3";
        case PinType::Vector4:
          return "Vector4";
        case PinType::Quaternion:
          return "Quaternion";
        case PinType::String:
          return "String";
        case PinType::Handle:
          return "Handle";
        case PinType::Struct:
          return "Struct";
        case PinType::Enum:
          return "Enum";
        case PinType::Delegate:
          return "Delegate";
        case PinType::Dynamic:
          return "Dynamic";
        }

        return "Unknown";
      }

      PinType string_to_pin_type(const Util::String &p_Type)
      {
        if (p_Type == "Execution") {
          return PinType::Execution;
        }
        if (p_Type == "Bool") {
          return PinType::Bool;
        }
        if (p_Type == "Number") {
          return PinType::Number;
        }
        if (p_Type == "Vector2") {
          return PinType::Vector2;
        }
        if (p_Type == "Vector3") {
          return PinType::Vector3;
        }
        if (p_Type == "Vector4") {
          return PinType::Vector4;
        }
        if (p_Type == "Quaternion") {
          return PinType::Quaternion;
        }
        if (p_Type == "String") {
          return PinType::String;
        }
        if (p_Type == "Handle") {
          return PinType::Handle;
        }
        if (p_Type == "Struct") {
          return PinType::Struct;
        }
        if (p_Type == "Enum") {
          return PinType::Enum;
        }
        if (p_Type == "Delegate") {
          return PinType::Delegate;
        }
        if (p_Type == "Dynamic") {
          return PinType::Dynamic;
        }

        return PinType::Dynamic;
      }

      PinType
      variant_type_to_pin_type(Util::VariantType p_VariantType)
      {
        switch (p_VariantType) {
        case Util::VariantType::Bool:
          return PinType::Bool;
        case Util::VariantType::Int32:
        case Util::VariantType::UInt32:
        case Util::VariantType::UInt64:
        case Util::VariantType::Float:
          return PinType::Number;
        case Util::VariantType::Vector2:
          return PinType::Vector2;
        case Util::VariantType::Vector3:
          return PinType::Vector3;
        case Util::VariantType::Vector4:
          return PinType::Vector4;
        case Util::VariantType::Quaternion:
          return PinType::Quaternion;
        case Util::VariantType::Name:
        case Util::VariantType::String:
          return PinType::String;
        case Util::VariantType::Handle:
          return PinType::Handle;
        default:
          return PinType::Dynamic;
        }
      }

      Util::RTTI::PropertyType::Enum
      pin_type_to_property_type(PinType p_Type,
                                NumberSubtype p_NumberSubtype,
                                StringSubtype p_StringSubtype)
      {
        namespace PropertyType = Util::RTTI::PropertyType;

        switch (p_Type) {
        case PinType::Bool:
          return PropertyType::BOOL;
        case PinType::Number:
          switch (p_NumberSubtype) {
          case NumberSubtype::Float:
            return PropertyType::FLOAT;
          case NumberSubtype::Int32:
            return PropertyType::INT;
          case NumberSubtype::UInt32:
            return PropertyType::UINT32;
          case NumberSubtype::UInt64:
            return PropertyType::UINT64;
          }
          return PropertyType::UNKNOWN;
        case PinType::String:
          switch (p_StringSubtype) {
          case StringSubtype::String:
            return PropertyType::STRING;
          case StringSubtype::Name:
            return PropertyType::NAME;
          }
          return PropertyType::UNKNOWN;
        case PinType::Vector2:
          return PropertyType::VECTOR2;
        case PinType::Vector3:
          return PropertyType::VECTOR3;
        case PinType::Vector4:
          return PropertyType::VECTOR4;
        case PinType::Quaternion:
          return PropertyType::QUATERNION;
        case PinType::Handle:
          return PropertyType::HANDLE;
        case PinType::Struct:
          return PropertyType::STRUCT;
        case PinType::Enum:
          return PropertyType::ENUM;
        default:
          return PropertyType::UNKNOWN;
        }
      }

      ListDefaultValue make_variable_list_default(
          PinType p_Type, NumberSubtype p_NumberSubtype,
          StringSubtype p_StringSubtype,
          Util::TypeIdentifier p_ReferencedType)
      {
        ListDefaultValue l_Default;
        // The only mapping from variable metadata to concrete list
        // storage.
        switch (pin_type_to_property_type(p_Type, p_NumberSubtype,
                                          p_StringSubtype)) {
        case Util::RTTI::PropertyType::BOOL:
          l_Default.create<bool>();
          break;
        case Util::RTTI::PropertyType::FLOAT:
          l_Default.create<float>();
          break;
        case Util::RTTI::PropertyType::INT:
          l_Default.create<int>();
          break;
        case Util::RTTI::PropertyType::UINT32:
          l_Default.create<u32>();
          break;
        case Util::RTTI::PropertyType::UINT64:
          l_Default.create<u64>();
          break;
        case Util::RTTI::PropertyType::STRING:
          l_Default.create<Util::String>();
          break;
        case Util::RTTI::PropertyType::NAME:
          l_Default.create<Util::Name>();
          break;
        case Util::RTTI::PropertyType::VECTOR2:
          l_Default.create<Math::Vector2>();
          break;
        case Util::RTTI::PropertyType::VECTOR3:
          l_Default.create<Math::Vector3>();
          break;
        case Util::RTTI::PropertyType::VECTOR4:
          l_Default.create<Math::Vector4>();
          break;
        case Util::RTTI::PropertyType::QUATERNION:
          l_Default.create<Math::Quaternion>();
          break;
        case Util::RTTI::PropertyType::HANDLE:
          l_Default.create<u64, HandleListDefaultSerialization>(
              p_ReferencedType);
          break;
        case Util::RTTI::PropertyType::ENUM:
          l_Default.create<int, EnumListDefaultSerialization>(
              p_ReferencedType);
          break;
        default:
          break;
        }
        return l_Default;
      }

      Util::VariantType pin_to_variant_type(const Pin &p_Pin)
      {
        switch (p_Pin.type) {
        case PinType::Bool:
          return Util::VariantType::Bool;
        case PinType::Number:
          switch (p_Pin.number_subtype) {
          case NumberSubtype::Float:
            return Util::VariantType::Float;
          case NumberSubtype::Int32:
            return Util::VariantType::Int32;
          case NumberSubtype::UInt32:
            return Util::VariantType::UInt32;
          case NumberSubtype::UInt64:
            return Util::VariantType::UInt64;
          }
          return Util::VariantType::Float;
        case PinType::Vector2:
          return Util::VariantType::Vector2;
        case PinType::Vector3:
          return Util::VariantType::Vector3;
        case PinType::Vector4:
          return Util::VariantType::Vector4;
        case PinType::Quaternion:
          return Util::VariantType::Quaternion;
        case PinType::String:
          return p_Pin.string_subtype == StringSubtype::Name
                     ? Util::VariantType::Name
                     : Util::VariantType::String;
        case PinType::Handle:
          return Util::VariantType::Handle;
        case PinType::Enum:
          return Util::VariantType::UInt32;
        default:
          return Util::VariantType::String;
        }
      }

      Util::Variant default_value_for_pin(const Pin &p_Pin)
      {
        switch (p_Pin.type) {
        case PinType::Bool:
          return Util::Variant(false);
        case PinType::Number:
          switch (p_Pin.number_subtype) {
          case NumberSubtype::Float:
            return Util::Variant(0.0f);
          case NumberSubtype::Int32:
            return Util::Variant((i32)0);
          case NumberSubtype::UInt32:
            return Util::Variant((u32)0);
          case NumberSubtype::UInt64:
            return Util::Variant((u64)0);
          }
          return Util::Variant(0.0f);
        case PinType::Execution:
          return Util::Variant((u64)0);
        case PinType::Vector2:
          return Util::Variant(Math::Vector2(0.0f, 0.0f));
        case PinType::Vector3:
          return Util::Variant(Math::Vector3(0.0f, 0.0f, 0.0f));
        case PinType::Vector4:
          return Util::Variant(Math::Vector4(0.0f, 0.0f, 0.0f, 0.0f));
        case PinType::Quaternion:
          return Util::Variant(
              Math::Quaternion(1.0f, 0.0f, 0.0f, 0.0f));
        case PinType::String:
          if (p_Pin.string_subtype == StringSubtype::Name) {
            return Util::Variant(LOW_NAME(""));
          }
          return Util::Variant(Util::String(""));
        case PinType::Dynamic:
          return Util::Variant(Util::String(""));
        case PinType::Handle:
          return Util::Variant::from_handle(Util::Handle());
        case PinType::Enum:
          if ((u64)p_Pin.handle_type != 0) {
            Util::RTTI::EnumInfo &l_EnumInfo =
                Util::get_enum_info(p_Pin.handle_type);
            if (!l_EnumInfo.entries.empty()) {
              return Util::Variant((u32)l_EnumInfo.entries[0].value);
            }
          }
          return Util::Variant((u32)0);
        }

        return Util::Variant(Util::String(""));
      }

      Pin make_input_pin(Graph &p_Graph, NodeId p_NodeId, Pin l_Pin)
      {
        l_Pin.id = p_Graph.allocate_pin_id();
        l_Pin.node = p_NodeId;
        l_Pin.direction = PinDirection::Input;
        return l_Pin;
      }

      Pin make_output_pin(Graph &p_Graph, NodeId p_NodeId, Pin l_Pin)
      {
        l_Pin.id = p_Graph.allocate_pin_id();
        l_Pin.node = p_NodeId;
        l_Pin.direction = PinDirection::Output;
        return l_Pin;
      }

      Pin make_execution_pin(Util::String p_DisplayName)
      {
        Pin l_Pin;
        l_Pin.display_name = p_DisplayName;
        l_Pin.type = PinType::Execution;
        l_Pin.widget = PinWidget::None;
        l_Pin.show_default_value_when_unlinked = false;
        l_Pin.default_value = Util::Variant((u64)0);
        return l_Pin;
      }

      Pin make_bool_pin(Util::String p_DisplayName,
                        bool p_DefaultValue)
      {
        Pin l_Pin;
        l_Pin.display_name = p_DisplayName;
        l_Pin.type = PinType::Bool;
        l_Pin.default_value = Util::Variant(p_DefaultValue);
        return l_Pin;
      }

      Pin make_number_pin(Util::String p_DisplayName,
                          NumberSubtype p_NumberSubtype,
                          PinContainerType p_ContainerType)
      {
        Pin l_Pin;
        l_Pin.display_name = p_DisplayName;
        l_Pin.type = PinType::Number;
        l_Pin.number_subtype = p_NumberSubtype;
        l_Pin.container_type = p_ContainerType;
        l_Pin.default_value = default_value_for_pin(l_Pin);
        return l_Pin;
      }

      Pin make_string_pin(Util::String p_DisplayName,
                          StringSubtype p_StringSubtype,
                          PinContainerType p_ContainerType)
      {
        Pin l_Pin;
        l_Pin.display_name = p_DisplayName;
        l_Pin.type = PinType::String;
        l_Pin.string_subtype = p_StringSubtype;
        l_Pin.container_type = p_ContainerType;
        l_Pin.default_value = default_value_for_pin(l_Pin);
        return l_Pin;
      }

      Pin make_handle_pin(Util::String p_DisplayName,
                          Util::TypeIdentifier p_HandleType,
                          PinContainerType p_ContainerType)
      {
        Pin l_Pin;
        l_Pin.display_name = p_DisplayName;
        l_Pin.type = PinType::Handle;
        l_Pin.handle_type = p_HandleType;
        l_Pin.container_type = p_ContainerType;
        l_Pin.default_value = default_value_for_pin(l_Pin);
        return l_Pin;
      }

      Pin make_struct_pin(Util::String p_DisplayName,
                          Util::TypeIdentifier p_StructType,
                          PinContainerType p_ContainerType)
      {
        Pin l_Pin;
        l_Pin.display_name = p_DisplayName;
        l_Pin.type = PinType::Struct;
        l_Pin.handle_type = p_StructType;
        l_Pin.container_type = p_ContainerType;
        l_Pin.default_value = default_value_for_pin(l_Pin);
        return l_Pin;
      }

      Pin make_enum_pin(Util::String p_DisplayName,
                        Util::TypeIdentifier p_EnumType,
                        PinContainerType p_ContainerType)
      {
        Pin l_Pin;
        l_Pin.display_name = p_DisplayName;
        l_Pin.type = PinType::Enum;
        l_Pin.handle_type = p_EnumType;
        l_Pin.container_type = p_ContainerType;
        l_Pin.default_value = default_value_for_pin(l_Pin);
        return l_Pin;
      }

      Pin make_vector2_pin(Util::String p_DisplayName,
                           PinContainerType p_ContainerType)
      {
        Pin l_Pin;
        l_Pin.display_name = p_DisplayName;
        l_Pin.type = PinType::Vector2;
        l_Pin.container_type = p_ContainerType;
        l_Pin.default_value = default_value_for_pin(l_Pin);
        return l_Pin;
      }

      Pin make_vector3_pin(Util::String p_DisplayName,
                           PinContainerType p_ContainerType)
      {
        Pin l_Pin;
        l_Pin.display_name = p_DisplayName;
        l_Pin.type = PinType::Vector3;
        l_Pin.container_type = p_ContainerType;
        l_Pin.default_value = default_value_for_pin(l_Pin);
        return l_Pin;
      }

      Pin make_dynamic_pin(Util::String p_DisplayName,
                           PinContainerType p_ContainerType)
      {
        Pin l_Pin;
        l_Pin.display_name = p_DisplayName;
        l_Pin.type = PinType::Dynamic;
        l_Pin.container_type = p_ContainerType;
        l_Pin.default_value = default_value_for_pin(l_Pin);
        return l_Pin;
      }

      Util::String make_vs_identifier(const Util::String &p_Value,
                                      const Util::String &p_Fallback)
      {
        return make_script_identifier(p_Value, p_Fallback);
      }
    } // namespace VisualScript
  }   // namespace Editor
} // namespace Low
