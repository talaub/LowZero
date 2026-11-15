#include "LowCoreCallable.h"

#include "LowUtilAssert.h"

#include <angelscript.h>

namespace Low {
  namespace Core {

    bool NativeCallable::is_bound() const
    {
      return (bool)m_Function;
    }

    void NativeCallable::invoke(
        const Util::List<Util::Variant> &p_Args) const
    {
      _LOW_ASSERT(is_bound());
      m_Function(p_Args);
    }

    void ScriptCallable::invoke(
        const Util::List<Util::Variant> &p_Args) const
    {
      if (!is_bound()) {
        return;
      }

      asIScriptFunction *l_Function =
          (asIScriptFunction *)m_Function.get_ptr();
      if (!l_Function) {
        return;
      }

      asIScriptEngine *l_Engine = Scripting::get_engine();
      asIScriptContext *l_Context = l_Engine->RequestContext();
      if (!l_Context) {
        return;
      }

      if (l_Context->Prepare(l_Function) < 0) {
        l_Engine->ReturnContext(l_Context);
        return;
      }

      bool l_ArgsSet = true;
      for (u32 i = 0; i < p_Args.size(); ++i) {
        if (!Scripting::set_variant_arg(l_Context, i, p_Args[i])) {
          l_ArgsSet = false;
          break;
        }
      }

      LOW_EXPECT(l_ArgsSet)
          << "Failed to pass arguments to delegate target function '"
          << m_Function.get_name().c_str() << "'.";
      if (!l_ArgsSet) {
        l_Engine->ReturnContext(l_Context);
        return;
      }

      const int l_Result = l_Context->Execute();
      l_Engine->ReturnContext(l_Context);

      LOW_EXPECT(l_Result == asEXECUTION_FINISHED)
          << "Failed to invoke delegate target function '"
          << m_Function.get_name().c_str() << "'.";
    }

    void InstanceScriptCallable::invoke(
        const Util::List<Util::Variant> &p_Args) const
    {
      Scripting::ClassInstance l_Instance = m_Instance;
      if (!l_Instance.is_alive()) {
        return;
      }

      const bool l_Success =
          l_Instance.call_method_by_name(m_MethodName, p_Args);
      LOW_EXPECT(l_Success)
          << "Failed to invoke delegate target method '"
          << m_MethodName.c_str() << "'.";
    }

    bool Delegate::is_bound() const
    {
      return std::visit(
          [](const auto &p_Callable) { return p_Callable.is_bound(); },
          m_Internal);
    }

    void Delegate::invoke(const Util::List<Util::Variant> &p_Args) const
    {
      if (!is_bound()) {
        return;
      }

      LOW_ASSERT(p_Args.size() == m_Signature.parameters.size(),
                 "Delegate invoked with a different argument count "
                 "than its signature.");

      std::visit(
          [&p_Args](const auto &p_Callable) {
            p_Callable.invoke(p_Args);
          },
          m_Internal);
    }

    bool Delegate::bind_function(ScriptFunction p_Function)
    {
      LOW_EXPECT_RETURN_FALSE(
          p_Function.is_alive(),
          "Cannot bind a script function that is not alive.");

      asIScriptFunction *l_AsFunction =
          (asIScriptFunction *)p_Function.get_ptr();
      LOW_EXPECT_RETURN_FALSE(
          l_AsFunction != nullptr,
          "Script function '" << p_Function.get_name().c_str()
                              << "' has no compiled function.");

      const DelegateSignature l_Signature =
          Scripting::delegate_signature_from_function(l_AsFunction);

      LOW_EXPECT_RETURN_FALSE(
          m_Signature.is_compatible_with(l_Signature),
          "Cannot bind script function '"
              << p_Function.get_name().c_str() << "' with signature "
              << l_Signature.to_string().c_str()
              << " to a delegate expecting "
              << m_Signature.to_string().c_str() << ".");

      m_Internal = ScriptCallable::bind(p_Function);
      return true;
    }

    bool Delegate::bind_method(Scripting::ClassInstance p_Instance,
                               Util::Name p_MethodName)
    {
      LOW_EXPECT_RETURN_FALSE(p_Instance.is_alive(),
                              "Cannot bind method '"
                                  << p_MethodName.c_str()
                                  << "' on a dead script instance.");

      DelegateSignature l_Signature;
      LOW_EXPECT_RETURN_FALSE(
          p_Instance.get_method_signature(p_MethodName, l_Signature),
          "Script class has no method '" << p_MethodName.c_str()
                                         << "'.");

      LOW_EXPECT_RETURN_FALSE(
          m_Signature.is_compatible_with(l_Signature),
          "Cannot bind script method '" << p_MethodName.c_str()
                                        << "' with signature "
                                        << l_Signature.to_string().c_str()
                                        << " to a delegate expecting "
                                        << m_Signature.to_string().c_str()
                                        << ".");

      m_Internal = InstanceScriptCallable::bind(p_Instance, p_MethodName);
      return true;
    }

  } // namespace Core
} // namespace Low
