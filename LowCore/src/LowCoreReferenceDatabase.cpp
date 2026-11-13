#include "LowCoreReferenceDatabase.h"

#include "LowUtilContainers.h"
#include "LowUtilHandle.h"
#include "LowCoreEventManager.h"

namespace Low {
  namespace Core {
    namespace ReferenceDatabase {
      struct RefEntry
      {
        Util::Name property_name;
        Util::Handle handle;
      };

      Util::Map<Util::Handle, Util::List<RefEntry>> g_References;
      Util::Map<Util::Handle, Util::List<RefEntry>> g_ReferencedBy;

      static Util::Handle insert_into_references(
          Util::Handle p_Referencer, Util::Handle p_Referencee,
          Util::Name p_PropertyName, bool p_IsCollection)
      {
        Util::Handle l_Result = 0;
        auto l_Pos = g_References.find(p_Referencer);
        if (l_Pos == g_References.end()) {
          g_References[p_Referencer].push_back(
              {.property_name = p_PropertyName,
               .handle = p_Referencee});
        } else {
          if (p_IsCollection) {
            bool l_Found = false;
            for (RefEntry &i_Entry : l_Pos->second) {
              if (i_Entry.property_name == p_PropertyName &&
                  i_Entry.handle == p_Referencee) {
                l_Found = true;
                break;
              }
            }
            if (!l_Found) {
              g_References[p_Referencer].push_back(
                  {.property_name = p_PropertyName,
                   .handle = p_Referencee});
            }
          } else {
            bool l_Found = false;
            for (RefEntry &i_Entry : l_Pos->second) {
              if (i_Entry.property_name == p_PropertyName) {
                l_Found = true;
                l_Result = i_Entry.handle;
                i_Entry.handle = p_Referencee;
                break;
              }
            }
            if (!l_Found) {

              g_References[p_Referencer].push_back(
                  {.property_name = p_PropertyName,
                   .handle = p_Referencee});
            }
          }
        }
        return l_Result;
      }

      static void insert_into_referenced(Util::Handle p_Referencer,
                                         Util::Handle p_Referencee,
                                         Util::Name p_PropertyName,
                                         bool p_IsCollection,
                                         Util::Handle p_OldReferenced)
      {
        // A single-handle property was repointed: drop the back
        // reference held by the previous target.
        if (!p_IsCollection && p_OldReferenced.get_id() != 0 &&
            p_OldReferenced != p_Referencee) {
          auto l_OldPos = g_ReferencedBy.find(p_OldReferenced);
          if (l_OldPos != g_ReferencedBy.end()) {
            Util::List<RefEntry> &l_OldList = l_OldPos->second;
            for (size_t i = 0; i < l_OldList.size(); ++i) {
              if (l_OldList[i].property_name == p_PropertyName &&
                  l_OldList[i].handle == p_Referencer) {
                l_OldList.erase(l_OldList.begin() + i);
                break;
              }
            }
          }
        }

        Util::List<RefEntry> &l_List = g_ReferencedBy[p_Referencee];
        for (RefEntry &i_Entry : l_List) {
          if (i_Entry.property_name == p_PropertyName &&
              i_Entry.handle == p_Referencer) {
            return;
          }
        }
        l_List.push_back({.property_name = p_PropertyName,
                          .handle = p_Referencer});
      }

      static void add_reference(Util::Handle p_Referencer,
                                Util::Handle p_Referencee,
                                Util::Name p_PropertyName,
                                bool l_IsCollection)
      {
        Util::Handle l_OldReferenced =
            insert_into_references(p_Referencer, p_Referencee,
                                   p_PropertyName, l_IsCollection);

        insert_into_referenced(p_Referencer, p_Referencee,
                               p_PropertyName, l_IsCollection,
                               l_OldReferenced);
      }

      void
      event_handle_referenced(Util::List<Util::Variant> &p_Values)
      {
        Util::Handle l_Referencer = p_Values[0].as_u64();
        Util::Handle l_Referencee = p_Values[1].as_u64();
        Util::Name l_PropertyName = p_Values[2].as_name();
        bool l_IsCollection = p_Values[3].as_bool();

        add_reference(l_Referencer, l_Referencee, l_PropertyName,
                      l_IsCollection);
      }

      void initialize()
      {
        EventManager::bind_event(N(low_handle_reference),
                                 &event_handle_referenced);
      }
    }; // namespace ReferenceDatabase
  } // namespace Core
} // namespace Low
