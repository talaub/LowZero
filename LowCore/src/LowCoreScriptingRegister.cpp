#include <angelscript.h>

#include "LowUtilLogger.h"
#include "LowUtilContainers.h"
#include "LowUtilString.h"
#include "LowUtilHandle.h"
#include "LowUtilVariant.h"

#include <new>

#include "LowMathVectorUtil.h"
#include "LowMathQuaternionUtil.h"

#include "LowCoreEntity.h"
#include "LowCoreInput.h"
#include "LowCorePhysics.h"
#include "LowCorePhysicsWorld.h"
#include "LowCoreCallable.h"

#include "LowCore.h"

#include <scriptstdstring/scriptstdstring.h>
#include <scriptarray/scriptarray.h>

namespace Low {
  namespace Core {
    namespace Scripting {
      // BEGIN REGISTER RUNTIME
      static bool runtime_is_playing()
      {
        return Low::Core::get_engine_state() ==
               Low::Util::EngineState::PLAYING;
      }

      static void expose_runtime(asIScriptEngine *p_Engine)
      {
        int r = p_Engine->SetDefaultNamespace("Runtime");
        LOW_ASSERT(r >= 0, "Failed to set namespace");

        r = p_Engine->RegisterEnum("EngineState");
        LOW_ASSERT(r >= 0, "Failed to register Runtime::EngineState");

        r = p_Engine->RegisterEnumValue(
            "EngineState", "Editing",
            static_cast<int>(Low::Util::EngineState::EDITING));
        LOW_ASSERT(
            r >= 0,
            "Failed to register Runtime::EngineState::Editing");

        r = p_Engine->RegisterEnumValue(
            "EngineState", "Playing",
            static_cast<int>(Low::Util::EngineState::PLAYING));
        LOW_ASSERT(
            r >= 0,
            "Failed to register Runtime::EngineState::Playing");

        r = p_Engine->RegisterGlobalFunction(
            "float get_delta_time() property",
            asFUNCTION(Low::Core::get_delta_time), asCALL_CDECL);
        LOW_ASSERT(r >= 0, "Failed to register Runtime::delta_time");

        r = p_Engine->RegisterGlobalFunction(
            "EngineState get_state() property",
            asFUNCTION(Low::Core::get_engine_state), asCALL_CDECL);
        LOW_ASSERT(r >= 0, "Failed to register Runtime::state");

        r = p_Engine->RegisterGlobalFunction(
            "bool get_is_playing() property",
            asFUNCTION(runtime_is_playing), asCALL_CDECL);
        LOW_ASSERT(r >= 0, "Failed to register Runtime::is_playing");

        r = p_Engine->SetDefaultNamespace("");
        LOW_ASSERT(r >= 0, "Failed to reset namespace");
      }
      // END REGISTER RUNTIME
      // ------------------------------------------------------
      // BEGIN REGISTER INPUT
      static bool
      input_is_key_down(Low::Util::KeyboardButton p_Button)
      {
        return Low::Core::Input::keyboard_button_down(p_Button);
      }

      static void expose_input(asIScriptEngine *p_Engine)
      {
        int r = p_Engine->SetDefaultNamespace("Input");
        LOW_ASSERT(r >= 0, "Failed to set Input namespace");

        r = p_Engine->RegisterEnum("KeyboardButton");
        LOW_ASSERT(r >= 0,
                   "Failed to register Input::KeyboardButton");

#define LOW_AS_REGISTER_KEYBOARD_BUTTON(x)                           \
  r = p_Engine->RegisterEnumValue(                                   \
      "KeyboardButton", #x,                                          \
      static_cast<int>(Low::Util::KeyboardButton::x));               \
  LOW_ASSERT(r >= 0, "Failed to register "                           \
                     "Input::KeyboardButton::" #x)

        LOW_AS_REGISTER_KEYBOARD_BUTTON(Q);
        LOW_AS_REGISTER_KEYBOARD_BUTTON(W);
        LOW_AS_REGISTER_KEYBOARD_BUTTON(E);
        LOW_AS_REGISTER_KEYBOARD_BUTTON(R);
        LOW_AS_REGISTER_KEYBOARD_BUTTON(T);
        LOW_AS_REGISTER_KEYBOARD_BUTTON(Y);
        LOW_AS_REGISTER_KEYBOARD_BUTTON(U);
        LOW_AS_REGISTER_KEYBOARD_BUTTON(I);
        LOW_AS_REGISTER_KEYBOARD_BUTTON(O);
        LOW_AS_REGISTER_KEYBOARD_BUTTON(P);
        LOW_AS_REGISTER_KEYBOARD_BUTTON(A);
        LOW_AS_REGISTER_KEYBOARD_BUTTON(S);
        LOW_AS_REGISTER_KEYBOARD_BUTTON(D);
        LOW_AS_REGISTER_KEYBOARD_BUTTON(F);
        LOW_AS_REGISTER_KEYBOARD_BUTTON(G);
        LOW_AS_REGISTER_KEYBOARD_BUTTON(H);
        LOW_AS_REGISTER_KEYBOARD_BUTTON(J);
        LOW_AS_REGISTER_KEYBOARD_BUTTON(K);
        LOW_AS_REGISTER_KEYBOARD_BUTTON(L);
        LOW_AS_REGISTER_KEYBOARD_BUTTON(Z);
        LOW_AS_REGISTER_KEYBOARD_BUTTON(X);
        LOW_AS_REGISTER_KEYBOARD_BUTTON(C);
        LOW_AS_REGISTER_KEYBOARD_BUTTON(V);
        LOW_AS_REGISTER_KEYBOARD_BUTTON(B);
        LOW_AS_REGISTER_KEYBOARD_BUTTON(N);
        LOW_AS_REGISTER_KEYBOARD_BUTTON(M);

#undef LOW_AS_REGISTER_KEYBOARD_BUTTON

        r = p_Engine->RegisterGlobalFunction(
            "bool is_key_down(KeyboardButton)",
            asFUNCTION(input_is_key_down), asCALL_CDECL);
        LOW_ASSERT(r >= 0, "Failed to register Input::is_key_down");

        r = p_Engine->SetDefaultNamespace("");
        LOW_ASSERT(r >= 0, "Failed to reset namespace");
      }
      // END REGISTER INPUT
      // ------------------------------------------------------
      // BEGIN REGISTER HANDLE
      static void
      handle_default_construct(Low::Util::Handle *p_Memory)
      {
        new (p_Memory) Low::Util::Handle();
      }

      static void handle_u64_construct(u64 p_Id,
                                       Low::Util::Handle *p_Memory)
      {
        new (p_Memory) Low::Util::Handle(p_Id);
      }

      static void
      handle_copy_construct(const Low::Util::Handle &p_Other,
                            Low::Util::Handle *p_Memory)
      {
        new (p_Memory) Low::Util::Handle(p_Other);
      }

      static void handle_destruct(Low::Util::Handle *p_Memory)
      {
        p_Memory->~Handle();
      }

      static Low::Util::Handle &
      handle_assign(const Low::Util::Handle &p_Other,
                    Low::Util::Handle *p_Self)
      {
        *p_Self = p_Other;
        return *p_Self;
      }

      static bool handle_equals(const Low::Util::Handle &p_A,
                                const Low::Util::Handle &p_B)
      {
        return p_A == p_B;
      }

      static int handle_cmp(const Low::Util::Handle &p_A,
                            const Low::Util::Handle &p_B)
      {
        if (p_A == p_B) {
          return 0;
        }
        return p_A < p_B ? -1 : 1;
      }

      static u64 handle_get_id(const Low::Util::Handle &p_Handle)
      {
        return p_Handle.get_id();
      }

      static u64 find_handle_id_by_unique_id(u64 p_UniqueId)
      {
        return Util::find_handle_by_unique_id(p_UniqueId).get_id();
      }

      static u32 handle_get_index(const Low::Util::Handle &p_Handle)
      {
        return p_Handle.get_index();
      }

      static u16
      handle_get_generation(const Low::Util::Handle &p_Handle)
      {
        return p_Handle.get_generation();
      }

      static u16 handle_get_type(const Low::Util::Handle &p_Handle)
      {
        return p_Handle.get_type();
      }

      static bool handle_is_valid(const Low::Util::Handle &p_Handle)
      {
        return p_Handle.get_id() != Low::Util::Handle::DEAD;
      }

      static void expose_handle(asIScriptEngine *p_Engine)
      {
        int r = 0;

        r = p_Engine->RegisterGlobalFunction(
            "u64 find_handle_id_by_unique_id(u64 unique_id)",
            asFUNCTION(find_handle_id_by_unique_id), asCALL_CDECL);
        LOW_ASSERT(r >= 0,
                   "Failed to register handle reference lookup");

        r = p_Engine->RegisterObjectType(
            "Handle", sizeof(Low::Util::Handle),
            asOBJ_VALUE | asGetTypeTraits<Low::Util::Handle>() |
                asOBJ_APP_CLASS_ALLINTS | asOBJ_APP_CLASS_UNION);
        LOW_ASSERT(r >= 0, "Failed to register Handle type");

        r = p_Engine->RegisterObjectBehaviour(
            "Handle", asBEHAVE_CONSTRUCT, "void f()",
            asFUNCTION(handle_default_construct),
            asCALL_CDECL_OBJLAST);
        LOW_ASSERT(r >= 0, "Failed to register Handle default ctor");

        r = p_Engine->RegisterObjectBehaviour(
            "Handle", asBEHAVE_CONSTRUCT, "void f(u64 id)",
            asFUNCTION(handle_u64_construct), asCALL_CDECL_OBJLAST);
        LOW_ASSERT(r >= 0, "Failed to register Handle u64 ctor");

        r = p_Engine->RegisterObjectBehaviour(
            "Handle", asBEHAVE_CONSTRUCT, "void f(const Handle &in)",
            asFUNCTION(handle_copy_construct), asCALL_CDECL_OBJLAST);
        LOW_ASSERT(r >= 0, "Failed to register Handle copy ctor");

        r = p_Engine->RegisterObjectBehaviour(
            "Handle", asBEHAVE_DESTRUCT, "void f()",
            asFUNCTION(handle_destruct), asCALL_CDECL_OBJLAST);
        LOW_ASSERT(r >= 0, "Failed to register Handle dtor");

        r = p_Engine->RegisterObjectMethod(
            "Handle", "Handle &opAssign(const Handle &in)",
            asFUNCTION(handle_assign), asCALL_CDECL_OBJLAST);
        LOW_ASSERT(r >= 0, "Failed to register Handle assignment");

        r = p_Engine->RegisterObjectMethod(
            "Handle", "bool opEquals(const Handle &in) const",
            asFUNCTION(handle_equals), asCALL_CDECL_OBJFIRST);
        LOW_ASSERT(r >= 0, "Failed to register Handle equality");

        r = p_Engine->RegisterObjectMethod(
            "Handle", "int opCmp(const Handle &in) const",
            asFUNCTION(handle_cmp), asCALL_CDECL_OBJFIRST);
        LOW_ASSERT(r >= 0, "Failed to register Handle compare");

        r = p_Engine->RegisterObjectMethod(
            "Handle", "u64 get_id() const property",
            asFUNCTION(handle_get_id), asCALL_CDECL_OBJFIRST);
        LOW_ASSERT(r >= 0, "Failed to register Handle::id");

        r = p_Engine->RegisterObjectMethod(
            "Handle", "u32 get_index() const property",
            asFUNCTION(handle_get_index), asCALL_CDECL_OBJFIRST);
        LOW_ASSERT(r >= 0, "Failed to register Handle::index");

        r = p_Engine->RegisterObjectMethod(
            "Handle", "u16 get_generation() const property",
            asFUNCTION(handle_get_generation), asCALL_CDECL_OBJFIRST);
        LOW_ASSERT(r >= 0, "Failed to register Handle::generation");

        r = p_Engine->RegisterObjectMethod(
            "Handle", "u16 get_type() const property",
            asFUNCTION(handle_get_type), asCALL_CDECL_OBJFIRST);
        LOW_ASSERT(r >= 0, "Failed to register Handle::type");

        r = p_Engine->RegisterObjectMethod(
            "Handle", "bool get_is_valid() const property",
            asFUNCTION(handle_is_valid), asCALL_CDECL_OBJFIRST);
        LOW_ASSERT(r >= 0, "Failed to register Handle::is_valid");
      }

      // END REGISTER HANDLE
      // ------------------------------------------------------
      // BEGIN REGISTER VARIANT
      static void variant_default_construct(asIScriptGeneric *p_Gen)
      {
        new (p_Gen->GetObject()) Util::Variant();
      }

      static void variant_destruct(asIScriptGeneric *p_Gen)
      {
        static_cast<Util::Variant *>(p_Gen->GetObject())->~Variant();
      }

      template <typename T>
      static const T &variant_input(const T &p_Value)
      {
        return p_Value;
      }

      // AngelScript's string is std::string; Variant owns a
      // Util::String.
      static Util::String variant_input(const std::string &p_Value)
      {
        return Util::String(p_Value.data(), p_Value.size());
      }

      template <typename T>
      static const T &variant_argument(asIScriptGeneric *p_Gen)
      {
        if constexpr (std::is_arithmetic_v<T>) {
          return *static_cast<const T *>(p_Gen->GetAddressOfArg(0));
        } else {
          return *static_cast<const T *>(p_Gen->GetArgObject(0));
        }
      }

      template <typename T>
      static void variant_construct(asIScriptGeneric *p_Gen)
      {
        const T &l_Value = variant_argument<T>(p_Gen);
        new (p_Gen->GetObject())
            Util::Variant(variant_input(l_Value));
      }

      template <typename T>
      static void variant_assign(asIScriptGeneric *p_Gen)
      {
        const T &l_Value = variant_argument<T>(p_Gen);
        auto *l_Self =
            static_cast<Util::Variant *>(p_Gen->GetObject());
        *l_Self = variant_input(l_Value);
        p_Gen->SetReturnAddress(l_Self);
      }

      template <typename T>
      static T variant_output(const Util::Variant &p_Value)
      {
        return static_cast<T>(p_Value);
      }

      template <>
      Util::Handle variant_output(const Util::Variant &p_Value)
      {
        return p_Value.operator Util::Handle();
      }

      template <>
      std::string variant_output(const Util::Variant &p_Value)
      {
        const Util::String l_Value = p_Value.as_string();
        return std::string(l_Value.data(), l_Value.size());
      }

      template <typename T, Util::VariantType TType>
      static void variant_get(asIScriptGeneric *p_Gen)
      {
        const auto &l_Self =
            *static_cast<const Util::Variant *>(p_Gen->GetObject());
        if (l_Self.get_type() != TType) {
          asGetActiveContext()->SetException("Variant type mismatch");
          return;
        }
        new (p_Gen->GetAddressOfReturnLocation())
            T(variant_output<T>(l_Self));
      }

      static void variant_get_type(asIScriptGeneric *p_Gen)
      {
        const auto *l_Self =
            static_cast<const Util::Variant *>(p_Gen->GetObject());
        p_Gen->SetReturnDWord(
            static_cast<asDWORD>(l_Self->get_type()));
      }

      static void variant_equals(asIScriptGeneric *p_Gen)
      {
        const auto &l_Self =
            *static_cast<const Util::Variant *>(p_Gen->GetObject());
        const auto &l_Other = variant_argument<Util::Variant>(p_Gen);
        p_Gen->SetReturnByte(l_Self == l_Other);
      }

      template <typename T, Util::VariantType TType>
      static void register_variant_value(asIScriptEngine *p_Engine,
                                         const char *p_TypeName,
                                         const char *p_Parameter,
                                         const char *p_Getter)
      {
        int r = p_Engine->SetDefaultNamespace("VariantType");
        LOW_ASSERT(r >= 0, "Failed to set VariantType namespace");
        r = p_Engine->RegisterEnumValue("Enum", p_TypeName,
                                        static_cast<int>(TType));
        LOW_ASSERT(r >= 0, "Failed to register Variant type tag");
        r = p_Engine->SetDefaultNamespace("");
        LOW_ASSERT(r >= 0, "Failed to reset namespace");

        const std::string l_Constructor =
            std::string("void f(") + p_Parameter + ")";
        r = p_Engine->RegisterObjectBehaviour(
            "Variant", asBEHAVE_CONSTRUCT, l_Constructor.c_str(),
            asFUNCTION(variant_construct<T>), asCALL_GENERIC);
        LOW_ASSERT(r >= 0, "Failed to register Variant value ctor");

        const std::string l_Assignment =
            std::string("Variant &opAssign(") + p_Parameter + ")";
        r = p_Engine->RegisterObjectMethod(
            "Variant", l_Assignment.c_str(),
            asFUNCTION(variant_assign<T>), asCALL_GENERIC);
        LOW_ASSERT(r >= 0,
                   "Failed to register Variant value assignment");

        r = p_Engine->RegisterObjectMethod(
            "Variant", p_Getter, asFUNCTION((variant_get<T, TType>)),
            asCALL_GENERIC);
        LOW_ASSERT(r >= 0, "Failed to register Variant getter");
      }

      static void expose_variant(asIScriptEngine *p_Engine)
      {
        int r = p_Engine->SetDefaultNamespace("VariantType");
        LOW_ASSERT(r >= 0, "Failed to set VariantType namespace");
        r = p_Engine->RegisterEnum("Enum");
        LOW_ASSERT(r >= 0, "Failed to register VariantType enum");
        r = p_Engine->SetDefaultNamespace("");
        LOW_ASSERT(r >= 0, "Failed to reset namespace");

        // The union and owned string storage require real lifetime
        // operations. Generic calls avoid native aggregate ABI
        // assumptions.
        r = p_Engine->RegisterObjectType(
            "Variant", sizeof(Util::Variant),
            asOBJ_VALUE | asGetTypeTraits<Util::Variant>());
        LOW_ASSERT(r >= 0, "Failed to register Variant type");
        r = p_Engine->RegisterObjectBehaviour(
            "Variant", asBEHAVE_CONSTRUCT, "void f()",
            asFUNCTION(variant_default_construct), asCALL_GENERIC);
        LOW_ASSERT(r >= 0, "Failed to register Variant default ctor");
        r = p_Engine->RegisterObjectBehaviour(
            "Variant", asBEHAVE_CONSTRUCT,
            "void f(const Variant &in)",
            asFUNCTION(variant_construct<Util::Variant>),
            asCALL_GENERIC);
        LOW_ASSERT(r >= 0, "Failed to register Variant copy ctor");
        r = p_Engine->RegisterObjectBehaviour(
            "Variant", asBEHAVE_DESTRUCT, "void f()",
            asFUNCTION(variant_destruct), asCALL_GENERIC);
        LOW_ASSERT(r >= 0, "Failed to register Variant dtor");
        r = p_Engine->RegisterObjectMethod(
            "Variant", "Variant &opAssign(const Variant &in)",
            asFUNCTION(variant_assign<Util::Variant>),
            asCALL_GENERIC);
        LOW_ASSERT(r >= 0, "Failed to register Variant assignment");
        r = p_Engine->RegisterObjectMethod(
            "Variant", "bool opEquals(const Variant &in) const",
            asFUNCTION(variant_equals), asCALL_GENERIC);
        LOW_ASSERT(r >= 0, "Failed to register Variant equality");
        r = p_Engine->RegisterObjectMethod(
            "Variant", "VariantType::Enum get_type() const property",
            asFUNCTION(variant_get_type), asCALL_GENERIC);
        LOW_ASSERT(r >= 0,
                   "Failed to register Variant type property");

        register_variant_value<bool, Util::VariantType::Bool>(
            p_Engine, "Bool", "bool", "bool as_bool() const");
        register_variant_value<int32_t, Util::VariantType::Int32>(
            p_Engine, "Int32", "int", "int as_i32() const");
        register_variant_value<uint32_t, Util::VariantType::UInt32>(
            p_Engine, "UInt32", "u32", "u32 as_u32() const");
        register_variant_value<uint64_t, Util::VariantType::UInt64>(
            p_Engine, "UInt64", "u64", "u64 as_u64() const");
        register_variant_value<float, Util::VariantType::Float>(
            p_Engine, "Float", "float", "float as_float() const");
        register_variant_value<Math::UVector2,
                               Util::VariantType::UVector2>(
            p_Engine, "UVector2", "const UVector2 &in",
            "UVector2 as_uvector2() const");
        register_variant_value<Math::Vector2,
                               Util::VariantType::Vector2>(
            p_Engine, "Vector2", "const Vector2 &in",
            "Vector2 as_vector2() const");
        register_variant_value<Math::Vector3,
                               Util::VariantType::Vector3>(
            p_Engine, "Vector3", "const Vector3 &in",
            "Vector3 as_vector3() const");
        register_variant_value<Math::Vector4,
                               Util::VariantType::Vector4>(
            p_Engine, "Vector4", "const Vector4 &in",
            "Vector4 as_vector4() const");
        register_variant_value<Math::Quaternion,
                               Util::VariantType::Quaternion>(
            p_Engine, "Quaternion", "const Quaternion &in",
            "Quaternion as_quaternion() const");
        register_variant_value<Util::Name, Util::VariantType::Name>(
            p_Engine, "Name", "const Name &in",
            "Name as_name() const");
        register_variant_value<Util::Handle,
                               Util::VariantType::Handle>(
            p_Engine, "Handle", "const Handle &in",
            "Handle as_handle() const");
        register_variant_value<std::string,
                               Util::VariantType::String>(
            p_Engine, "String", "const string &in",
            "string as_string() const");
      }
      // END REGISTER VARIANT
      // ------------------------------------------------------
      // BEGIN REGISTER DELEGATE
      static bool
      delegate_template_callback(asITypeInfo *p_Type,
                                 bool &p_DontGarbageCollect)
      {
        p_DontGarbageCollect = true;

        asIScriptEngine *l_Engine = p_Type->GetEngine();
        asITypeInfo *l_SubType = p_Type->GetSubType();

        if (!(p_Type->GetSubTypeId() & asTYPEID_OBJHANDLE) ||
            !l_SubType || !(l_SubType->GetFlags() & asOBJ_FUNCDEF)) {
          l_Engine->WriteMessage(
              "", 0, 0, asMSGTYPE_ERROR,
              "Delegate<T> requires T to be a funcdef handle, like "
              "Delegate<MyFuncdef@>");
          return false;
        }

        const Low::Core::DelegateSignature l_Signature =
            Low::Core::Scripting::delegate_signature_from_function(
                l_SubType->GetFuncdefSignature());
        if (!l_Signature.is_valid()) {
          const Low::Util::String l_Message =
              Low::Util::String("Delegate<") + l_SubType->GetName() +
              "@> uses types that are not supported in delegates: " +
              l_Signature.to_string();
          l_Engine->WriteMessage("", 0, 0, asMSGTYPE_ERROR,
                                 l_Message.c_str());
          return false;
        }

        return true;
      }

      static void delegate_default_construct(asITypeInfo *p_Type,
                                             void *p_Memory)
      {
        new (p_Memory) Low::Core::Delegate(
            Low::Core::Scripting::delegate_signature_from_function(
                p_Type->GetSubType()->GetFuncdefSignature()));
      }

      static void
      delegate_copy_construct(asITypeInfo *,
                              const Low::Core::Delegate *p_Other,
                              void *p_Memory)
      {
        new (p_Memory) Low::Core::Delegate(*p_Other);
      }

      static void delegate_destruct(Low::Core::Delegate *p_Memory)
      {
        p_Memory->~Delegate();
      }

      static Low::Core::Delegate &
      delegate_assign(const Low::Core::Delegate &p_Other,
                      Low::Core::Delegate *p_Self)
      {
        *p_Self = p_Other;
        return *p_Self;
      }

      static bool delegate_is_bound(Low::Core::Delegate *p_Self)
      {
        return p_Self->is_bound();
      }

      static void delegate_unbind(Low::Core::Delegate *p_Self)
      {
        p_Self->unbind();
      }

      static Low::Core::ScriptFunction
      find_script_function(asIScriptFunction *p_Function)
      {
        Low::Core::ScriptFunction *l_Functions =
            Low::Core::ScriptFunction::living_instances();
        for (u32 i = 0; i < Low::Core::ScriptFunction::living_count();
             ++i) {
          if (l_Functions[i].get_ptr() == (char *)p_Function) {
            return l_Functions[i];
          }
        }

        return Low::Core::ScriptFunction();
      }

      static bool delegate_bind(void *p_FunctionRef,
                                Low::Core::Delegate *p_Self)
      {
        asIScriptFunction *l_Function =
            *(asIScriptFunction **)p_FunctionRef;
        LOW_EXPECT_RETURN_FALSE(
            l_Function != nullptr,
            "Cannot bind a null function to a delegate.");

        if (l_Function->GetFuncType() == asFUNC_DELEGATE) {
          Low::Core::Scripting::ClassInstance l_Instance =
              Low::Core::Scripting::find_instance_by_script_object(
                  l_Function->GetDelegateObject());
          LOW_EXPECT_RETURN_FALSE(
              l_Instance.is_alive(),
              "Delegates can only bind methods of engine spawned "
              "script instances, like controllers or gameplay "
              "systems.");

          return p_Self->bind_method(
              l_Instance,
              Low::Util::Name(
                  l_Function->GetDelegateFunction()->GetName()));
        }

        Low::Core::ScriptFunction l_ScriptFunction =
            find_script_function(l_Function);
        LOW_EXPECT_RETURN_FALSE(
            l_ScriptFunction.is_alive(),
            "Delegates can only bind named global script functions "
            "or methods of script instances.");

        return p_Self->bind_function(l_ScriptFunction);
      }

      static bool
      push_script_value(Low::Util::List<Low::Util::Variant> &p_Args,
                        const void *p_Value,
                        const Low::Core::DelegateType &p_Type)
      {
        if (p_Type.container !=
            Low::Util::RTTI::ContainerType::NONE) {
          return false;
        }

        switch (p_Type.type) {
        case Low::Util::RTTI::PropertyType::BOOL:
          p_Args.push_back(
              Low::Util::Variant(*(const bool *)p_Value));
          return true;
        case Low::Util::RTTI::PropertyType::INT:
          p_Args.push_back(
              Low::Util::Variant(*(const int32_t *)p_Value));
          return true;
        case Low::Util::RTTI::PropertyType::ENUM:
          p_Args.push_back(Low::Util::Variant::make_enum(
              p_Type.identity, *(const int32_t *)p_Value));
          return true;
        case Low::Util::RTTI::PropertyType::STRUCT:
          p_Args.push_back(Low::Util::Variant::make_struct(
              p_Type.identity, p_Value));
          return true;
        case Low::Util::RTTI::PropertyType::UINT8:
          p_Args.push_back(Low::Util::Variant(
              static_cast<uint32_t>(*(const u8 *)p_Value)));
          return true;
        case Low::Util::RTTI::PropertyType::UINT16:
          p_Args.push_back(Low::Util::Variant(
              static_cast<uint32_t>(*(const u16 *)p_Value)));
          return true;
        case Low::Util::RTTI::PropertyType::UINT32:
          p_Args.push_back(
              Low::Util::Variant(*(const uint32_t *)p_Value));
          return true;
        case Low::Util::RTTI::PropertyType::UINT64:
          p_Args.push_back(
              Low::Util::Variant(*(const uint64_t *)p_Value));
          return true;
        case Low::Util::RTTI::PropertyType::FLOAT:
          p_Args.push_back(
              Low::Util::Variant(*(const float *)p_Value));
          return true;
        case Low::Util::RTTI::PropertyType::STRING:
          p_Args.push_back(Low::Util::Variant(Low::Util::String(
              ((const std::string *)p_Value)->c_str())));
          return true;
        case Low::Util::RTTI::PropertyType::NAME:
          p_Args.push_back(
              Low::Util::Variant(*(const Low::Util::Name *)p_Value));
          return true;
        case Low::Util::RTTI::PropertyType::VECTOR2:
          p_Args.push_back(Low::Util::Variant(
              *(const Low::Math::Vector2 *)p_Value));
          return true;
        case Low::Util::RTTI::PropertyType::VECTOR3:
        case Low::Util::RTTI::PropertyType::COLORRGB:
          p_Args.push_back(Low::Util::Variant(
              *(const Low::Math::Vector3 *)p_Value));
          return true;
        case Low::Util::RTTI::PropertyType::VECTOR4:
        case Low::Util::RTTI::PropertyType::COLOR:
          p_Args.push_back(Low::Util::Variant(
              *(const Low::Math::Vector4 *)p_Value));
          return true;
        case Low::Util::RTTI::PropertyType::QUATERNION:
          p_Args.push_back(Low::Util::Variant(
              *(const Low::Math::Quaternion *)p_Value));
          return true;
        case Low::Util::RTTI::PropertyType::HANDLE:
          p_Args.push_back(Low::Util::Variant(
              *(const Low::Util::Handle *)p_Value));
          return true;
        default:
          return false;
        }
      }

      static void delegate_invoke_script(Low::Core::Delegate *p_Self,
                                         const void *const *p_Values,
                                         const int *p_TypeIds,
                                         const u32 p_Count)
      {
        if (!p_Self->is_bound()) {
          return;
        }

        const Low::Core::DelegateSignature &l_Signature =
            p_Self->m_Signature;

        LOW_EXPECT_RETURN(
            p_Count == l_Signature.parameters.size(),
            "Delegate invoked with "
                << p_Count << " arguments but its signature is "
                << l_Signature.to_string().c_str() << ".");

        Low::Util::List<Low::Util::Variant> l_Args;
        for (u32 i = 0; i < p_Count; ++i) {
          const Low::Core::DelegateType l_Type =
              Low::Core::Scripting::delegate_type_from_type_id(
                  p_TypeIds[i]);

          LOW_EXPECT_RETURN(
              l_Type.is_compatible_with(l_Signature.parameters[i]),
              "Delegate argument "
                  << i << " is " << l_Type.to_string().c_str()
                  << " but its signature expects "
                  << l_Signature.parameters[i].to_string().c_str()
                  << ".");

          LOW_EXPECT_RETURN(
              push_script_value(l_Args, p_Values[i], l_Type),
              "Delegate argument "
                  << i << " of type " << l_Type.to_string().c_str()
                  << " can not be passed through a delegate yet.");
        }

        const Low::Util::List<Low::Util::Variant> &l_FinalArgs =
            l_Args;
        p_Self->invoke(l_FinalArgs);
      }

      static void delegate_invoke_0(Low::Core::Delegate *p_Self)
      {
        delegate_invoke_script(p_Self, nullptr, nullptr, 0);
      }

      static void delegate_invoke_1(void *p_A, int p_ATypeId,
                                    Low::Core::Delegate *p_Self)
      {
        const void *l_Values[] = {p_A};
        const int l_TypeIds[] = {p_ATypeId};
        delegate_invoke_script(p_Self, l_Values, l_TypeIds, 1);
      }

      static void delegate_invoke_2(void *p_A, int p_ATypeId,
                                    void *p_B, int p_BTypeId,
                                    Low::Core::Delegate *p_Self)
      {
        const void *l_Values[] = {p_A, p_B};
        const int l_TypeIds[] = {p_ATypeId, p_BTypeId};
        delegate_invoke_script(p_Self, l_Values, l_TypeIds, 2);
      }

      static void delegate_invoke_3(void *p_A, int p_ATypeId,
                                    void *p_B, int p_BTypeId,
                                    void *p_C, int p_CTypeId,
                                    Low::Core::Delegate *p_Self)
      {
        const void *l_Values[] = {p_A, p_B, p_C};
        const int l_TypeIds[] = {p_ATypeId, p_BTypeId, p_CTypeId};
        delegate_invoke_script(p_Self, l_Values, l_TypeIds, 3);
      }

      static void delegate_invoke_4(void *p_A, int p_ATypeId,
                                    void *p_B, int p_BTypeId,
                                    void *p_C, int p_CTypeId,
                                    void *p_D, int p_DTypeId,
                                    Low::Core::Delegate *p_Self)
      {
        const void *l_Values[] = {p_A, p_B, p_C, p_D};
        const int l_TypeIds[] = {p_ATypeId, p_BTypeId, p_CTypeId,
                                 p_DTypeId};
        delegate_invoke_script(p_Self, l_Values, l_TypeIds, 4);
      }

      static void expose_delegate(asIScriptEngine *p_Engine)
      {
        int r = 0;

        r = p_Engine->RegisterObjectType(
            "Delegate<class T>", sizeof(Low::Core::Delegate),
            asOBJ_VALUE | asOBJ_TEMPLATE |
                asGetTypeTraits<Low::Core::Delegate>() |
                asOBJ_APP_CLASS_CDAK);
        LOW_ASSERT(r >= 0, "Failed to register Delegate type");

        r = p_Engine->RegisterObjectBehaviour(
            "Delegate<T>", asBEHAVE_TEMPLATE_CALLBACK,
            "bool f(int&in, bool&out)",
            asFUNCTION(delegate_template_callback), asCALL_CDECL);
        LOW_ASSERT(r >= 0, "Failed to register Delegate callback");

        r = p_Engine->RegisterObjectBehaviour(
            "Delegate<T>", asBEHAVE_CONSTRUCT, "void f(int&in)",
            asFUNCTION(delegate_default_construct),
            asCALL_CDECL_OBJLAST);
        LOW_ASSERT(r >= 0,
                   "Failed to register Delegate default ctor");

        r = p_Engine->RegisterObjectBehaviour(
            "Delegate<T>", asBEHAVE_CONSTRUCT,
            "void f(int&in, const Delegate<T> &in)",
            asFUNCTION(delegate_copy_construct),
            asCALL_CDECL_OBJLAST);
        LOW_ASSERT(r >= 0, "Failed to register Delegate copy ctor");

        r = p_Engine->RegisterObjectBehaviour(
            "Delegate<T>", asBEHAVE_DESTRUCT, "void f()",
            asFUNCTION(delegate_destruct), asCALL_CDECL_OBJLAST);
        LOW_ASSERT(r >= 0, "Failed to register Delegate dtor");

        r = p_Engine->RegisterObjectMethod(
            "Delegate<T>",
            "Delegate<T> &opAssign(const Delegate<T> &in)",
            asFUNCTION(delegate_assign), asCALL_CDECL_OBJLAST);
        LOW_ASSERT(r >= 0, "Failed to register Delegate assignment");

        r = p_Engine->RegisterObjectMethod(
            "Delegate<T>", "bool is_bound() const",
            asFUNCTION(delegate_is_bound), asCALL_CDECL_OBJLAST);
        LOW_ASSERT(r >= 0, "Failed to register Delegate::is_bound");

        r = p_Engine->RegisterObjectMethod(
            "Delegate<T>", "void unbind()",
            asFUNCTION(delegate_unbind), asCALL_CDECL_OBJLAST);
        LOW_ASSERT(r >= 0, "Failed to register Delegate::unbind");

        r = p_Engine->RegisterObjectMethod(
            "Delegate<T>", "bool bind(const T &in)",
            asFUNCTION(delegate_bind), asCALL_CDECL_OBJLAST);
        LOW_ASSERT(r >= 0, "Failed to register Delegate::bind");

        const char *l_InvokeDecls[] = {
            "void invoke()", "void invoke(?&in)",
            "void invoke(?&in, ?&in)",
            "void invoke(?&in, ?&in, ?&in)",
            "void invoke(?&in, ?&in, ?&in, ?&in)"};
        const char *l_CallDecls[] = {
            "void opCall()", "void opCall(?&in)",
            "void opCall(?&in, ?&in)",
            "void opCall(?&in, ?&in, ?&in)",
            "void opCall(?&in, ?&in, ?&in, ?&in)"};
        const asSFuncPtr l_InvokeFunctions[] = {
            asFUNCTION(delegate_invoke_0),
            asFUNCTION(delegate_invoke_1),
            asFUNCTION(delegate_invoke_2),
            asFUNCTION(delegate_invoke_3),
            asFUNCTION(delegate_invoke_4)};

        for (int i = 0; i < 5; ++i) {
          r = p_Engine->RegisterObjectMethod(
              "Delegate<T>", l_InvokeDecls[i], l_InvokeFunctions[i],
              asCALL_CDECL_OBJLAST);
          LOW_ASSERT(r >= 0, "Failed to register Delegate::invoke");

          r = p_Engine->RegisterObjectMethod(
              "Delegate<T>", l_CallDecls[i], l_InvokeFunctions[i],
              asCALL_CDECL_OBJLAST);
          LOW_ASSERT(r >= 0, "Failed to register Delegate::opCall");
        }
      }
      // END REGISTER DELEGATE
      // ------------------------------------------------------
      // BEGIN REGISTER PHYSICS
      static bool physics_world_raycast(
          Low::Core::Physics::World p_World,
          Low::Math::Vector3 p_Origin, Low::Math::Vector3 p_Direction,
          float p_MaxDistance, Low::Core::Physics::QueryHit &p_Hit)
      {
        return p_World.raycast(p_Origin, p_Direction, p_MaxDistance,
                               &p_Hit);
      }

      static bool physics_world_sphere_cast(
          Low::Core::Physics::World p_World,
          Low::Math::Vector3 p_Origin, float p_Radius,
          Low::Math::Vector3 p_Direction, float p_MaxDistance,
          Low::Core::Physics::QueryHit &p_Hit)
      {
        return p_World.sphere_cast(p_Origin, p_Radius, p_Direction,
                                   p_MaxDistance, &p_Hit);
      }

      static bool
      physics_world_box_cast(Low::Core::Physics::World p_World,
                             Low::Math::Vector3 p_Origin,
                             Low::Math::Vector3 p_HalfExtents,
                             Low::Math::Quaternion p_Rotation,
                             Low::Math::Vector3 p_Direction,
                             float p_MaxDistance,
                             Low::Core::Physics::QueryHit &p_Hit)
      {
        return p_World.box_cast(p_Origin, p_HalfExtents, p_Rotation,
                                p_Direction, p_MaxDistance, &p_Hit);
      }

      static bool physics_world_overlap_sphere(
          Low::Core::Physics::World p_World,
          Low::Math::Vector3 p_Position, float p_Radius,
          Low::Core::Physics::QueryHit &p_Hit)
      {
        return p_World.overlap_sphere(p_Position, p_Radius, &p_Hit);
      }

      static bool
      physics_world_overlap_box(Low::Core::Physics::World p_World,
                                Low::Math::Vector3 p_Position,
                                Low::Math::Vector3 p_HalfExtents,
                                Low::Math::Quaternion p_Rotation,
                                Low::Core::Physics::QueryHit &p_Hit)
      {
        return p_World.overlap_box(p_Position, p_HalfExtents,
                                   p_Rotation, &p_Hit);
      }

      static void expose_physics(asIScriptEngine *p_Engine)
      {
      }

      static void expose_physics_late(asIScriptEngine *p_Engine)
      {
        int r = 0;

        r = p_Engine->RegisterObjectMethod(
            "PhysicsWorld",
            "bool raycast(Vector3 origin, Vector3 direction, "
            "float maxDistance, Physics::QueryHit &out hit)",
            asFUNCTION(physics_world_raycast), asCALL_CDECL_OBJFIRST);
        LOW_ASSERT(r >= 0,
                   "Failed to register PhysicsWorld::raycast");

        r = p_Engine->RegisterObjectMethod(
            "PhysicsWorld",
            "bool sphere_cast(Vector3 origin, float radius, "
            "Vector3 direction, float maxDistance, "
            "Physics::QueryHit &out hit)",
            asFUNCTION(physics_world_sphere_cast),
            asCALL_CDECL_OBJFIRST);
        LOW_ASSERT(r >= 0,
                   "Failed to register PhysicsWorld::sphere_cast");

        r = p_Engine->RegisterObjectMethod(
            "PhysicsWorld",
            "bool box_cast(Vector3 origin, Vector3 halfExtents, "
            "Quaternion rotation, Vector3 direction, "
            "float maxDistance, Physics::QueryHit &out hit)",
            asFUNCTION(physics_world_box_cast),
            asCALL_CDECL_OBJFIRST);
        LOW_ASSERT(r >= 0,
                   "Failed to register PhysicsWorld::box_cast");

        r = p_Engine->RegisterObjectMethod(
            "PhysicsWorld",
            "bool overlap_sphere(Vector3 position, float radius, "
            "Physics::QueryHit &out hit)",
            asFUNCTION(physics_world_overlap_sphere),
            asCALL_CDECL_OBJFIRST);
        LOW_ASSERT(r >= 0,
                   "Failed to register PhysicsWorld::overlap_sphere");

        r = p_Engine->RegisterObjectMethod(
            "PhysicsWorld",
            "bool overlap_box(Vector3 position, Vector3 halfExtents, "
            "Quaternion rotation, Physics::QueryHit &out hit)",
            asFUNCTION(physics_world_overlap_box),
            asCALL_CDECL_OBJFIRST);
        LOW_ASSERT(r >= 0,
                   "Failed to register PhysicsWorld::overlap_box");
      }
      // END REGISTER PHYSICS
      // ------------------------------------------------------
      // BEGIN REGISTER MATH
      static void expose_typedefs(asIScriptEngine *p_Engine)
      {
        int r = 0;

        r = p_Engine->RegisterTypedef("u8", "uint8");
        LOW_ASSERT(r >= 0, "Failed to register typedef u8");

        r = p_Engine->RegisterTypedef("u16", "uint16");
        LOW_ASSERT(r >= 0, "Failed to register typedef u16");

        r = p_Engine->RegisterTypedef("u32", "uint");
        LOW_ASSERT(r >= 0, "Failed to register typedef u32");

        r = p_Engine->RegisterTypedef("u64", "uint64");
        LOW_ASSERT(r >= 0, "Failed to register typedef u64");

        r = p_Engine->RegisterTypedef("i32", "int");
        LOW_ASSERT(r >= 0, "Failed to register typedef i32");

        r = p_Engine->RegisterTypedef("i64", "int64");
        LOW_ASSERT(r >= 0, "Failed to register typedef i64");
      }
      static void
      uvector2_default_construct(Low::Math::UVector2 *p_Memory)
      {
        new (p_Memory) Low::Math::UVector2();
      }
      static void
      uvector2_init_construct(const u32 p_X, const u32 p_Y,
                              Low::Math::UVector2 *p_Memory)
      {
        new (p_Memory) Low::Math::UVector2(p_X, p_Y);
      }

      static void
      uvector2_scalar_construct(const u32 p_Value,
                                Low::Math::UVector2 *p_Memory)
      {
        new (p_Memory) Low::Math::UVector2(p_Value);
      }

      static void
      vector2_default_construct(Low::Math::Vector2 *p_Memory)
      {
        new (p_Memory) Low::Math::Vector2();
      }

      static void vector2_init_construct(const float p_X,
                                         const float p_Y,
                                         Low::Math::Vector2 *p_Memory)
      {
        new (p_Memory) Low::Math::Vector2(p_X, p_Y);
      }

      static void
      vector2_scalar_construct(const float p_Value,
                               Low::Math::Vector2 *p_Memory)
      {
        new (p_Memory) Low::Math::Vector2(p_Value);
      }

      static void
      vector3_default_construct(Low::Math::Vector3 *p_Memory)
      {
        new (p_Memory) Low::Math::Vector3();
      }

      static void vector3_init_construct(float p_X, float p_Y,
                                         float p_Z,
                                         Low::Math::Vector3 *p_Memory)
      {
        new (p_Memory) Low::Math::Vector3(p_X, p_Y, p_Z);
      }

      static void
      vector3_scalar_construct(const float p_Value,
                               Low::Math::Vector3 *p_Memory)
      {
        new (p_Memory) Low::Math::Vector3(p_Value);
      }

      static void
      vector4_default_construct(Low::Math::Vector4 *p_Memory)
      {
        new (p_Memory) Low::Math::Vector4();
      }

      static void vector4_init_construct(float p_X, float p_Y,
                                         float p_Z, float p_W,
                                         Low::Math::Vector4 *p_Memory)
      {
        new (p_Memory) Low::Math::Vector4(p_X, p_Y, p_Z, p_W);
      }

      static void
      vector4_scalar_construct(const float p_Value,
                               Low::Math::Vector4 *p_Memory)
      {
        new (p_Memory) Low::Math::Vector4(p_Value);
      }

      static void
      quaternion_default_construct(Low::Math::Quaternion *p_Memory)
      {
        new (p_Memory) Low::Math::Quaternion();
      }

      static void
      quaternion_init_construct(float p_X, float p_Y, float p_Z,
                                float p_W,
                                Low::Math::Quaternion *p_Memory)
      {
        Low::Math::Quaternion l_Q;
        l_Q.x = p_X;
        l_Q.y = p_Y;
        l_Q.z = p_Z;
        l_Q.w = p_W;
        new (p_Memory) Low::Math::Quaternion(l_Q);
      }

      static float script_arg_float(asIScriptGeneric *p_Gen)
      {
        return p_Gen->GetArgFloat(0);
      }

      static u32 script_arg_u32(asIScriptGeneric *p_Gen)
      {
        return static_cast<u32>(p_Gen->GetArgDWord(0));
      }

#define VEC_OPT(x, y, s, get_scalar)                                 \
  static void x##_add_generic(asIScriptGeneric *p_Gen)               \
  {                                                                  \
    auto *l_Self = static_cast<Low::Math::y *>(p_Gen->GetObject());  \
    auto *l_Other =                                                  \
        static_cast<Low::Math::y *>(p_Gen->GetArgAddress(0));        \
    auto *l_Return = static_cast<Low::Math::y *>(                    \
        p_Gen->GetAddressOfReturnLocation());                        \
    *l_Return = (*l_Self) + (*l_Other);                              \
  }                                                                  \
  static Low::Math::y &x##_add_assign(const Low::Math::y &p_Other,   \
                                      Low::Math::y *p_Self)          \
  {                                                                  \
    *p_Self += p_Other;                                              \
    return *p_Self;                                                  \
  }                                                                  \
  static void x##_sub_generic(asIScriptGeneric *p_Gen)               \
  {                                                                  \
    auto *l_Self = static_cast<Low::Math::y *>(p_Gen->GetObject());  \
    auto *l_Other =                                                  \
        static_cast<Low::Math::y *>(p_Gen->GetArgAddress(0));        \
    auto *l_Return = static_cast<Low::Math::y *>(                    \
        p_Gen->GetAddressOfReturnLocation());                        \
    *l_Return = (*l_Self) - (*l_Other);                              \
  }                                                                  \
  static void x##_mul_generic(asIScriptGeneric *p_Gen)               \
  {                                                                  \
    auto *l_Self = static_cast<Low::Math::y *>(p_Gen->GetObject());  \
    const s l_Other = get_scalar(p_Gen);                             \
    auto *l_Return = static_cast<Low::Math::y *>(                    \
        p_Gen->GetAddressOfReturnLocation());                        \
    *l_Return = (*l_Self) * l_Other;                                 \
  }                                                                  \
  static void x##_div_generic(asIScriptGeneric *p_Gen)               \
  {                                                                  \
    auto *l_Self = static_cast<Low::Math::y *>(p_Gen->GetObject());  \
    const s l_Other = get_scalar(p_Gen);                             \
    auto *l_Return = static_cast<Low::Math::y *>(                    \
        p_Gen->GetAddressOfReturnLocation());                        \
    *l_Return = (*l_Self) / l_Other;                                 \
  }                                                                  \
  static void x##_equals_generic(asIScriptGeneric *p_Gen)            \
  {                                                                  \
    auto *l_Self = static_cast<Low::Math::y *>(p_Gen->GetObject());  \
    auto *l_Other =                                                  \
        static_cast<Low::Math::y *>(p_Gen->GetArgAddress(0));        \
    auto *l_Return =                                                 \
        static_cast<bool *>(p_Gen->GetAddressOfReturnLocation());    \
    *l_Return = (*l_Self) == (*l_Other);                             \
  }

      VEC_OPT(vector2, Vector2, float, script_arg_float)
      VEC_OPT(uvector2, UVector2, u32, script_arg_u32)
      VEC_OPT(vector3, Vector3, float, script_arg_float)
      VEC_OPT(vector4, Vector4, float, script_arg_float)

#undef VEC_OPT

      static float vector2_magnitude(const Low::Math::Vector2 &p_Self)
      {
        return glm::length(p_Self);
      }

      static Low::Math::Vector2
      vector2_lerp(const Low::Math::Vector2 &p_From,
                   const Low::Math::Vector2 &p_To,
                   const float p_Delta)
      {
        return Low::Math::VectorUtil::lerp(p_From, p_To, p_Delta);
      }

      static float vector3_magnitude(const Low::Math::Vector3 &p_Self)
      {
        return Low::Math::VectorUtil::magnitude(p_Self);
      }

      static Low::Math::Vector3
      vector3_normalized(const Low::Math::Vector3 &p_Self)
      {
        return Low::Math::VectorUtil::normalize(p_Self);
      }

      static float
      vector3_distance_to(const Low::Math::Vector3 &p_Self,
                          const Low::Math::Vector3 &p_Other)
      {
        return Low::Math::VectorUtil::distance(p_Self, p_Other);
      }

      static Low::Math::Vector3
      vector3_lerp(const Low::Math::Vector3 &p_From,
                   const Low::Math::Vector3 &p_To,
                   const float p_Delta)
      {
        return Low::Math::VectorUtil::lerp(p_From, p_To, p_Delta);
      }

      static Low::Math::Vector3 vector3_forward()
      {
        return Low::Math::Vector3(0.0f, 0.0f, -1.0f);
      }

      static Low::Math::Vector3 vector3_back()
      {
        return Low::Math::Vector3(0.0f, 0.0f, 1.0f);
      }

      static Low::Math::Vector3 vector3_up()
      {
        return Low::Math::Vector3(0.0f, 1.0f, 0.0f);
      }

      static Low::Math::Vector3 vector3_down()
      {
        return Low::Math::Vector3(0.0f, -1.0f, 0.0f);
      }

      static Low::Math::Vector3 vector3_right()
      {
        return Low::Math::Vector3(1.0f, 0.0f, 0.0f);
      }

      static Low::Math::Vector3 vector3_left()
      {
        return Low::Math::Vector3(-1.0f, 0.0f, 0.0f);
      }

      static Low::Math::Quaternion
      quaternion_from_direction(const Low::Math::Vector3 &p_Direction,
                                const Low::Math::Vector3 &p_Up)
      {
        return Low::Math::VectorUtil::from_direction(p_Direction,
                                                     p_Up);
      }

      static Low::Math::Quaternion
      quaternion_slerp(const Low::Math::Quaternion &p_From,
                       const Low::Math::Quaternion &p_To,
                       const float p_T)
      {
        return Low::Math::QuaternionUtil::slerp(p_From, p_To, p_T);
      }

      static void box2d_default_construct(Low::Math::Box2D *p_Memory)
      {
        new (p_Memory) Low::Math::Box2D{
            Low::Math::Vector2(0.0f), 0.0f, Low::Math::Vector2(0.0f)};
      }

      static void
      box2d_init_construct(const Low::Math::Vector2 &p_Center,
                           float p_RotationRadians,
                           const Low::Math::Vector2 &p_HalfExtents,
                           Low::Math::Box2D *p_Memory)
      {
        new (p_Memory) Low::Math::Box2D{p_Center, p_RotationRadians,
                                        p_HalfExtents};
      }

      static bool
      box2d_is_in_bounding_box(const Low::Math::Box2D &p_Box,
                               const Low::Math::Vector2 &p_Position)
      {
        return Low::Math::is_in_bounding_box(p_Box, p_Position);
      }

      static void expose_math(asIScriptEngine *p_Engine)
      {
        expose_typedefs(p_Engine);

        int r = p_Engine->SetDefaultNamespace("Math");
        LOW_ASSERT(r >= 0, "Failed to set Math namespace");
        r = p_Engine->RegisterGlobalFunction(
            "float atan2(float y, float x)",
            asFUNCTION(Low::Math::Util::atan2), asCALL_CDECL);
        LOW_ASSERT(r >= 0, "Failed to register Math::atan2");
        r = p_Engine->SetDefaultNamespace("");
        LOW_ASSERT(r >= 0, "Failed to reset Math namespace");

        r = p_Engine->RegisterObjectType(
            "Vector2", sizeof(Low::Math::Vector2),
            asOBJ_VALUE | asOBJ_POD |
                asGetTypeTraits<Low::Math::Vector2>() |
                asOBJ_APP_CLASS_ALLFLOATS |
                asOBJ_APP_CLASS_MORE_CONSTRUCTORS);
        LOW_ASSERT(r >= 0, "Failed to register Vector2");

        r = p_Engine->RegisterObjectType(
            "UVector2", sizeof(Low::Math::UVector2),
            asOBJ_VALUE | asOBJ_POD |
                asGetTypeTraits<Low::Math::UVector2>() |
                asOBJ_APP_CLASS_ALLINTS |
                asOBJ_APP_CLASS_MORE_CONSTRUCTORS);
        LOW_ASSERT(r >= 0, "Failed to register UVector2");

        r = p_Engine->RegisterObjectType(
            "Vector3", sizeof(Low::Math::Vector3),
            asOBJ_VALUE | asOBJ_POD |
                asGetTypeTraits<Low::Math::Vector3>() |
                asOBJ_APP_CLASS_ALLFLOATS);
        LOW_ASSERT(r >= 0, "Failed to register Vector3");

        r = p_Engine->RegisterObjectType(
            "Vector4", sizeof(Low::Math::Vector4),
            asOBJ_VALUE | asOBJ_POD |
                asGetTypeTraits<Low::Math::Vector4>() |
                asOBJ_APP_CLASS_ALLFLOATS);
        LOW_ASSERT(r >= 0, "Failed to register Vector4");

        r = p_Engine->RegisterObjectType(
            "Quaternion", sizeof(Low::Math::Quaternion),
            asOBJ_VALUE | asOBJ_POD |
                asGetTypeTraits<Low::Math::Quaternion>() |
                asOBJ_APP_CLASS_ALLFLOATS);
        LOW_ASSERT(r >= 0, "Failed to register Quaternion");

        // UVec2
        {
          r = p_Engine->RegisterObjectProperty(
              "UVector2", "u32 x", asOFFSET(Low::Math::UVector2, x));
          LOW_ASSERT(r >= 0, "Failed to register UVector2 x field");
          r = p_Engine->RegisterObjectProperty(
              "UVector2", "u32 y", asOFFSET(Low::Math::UVector2, y));
          LOW_ASSERT(r >= 0, "Failed to register UVector2 y field");

          r = p_Engine->RegisterObjectBehaviour(
              "UVector2", asBEHAVE_CONSTRUCT, "void f()",
              asFUNCTION(uvector2_default_construct),
              asCALL_CDECL_OBJLAST);
          LOW_ASSERT(
              r >= 0,
              "Failed to register UVector2 default constructor");

          r = p_Engine->RegisterObjectBehaviour(
              "UVector2", asBEHAVE_CONSTRUCT, "void f(u32 x, u32 y)",
              asFUNCTION(uvector2_init_construct),
              asCALL_CDECL_OBJLAST);
          LOW_ASSERT(r >= 0,
                     "Failed to register UVector2 init constructor");
          r = p_Engine->RegisterObjectBehaviour(
              "UVector2", asBEHAVE_CONSTRUCT, "void f(u32 value)",
              asFUNCTION(uvector2_scalar_construct),
              asCALL_CDECL_OBJLAST);
          LOW_ASSERT(
              r >= 0,
              "Failed to register UVector2 scalar constructor");

          r = p_Engine->RegisterObjectMethod(
              "UVector2", "UVector2 opAdd(const UVector2 &in) const",
              asFUNCTION(uvector2_add_generic), asCALL_GENERIC);
          LOW_ASSERT(r >= 0, "Failed to register UVector2::opAdd");
          r = p_Engine->RegisterObjectMethod(
              "UVector2", "UVector2& opAddAssign(const UVector2 &in)",
              asFUNCTION(uvector2_add_assign), asCALL_CDECL_OBJLAST);
          LOW_ASSERT(r >= 0,
                     "Failed to register UVector2::opAddAssign");
          r = p_Engine->RegisterObjectMethod(
              "UVector2", "UVector2 opSub(const UVector2 &in) const",
              asFUNCTION(uvector2_sub_generic), asCALL_GENERIC);
          LOW_ASSERT(r >= 0, "Failed to register UVector2::opSub");
          r = p_Engine->RegisterObjectMethod(
              "UVector2", "UVector2 opMul(const u32) const",
              asFUNCTION(uvector2_mul_generic), asCALL_GENERIC);
          LOW_ASSERT(r >= 0, "Failed to register UVector2::opMul");
          r = p_Engine->RegisterObjectMethod(
              "UVector2", "UVector2 opDiv(const u32) const",
              asFUNCTION(uvector2_div_generic), asCALL_GENERIC);
          LOW_ASSERT(r >= 0, "Failed to register UVector2::opDiv");
          r = p_Engine->RegisterObjectMethod(
              "UVector2", "bool opEquals(const UVector2& in) const",
              asFUNCTION(uvector2_equals_generic), asCALL_GENERIC);
          LOW_ASSERT(r >= 0, "Failed to register UVector2::opEquals");
        }

        // Vec2
        {
          r = p_Engine->RegisterObjectProperty(
              "Vector2", "float x", asOFFSET(Low::Math::Vector2, x));
          LOW_ASSERT(r >= 0, "Failed to register Vector2 x field");
          r = p_Engine->RegisterObjectProperty(
              "Vector2", "float y", asOFFSET(Low::Math::Vector2, y));
          LOW_ASSERT(r >= 0, "Failed to register Vector2 y field");

          r = p_Engine->RegisterObjectBehaviour(
              "Vector2", asBEHAVE_CONSTRUCT, "void f()",
              asFUNCTION(vector2_default_construct),
              asCALL_CDECL_OBJLAST);
          LOW_ASSERT(
              r >= 0,
              "Failed to register Vector2 default constructor");

          r = p_Engine->RegisterObjectBehaviour(
              "Vector2", asBEHAVE_CONSTRUCT,
              "void f(float x, float y)",
              asFUNCTION(vector2_init_construct),
              asCALL_CDECL_OBJLAST);
          LOW_ASSERT(r >= 0,
                     "Failed to register Vector2 init constructor");
          r = p_Engine->RegisterObjectBehaviour(
              "Vector2", asBEHAVE_CONSTRUCT, "void f(float value)",
              asFUNCTION(vector2_scalar_construct),
              asCALL_CDECL_OBJLAST);
          LOW_ASSERT(r >= 0,
                     "Failed to register Vector2 scalar constructor");

          r = p_Engine->RegisterObjectMethod(
              "Vector2", "Vector2 opAdd(const Vector2 &in) const",
              asFUNCTION(vector2_add_generic), asCALL_GENERIC);
          LOW_ASSERT(r >= 0, "Failed to register Vector2::opAdd");
          r = p_Engine->RegisterObjectMethod(
              "Vector2", "Vector2& opAddAssign(const Vector2 &in)",
              asFUNCTION(vector2_add_assign), asCALL_CDECL_OBJLAST);
          LOW_ASSERT(r >= 0,
                     "Failed to register Vector2::opAddAssign");
          r = p_Engine->RegisterObjectMethod(
              "Vector2", "Vector2 opSub(const Vector2 &in) const",
              asFUNCTION(vector2_sub_generic), asCALL_GENERIC);
          LOW_ASSERT(r >= 0, "Failed to register Vector2::opSub");
          r = p_Engine->RegisterObjectMethod(
              "Vector2", "Vector2 opMul(const float) const",
              asFUNCTION(vector2_mul_generic), asCALL_GENERIC);
          LOW_ASSERT(r >= 0, "Failed to register Vector2::opMul");
          r = p_Engine->RegisterObjectMethod(
              "Vector2", "Vector2 opDiv(const float) const",
              asFUNCTION(vector2_div_generic), asCALL_GENERIC);
          LOW_ASSERT(r >= 0, "Failed to register Vector2::opDiv");
          r = p_Engine->RegisterObjectMethod(
              "Vector2", "bool opEquals(const Vector2& in) const",
              asFUNCTION(vector2_equals_generic), asCALL_GENERIC);
          LOW_ASSERT(r >= 0, "Failed to register Vector2::opEquals");

          r = p_Engine->RegisterObjectMethod(
              "Vector2", "float get_magnitude() const property",
              asFUNCTION(vector2_magnitude), asCALL_CDECL_OBJFIRST);
          LOW_ASSERT(r >= 0, "Failed to register Vector2::magnitude");

          r = p_Engine->SetDefaultNamespace("Vector2");
          LOW_ASSERT(r >= 0, "Failed to set Vector2 namespace");

          r = p_Engine->RegisterGlobalFunction(
              "Vector2 lerp(const Vector2 &in, const Vector2 &in, "
              "float)",
              asFUNCTION(vector2_lerp), asCALL_CDECL);
          LOW_ASSERT(r >= 0, "Failed to register Vector2::lerp");

          r = p_Engine->SetDefaultNamespace("");
          LOW_ASSERT(r >= 0, "Failed to reset namespace");
        }
        // Vec3
        {
          r = p_Engine->RegisterObjectProperty(
              "Vector3", "float x", asOFFSET(Low::Math::Vector3, x));
          r = p_Engine->RegisterObjectProperty(
              "Vector3", "float y", asOFFSET(Low::Math::Vector3, y));
          r = p_Engine->RegisterObjectProperty(
              "Vector3", "float z", asOFFSET(Low::Math::Vector3, z));

          r = p_Engine->RegisterObjectBehaviour(
              "Vector3", asBEHAVE_CONSTRUCT, "void f()",
              asFUNCTION(vector3_default_construct),
              asCALL_CDECL_OBJLAST);

          r = p_Engine->RegisterObjectBehaviour(
              "Vector3", asBEHAVE_CONSTRUCT,
              "void f(float x, float y, float z)",
              asFUNCTION(vector3_init_construct),
              asCALL_CDECL_OBJLAST);
          r = p_Engine->RegisterObjectBehaviour(
              "Vector3", asBEHAVE_CONSTRUCT, "void f(float value)",
              asFUNCTION(vector3_scalar_construct),
              asCALL_CDECL_OBJLAST);
          LOW_ASSERT(r >= 0,
                     "Failed to register Vector3 scalar constructor");

          r = p_Engine->RegisterObjectMethod(
              "Vector3", "Vector3 opAdd(const Vector3 &in) const",
              asFUNCTION(vector3_add_generic), asCALL_GENERIC);
          LOW_ASSERT(r >= 0, "Failed to register Vector3::opAdd");
          r = p_Engine->RegisterObjectMethod(
              "Vector3", "Vector3& opAddAssign(const Vector3 &in)",
              asFUNCTION(vector3_add_assign), asCALL_CDECL_OBJLAST);
          LOW_ASSERT(r >= 0,
                     "Failed to register Vector3::opAddAssign");
          r = p_Engine->RegisterObjectMethod(
              "Vector3", "Vector3 opSub(const Vector3 &in) const",
              asFUNCTION(vector3_sub_generic), asCALL_GENERIC);
          LOW_ASSERT(r >= 0, "Failed to register Vector3::opSub");
          r = p_Engine->RegisterObjectMethod(
              "Vector3", "Vector3 opMul(const float) const",
              asFUNCTION(vector3_mul_generic), asCALL_GENERIC);
          LOW_ASSERT(r >= 0, "Failed to register Vector3::opMul");
          r = p_Engine->RegisterObjectMethod(
              "Vector3", "Vector3 opDiv(const float) const",
              asFUNCTION(vector3_div_generic), asCALL_GENERIC);
          LOW_ASSERT(r >= 0, "Failed to register Vector3::opDiv");
          r = p_Engine->RegisterObjectMethod(
              "Vector3", "bool opEquals(const Vector3& in) const",
              asFUNCTION(vector3_equals_generic), asCALL_GENERIC);
          LOW_ASSERT(r >= 0, "Failed to register Vector3::opEquals");

          r = p_Engine->RegisterObjectMethod(
              "Vector3", "float get_magnitude() const property",
              asFUNCTION(vector3_magnitude), asCALL_CDECL_OBJFIRST);
          LOW_ASSERT(r >= 0, "Failed to register Vector3::magnitude");

          r = p_Engine->RegisterObjectMethod(
              "Vector3", "Vector3 get_normalized() const property",
              asFUNCTION(vector3_normalized), asCALL_CDECL_OBJFIRST);
          LOW_ASSERT(r >= 0, "Failed to register Vector3::normalize");

          r = p_Engine->RegisterObjectMethod(
              "Vector3", "float distance_to(const Vector3 &in) const",
              asFUNCTION(vector3_distance_to), asCALL_CDECL_OBJFIRST);
          LOW_ASSERT(r >= 0,
                     "Failed to register Vector3::distance_to");

          r = p_Engine->SetDefaultNamespace("Vector3");
          LOW_ASSERT(r >= 0, "Failed to set Vector3 namespace");

          r = p_Engine->RegisterGlobalFunction(
              "Vector3 lerp(const Vector3 &in, const Vector3 &in, "
              "float)",
              asFUNCTION(vector3_lerp), asCALL_CDECL);
          LOW_ASSERT(r >= 0, "Failed to register Vector3::lerp");

          r = p_Engine->RegisterGlobalFunction(
              "Vector3 get_forward() property",
              asFUNCTION(vector3_forward), asCALL_CDECL);
          LOW_ASSERT(r >= 0, "Failed to register Vector3::forward");

          r = p_Engine->RegisterGlobalFunction(
              "Vector3 get_back() property", asFUNCTION(vector3_back),
              asCALL_CDECL);
          LOW_ASSERT(r >= 0, "Failed to register Vector3::back");

          r = p_Engine->RegisterGlobalFunction(
              "Vector3 get_up() property", asFUNCTION(vector3_up),
              asCALL_CDECL);
          LOW_ASSERT(r >= 0, "Failed to register Vector3::up");

          r = p_Engine->RegisterGlobalFunction(
              "Vector3 get_down() property", asFUNCTION(vector3_down),
              asCALL_CDECL);
          LOW_ASSERT(r >= 0, "Failed to register Vector3::down");

          r = p_Engine->RegisterGlobalFunction(
              "Vector3 get_right() property",
              asFUNCTION(vector3_right), asCALL_CDECL);
          LOW_ASSERT(r >= 0, "Failed to register Vector3::right");

          r = p_Engine->RegisterGlobalFunction(
              "Vector3 get_left() property", asFUNCTION(vector3_left),
              asCALL_CDECL);
          LOW_ASSERT(r >= 0, "Failed to register Vector3::left");

          r = p_Engine->SetDefaultNamespace("");
          LOW_ASSERT(r >= 0, "Failed to reset namespace");
        }
        // Vec4
        {
          r = p_Engine->RegisterObjectProperty(
              "Vector4", "float x", asOFFSET(Low::Math::Vector4, x));
          r = p_Engine->RegisterObjectProperty(
              "Vector4", "float y", asOFFSET(Low::Math::Vector4, y));
          r = p_Engine->RegisterObjectProperty(
              "Vector4", "float z", asOFFSET(Low::Math::Vector4, z));
          r = p_Engine->RegisterObjectProperty(
              "Vector4", "float w", asOFFSET(Low::Math::Vector4, w));

          r = p_Engine->RegisterObjectBehaviour(
              "Vector4", asBEHAVE_CONSTRUCT, "void f()",
              asFUNCTION(vector4_default_construct),
              asCALL_CDECL_OBJLAST);

          r = p_Engine->RegisterObjectBehaviour(
              "Vector4", asBEHAVE_CONSTRUCT,
              "void f(float x, float y, float z, float w)",
              asFUNCTION(vector4_init_construct),
              asCALL_CDECL_OBJLAST);
          r = p_Engine->RegisterObjectBehaviour(
              "Vector4", asBEHAVE_CONSTRUCT, "void f(float value)",
              asFUNCTION(vector4_scalar_construct),
              asCALL_CDECL_OBJLAST);
          LOW_ASSERT(r >= 0,
                     "Failed to register Vector4 scalar constructor");

          r = p_Engine->RegisterObjectMethod(
              "Vector4", "Vector4 opAdd(const Vector4 &in) const",
              asFUNCTION(vector4_add_generic), asCALL_GENERIC);
          LOW_ASSERT(r >= 0, "Failed to register Vector4::opAdd");
          r = p_Engine->RegisterObjectMethod(
              "Vector4", "Vector4& opAddAssign(const Vector4 &in)",
              asFUNCTION(vector4_add_assign), asCALL_CDECL_OBJLAST);
          LOW_ASSERT(r >= 0,
                     "Failed to register Vector4::opAddAssign");
          r = p_Engine->RegisterObjectMethod(
              "Vector4", "Vector4 opSub(const Vector4 &in) const",
              asFUNCTION(vector4_sub_generic), asCALL_GENERIC);
          LOW_ASSERT(r >= 0, "Failed to register Vector4::opSub");
          r = p_Engine->RegisterObjectMethod(
              "Vector4", "Vector4 opMul(const float) const",
              asFUNCTION(vector4_mul_generic), asCALL_GENERIC);
          LOW_ASSERT(r >= 0, "Failed to register Vector4::opMul");
          r = p_Engine->RegisterObjectMethod(
              "Vector4", "Vector4 opDiv(const float) const",
              asFUNCTION(vector4_div_generic), asCALL_GENERIC);
          LOW_ASSERT(r >= 0, "Failed to register Vector4::opDiv");
          r = p_Engine->RegisterObjectMethod(
              "Vector4", "bool opEquals(const Vector4& in) const",
              asFUNCTION(vector4_equals_generic), asCALL_GENERIC);
          LOW_ASSERT(r >= 0, "Failed to register Vector4::opEquals");
        }
        // Quat
        {
          r = p_Engine->RegisterObjectProperty(
              "Quaternion", "float x",
              asOFFSET(Low::Math::Quaternion, x));
          r = p_Engine->RegisterObjectProperty(
              "Quaternion", "float y",
              asOFFSET(Low::Math::Quaternion, y));
          r = p_Engine->RegisterObjectProperty(
              "Quaternion", "float z",
              asOFFSET(Low::Math::Quaternion, z));
          r = p_Engine->RegisterObjectProperty(
              "Quaternion", "float w",
              asOFFSET(Low::Math::Quaternion, w));

          r = p_Engine->RegisterObjectBehaviour(
              "Quaternion", asBEHAVE_CONSTRUCT, "void f()",
              asFUNCTION(quaternion_default_construct),
              asCALL_CDECL_OBJLAST);

          r = p_Engine->RegisterObjectBehaviour(
              "Quaternion", asBEHAVE_CONSTRUCT,
              "void f(float x, float y, float z, float w)",
              asFUNCTION(quaternion_init_construct),
              asCALL_CDECL_OBJLAST);

          r = p_Engine->SetDefaultNamespace("Quaternion");
          LOW_ASSERT(r >= 0, "Failed to set Quaternion namespace");

          r = p_Engine->RegisterGlobalFunction(
              "Quaternion from_direction(const Vector3 &in, "
              "const Vector3 &in)",
              asFUNCTION(quaternion_from_direction), asCALL_CDECL);
          LOW_ASSERT(r >= 0,
                     "Failed to register Quaternion::from_direction");

          r = p_Engine->RegisterGlobalFunction(
              "Quaternion slerp(const Quaternion &in, "
              "const Quaternion &in, float)",
              asFUNCTION(quaternion_slerp), asCALL_CDECL);
          LOW_ASSERT(r >= 0, "Failed to register Quaternion::slerp");

          r = p_Engine->SetDefaultNamespace("");
          LOW_ASSERT(r >= 0, "Failed to reset namespace");
        }

        r = p_Engine->SetDefaultNamespace("Math");
        LOW_ASSERT(r >= 0, "Failed to set Math namespace");

        r = p_Engine->RegisterObjectType(
            "Box2D", sizeof(Low::Math::Box2D),
            asOBJ_VALUE | asOBJ_POD |
                asGetTypeTraits<Low::Math::Box2D>());
        LOW_ASSERT(r >= 0, "Failed to register Math::Box2D");

        r = p_Engine->RegisterObjectProperty(
            "Box2D", "Vector2 center",
            asOFFSET(Low::Math::Box2D, center));
        LOW_ASSERT(r >= 0, "Failed to register Box2D::center");
        r = p_Engine->RegisterObjectProperty(
            "Box2D", "float rotationRadians",
            asOFFSET(Low::Math::Box2D, rotationRadians));
        LOW_ASSERT(r >= 0,
                   "Failed to register Box2D::rotationRadians");
        r = p_Engine->RegisterObjectProperty(
            "Box2D", "Vector2 halfExtents",
            asOFFSET(Low::Math::Box2D, halfExtents));
        LOW_ASSERT(r >= 0, "Failed to register Box2D::halfExtents");

        r = p_Engine->RegisterObjectBehaviour(
            "Box2D", asBEHAVE_CONSTRUCT, "void f()",
            asFUNCTION(box2d_default_construct),
            asCALL_CDECL_OBJLAST);
        LOW_ASSERT(r >= 0,
                   "Failed to register Box2D default constructor");
        r = p_Engine->RegisterObjectBehaviour(
            "Box2D", asBEHAVE_CONSTRUCT,
            "void f(const Vector2 &in, float, const Vector2 &in)",
            asFUNCTION(box2d_init_construct), asCALL_CDECL_OBJLAST);
        LOW_ASSERT(r >= 0,
                   "Failed to register Box2D value constructor");

        r = p_Engine->RegisterGlobalFunction(
            "bool is_in_bounding_box(const Box2D &in, "
            "const Vector2 &in)",
            asFUNCTION(box2d_is_in_bounding_box), asCALL_CDECL);
        LOW_ASSERT(r >= 0,
                   "Failed to register Math::is_in_bounding_box");

        r = p_Engine->SetDefaultNamespace("");
        LOW_ASSERT(r >= 0, "Failed to reset Math namespace");
      }
      // END REGISTER MATH
      // ------------------------------------------------------
      // BEGIN REGISTER NAME
      static void name_default_construct(Low::Util::Name *p_Memory)
      {
        new (p_Memory) Low::Util::Name();
      }

      static void name_copy_construct(const Low::Util::Name &p_Other,
                                      Low::Util::Name *p_Memory)
      {
        new (p_Memory) Low::Util::Name(p_Other);
      }

      static void
      name_from_string_construct(const std::string &p_String,
                                 Low::Util::Name *p_Memory)
      {
        new (p_Memory) Low::Util::Name(p_String.c_str());
      }

      static void name_destruct(Low::Util::Name *p_Memory)
      {
        p_Memory->~Name();
      }

      static int name_op_cmp(const Low::Util::Name &p_A,
                             const Low::Util::Name &p_B)
      {
        if (p_A == p_B) {
          return 0;
        }
        return p_A < p_B ? -1 : 1;
      }

      static std::string name_to_string(const Low::Util::Name &p_Name)
      {
        return p_Name.c_str() ? p_Name.c_str() : "";
      }

      static Low::Util::Name make_name(const std::string &p_String)
      {
        return Low::Util::Name(p_String.c_str());
      }

      static void expose_name(asIScriptEngine *p_Engine)
      {
        int r = 0;

        r = p_Engine->RegisterObjectType(
            "Name", sizeof(Low::Util::Name),
            asOBJ_VALUE | asGetTypeTraits<Low::Util::Name>());
        LOW_ASSERT(r >= 0, "Failed to register Name type");

        r = p_Engine->RegisterObjectBehaviour(
            "Name", asBEHAVE_CONSTRUCT, "void f()",
            asFUNCTION(name_default_construct), asCALL_CDECL_OBJLAST);
        LOW_ASSERT(r >= 0, "Failed to register Name default ctor");

        r = p_Engine->RegisterObjectBehaviour(
            "Name", asBEHAVE_CONSTRUCT, "void f(const Name &in)",
            asFUNCTION(name_copy_construct), asCALL_CDECL_OBJLAST);
        LOW_ASSERT(r >= 0, "Failed to register Name copy ctor");

        r = p_Engine->RegisterObjectBehaviour(
            "Name", asBEHAVE_CONSTRUCT, "void f(const string &in)",
            asFUNCTION(name_from_string_construct),
            asCALL_CDECL_OBJLAST);
        LOW_ASSERT(r >= 0, "Failed to register Name string ctor");

        r = p_Engine->RegisterObjectBehaviour(
            "Name", asBEHAVE_DESTRUCT, "void f()",
            asFUNCTION(name_destruct), asCALL_CDECL_OBJLAST);
        LOW_ASSERT(r >= 0, "Failed to register Name dtor");

        r = p_Engine->RegisterObjectMethod(
            "Name", "Name &opAssign(const Name &in)",
            asMETHODPR(Low::Util::Name, operator=,
                       (const Low::Util::Name), Low::Util::Name &),
            asCALL_THISCALL);
        LOW_ASSERT(r >= 0, "Failed to register Name assignment");

        r = p_Engine->RegisterObjectMethod(
            "Name", "bool opEquals(const Name &in) const",
            asMETHODPR(Low::Util::Name, operator==,
                       (const Low::Util::Name &) const, bool),
            asCALL_THISCALL);
        LOW_ASSERT(r >= 0, "Failed to register Name equality");

        r = p_Engine->RegisterObjectMethod(
            "Name", "bool opCmp(const Name &in) const",
            asFUNCTION(name_op_cmp), asCALL_CDECL_OBJFIRST);
        LOW_ASSERT(r >= 0, "Failed to register Name compare");

        r = p_Engine->RegisterObjectMethod(
            "Name", "bool is_valid() const",
            asMETHOD(Low::Util::Name, is_valid), asCALL_THISCALL);
        LOW_ASSERT(r >= 0, "Failed to register Name::is_valid");

        r = p_Engine->RegisterObjectMethod(
            "Name", "string to_string() const",
            asFUNCTION(name_to_string), asCALL_CDECL_OBJFIRST);
        LOW_ASSERT(r >= 0, "Failed to register Name::to_string");

        r = p_Engine->RegisterGlobalFunction(
            "Name _N(const string &in)", asFUNCTION(make_name),
            asCALL_CDECL);
        LOW_ASSERT(r >= 0, "Failed to register _N() helper");
      }
      // END REGISTER NAME
      // ------------------------------------------------------
      // BEGIN REGISTER LOGGER
      static Low::Util::String
      script_arg_to_string(asIScriptGeneric *p_Gen, asUINT p_Index,
                           asIScriptEngine *p_Engine)
      {
        int l_TypeId = p_Gen->GetArgTypeId(p_Index);
        void *l_Arg = p_Gen->GetArgAddress(p_Index);

        using namespace Low;
        using namespace Low::Util;

        if (l_TypeId == p_Engine->GetTypeIdByDecl("int")) {
          return LOW_TO_STRING(*static_cast<int *>(l_Arg));
        }
        if (l_TypeId == p_Engine->GetTypeIdByDecl("uint")) {
          return LOW_TO_STRING(*static_cast<uint32_t *>(l_Arg));
        }
        if (l_TypeId == p_Engine->GetTypeIdByDecl("uint64")) {
          return LOW_TO_STRING(*static_cast<uint64_t *>(l_Arg));
        }
        if (l_TypeId == p_Engine->GetTypeIdByDecl("float")) {
          return LOW_TO_STRING(*static_cast<float *>(l_Arg));
        }
        if (l_TypeId == p_Engine->GetTypeIdByDecl("bool")) {
          return *static_cast<bool *>(l_Arg) ? "true" : "false";
        }
        if (l_TypeId == p_Engine->GetTypeIdByDecl("string")) {
          return static_cast<std::string *>(l_Arg)->c_str();
        }

        // Engine types you expose to script:
        if (l_TypeId == p_Engine->GetTypeIdByDecl("Name")) {
          Name l_Name = *static_cast<Name *>(l_Arg);
          return l_Name.c_str();
        }
        if (l_TypeId == p_Engine->GetTypeIdByDecl("Handle")) {
          Handle l_Handle = *static_cast<Handle *>(l_Arg);
          return LOW_TO_STRING(l_Handle.get_id());
        }

        return "<unsupported>";
      }

      static Low::Util::String
      simple_format(const Low::Util::String &p_Fmt,
                    const Low::Util::List<Low::Util::String> &p_Args)
      {
        using namespace Low::Util;

        String l_Out;
        size_t l_SearchStart = 0;
        uint32_t l_ArgIndex = 0;

        while (true) {
          size_t l_Pos = p_Fmt.find("{}", l_SearchStart);
          if (l_Pos == String::npos) {
            l_Out += p_Fmt.substr(l_SearchStart);
            break;
          }

          l_Out += p_Fmt.substr(l_SearchStart, l_Pos - l_SearchStart);

          if (l_ArgIndex < p_Args.size()) {
            l_Out += p_Args[l_ArgIndex++];
          } else {
            l_Out += "{}";
          }

          l_SearchStart = l_Pos + 2;
        }

        return l_Out;
      }

      static void
      script_log_impl(asIScriptGeneric *p_Gen,
                      Low::Util::Log::LogLevel::Enum p_Level)
      {
        using namespace Low;
        using namespace Low::Util;

        auto *l_FmtStd =
            static_cast<std::string *>(p_Gen->GetArgAddress(0));
        String l_Fmt = l_FmtStd->c_str();

        List<String> l_Args;
        for (asUINT i = 1; i < p_Gen->GetArgCount(); ++i) {
          l_Args.push_back(
              script_arg_to_string(p_Gen, i, p_Gen->GetEngine()));
        }

        String l_Message = simple_format(l_Fmt, l_Args);

        Log::begin_log(p_Level, "Script")
            << l_Message << Log::LogLineEnd::LINE_END;
      }

      static void script_log_info(asIScriptGeneric *p_Gen)
      {
        script_log_impl(p_Gen, Low::Util::Log::LogLevel::INFO);
      }

      static void script_log_warn(asIScriptGeneric *p_Gen)
      {
        script_log_impl(p_Gen, Low::Util::Log::LogLevel::WARN);
      }

      static void script_log_error(asIScriptGeneric *p_Gen)
      {
        script_log_impl(p_Gen, Low::Util::Log::LogLevel::ERROR);
      }

      static void script_log_debug(asIScriptGeneric *p_Gen)
      {
        script_log_impl(p_Gen, Low::Util::Log::LogLevel::DEBUG);
      }

      static void expose_logger(asIScriptEngine *p_Engine)
      {
        p_Engine->SetDefaultNamespace("Log");
        int r = p_Engine->RegisterGlobalFunction(
            "void info(const string &in fmt, const ?&in ...)",
            asFUNCTION(script_log_info), asCALL_GENERIC);

        r = p_Engine->RegisterGlobalFunction(
            "void warn(const string &in fmt, const ?&in ...)",
            asFUNCTION(script_log_warn), asCALL_GENERIC);

        r = p_Engine->RegisterGlobalFunction(
            "void error(const string &in fmt, const ?&in ...)",
            asFUNCTION(script_log_error), asCALL_GENERIC);

        r = p_Engine->RegisterGlobalFunction(
            "void debug(const string &in fmt, const ?&in ...)",
            asFUNCTION(script_log_debug), asCALL_GENERIC);
        p_Engine->SetDefaultNamespace("");
      }
      // END REGISTER LOGGER
      // BEGIN REGISTER INTERFACES
      // END REGISTER INTERFACES

      static void register_base_types(asIScriptEngine *p_Engine)
      {
        RegisterStdString(p_Engine);
        RegisterScriptArray(p_Engine, true);
      }

      void expose(asIScriptEngine *p_Engine)
      {
        register_base_types(p_Engine);
        expose_math(p_Engine);
        expose_name(p_Engine);
        expose_logger(p_Engine);
        expose_handle(p_Engine);
        expose_variant(p_Engine);
        expose_delegate(p_Engine);
        expose_physics(p_Engine);
        expose_runtime(p_Engine);
        expose_input(p_Engine);
      }

      void expose_late(asIScriptEngine *p_Engine)
      {
        expose_physics_late(p_Engine);
      }

      void register_interfaces(asIScriptEngine *p_Engine)
      {
      }
    } // namespace Scripting
  }   // namespace Core
} // namespace Low
