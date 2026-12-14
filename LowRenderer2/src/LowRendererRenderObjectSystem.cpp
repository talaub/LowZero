#include "LowRendererRenderObjectSystem.h"

#include "LowMath.h"
#include "LowRendererDrawCommand.h"
#include "LowRendererGlobals.h"
#include "LowRendererRenderObject.h"
#include "LowRendererAdaptiveRenderObject.h"
#include "LowRendererRenderScene.h"
#include "LowRendererSkeletalRenderObject.h"
#include "LowRendererMeshGeometry.h"
#include "LowRendererMeshInstanceNode.h"
#include "LowRendererTextureState.h"
#include "LowRendererUiDrawCommand.h"
#include "LowRendererUiRenderObject.h"
#include "LowRendererVulkan.h"
#include "LowRendererVulkanBuffer.h"
#include "LowRenderer.h"
#include "LowRendererUiCanvas.h"
#include "LowUtilAssert.h"
#include "LowUtilLogger.h"

#include "LowRendererSS2DDrawCommand.h"

namespace Low {
  namespace Renderer {
    namespace RenderObjectSystem {

      static void cmd_prepare_storage_buffer_upload(
          VkCommandBuffer p_Cmd, Vulkan::DynamicBuffer &p_Buffer,
          const VkBufferCopy &p_CopyRegion)
      {
        Vulkan::BufferUtil::cmd_buffer_barrier(
            p_Cmd, p_Buffer, p_CopyRegion,
            VK_PIPELINE_STAGE_2_TRANSFER_BIT |
                VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT |
                VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT |
                VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
            VK_ACCESS_2_TRANSFER_WRITE_BIT |
                VK_ACCESS_2_SHADER_STORAGE_READ_BIT,
            VK_PIPELINE_STAGE_2_TRANSFER_BIT,
            VK_ACCESS_2_TRANSFER_WRITE_BIT);
      }

      static void cmd_finish_storage_buffer_upload(
          VkCommandBuffer p_Cmd, Vulkan::DynamicBuffer &p_Buffer,
          const VkBufferCopy &p_CopyRegion)
      {
        Vulkan::BufferUtil::cmd_buffer_barrier(
            p_Cmd, p_Buffer, p_CopyRegion,
            VK_PIPELINE_STAGE_2_TRANSFER_BIT,
            VK_ACCESS_2_TRANSFER_WRITE_BIT,
            VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT |
                VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT |
                VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
            VK_ACCESS_2_SHADER_STORAGE_READ_BIT);
      }

      static void cmd_prepare_storage_buffer_upload(
          VkCommandBuffer p_Cmd, Vulkan::AllocatedBuffer p_Buffer,
          const VkBufferCopy &p_CopyRegion)
      {
        Vulkan::BufferUtil::cmd_buffer_barrier(
            p_Cmd, p_Buffer, p_CopyRegion,
            VK_PIPELINE_STAGE_2_TRANSFER_BIT |
                VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT |
                VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT |
                VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
            VK_ACCESS_2_TRANSFER_WRITE_BIT |
                VK_ACCESS_2_SHADER_STORAGE_READ_BIT,
            VK_PIPELINE_STAGE_2_TRANSFER_BIT,
            VK_ACCESS_2_TRANSFER_WRITE_BIT);
      }

      static void cmd_finish_storage_buffer_upload(
          VkCommandBuffer p_Cmd, Vulkan::AllocatedBuffer p_Buffer,
          const VkBufferCopy &p_CopyRegion)
      {
        Vulkan::BufferUtil::cmd_buffer_barrier(
            p_Cmd, p_Buffer, p_CopyRegion,
            VK_PIPELINE_STAGE_2_TRANSFER_BIT,
            VK_ACCESS_2_TRANSFER_WRITE_BIT,
            VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT |
                VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT |
                VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
            VK_ACCESS_2_SHADER_STORAGE_READ_BIT);
      }

      static bool update_dirty_drawcommands(float p_Delta)
      {
        bool l_Result = true;

        for (auto it = DrawCommand::ms_Dirty.begin();
             it != DrawCommand::ms_Dirty.end(); ++it) {
          DrawCommand i_DrawCommand = *it;

          if (!i_DrawCommand.is_alive() ||
              (i_DrawCommand.has_static_render_object() &&
               i_DrawCommand.get_static_render_object().is_dirty()) ||
              (i_DrawCommand.has_skeletal_render_object() &&
               i_DrawCommand.get_skeletal_render_object()
                   .is_dirty())) {
            // We will skip dead draw commands as well as ones that
            // have a dirty renderobject because then they will be
            // updated later together with their render object
            continue;
          }

          size_t l_StagingOffset = 0;
          const u64 l_FrameUploadSpace =
              Vulkan::Global::get_current_frame_staging_buffer()
                  .request_space(sizeof(DrawCommandUpload),
                                 &l_StagingOffset);

          if (l_FrameUploadSpace < sizeof(DrawCommandUpload)) {
            // We don't have enough space on the staging buffer to
            // upload this drawcommand
            l_Result = false;
            break;
          }

          bool i_IsFirstTimeUpload = false;
          if (!i_DrawCommand.is_uploaded()) {
            LOW_ASSERT(
                !i_DrawCommand.has_static_render_object() &&
                    !i_DrawCommand.has_skeletal_render_object(),
                "Drawcommands that are not yet uploaded should exist "
                "on their own and not as part of a renderobject");

            u32 i_Slot = 0;
            if (!Vulkan::Global::get_drawcommand_buffer().reserve(
                    1, &i_Slot)) {
              // Could not reserve space in the draw command buffer
              // for another entry
              l_Result = false;
              break;
            }

            i_DrawCommand.set_slot(i_Slot);
            i_DrawCommand.set_uploaded(true);
            i_IsFirstTimeUpload = true;
          }

          _LOW_ASSERT(i_DrawCommand.is_uploaded());

          DrawCommandUpload i_Upload;
          i_Upload.worldTransform =
              i_DrawCommand.get_world_transform();

          i_Upload.additionalFields =
              i_DrawCommand.get_additional_fields();

          i_Upload.objectId = i_DrawCommand.get_object_id();

          i_Upload.materialIndex =
              get_default_material().get_gpu().get_index();
          if (i_DrawCommand.get_material().is_alive() &&
              i_DrawCommand.get_material().get_state() ==
                  MaterialState::LOADED) {
            i_Upload.materialIndex =
                i_DrawCommand.get_material().get_gpu().get_index();
          }

          RenderScene i_RenderScene =
              i_DrawCommand.get_render_scene_handle();

          if (i_IsFirstTimeUpload) {
            LOW_ASSERT(
                i_RenderScene.insert_draw_command(i_DrawCommand),
                "Failed so add draw command to render scene");
          }

          LOW_ASSERT(
              Vulkan::Global::get_current_frame_staging_buffer()
                  .write(&i_Upload, sizeof(DrawCommandUpload),
                         l_StagingOffset),
              "Failed to write draw command data to staging buffer");

          VkBufferCopy i_CopyRegion;
          i_CopyRegion.srcOffset = l_StagingOffset;
          i_CopyRegion.dstOffset =
              i_DrawCommand.get_slot() * sizeof(DrawCommandUpload);
          i_CopyRegion.size = l_FrameUploadSpace;

          // TODO: Change to transfer queue command buffer - or leave
          // this specifically on the graphics queue not sure tbh
          cmd_prepare_storage_buffer_upload(
              Vulkan::Global::get_current_command_buffer(),
              Vulkan::Global::get_drawcommand_buffer(), i_CopyRegion);
          vkCmdCopyBuffer(
              Vulkan::Global::get_current_command_buffer(),
              Vulkan::Global::get_current_frame_staging_buffer()
                  .buffer.buffer,
              Vulkan::Global::get_drawcommand_buffer()
                  .m_Buffer.buffer,
              1, &i_CopyRegion);
          cmd_finish_storage_buffer_upload(
              Vulkan::Global::get_current_command_buffer(),
              Vulkan::Global::get_drawcommand_buffer(), i_CopyRegion);
        }

        DrawCommand::ms_Dirty.clear();
        return l_Result;
      }

      static bool update_dirty_renderobjects(float p_Delta)
      {
        bool l_Result = true;

        Util::List<RenderObject> l_RescheduleRenderObjects;

        for (auto it = RenderObject::ms_Dirty.begin();
             it != RenderObject::ms_Dirty.end(); ++it) {
          RenderObject i_RenderObject = *it;
          if (!i_RenderObject.is_alive()) {
            continue;
          }

          RenderScene i_RenderScene =
              i_RenderObject.get_render_scene_handle();

          if (i_RenderObject.get_mesh().get_state() !=
                  MeshState::LOADED ||
              !i_RenderObject.get_mesh().get_gpu().is_alive()) {
            // If the renderobject's meshresource has not been loaded
            // yet we reschedule its update so that we can initialize
            // everything properly
            l_RescheduleRenderObjects.push_back(i_RenderObject);
            continue;
          }

          // The mesh we last uploaded was refreshed
          if (i_RenderObject.is_uploaded() &&
              i_RenderObject.get_mesh().get_gpu().get_id() !=
                  i_RenderObject.get_last_uploaded_mesh_gpu_id()) {
            for (DrawCommand i_DrawCommand :
                 i_RenderObject.get_draw_commands()) {
              i_DrawCommand.destroy();
            }

            Vulkan::Global::get_drawcommand_buffer().free(
                i_RenderObject.get_slot(),
                i_RenderObject.get_draw_commands().size());
            i_RenderObject.set_uploaded(false);
            i_RenderObject.get_draw_commands().clear();
          }

          if (i_RenderObject.get_draw_commands().empty()) {
            Mesh i_Mesh = i_RenderObject.get_mesh();
            GpuMesh i_GpuMesh = i_Mesh.get_gpu();

            for (auto sit = i_GpuMesh.get_submeshes().begin();
                 sit != i_GpuMesh.get_submeshes().end(); ++sit) {
              GpuSubmesh i_GpuSubmesh = *sit;

              DrawCommand i_DrawCommand = DrawCommand::make(
                  i_RenderObject,
                  i_RenderObject.get_render_scene_handle(),
                  i_GpuSubmesh);

              if (!i_DrawCommand.get_material().is_alive()) {
                i_DrawCommand.set_material(
                    i_RenderObject.get_material());
              }

              i_RenderObject.get_draw_commands().push_back(
                  i_DrawCommand);
            }
          }

          const Util::List<DrawCommand> &i_DrawCommands =
              i_RenderObject.get_draw_commands();

          bool i_HasPendingMaterial = false;
          for (DrawCommand i_DrawCommand : i_DrawCommands) {
            if (i_RenderObject.get_material().is_alive() &&
                i_DrawCommand.get_material() !=
                    i_RenderObject.get_material()) {
              i_DrawCommand.set_material(
                  i_RenderObject.get_material());
            }

            Material i_Material = i_DrawCommand.get_material();
            if (i_Material.is_alive() &&
                i_Material.get_state() != MaterialState::LOADED) {
              i_HasPendingMaterial = true;
            }

            i_DrawCommand.set_additional_fields(
                i_RenderObject.get_additional_fields());
          }

          size_t l_StagingOffset = 0;
          const u64 l_FrameUploadSpace =
              Vulkan::Global::get_current_frame_staging_buffer()
                  .request_space(sizeof(DrawCommandUpload) *
                                     i_DrawCommands.size(),
                                 &l_StagingOffset);

          if (l_FrameUploadSpace <
              (sizeof(DrawCommandUpload) * i_DrawCommands.size())) {
            // We don't have enough space on the staging buffer to
            // upload this drawcommand
            l_Result = false;
            break;
          }

          bool i_IsFirstTimeUpload = false;
          if (!i_RenderObject.is_uploaded()) {
            u32 i_Slot = 0;
            if (!Vulkan::Global::get_drawcommand_buffer().reserve(
                    i_DrawCommands.size(), &i_Slot)) {
              // Could not reserve space in the draw command buffer
              // for another entry
              l_Result = false;
              break;
            }

            i_RenderObject.set_slot(i_Slot);
            i_RenderObject.set_uploaded(true);
            i_IsFirstTimeUpload = true;
          }
          i_RenderObject.set_last_uploaded_mesh_gpu_id(
              i_RenderObject.get_mesh().get_gpu().get_id());

          Util::List<DrawCommandUpload> i_Uploads;

          for (u32 i = 0; i < i_DrawCommands.size(); ++i) {
            DrawCommand i_DrawCommand = i_DrawCommands[i];

            if (i_IsFirstTimeUpload) {
              i_DrawCommand.set_slot(i_RenderObject.get_slot() + i);
              i_DrawCommand.set_uploaded(true);

              RenderScene i_RenderScene =
                  i_DrawCommand.get_render_scene_handle();
              i_RenderScene.insert_draw_command(i_DrawCommand);
            }

            Math::Matrix4x4 i_WorldTransform =
                i_RenderObject.get_world_transform() *
                i_DrawCommand.get_submesh().get_transform();
            i_DrawCommand.set_world_transform(i_WorldTransform);

            i_DrawCommand.set_object_id(
                i_RenderObject.get_object_id());

            DrawCommandUpload i_Upload;
            i_Upload.worldTransform =
                i_DrawCommand.get_world_transform();
            i_Upload.objectId = i_DrawCommand.get_object_id();

            i_Upload.additionalFields =
                i_DrawCommand.get_additional_fields();

            i_Upload.materialIndex =
                get_default_material().get_gpu().get_index();
            if (i_DrawCommand.get_material().is_alive() &&
                i_DrawCommand.get_material().get_state() ==
                    MaterialState::LOADED) {
              i_Upload.materialIndex =
                  i_DrawCommand.get_material().get_gpu().get_index();
            }

            i_Uploads.push_back(i_Upload);
          }

          LOW_ASSERT(
              Vulkan::Global::get_current_frame_staging_buffer()
                  .write(i_Uploads.data(),
                         sizeof(DrawCommandUpload) * i_Uploads.size(),
                         l_StagingOffset),
              "Failed to write draw command data to staging buffer");

          VkBufferCopy i_CopyRegion;
          i_CopyRegion.srcOffset = l_StagingOffset;
          i_CopyRegion.dstOffset =
              i_RenderObject.get_slot() * sizeof(DrawCommandUpload);
          i_CopyRegion.size = l_FrameUploadSpace;

          // TODO: Change to transfer queue command buffer - or leave
          // this specifically on the graphics queue not sure tbh
          // TODO: Also adjust the staging buffer if necessary
          cmd_prepare_storage_buffer_upload(
              Vulkan::Global::get_current_command_buffer(),
              Vulkan::Global::get_drawcommand_buffer(), i_CopyRegion);
          vkCmdCopyBuffer(
              Vulkan::Global::get_current_command_buffer(),
              Vulkan::Global::get_current_frame_staging_buffer()
                  .buffer.buffer,
              Vulkan::Global::get_drawcommand_buffer()
                  .m_Buffer.buffer,
              1, &i_CopyRegion);
          cmd_finish_storage_buffer_upload(
              Vulkan::Global::get_current_command_buffer(),
              Vulkan::Global::get_drawcommand_buffer(), i_CopyRegion);

          i_RenderObject.set_dirty(false);

          if (i_HasPendingMaterial) {
            l_RescheduleRenderObjects.push_back(i_RenderObject);
          }
        }

        RenderObject::ms_Dirty.clear();

        for (auto it = l_RescheduleRenderObjects.begin();
             it != l_RescheduleRenderObjects.end(); ++it) {
          it->set_dirty(true);
        }

        return l_Result;
      }

      static bool update_dirty_skeletal_renderobjects(float p_Delta)
      {
        bool l_Result = true;

        Util::List<SkeletalRenderObject> l_Reschedules;

        for (auto it = SkeletalRenderObject::ms_Dirty.begin();
             it != SkeletalRenderObject::ms_Dirty.end(); ++it) {
          SkeletalRenderObject i_SRO = *it;
          if (!i_SRO.is_alive()) {
            continue;
          }

          if (i_SRO.get_mesh().get_state() != MeshState::LOADED ||
              !i_SRO.get_mesh().get_gpu().is_alive()) {
            l_Reschedules.push_back(i_SRO);
            continue;
          }

          // Mesh was reloaded — destroy existing DrawCommands and
          // MeshInstanceNodes and start fresh
          if (i_SRO.is_uploaded() &&
              i_SRO.get_mesh().get_gpu().get_id() !=
                  i_SRO.get_last_uploaded_mesh_gpu_id()) {
            for (MeshInstanceNode i_Node : i_SRO.get_nodes()) {
              if (i_Node.is_alive()) {
                i_Node.destroy();
              }
            }
            i_SRO.get_nodes().clear();

            for (DrawCommand i_DrawCommand :
                 i_SRO.get_draw_commands()) {
              if (i_DrawCommand.is_alive()) {
                i_DrawCommand.destroy();
              }
            }
            Vulkan::Global::get_drawcommand_buffer().free(
                i_SRO.get_slot(), i_SRO.get_draw_commands().size());
            i_SRO.set_uploaded(false);
            i_SRO.get_draw_commands().clear();
          }

          Mesh i_Mesh = i_SRO.get_mesh();
          GpuMesh i_GpuMesh = i_Mesh.get_gpu();
          MeshGeometry i_MeshGeometry = i_Mesh.get_geometry();
          RenderScene i_RenderScene = i_SRO.get_render_scene_handle();

          // Create MeshInstanceNodes once geometry nodes are
          // available. Geometry nodes may be empty on first tick if
          // the skeleton wasn't loaded yet when the mesh callback
          // ran, so we retry every frame until they appear.
          if (i_SRO.get_nodes().empty() &&
              i_MeshGeometry.is_alive() &&
              !i_MeshGeometry.get_nodes().empty()) {
            Util::List<MeshNode> &i_MeshNodes =
                i_MeshGeometry.get_nodes();
            for (u32 i = 0u; i < (u32)i_MeshNodes.size(); ++i) {
              MeshInstanceNode i_Node = MeshInstanceNode::make(
                  i_MeshNodes[i].name, i_MeshNodes[i].parent_index,
                  i_MeshNodes[i].bone_index);
              i_SRO.get_nodes().push_back(i_Node);
            }
            // Re-wire DrawCommands that existed before nodes were
            // ready
            for (DrawCommand i_Dc : i_SRO.get_draw_commands()) {
              const i32 i_RewireIdx =
                  i_Dc.get_submesh().get_node_index();
              if (i_RewireIdx >= 0 &&
                  (u32)i_RewireIdx < (u32)i_SRO.get_nodes().size()) {
                i_SRO.get_nodes()[(u32)i_RewireIdx].set_draw_command(
                    i_Dc);
              }
            }
          }

          // Create DrawCommands on first setup and wire
          // MeshInstanceNode backrefs
          if (i_SRO.get_draw_commands().empty()) {
            for (auto sit = i_GpuMesh.get_submeshes().begin();
                 sit != i_GpuMesh.get_submeshes().end(); ++sit) {
              GpuSubmesh i_GpuSubmesh = *sit;

              DrawCommand i_DrawCommand = DrawCommand::make(
                  i_SRO, i_RenderScene, i_GpuSubmesh);

              if (!i_DrawCommand.get_material().is_alive()) {
                i_DrawCommand.set_material(i_SRO.get_material());
              }

              i_SRO.get_draw_commands().push_back(i_DrawCommand);

              const i32 i_NodeIdx = i_GpuSubmesh.get_node_index();
              if (i_NodeIdx >= 0 &&
                  (u32)i_NodeIdx < (u32)i_SRO.get_nodes().size()) {
                i_SRO.get_nodes()[(u32)i_NodeIdx].set_draw_command(
                    i_DrawCommand);
              }
            }
          }

          const Util::List<DrawCommand> &i_DrawCommands =
              i_SRO.get_draw_commands();

          bool i_HasPendingMaterial = false;
          for (DrawCommand i_DrawCommand : i_DrawCommands) {
            if (i_SRO.get_material().is_alive() &&
                i_DrawCommand.get_material() !=
                    i_SRO.get_material()) {
              i_DrawCommand.set_material(i_SRO.get_material());
            }
            if (i_DrawCommand.get_material().is_alive() &&
                i_DrawCommand.get_material().get_state() !=
                    MaterialState::LOADED) {
              i_HasPendingMaterial = true;
            }
          }

          size_t l_StagingOffset = 0;
          const u64 l_FrameUploadSpace =
              Vulkan::Global::get_current_frame_staging_buffer()
                  .request_space(sizeof(DrawCommandUpload) *
                                     i_DrawCommands.size(),
                                 &l_StagingOffset);

          if (l_FrameUploadSpace <
              (sizeof(DrawCommandUpload) * i_DrawCommands.size())) {
            l_Result = false;
            break;
          }

          bool i_IsFirstTimeUpload = false;
          if (!i_SRO.is_uploaded()) {
            u32 i_Slot = 0;
            if (!Vulkan::Global::get_drawcommand_buffer().reserve(
                    i_DrawCommands.size(), &i_Slot)) {
              l_Result = false;
              break;
            }
            i_SRO.set_slot(i_Slot);
            i_SRO.set_uploaded(true);
            i_IsFirstTimeUpload = true;
          }
          i_SRO.set_last_uploaded_mesh_gpu_id(i_GpuMesh.get_id());

          Util::List<DrawCommandUpload> i_Uploads;

          for (u32 i = 0u; i < (u32)i_DrawCommands.size(); ++i) {
            DrawCommand i_DrawCommand = i_DrawCommands[i];

            if (i_IsFirstTimeUpload) {
              i_DrawCommand.set_slot(i_SRO.get_slot() + i);
              i_DrawCommand.set_uploaded(true);
              i_DrawCommand.set_object_id(i_SRO.get_object_id());
              i_RenderScene.insert_draw_command(i_DrawCommand);
            }

            Math::Matrix4x4 i_WorldTransform;
            if (i_DrawCommand.get_submesh().get_bone_weight_count() ==
                0u) {
              bool i_HasNodeTransform = false;
              const i32 i_NodeIndex =
                  i_DrawCommand.get_submesh().get_node_index();
              if (i_NodeIndex >= 0 &&
                  (u32)i_NodeIndex < i_SRO.get_nodes().size()) {
                MeshInstanceNode i_Node =
                    i_SRO.get_nodes()[(u32)i_NodeIndex];
                if (i_Node.is_alive()) {
                  i_WorldTransform = i_Node.get_world_transform();
                  i_HasNodeTransform = true;
                }
              }

              if (!i_HasNodeTransform) {
                i_WorldTransform =
                    i_SRO.get_world_transform() *
                    i_DrawCommand.get_submesh().get_transform();
              }
              i_DrawCommand.set_world_transform(i_WorldTransform);
            } else {
              // Skinned submesh: compute shader deforms from
              // bind-pose model space; only SRO world transform is
              // needed
              i_WorldTransform = i_SRO.get_world_transform();
              i_DrawCommand.set_world_transform(i_WorldTransform);
            }

            DrawCommandUpload i_Upload;
            i_Upload.worldTransform =
                i_DrawCommand.get_world_transform();
            i_Upload.objectId = i_DrawCommand.get_object_id();

            i_Upload.materialIndex =
                get_default_material().get_gpu().get_index();
            if (i_DrawCommand.get_material().is_alive() &&
                i_DrawCommand.get_material().get_state() ==
                    MaterialState::LOADED) {
              i_Upload.materialIndex =
                  i_DrawCommand.get_material().get_gpu().get_index();
            }

            i_Uploads.push_back(i_Upload);
          }

          LOW_ASSERT(
              Vulkan::Global::get_current_frame_staging_buffer()
                  .write(i_Uploads.data(),
                         sizeof(DrawCommandUpload) * i_Uploads.size(),
                         l_StagingOffset),
              "Failed to write draw command data to staging buffer");

          VkBufferCopy i_CopyRegion;
          i_CopyRegion.srcOffset = l_StagingOffset;
          i_CopyRegion.dstOffset =
              i_SRO.get_slot() * sizeof(DrawCommandUpload);
          i_CopyRegion.size = l_FrameUploadSpace;

          cmd_prepare_storage_buffer_upload(
              Vulkan::Global::get_current_command_buffer(),
              Vulkan::Global::get_drawcommand_buffer(), i_CopyRegion);
          vkCmdCopyBuffer(
              Vulkan::Global::get_current_command_buffer(),
              Vulkan::Global::get_current_frame_staging_buffer()
                  .buffer.buffer,
              Vulkan::Global::get_drawcommand_buffer()
                  .m_Buffer.buffer,
              1, &i_CopyRegion);
          cmd_finish_storage_buffer_upload(
              Vulkan::Global::get_current_command_buffer(),
              Vulkan::Global::get_drawcommand_buffer(), i_CopyRegion);

          i_SRO.set_dirty(false);

          if (i_HasPendingMaterial) {
            l_Reschedules.push_back(i_SRO);
          }
        }

        SkeletalRenderObject::ms_Dirty.clear();

        for (SkeletalRenderObject &i_SRO : l_Reschedules) {
          i_SRO.mark_dirty();
        }

        return l_Result;
      }

      static bool update_dirty_ui_drawcommands(float p_Delta)
      {
        bool l_Result = true;

        Util::List<UiDrawCommand> l_RescheduleDrawCommands;

        for (auto it = UiDrawCommand::ms_Dirty.begin();
             it != UiDrawCommand::ms_Dirty.end(); ++it) {
          UiDrawCommand i_DrawCommand = *it;

          if (!i_DrawCommand.is_alive() ||
              (i_DrawCommand.get_render_object().is_alive() &&
               i_DrawCommand.get_render_object().is_dirty())) {
            // We will skip dead draw commands as well as ones that
            // have a dirty renderobject because then they will be
            // updated later together with their render object
            continue;
          }

          size_t l_StagingOffset = 0;
          const u64 l_FrameUploadSpace =
              Vulkan::Global::get_current_frame_staging_buffer()
                  .request_space(sizeof(UiDrawCommandUpload),
                                 &l_StagingOffset);

          if (l_FrameUploadSpace < sizeof(UiDrawCommandUpload)) {
            // We don't have enough space on the staging buffer to
            // upload this drawcommand
            l_Result = false;
            break;
          }

          bool i_IsFirstTimeUpload = false;
          if (!i_DrawCommand.is_uploaded()) {
            LOW_ASSERT(
                !i_DrawCommand.get_render_object().is_alive(),
                "UIDrawcommands that are not yet uploaded should "
                "exist "
                "on their own and not as part of a renderobject");

            u32 i_Slot = 0;
            if (!Vulkan::Global::get_ui_drawcommand_buffer().reserve(
                    1, &i_Slot)) {
              // Could not reserve space in the draw command buffer
              // for another entry
              l_Result = false;
              break;
            }

            i_DrawCommand.set_slot(i_Slot);
            i_DrawCommand.set_uploaded(true);
            i_IsFirstTimeUpload = true;
          }

          _LOW_ASSERT(i_DrawCommand.is_uploaded());

          UiDrawCommandUpload i_Upload;
          i_Upload.position = i_DrawCommand.get_position();
          i_Upload.size = i_DrawCommand.get_size();
          i_Upload.uvRect = i_DrawCommand.get_uv_rect();
          i_Upload.rotation2D = i_DrawCommand.get_rotation2D();
          i_Upload.color = i_DrawCommand.get_color();

          i_Upload.textureIndex =
              get_default_texture().get_gpu().get_bindless_index();
          if (i_DrawCommand.get_texture().is_alive() &&
              i_DrawCommand.get_texture().get_state() ==
                  TextureState::LOADED) {
            i_Upload.textureIndex = i_DrawCommand.get_texture()
                                        .get_gpu()
                                        .get_bindless_index();
          } else if (i_DrawCommand.get_texture().is_alive() &&
                     i_DrawCommand.get_texture().get_state() !=
                         TextureState::LOADED) {
            l_RescheduleDrawCommands.push_back(i_DrawCommand);
          }

          i_Upload.materialIndex =
              get_default_material().get_gpu().get_index();
          if (i_DrawCommand.get_material().is_alive() &&
              i_DrawCommand.get_material().get_state() ==
                  MaterialState::LOADED) {
            i_Upload.materialIndex =
                i_DrawCommand.get_material().get_gpu().get_index();
          }

          LOW_ASSERT(
              Vulkan::Global::get_current_frame_staging_buffer()
                  .write(&i_Upload, sizeof(UiDrawCommandUpload),
                         l_StagingOffset),
              "Failed to write ui draw command data to staging "
              "buffer");

          VkBufferCopy i_CopyRegion;
          i_CopyRegion.srcOffset = l_StagingOffset;
          i_CopyRegion.dstOffset =
              i_DrawCommand.get_slot() * sizeof(UiDrawCommandUpload);
          i_CopyRegion.size = l_FrameUploadSpace;

          // TODO: Change to transfer queue command buffer - or leave
          // this specifically on the graphics queue not sure tbh
          cmd_prepare_storage_buffer_upload(
              Vulkan::Global::get_current_command_buffer(),
              Vulkan::Global::get_ui_drawcommand_buffer(),
              i_CopyRegion);
          vkCmdCopyBuffer(
              Vulkan::Global::get_current_command_buffer(),
              Vulkan::Global::get_current_frame_staging_buffer()
                  .buffer.buffer,
              Vulkan::Global::get_ui_drawcommand_buffer()
                  .m_Buffer.buffer,
              1, &i_CopyRegion);
          cmd_finish_storage_buffer_upload(
              Vulkan::Global::get_current_command_buffer(),
              Vulkan::Global::get_ui_drawcommand_buffer(),
              i_CopyRegion);
        }

        UiDrawCommand::ms_Dirty.clear();

        for (auto i_DrawCommand : l_RescheduleDrawCommands) {
          i_DrawCommand.mark_dirty();
        }
        return l_Result;
      }

      static bool update_dirty_ui_renderobjects(float p_Delta)
      {
        bool l_Result = true;

        Util::List<UiRenderObject> l_RescheduleRenderObjects;

        for (auto it = UiRenderObject::ms_Dirty.begin();
             it != UiRenderObject::ms_Dirty.end(); ++it) {
          UiRenderObject i_RenderObject = *it;
          if (!i_RenderObject.is_alive()) {

            continue;
          }

          if (i_RenderObject.get_mesh().get_state() !=
              MeshState::LOADED) {
            // If the renderobject's meshresource has not been loaded
            // yet we reschedule its update so that we can initialize
            // everything properly
            l_RescheduleRenderObjects.push_back(i_RenderObject);
            continue;
          }

          UiCanvas i_Canvas = i_RenderObject.get_canvas_handle();

          if (i_RenderObject.get_draw_commands().empty()) {
            Mesh i_Mesh = i_RenderObject.get_mesh();
            GpuMesh i_GpuMesh = i_Mesh.get_gpu();

            for (auto sit = i_GpuMesh.get_submeshes().begin();
                 sit != i_GpuMesh.get_submeshes().end(); ++sit) {
              GpuSubmesh i_GpuSubmesh = *sit;

              UiDrawCommand i_DrawCommand = UiDrawCommand::make(
                  i_RenderObject, i_Canvas, i_GpuSubmesh);

              i_DrawCommand.set_texture(i_RenderObject.get_texture());
              i_DrawCommand.set_color(i_RenderObject.get_color());

              if (!i_DrawCommand.get_material().is_alive()) {
                i_DrawCommand.set_material(
                    i_RenderObject.get_material());
              }

              i_RenderObject.get_draw_commands().push_back(
                  i_DrawCommand);
            }
          }

          const Util::List<UiDrawCommand> &i_DrawCommands =
              i_RenderObject.get_draw_commands();

          size_t l_StagingOffset = 0;
          const u64 l_FrameUploadSpace =
              Vulkan::Global::get_current_frame_staging_buffer()
                  .request_space(sizeof(UiDrawCommandUpload) *
                                     i_DrawCommands.size(),
                                 &l_StagingOffset);

          if (l_FrameUploadSpace <
              (sizeof(UiDrawCommandUpload) * i_DrawCommands.size())) {
            // We don't have enough space on the staging buffer to
            // upload this drawcommand
            l_Result = false;
            break;
          }

          bool i_IsFirstTimeUpload = false;
          if (!i_RenderObject.is_uploaded()) {
            u32 i_Slot = 0;
            if (!Vulkan::Global::get_ui_drawcommand_buffer().reserve(
                    i_DrawCommands.size(), &i_Slot)) {
              // Could not reserve space in the draw command buffer
              // for another entry
              l_Result = false;
              break;
            }

            i_RenderObject.set_slot(i_Slot);
            i_RenderObject.set_uploaded(true);
            i_IsFirstTimeUpload = true;
          }

          Util::List<UiDrawCommandUpload> i_Uploads;

          for (u32 i = 0; i < i_DrawCommands.size(); ++i) {
            UiDrawCommand i_DrawCommand = i_DrawCommands[i];

            if (i_IsFirstTimeUpload) {
              i_DrawCommand.set_slot(i_RenderObject.get_slot() + i);
              i_DrawCommand.set_uploaded(true);
            }

            // TODO: Take submesh transform into account
            // Submesh can be fetched from the meshinfo of the draw
            // command

            Math::Vector2 s = i_RenderObject.get_size();
            i_DrawCommand.set_position(i_RenderObject.get_position());
            i_DrawCommand.set_size(i_RenderObject.get_size());
            i_DrawCommand.set_z_sorting(
                i_RenderObject.get_z_sorting());
            i_DrawCommand.set_material(i_RenderObject.get_material());
            i_DrawCommand.set_texture(i_RenderObject.get_texture());
            i_DrawCommand.set_rotation2D(
                i_RenderObject.get_rotation2D());
            i_DrawCommand.set_uv_rect(i_RenderObject.get_uv_rect());
            i_DrawCommand.set_color(i_RenderObject.get_color());

            UiDrawCommandUpload i_Upload;
            i_Upload.position = i_DrawCommand.get_position();
            i_Upload.size = i_DrawCommand.get_size();
            i_Upload.uvRect = i_DrawCommand.get_uv_rect();
            i_Upload.rotation2D = i_DrawCommand.get_rotation2D();
            i_Upload.color = i_DrawCommand.get_color();

            i_Upload.textureIndex =
                get_default_texture().get_gpu().get_bindless_index();
            if (i_DrawCommand.get_texture().is_alive() &&
                i_DrawCommand.get_texture().get_state() ==
                    TextureState::LOADED) {
              i_Upload.textureIndex = i_DrawCommand.get_texture()
                                          .get_gpu()
                                          .get_bindless_index();
            } else if (i_DrawCommand.get_texture().is_alive() &&
                       i_DrawCommand.get_texture().get_state() !=
                           TextureState::LOADED) {
              i_DrawCommand.mark_dirty();
            }

            i_Upload.materialIndex =
                get_default_material().get_gpu().get_index();
            if (i_DrawCommand.get_material().is_alive() &&
                i_DrawCommand.get_material().get_state() ==
                    MaterialState::LOADED) {
              i_Upload.materialIndex =
                  i_DrawCommand.get_material().get_gpu().get_index();
            }

            i_Uploads.push_back(i_Upload);
          }

          LOW_ASSERT(
              Vulkan::Global::get_current_frame_staging_buffer()
                  .write(i_Uploads.data(),
                         sizeof(UiDrawCommandUpload) *
                             i_Uploads.size(),
                         l_StagingOffset),
              "Failed to write draw command data to staging buffer");

          VkBufferCopy i_CopyRegion;
          i_CopyRegion.srcOffset = l_StagingOffset;
          i_CopyRegion.dstOffset =
              i_RenderObject.get_slot() * sizeof(UiDrawCommandUpload);
          i_CopyRegion.size = l_FrameUploadSpace;

          // TODO: Change to transfer queue command buffer - or leave
          // this specifically on the graphics queue not sure tbh
          // TODO: Also adjust the staging buffer if necessary
          cmd_prepare_storage_buffer_upload(
              Vulkan::Global::get_current_command_buffer(),
              Vulkan::Global::get_ui_drawcommand_buffer(),
              i_CopyRegion);
          vkCmdCopyBuffer(
              Vulkan::Global::get_current_command_buffer(),
              Vulkan::Global::get_current_frame_staging_buffer()
                  .buffer.buffer,
              Vulkan::Global::get_ui_drawcommand_buffer()
                  .m_Buffer.buffer,
              1, &i_CopyRegion);
          cmd_finish_storage_buffer_upload(
              Vulkan::Global::get_current_command_buffer(),
              Vulkan::Global::get_ui_drawcommand_buffer(),
              i_CopyRegion);

          i_RenderObject.set_dirty(false);
        }

        UiRenderObject::ms_Dirty.clear();

        for (auto it = l_RescheduleRenderObjects.begin();
             it != l_RescheduleRenderObjects.end(); ++it) {
          it->mark_dirty();
        }

        return l_Result;
      }

      static bool update_ss2d_drawcommand_buffer(float p_Delta)
      {
        bool l_Result = true;

        for (auto it = SS2DDrawCommand::ms_Dirty.begin();
             it != SS2DDrawCommand::ms_Dirty.end(); ++it) {
          SS2DDrawCommand i_DrawCommand = *it;

          size_t l_StagingOffset = 0;
          const u64 l_FrameUploadSpace =
              Vulkan::Global::get_current_frame_staging_buffer()
                  .request_space(sizeof(SS2DDrawCommandUpload),
                                 &l_StagingOffset);

          if (l_FrameUploadSpace < sizeof(SS2DDrawCommandUpload)) {
            // We don't have enough space on the staging buffer to
            // upload this drawcommand
            l_Result = false;
            break;
          }

          SS2DDrawCommandUpload i_Upload;
          i_Upload.color = i_DrawCommand.get_color();
          i_Upload.half_extents = i_DrawCommand.get_half_extents();
          i_Upload.position = i_DrawCommand.get_position();
          i_Upload.type = (u32)i_DrawCommand.get_type();
          i_Upload.corners = i_DrawCommand.get_corner_radius();

          LOW_ASSERT(
              Vulkan::Global::get_current_frame_staging_buffer()
                  .write(&i_Upload, sizeof(SS2DDrawCommandUpload),
                         l_StagingOffset),
              "Failed to write draw command data to staging buffer");

          VkBufferCopy i_CopyRegion;
          i_CopyRegion.srcOffset = l_StagingOffset;
          i_CopyRegion.dstOffset = i_DrawCommand.get_index() *
                                   sizeof(SS2DDrawCommandUpload);
          i_CopyRegion.size = l_FrameUploadSpace;

          // TODO: Change to transfer queue command buffer - or leave
          // this specifically on the graphics queue not sure tbh
          cmd_prepare_storage_buffer_upload(
              Vulkan::Global::get_current_command_buffer(),
              Vulkan::Global::get_ss2d_drawcommand_buffer(),
              i_CopyRegion);
          vkCmdCopyBuffer(
              Vulkan::Global::get_current_command_buffer(),
              Vulkan::Global::get_current_frame_staging_buffer()
                  .buffer.buffer,
              Vulkan::Global::get_ss2d_drawcommand_buffer().buffer, 1,
              &i_CopyRegion);
          cmd_finish_storage_buffer_upload(
              Vulkan::Global::get_current_command_buffer(),
              Vulkan::Global::get_ss2d_drawcommand_buffer(),
              i_CopyRegion);
        }

        SS2DDrawCommand::ms_Dirty.clear();
        return l_Result;
      }

      static bool update_drawcommand_buffer(float p_Delta)
      {
        update_dirty_drawcommands(p_Delta);
        update_dirty_renderobjects(p_Delta);
        update_dirty_skeletal_renderobjects(p_Delta);
        return true;
      }

      static bool update_ui_drawcommand_buffer(float p_Delta)
      {
        update_dirty_ui_drawcommands(p_Delta);
        LOW_ASSERT_ERROR_RETURN_FALSE(
            update_dirty_ui_renderobjects(p_Delta),
            "Failed to update ui renderobjects.");
        return true;
      }

      void tick(float p_Delta)
      {
        update_drawcommand_buffer(p_Delta);
        update_ui_drawcommand_buffer(p_Delta);

        update_ss2d_drawcommand_buffer(p_Delta);
      }
    } // namespace RenderObjectSystem
  }   // namespace Renderer
} // namespace Low
