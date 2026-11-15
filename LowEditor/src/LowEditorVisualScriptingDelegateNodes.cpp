#include "LowEditorVisualScriptNodes.h"

#include "LowGuiIcons.h"

namespace Low {
  namespace Editor {
    namespace VisualScript {
      namespace DelegateNodes {
        namespace {
          static ImU32 g_DelegateColor = IM_COL32(240, 180, 40, 255);

        } // namespace

        Util::Name MakeDelegateNode::get_name() const
        {
          return N(vs_delegate_make);
        }

        Util::String
        MakeDelegateNode::get_title(const Graph &p_Graph) const
        {
          if (!function_name.empty()) {
            return Util::String("Make Delegate: ") + function_name;
          }
          return "Make Delegate";
        }

        Util::String MakeDelegateNode::get_subtitle(const Graph &) const
        {
          return "Delegate";
        }

        Util::String MakeDelegateNode::get_category(const Graph &) const
        {
          return "Delegate";
        }

        Util::String MakeDelegateNode::get_icon(const Graph &) const
        {
          return ICON_LC_ZAP;
        }

        ImU32 MakeDelegateNode::get_color(const Graph &) const
        {
          return g_DelegateColor;
        }

        void MakeDelegateNode::setup_default_pins(
            Graph &p_Graph, const NodeGraphSchema *p_Schema) const
        {

          Pin l_DelegateMetadata;
          l_DelegateMetadata.display_name = "Delegate";
          l_DelegateMetadata.type = PinType::Delegate;
          l_DelegateMetadata.show_default_value_when_unlinked = false;
          p_Graph.add_pin(
              make_output_pin(p_Graph, id, l_DelegateMetadata),
              p_Schema);
        }

        void MakeDelegateNode::compile_output_pin(
            Graph &p_Graph, PinId p_PinId,
            CompileContext &p_CompileContext) const
        {
          (void)p_PinId;
          if (function_name.empty()) {
            p_CompileContext.main_code.append("Delegate()");
            return;
          }

          const Util::String l_FuncId =
              make_vs_identifier(function_name, "function");

          p_CompileContext.main_code.append("make_delegate(this, \"");
          p_CompileContext.main_code.append(l_FuncId);
          p_CompileContext.main_code.append("\")");
        }

        void
        MakeDelegateNode::serialize(Util::Serial::Node &p_Data) const
        {
          {
            p_Data["function_name"] = function_name;
          }
        }

        void
        MakeDelegateNode::deserialize(const Util::Serial::Node &p_Data)
        {
          if (p_Data["function_name"]) {
            function_name =
                p_Data["function_name"].as<Util::String>();
          }
        }

        namespace {

          struct InvokeDelegateNode : public Node
          {
            virtual Util::Name get_name() const override
            {
              return N(vs_delegate_invoke);
            }

            virtual Util::String
            get_title(const Graph &) const override
            {
              return "Invoke Delegate";
            }

            virtual Util::String
            get_subtitle(const Graph &) const override
            {
              return "Delegate";
            }

            virtual Util::String
            get_category(const Graph &) const override
            {
              return "Delegate";
            }

            virtual Util::String
            get_icon(const Graph &) const override
            {
              return ICON_LC_ZAP;
            }

            virtual ImU32 get_color(const Graph &) const override
            {
              return g_DelegateColor;
            }

            virtual void setup_default_pins(
                Graph &p_Graph,
                const NodeGraphSchema *p_Schema) const override
            {

              Pin l_ExecInMeta = make_execution_pin("");
              p_Graph.add_pin(
                  make_input_pin(p_Graph, id, l_ExecInMeta),
                  p_Schema);

              Pin l_DelegateMeta;
              l_DelegateMeta.display_name = "Delegate";
              l_DelegateMeta.type = PinType::Delegate;
              l_DelegateMeta.show_default_value_when_unlinked = false;
              p_Graph.add_pin(
                  make_input_pin(p_Graph, id, l_DelegateMeta),
                  p_Schema);

              Pin l_ExecOutMeta = make_execution_pin("Then");
              p_Graph.add_pin(
                  make_output_pin(p_Graph, id, l_ExecOutMeta),
                  p_Schema);
            }

            virtual void
            compile(Graph &p_Graph,
                    CompileContext &p_CompileContext) const override
            {
              const Pin *l_DelegatePin =
                  p_Graph.find_input_pin_checked(id, "Delegate");

              if (l_DelegatePin->id.is_valid() &&
                  p_Graph.is_pin_connected(l_DelegatePin->id)) {
                compile_input_pin(p_Graph, l_DelegatePin->id,
                                  p_CompileContext);
                p_CompileContext.main_code.append(".invoke();")
                    .endl();
              }

              const Pin *l_ThenPin =
                  p_Graph.find_output_pin_checked(id, "Then");
              p_Graph.continue_compilation(l_ThenPin->id,
                                           p_CompileContext);
            }
          };

        } // namespace

        void register_nodes(Graph &p_Graph)
        {
          const Util::Name l_MakeDelegateNodeType =
              p_Graph.register_node_type<MakeDelegateNode>();
          const Util::Name l_InvokeDelegateNodeType =
              p_Graph.register_node_type<InvokeDelegateNode>();

          NodeSpawnEntry l_MakeDelegateEntry;
          l_MakeDelegateEntry.id = N(vs_spawn_delegate_make);
          l_MakeDelegateEntry.category = "Delegate";
          l_MakeDelegateEntry.title = "Make Delegate";
          l_MakeDelegateEntry.search_text = "make delegate bind";
          l_MakeDelegateEntry.node_type = l_MakeDelegateNodeType;
          p_Graph.register_spawn_entry(l_MakeDelegateEntry);

          NodeSpawnEntry l_InvokeDelegateEntry;
          l_InvokeDelegateEntry.id = N(vs_spawn_delegate_invoke);
          l_InvokeDelegateEntry.category = "Delegate";
          l_InvokeDelegateEntry.title = "Invoke Delegate";
          l_InvokeDelegateEntry.search_text = "invoke delegate call fire";
          l_InvokeDelegateEntry.node_type = l_InvokeDelegateNodeType;
          p_Graph.register_spawn_entry(l_InvokeDelegateEntry);
        }
      } // namespace DelegateNodes
    }   // namespace VisualScript
  }     // namespace Editor
} // namespace Low
