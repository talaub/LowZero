#include "LowEditorVisualScriptAssetBuilder.h"

#include "LowCoreScripting.h"
#include "LowCoreScriptAssetGenerator.h"
#include "LowUtil.h"
#include "LowUtilAssetManager.h"
#include "LowUtilSerialization.h"

namespace Low {
  namespace Editor {
    namespace VisualScript {
      ScriptAssetBuilder::ScriptAssetBuilder()
          : graph_builder(document.graph, &document.schema)
      {
        compile_profile_registry =
            &VisualScript::get_compile_profile_registry();
      }

      ScriptAssetBuilder::ScriptAssetBuilder(Util::Name p_ContextName)
          : ScriptAssetBuilder()
      {
        const auto *l_Context =
            get_script_context_registry().find_context(p_ContextName);
        LOW_ASSERT(l_Context,
                   "Visual script context is not registered");
        if (l_Context) {
          apply_context(*l_Context);
        }
      }

      ScriptAssetBuilder::ScriptAssetBuilder(
          const ScriptContextDefinition &p_Context)
          : ScriptAssetBuilder()
      {
        apply_context(p_Context);
      }

      void ScriptAssetBuilder::apply_context(
          const ScriptContextDefinition &p_Context)
      {
        _LOW_ASSERT(compile_profile_registry);
        document.apply_context(p_Context, *compile_profile_registry);
        graph_builder.set_graph(document.graph)
            .set_schema(&document.schema);
      }

      void ScriptAssetBuilder::build_default_template()
      {
        const auto *l_EditorContext =
            get_editor_context_registry().find_context(
                document.context);
        if (l_EditorContext) {
          l_EditorContext->build_default_template(document);
        }
      }

      bool ScriptAssetBuilder::create_script_asset(
          Util::Name p_Name, Core::Scripting::Module p_Module,
          const Util::String &p_SourcePath)
      {
        if (!p_Name.is_valid() || !p_Module.is_alive() ||
            p_SourcePath.empty()) {
          return false;
        }

        script_asset = Core::ScriptAsset::make(p_Name);
        if (!script_asset.is_alive()) {
          return false;
        }

        script_asset.set_generator(
            Core::Scripting::AssetGenerator::VISUALSCRIPT);
        script_asset.set_module(p_Module);
        script_asset.set_source_path(
            Util::to_project_relative_path(p_SourcePath));
        script_asset.set_owner_unique_id(owner_unique_id);

        script_asset_sidecar_path =
            Util::get_project().assetCachePath;
        script_asset_sidecar_path += "/";
        script_asset_sidecar_path +=
            Util::hash_to_string(script_asset.get_unique_id());
        script_asset_sidecar_path += ".script.yaml";

        return true;
      }

      bool ScriptAssetBuilder::save_script_asset_sidecar()
      {
        if (!script_asset.is_alive() ||
            script_asset_sidecar_path.empty()) {
          return false;
        }

        Util::Serial::Node l_OutNode;
        script_asset.serialize(l_OutNode);
        Util::Serial::write_yaml_file(
            script_asset_sidecar_path.c_str(), l_OutNode);
        return true;
      }

      bool ScriptAssetBuilder::save_compile_and_build_module(
          const Util::String &p_VisualScriptPath)
      {
        if (!document.save_as(p_VisualScriptPath)) {
          return false;
        }

        if (script_asset.is_alive() && !save_script_asset_sidecar()) {
          return false;
        }

        if (script_asset.is_alive()) {
          Util::AssetManager::register_bundle(
              Util::AssetManager::BundleBuilder(script_asset.get_id())
                  .file(p_VisualScriptPath, N(graph),
                        Util::AssetManager::OnMissingPolicy::
                            DeleteBundle)
                  .file(
                      document.output_path, N(source),
                      Util::AssetManager::OnMissingPolicy::Regenerate)
                  .file(
                      script_asset_sidecar_path, N(sidecar),
                      Util::AssetManager::OnMissingPolicy::Regenerate)
                  .build());

          if (owner_unique_id != 0) {
            Util::AssetManager::owns_by_id(owner_unique_id,
                                           script_asset);
          }
        }

        _LOW_ASSERT(compile_profile_registry);
        if (!document.compile_and_write(*compile_profile_registry)) {
          return false;
        }

        if (script_asset.is_alive()) {
          Core::Scripting::build_module(script_asset.get_module());
        }

        return true;
      }
    } // namespace VisualScript
  }   // namespace Editor
} // namespace Low
