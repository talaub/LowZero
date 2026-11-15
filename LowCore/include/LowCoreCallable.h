#pragma once

#include "LowCoreApi.h"

#include "LowUtilContainers.h"
#include "LowUtilVariant.h"
#include "LowUtilAssert.h"

#include "LowCoreDelegateSignature.h"
#include "LowCoreScriptFunction.h"
#include "LowCoreScripting.h"

#include <type_traits>
#include <utility>
#include <variant>

namespace Low {
  namespace Core {

    struct LOW_CORE_API NativeCallable
    {
      Util::Function<void(const Util::List<Util::Variant> &)>
          m_Function;

      NativeCallable() = default;
      NativeCallable(
          Util::Function<void(const Util::List<Util::Variant> &)>
              p_Function)
          : m_Function(p_Function)
      {
      }

      bool is_bound() const;
      void invoke(const Util::List<Util::Variant> &p_Args) const;

      template <typename... TArgs>
      void invoke(TArgs &&...p_Args) const
      {
        const Util::List<Util::Variant> l_Args{
            Util::Variant(std::forward<TArgs>(p_Args))...};
        invoke(l_Args);
      }

      template <typename T>
      static T unpack_arg(const Util::Variant &p_Variant)
      {
        if constexpr (std::is_same_v<T, Util::String>) {
          return p_Variant.as_string();
        } else if constexpr (std::is_base_of_v<Util::Handle, T>) {
          return T(static_cast<Util::Handle>(p_Variant));
        } else if constexpr (std::is_enum_v<T>) {
          return static_cast<T>(static_cast<int32_t>(p_Variant));
        } else if constexpr (Detail::HasStructTraits<T>) {
          return p_Variant.as_struct<T>();
        } else {
          return static_cast<T>(p_Variant);
        }
      }

      template <typename... TArgs, size_t... TIndices>
      static void
      call_unpacked(const Util::Function<void(TArgs...)> &p_Function,
                    const Util::List<Util::Variant> &p_Args,
                    std::index_sequence<TIndices...>)
      {
        p_Function(
            unpack_arg<std::decay_t<TArgs>>(p_Args[TIndices])...);
      }

      // Unbound: args supplied at invoke() time.
      template <typename... TArgs>
      static NativeCallable
      bind(Util::Function<void(TArgs...)> p_Function)
      {
        return NativeCallable(
            [p_Function](const Util::List<Util::Variant> &p_Args) {
              _LOW_ASSERT(p_Args.size() == sizeof...(TArgs));
              call_unpacked(p_Function, p_Args,
                            std::index_sequence_for<TArgs...>{});
            });
      }

      // Curried: args baked in now, invoke() later takes none.
      template <typename... TArgs>
      static NativeCallable
      bind(Util::Function<void(TArgs...)> p_Function, TArgs... p_Args)
      {
        Util::List<Util::Variant> l_BoundArgs{
            Util::Variant(p_Args)...};
        return NativeCallable(
            [p_Function, l_BoundArgs](
                const Util::List<Util::Variant> &p_InvokeArgs) {
              _LOW_ASSERT(p_InvokeArgs.empty());
              call_unpacked(p_Function, l_BoundArgs,
                            std::index_sequence_for<TArgs...>{});
            });
      }

      // Plain function-pointer overloads so callers don't have to
      // spell out Util::Function<...> at the call site.
      template <typename... TArgs>
      static NativeCallable bind(void (*p_Function)(TArgs...))
      {
        return bind(Util::Function<void(TArgs...)>(p_Function));
      }

      template <typename... TArgs>
      static NativeCallable bind(void (*p_Function)(TArgs...),
                                 TArgs... p_Args)
      {
        return bind(Util::Function<void(TArgs...)>(p_Function),
                    p_Args...);
      }
    };

    struct LOW_CORE_API ScriptCallable
    {
      ScriptFunction m_Function;

      bool is_bound() const
      {
        return m_Function.is_alive();
      }

      void invoke(const Util::List<Util::Variant> &p_Args) const;

      void invoke() const
      {
        const Util::List<Util::Variant> l_Args;
        invoke(l_Args);
      }

      template <typename... TArgs>
        requires(sizeof...(TArgs) > 0)
      void invoke(TArgs &&...p_Args) const
      {
        const Util::String l_Declaration = m_Function.get_declaration();
        Scripting::call_function(m_Function.get_module(),
                                 l_Declaration.c_str(),
                                 std::forward<TArgs>(p_Args)...);
      }

      static ScriptCallable bind(ScriptFunction p_Function)
      {
        ScriptCallable l_Callable;
        l_Callable.m_Function = p_Function;
        return l_Callable;
      }
    };

    struct LOW_CORE_API InstanceScriptCallable
    {
      Scripting::ClassInstance m_Instance;
      Util::Name m_MethodName;

      bool is_bound() const
      {
        return m_Instance.is_alive();
      }

      void invoke() const
      {
        const Util::List<Util::Variant> l_Args;
        invoke(l_Args);
      }

      void invoke(const Util::List<Util::Variant> &p_Args) const;

      template <typename... TArgs>
        requires(sizeof...(TArgs) > 0)
      void invoke(TArgs &&...p_Args) const
      {
        const Util::List<Util::Variant> l_Args{
            Util::Variant(std::forward<TArgs>(p_Args))...};
        invoke(l_Args);
      }

      static InstanceScriptCallable
      bind(Scripting::ClassInstance p_Instance,
           Util::Name p_MethodName)
      {
        InstanceScriptCallable l_Callable;
        l_Callable.m_Instance = p_Instance;
        l_Callable.m_MethodName = p_MethodName;
        return l_Callable;
      }
    };

    struct LOW_CORE_API Delegate
    {
      DelegateSignature m_Signature;
      std::variant<NativeCallable, ScriptCallable,
                   InstanceScriptCallable>
          m_Internal;

      Delegate() = default;
      explicit Delegate(DelegateSignature p_Signature)
          : m_Signature(p_Signature)
      {
      }

      // Unbound delegate that only accepts targets of this shape
      template <typename TSignature> static Delegate of()
      {
        return Delegate(DelegateSignature::of<TSignature>());
      }

      bool is_bound() const;

      template <typename... TArgs>
      bool bind_native(Util::Function<void(TArgs...)> p_Function)
      {
        const DelegateSignature l_Signature =
            DelegateSignature::of<void(TArgs...)>();

        LOW_EXPECT_RETURN_FALSE(
            m_Signature.is_compatible_with(l_Signature),
            "Cannot bind native function with signature "
                << l_Signature.to_string().c_str()
                << " to a delegate expecting "
                << m_Signature.to_string().c_str() << ".");

        m_Internal = NativeCallable::bind(p_Function);
        return true;
      }

      bool bind_function(ScriptFunction p_Function);
      bool bind_method(Scripting::ClassInstance p_Instance,
                       Util::Name p_MethodName);

      void unbind()
      {
        m_Internal = NativeCallable();
      }

      void invoke(const Util::List<Util::Variant> &p_Args) const;

      template <typename... TArgs>
      void invoke(TArgs &&...p_Args) const
      {
        if (!is_bound()) {
          return;
        }

        _LOW_ASSERT(sizeof...(TArgs) == m_Signature.parameters.size());

        std::visit(
            [&](const auto &p_Callable) {
              p_Callable.invoke(std::forward<TArgs>(p_Args)...);
            },
            m_Internal);
      }

      template <typename... TArgs>
      void operator()(TArgs &&...p_Args) const
      {
        invoke(std::forward<TArgs>(p_Args)...);
      }
    };

  } // namespace Core
} // namespace Low
