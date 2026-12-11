#include "LowUtilHandle.h"

#include "LowMath.h"
#include "LowUtilAssert.h"
#include "LowUtilContainers.h"
#include "LowUtilLogger.h"
#include "LowUtilVariant.h"
#include "LowUtilString.h"
#include "LowUtilYaml.h"

#include <atomic>
#include <chrono>
#include <random>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

namespace Low {
  namespace Util {
    Map<uint16_t, RTTI::EnumInfo> g_EnumInfos;
    List<uint16_t> g_EnumIds;
    Map<u64, u16> g_EnumIdentifierToRuntimeId;
    Map<u16, u64> g_EnumRuntimeIdToIdentifier;
    u16 g_EnumTypeIdCounter = 0;

    Map<uint16_t, RTTI::StructInfo> g_StructInfos;
    List<uint16_t> g_StructIds;
    Map<u64, u16> g_StructIdentifierToRuntimeId;
    Map<u16, u64> g_StructRuntimeIdToIdentifier;
    u16 g_StructTypeIdCounter = 0;
    Set<u64> g_RegisteredTypes;
    Map<uint16_t, RTTI::TypeInfo> g_TypeInfos;
    List<uint16_t> g_ComponentTypes;
    Map<UniqueId, Handle> g_UniqueIdRegistry;
    Map<u64, u16> g_TypeIdentifierToRuntimeId;
    Map<u16, u64> g_RuntimeIdToIdentifier;

    Map<TypeIdentifier, RTTI::StructVariantInfo> g_StructVariants;

    u16 g_TypeIdCounter = 0;

    const u64 Handle::DEAD = 0ull;

    union UniqueIdCombination
    {
      UniqueId id;
      struct
      {
        uint32_t nameHash;
        uint16_t type;
        uint16_t randomComponent;
      } data;
    };

    enum class HandleReferenceResolverType
    {
      Uid,
      Name
    };

    struct HandleReferenceResolver
    {
      Handle referencer;
      Name property;
      HandleReferenceResolverType type;
      union
      {
        u64 uid;
        Name name;
      };
      RTTI::TypeInfo typeInfo;
      RTTI::TypeInfo referencedTypeInfo;

      HandleReferenceResolver(const HandleReferenceResolver &p_Other)
          : referencer(p_Other.referencer),
            property(p_Other.property), type(p_Other.type),
            typeInfo(p_Other.typeInfo),
            referencedTypeInfo(p_Other.referencedTypeInfo)
      {
        copy_union_value(p_Other);
      }

      HandleReferenceResolver &
      operator=(const HandleReferenceResolver &p_Other)
      {
        if (this != &p_Other) {
          referencer = p_Other.referencer;
          property = p_Other.property;
          type = p_Other.type;
          typeInfo = p_Other.typeInfo;
          referencedTypeInfo = p_Other.referencedTypeInfo;
          copy_union_value(p_Other);
        }

        return *this;
      }

      HandleReferenceResolver(Handle p_Referencer,
                              Name p_PropertyName,
                              HandleReferenceResolverType p_Type,
                              u64 p_Uid)
          : referencer(p_Referencer), property(p_PropertyName),
            type(p_Type)
      {
        uid = p_Uid;
        fill();
      }

      HandleReferenceResolver(Handle p_Referencer,
                              Name p_PropertyName,
                              HandleReferenceResolverType p_Type,
                              Name p_Name)
          : referencer(p_Referencer), property(p_PropertyName),
            type(p_Type)
      {
        name = p_Name;
        fill();
      }

      void fill()
      {

        typeInfo = Handle::get_type_info(referencer.get_type());
        referencedTypeInfo = Handle::get_type_info(
            typeInfo.properties[property].handleType);
      }

    private:
      void copy_union_value(const HandleReferenceResolver &p_Other)
      {
        if (type == HandleReferenceResolverType::Uid) {
          uid = p_Other.uid;
        } else {
          name = p_Other.name;
        }
      }
    };

    List<HandleReferenceResolver> g_ActiveReferenceResolvers;

    void
    resolve_handle_reference_by_unique_id(Handle p_Referencer,
                                          const Name p_PropertyName,
                                          const u64 p_UniqueId)
    {
      g_ActiveReferenceResolvers.emplace_back(
          p_Referencer, p_PropertyName,
          HandleReferenceResolverType::Uid, p_UniqueId);
    }

    void resolve_handle_reference_by_name(Handle p_Referencer,
                                          const Name p_PropertyName,
                                          const Name p_ReferencedName)
    {
      g_ActiveReferenceResolvers.emplace_back(
          p_Referencer, p_PropertyName,
          HandleReferenceResolverType::Name, p_ReferencedName);
    }

    void tick_handle_reference_resolvers(const float p_Delta)
    {
      for (auto it = g_ActiveReferenceResolvers.begin();
           it != g_ActiveReferenceResolvers.end();) {
        HandleReferenceResolver &i_Resolver = *it;
        if (!i_Resolver.typeInfo.is_alive(i_Resolver.referencer)) {
          it = g_ActiveReferenceResolvers.erase(it);
          continue;
        }

        Handle i_Handle = Handle::DEAD;

        if (i_Resolver.type == HandleReferenceResolverType::Uid) {
          i_Handle = find_handle_by_unique_id(i_Resolver.uid);
        } else if (i_Resolver.type ==
                   HandleReferenceResolverType::Name) {
          i_Handle = i_Resolver.referencedTypeInfo.find_by_name(
              i_Resolver.name);
        } else {
          LOW_ASSERT(false, "Unsupported resolver type");
        }

        if (i_Resolver.referencedTypeInfo.is_alive(i_Handle)) {
          i_Resolver.typeInfo.properties[i_Resolver.property].set(
              i_Resolver.referencer, &i_Handle);
          LOW_LOG_DEBUG << "Resolved reference successfully."
                        << LOW_LOG_END;
          it = g_ActiveReferenceResolvers.erase(it);
        } else {
          ++it;
        }
      }
    }

    void register_enum_info(u16 p_EnumId, RTTI::EnumInfo &p_EnumInfo)
    {
      LOW_ASSERT(
          g_EnumInfos.find(p_EnumId) == g_EnumInfos.end(),
          "Enum info for this enum id has already been registered");

      g_EnumInfos[p_EnumId] = p_EnumInfo;
      g_EnumIds.push_back(p_EnumId);
    }

    u16 register_enum_info(TypeIdentifier p_Identifier,
                           RTTI::EnumInfo &p_EnumInfo)
    {
      LOW_ASSERT(
          g_EnumIdentifierToRuntimeId.find((u64)p_Identifier) ==
              g_EnumIdentifierToRuntimeId.end(),
          "Enum already registered.");

      const u16 l_EnumId = ++g_EnumTypeIdCounter;

      p_EnumInfo.enumId = l_EnumId;
      p_EnumInfo.identifier = p_Identifier;

      g_EnumInfos[l_EnumId] = p_EnumInfo;
      g_EnumIds.push_back(l_EnumId);
      g_EnumIdentifierToRuntimeId[(u64)p_Identifier] = l_EnumId;
      g_EnumRuntimeIdToIdentifier[l_EnumId] = (u64)p_Identifier;

      return l_EnumId;
    }

    RTTI::EnumInfo &get_enum_info(u16 p_EnumId)
    {
      LOW_ASSERT(g_EnumInfos.find(p_EnumId) != g_EnumInfos.end(),
                 "Enum info has not been registered for enum id");

      return g_EnumInfos[p_EnumId];
    }

    RTTI::EnumInfo &get_enum_info(TypeIdentifier p_Identifier)
    {
      return get_enum_info(get_enum_id(p_Identifier));
    }

    u16 get_enum_id(TypeIdentifier p_Identifier)
    {
      LOW_ASSERT(
          g_EnumIdentifierToRuntimeId.find((u64)p_Identifier) !=
              g_EnumIdentifierToRuntimeId.end(),
          "Enum has not been registered for this identifier.");

      return g_EnumIdentifierToRuntimeId[(u64)p_Identifier];
    }

    TypeIdentifier enum_identifier(u16 p_EnumId)
    {
      LOW_ASSERT(g_EnumRuntimeIdToIdentifier.find(p_EnumId) !=
                     g_EnumRuntimeIdToIdentifier.end(),
                 "No identifier registered for this enum id.");

      return TypeIdentifier(g_EnumRuntimeIdToIdentifier[p_EnumId]);
    }

    List<u16> &get_enum_ids()
    {
      return g_EnumIds;
    }

    void register_struct_variant_info(
        const TypeIdentifier p_Identifier,
        const RTTI::StructVariantInfo &p_StructVariantInfo)
    {
      LOW_ASSERT(
          g_StructVariants.find(p_Identifier) ==
              g_StructVariants.end(),
          "This struct variant identifier was already registered");

      g_StructVariants[p_Identifier] = p_StructVariantInfo;
    }

    RTTI::StructVariantInfo &
    get_struct_variant_info(const TypeIdentifier p_Identifier)
    {
      auto l_Pos = g_StructVariants.find(p_Identifier);

      LOW_ASSERT(
          l_Pos != g_StructVariants.end(),
          "No struct variant with the requested identifier exists.");

      return l_Pos->second;
    }

    bool
    is_struct_variant_registered(const TypeIdentifier p_Identifier)
    {
      return g_StructVariants.find(p_Identifier) !=
             g_StructVariants.end();
    }

    u16 register_struct_info(TypeIdentifier p_Identifier,
                             RTTI::StructInfo &p_StructInfo)
    {
      LOW_ASSERT(
          g_StructIdentifierToRuntimeId.find((u64)p_Identifier) ==
              g_StructIdentifierToRuntimeId.end(),
          "Struct already registered.");

      const u16 l_StructId = ++g_StructTypeIdCounter;

      p_StructInfo.structId = l_StructId;
      p_StructInfo.identifier = p_Identifier;

      g_StructInfos[l_StructId] = p_StructInfo;
      g_StructIds.push_back(l_StructId);
      g_StructIdentifierToRuntimeId[(u64)p_Identifier] = l_StructId;
      g_StructRuntimeIdToIdentifier[l_StructId] = (u64)p_Identifier;

      return l_StructId;
    }

    bool is_struct_registered(const TypeIdentifier p_Identifier)
    {
      return g_StructIdentifierToRuntimeId.find(p_Identifier) !=
             g_StructIdentifierToRuntimeId.end();
    }

    RTTI::StructInfo &get_struct_info(u16 p_StructId)
    {
      LOW_ASSERT(g_StructInfos.find(p_StructId) !=
                     g_StructInfos.end(),
                 "Struct info has not been registered for struct id");
      return g_StructInfos[p_StructId];
    }

    RTTI::StructInfo &get_struct_info(TypeIdentifier p_Identifier)
    {
      return get_struct_info(get_struct_id(p_Identifier));
    }

    u16 get_struct_id(TypeIdentifier p_Identifier)
    {
      LOW_ASSERT(
          g_StructIdentifierToRuntimeId.find((u64)p_Identifier) !=
              g_StructIdentifierToRuntimeId.end(),
          "Struct has not been registered for this identifier.");
      return g_StructIdentifierToRuntimeId[(u64)p_Identifier];
    }

    TypeIdentifier struct_identifier(u16 p_StructId)
    {
      LOW_ASSERT(g_StructRuntimeIdToIdentifier.find(p_StructId) !=
                     g_StructRuntimeIdToIdentifier.end(),
                 "No identifier registered for this struct id.");
      return TypeIdentifier(
          g_StructRuntimeIdToIdentifier[p_StructId]);
    }

    List<u16> &get_struct_ids()
    {
      return g_StructIds;
    }

    UniqueId generate_unique_id(Handle p_Handle)
    {
      static Name l_NameName = N(name);
      static Name l_EntityPropertyName = N(entity);
      static Name l_ElementPropertyName = N(element);

      RTTI::TypeInfo &l_TypeInfo =
          Handle::get_type_info(p_Handle.get_type());

      UniqueIdCombination l_Combinator;

      RTTI::TypeInfo l_TypeInfoForName = l_TypeInfo;
      Handle l_HandleForName = p_Handle;

      if (l_TypeInfo.component) {
        LOW_ASSERT(
            l_TypeInfo.properties.find(l_EntityPropertyName) !=
                l_TypeInfo.properties.end(),
            "Could not find entity property for component while "
            "generating uniqueId");

        l_HandleForName =
            *(Handle *)l_TypeInfo.properties[l_EntityPropertyName]
                 .get_return(p_Handle);

        l_TypeInfoForName =
            Handle::get_type_info(l_HandleForName.get_type());
      }
      if (l_TypeInfo.uiComponent) {
        LOW_ASSERT(
            l_TypeInfo.properties.find(l_ElementPropertyName) !=
                l_TypeInfo.properties.end(),
            "Could not find element property for ui component while "
            "generating uniqueId");

        l_HandleForName =
            *(Handle *)l_TypeInfo.properties[l_ElementPropertyName]
                 .get_return(p_Handle);

        l_TypeInfoForName =
            Handle::get_type_info(l_HandleForName.get_type());
      }

      LOW_ASSERT(
          l_TypeInfoForName.properties.find(l_NameName) !=
              l_TypeInfoForName.properties.end(),
          "Could not find name property for unique id generation");

      l_Combinator.data.nameHash =
          ((Name *)l_TypeInfoForName.properties[l_NameName]
               .get_return(l_HandleForName))
              ->m_Index;
      l_Combinator.data.type = p_Handle.get_type();
      static std::mt19937 s_Rng(
          (u32)std::chrono::high_resolution_clock::now()
              .time_since_epoch()
              .count());
      static std::uniform_int_distribution<u16> s_Dist(
          0, LOW_UINT16_MAX);

      do {
        l_Combinator.data.randomComponent = s_Dist(s_Rng);
      } while (g_UniqueIdRegistry.find(l_Combinator.id) !=
               g_UniqueIdRegistry.end());

      return l_Combinator.id;
    }

    void register_unique_id(UniqueId p_UniqueId, Handle p_Handle)
    {
      LOW_ASSERT(g_UniqueIdRegistry.find(p_UniqueId) ==
                     g_UniqueIdRegistry.end(),
                 "UniqueId collision");

      g_UniqueIdRegistry[p_UniqueId] = p_Handle;
    }

    void remove_unique_id(UniqueId p_UniqueId)
    {
      g_UniqueIdRegistry.erase(p_UniqueId);
    }

    Handle find_handle_by_unique_id(UniqueId p_UniqueId)
    {
      if (g_UniqueIdRegistry.find(p_UniqueId) ==
          g_UniqueIdRegistry.end()) {
        return 0;
      }
      return g_UniqueIdRegistry[p_UniqueId];
    }

    Handle::Handle()
    {
    }

    Handle::Handle(uint64_t p_Id) : m_Id(p_Id)
    {
    }

    static const char *debug_type_string_for_handle(Handle p_Handle)
    {
      thread_local char s_Buffer[256];

      if (p_Handle.m_Id == Handle::DEAD) {
        snprintf(s_Buffer, sizeof(s_Buffer), "DEAD");
        return s_Buffer;
      }

      if (!Handle::is_registered_type(p_Handle.get_type())) {
        snprintf(s_Buffer, sizeof(s_Buffer), "<unregistered type %u>",
                 static_cast<unsigned>(p_Handle.get_type()));
        return s_Buffer;
      }

      TypeIdentifier l_Identifier =
          Handle::identifier(p_Handle.get_type());
      snprintf(s_Buffer, sizeof(s_Buffer), "%s:%s",
               Name::debug_string(l_Identifier.module.m_Index),
               Name::debug_string(l_Identifier.name.m_Index));

      return s_Buffer;
    }

    static const char *
    debug_liveness_string_for_handle(Handle p_Handle)
    {
      if (p_Handle.m_Id == Handle::DEAD) {
        return "dead";
      }

      if (!Handle::is_registered_type(p_Handle.get_type())) {
        return "unregistered";
      }

      RTTI::TypeInfo &l_TypeInfo =
          Handle::get_type_info(p_Handle.get_type());
      if (!l_TypeInfo.is_alive) {
        return "unknown";
      }

      return l_TypeInfo.is_alive(p_Handle) ? "alive" : "stale";
    }

    static const char *debug_name_string_for_handle(Handle p_Handle)
    {
      static const u32 l_NameHash = Name::to_hash("name");
      thread_local char s_Buffer[256];

      if (p_Handle.m_Id == Handle::DEAD) {
        return "<dead>";
      }

      if (!Handle::is_registered_type(p_Handle.get_type())) {
        return "<unregistered type>";
      }

      RTTI::TypeInfo &l_TypeInfo =
          Handle::get_type_info(p_Handle.get_type());
      if (!l_TypeInfo.is_alive || !l_TypeInfo.is_alive(p_Handle)) {
        return "<not alive>";
      }

      Name l_NameName(l_NameHash);
      auto l_PropertyIt = l_TypeInfo.properties.find(l_NameName);
      if (l_PropertyIt == l_TypeInfo.properties.end()) {
        return "<no name property>";
      }

      RTTI::PropertyInfo &l_PropertyInfo = l_PropertyIt->second;
      if (l_PropertyInfo.type != RTTI::PropertyType::NAME ||
          !l_PropertyInfo.get_return) {
        return "<name property is not a Name>";
      }

      const Name *l_Name = static_cast<const Name *>(
          l_PropertyInfo.get_return(p_Handle));
      if (!l_Name) {
        return "<null name>";
      }

      snprintf(s_Buffer, sizeof(s_Buffer), "%s",
               Name::debug_string(l_Name->m_Index));
      return s_Buffer;
    }

    const char *Handle::debug_type_string() const
    {
      return debug_type_string_for_handle(*this);
    }

    const char *Handle::debug_liveness_string() const
    {
      return debug_liveness_string_for_handle(*this);
    }

    const char *Handle::debug_name_string() const
    {
      return debug_name_string_for_handle(*this);
    }

    const char *Handle::debug_string() const
    {
      thread_local char s_Buffer[512];

      if (m_Id == DEAD) {
        snprintf(s_Buffer, sizeof(s_Buffer),
                 "DEAD (index=%u, generation=%u, type=%u)",
                 static_cast<unsigned>(get_index()),
                 static_cast<unsigned>(get_generation()),
                 static_cast<unsigned>(get_type()));
        return s_Buffer;
      }

      snprintf(s_Buffer, sizeof(s_Buffer),
               "%s, %s, name=%s, index=%u, generation=%u, type=%u",
               debug_type_string_for_handle(*this),
               debug_liveness_string_for_handle(*this),
               debug_name_string_for_handle(*this),
               static_cast<unsigned>(get_index()),
               static_cast<unsigned>(get_generation()),
               static_cast<unsigned>(get_type()));

      return s_Buffer;
    }

    bool Handle::operator==(const Handle &p_Other) const
    {
      return m_Id == p_Other.m_Id;
    }

    bool Handle::operator!=(const Handle &p_Other) const
    {
      return m_Id != p_Other.m_Id;
    }

    bool Handle::operator<(const Handle &p_Other) const
    {
      return m_Id < p_Other.m_Id;
    }

    uint64_t Handle::get_id() const
    {
      return m_Id;
    }

    uint32_t Handle::get_index() const
    {
      return m_Data.m_Index;
    }

    uint16_t Handle::get_generation() const
    {
      return m_Data.m_Generation;
    }

    uint16_t Handle::get_type() const
    {
      return m_Data.m_Type;
    }

    bool Handle::is_registered_type() const
    {
      return Handle::is_registered_type(get_type());
    }

    u16 Handle::type_id(const TypeIdentifier p_Identifier)
    {
      LOW_ASSERT(g_TypeIdentifierToRuntimeId.find(p_Identifier) !=
                     g_TypeIdentifierToRuntimeId.end(),
                 "Unknown type identifier.");
      return g_TypeIdentifierToRuntimeId[p_Identifier];
    }

    TypeIdentifier Handle::identifier(const u16 p_Id)
    {
      LOW_ASSERT(g_RuntimeIdToIdentifier.find(p_Id) !=
                     g_RuntimeIdToIdentifier.end(),
                 "Unknown type identifier.");
      return g_RuntimeIdToIdentifier[p_Id];
    }

    u16 Handle::register_type_info(const TypeIdentifier p_Identifier,
                                   RTTI::TypeInfo &p_TypeInfo)
    {
      LOW_ASSERT(g_RegisteredTypes.find((u64)p_Identifier) ==
                     g_RegisteredTypes.end(),
                 "Type already registered.");

      const u16 l_TypeId = ++g_TypeIdCounter;

      /*
      LOW_LOG_DEBUG << "Registering type: " << (String)p_Identifier
                    << " with IDENTIFIER " << (u64)p_Identifier
                    << " TO " << l_TypeId << LOW_LOG_END;
                    */

      p_TypeInfo.typeId = l_TypeId;

      g_TypeInfos[l_TypeId] = p_TypeInfo;

      if (p_TypeInfo.component) {
        g_ComponentTypes.push_back(l_TypeId);
      }

      g_RegisteredTypes.insert((u64)p_Identifier);
      g_TypeIdentifierToRuntimeId[(u64)p_Identifier] = l_TypeId;
      g_RuntimeIdToIdentifier[l_TypeId] = (u64)p_Identifier;

      return l_TypeId;
    }

    bool Handle::is_registered_type(uint16_t p_TypeId)
    {
      return g_TypeInfos.find(p_TypeId) != g_TypeInfos.end();
    }

    bool Handle::is_registered_type(const TypeIdentifier p_Identifier)
    {
      return g_RegisteredTypes.find(p_Identifier) !=
             g_RegisteredTypes.end();
    }

    RTTI::TypeInfo &
    Handle::get_type_info(const TypeIdentifier p_TypeIdentifier)
    {
      return get_type_info(type_id(p_TypeIdentifier));
    }

    RTTI::TypeInfo &Handle::get_type_info(uint16_t p_TypeId)
    {
      LOW_ASSERT(g_TypeInfos.find(p_TypeId) != g_TypeInfos.end(),
                 "Type info has not been registered for type id");

      return g_TypeInfos[p_TypeId];
    }

    List<uint16_t> &Handle::get_component_types()
    {
      return g_ComponentTypes;
    }

    bool Handle::generic_alive_check() const
    {
      if (!is_registered_type()) {
        return false;
      }
      const RTTI::TypeInfo &l_TypeInfo = get_type_info(get_type());

      return l_TypeInfo.is_alive(get_id());
    }

    void Handle::fill_variants(
        Util::Handle p_Handle,
        Util::RTTI::PropertyInfo &p_PropertyInfo,
        Util::Map<Util::Name, Util::Variant> &p_Variants)
    {
      if (p_PropertyInfo.containerType !=
          Util::RTTI::ContainerType::NONE) {
        return;
      }
      if (p_PropertyInfo.type == Util::RTTI::PropertyType::UNKNOWN) {
        return;
      }
      if (p_PropertyInfo.type == Util::RTTI::PropertyType::STRUCT) {
        return;
      }

      if (p_PropertyInfo.type == Util::RTTI::PropertyType::SHAPE) {
        Math::Shape l_Shape;
        p_PropertyInfo.get(p_Handle, &l_Shape);

        Util::String l_BaseString = p_PropertyInfo.name.c_str();
        l_BaseString += "__";

        if (l_Shape.type == Math::ShapeType::BOX) {
          p_Variants[LOW_NAME((l_BaseString + "type").c_str())] =
              N(BOX);

          p_Variants[LOW_NAME(
              (l_BaseString + "box_position").c_str())] =
              l_Shape.box.position;
          p_Variants[LOW_NAME(
              (l_BaseString + "box_rotation").c_str())] =
              l_Shape.box.rotation;
          p_Variants[LOW_NAME(
              (l_BaseString + "box_halfextents").c_str())] =
              l_Shape.box.halfExtents;
        } else {
          LOW_ASSERT(false,
                     "Reading component property while populating "
                     "prefab failed. Unsupported shape type");
        }

        return;
      }

      p_Variants[p_PropertyInfo.name] =
          p_PropertyInfo.get_variant(p_Handle);
    }

    Variant RTTI::PropertyInfo::get_variant(Handle p_Handle)
    {
      void const *l_Ptr = get_return(p_Handle);

      if (!l_Ptr) {
        return Variant(0);
      }

      if (type == Util::RTTI::PropertyType::BOOL) {
        return Variant(*(bool *)l_Ptr);
      }
      if (type == Util::RTTI::PropertyType::FLOAT) {
        return Variant(*(float *)l_Ptr);
      }
      if (type == Util::RTTI::PropertyType::INT) {
        return Variant(*(int *)l_Ptr);
      }
      if (type == Util::RTTI::PropertyType::UINT32) {
        return Variant(*(uint32_t *)l_Ptr);
      }
      if (type == Util::RTTI::PropertyType::UINT64) {
        return Variant(*(uint64_t *)l_Ptr);
      }
      if (type == Util::RTTI::PropertyType::VECTOR2) {
        return Variant(*(Math::Vector2 *)l_Ptr);
      }
      if (type == Util::RTTI::PropertyType::COLORRGB) {
        return Variant(*(Math::Vector3 *)l_Ptr);
      }
      if (type == Util::RTTI::PropertyType::COLOR) {
        return Variant(*(Math::Vector4 *)l_Ptr);
      }
      if (type == Util::RTTI::PropertyType::VECTOR3) {
        return Variant(*(Math::Vector3 *)l_Ptr);
      }
      if (type == Util::RTTI::PropertyType::QUATERNION) {
        return Variant(*(Math::Quaternion *)l_Ptr);
      }
      if (type == Util::RTTI::PropertyType::NAME) {
        return Variant(*(Name *)l_Ptr);
      }
      if (type == Util::RTTI::PropertyType::HANDLE) {
        return Variant::from_handle(*(uint64_t *)l_Ptr);
      }
      if (type == Util::RTTI::PropertyType::ENUM) {
        return Variant(*(u8 *)l_Ptr);
      }
      if (type == Util::RTTI::PropertyType::STRING) {
        return Variant(*(String *)l_Ptr);
      }

      LOW_ASSERT(
          false,
          "Getting property value as variant not supported for "
          "this property type");
    }

    namespace Instances {

      void initialize_buffer(uint8_t **p_Buffer,
                             const size_t p_ElementSize,
                             const size_t p_ElementCount,
                             Slot **p_Slots)
      {
        void *l_Buffer =
            calloc(p_ElementCount * p_ElementSize, sizeof(uint8_t));
        (*p_Buffer) = (uint8_t *)l_Buffer;

        void *l_SlotBuffer = malloc(
            p_ElementCount * sizeof(Low::Util::Instances::Slot));
        (*p_Slots) = (Low::Util::Instances::Slot *)l_SlotBuffer;

        // Initialize slots with unoccupied
        for (int i_Iter = 0; i_Iter < p_ElementCount; i_Iter++) {
          (*p_Slots)[i_Iter].m_Occupied = false;
          (*p_Slots)[i_Iter].m_Generation = 0;
        }
      }

      void initialize_page(Page *p_Page, const size_t p_ElementSize,
                           const size_t p_ElementCount)
      {
        p_Page->size = p_ElementCount;

        initialize_buffer(&p_Page->buffer, p_ElementSize,
                          p_ElementCount, &p_Page->slots);
      }
    } // namespace Instances
  }   // namespace Util
} // namespace Low
