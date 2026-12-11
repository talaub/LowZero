#include "LowCoreScriptingClasses.h"
#include "LowCoreScriptClass.h"
#include "LowCoreScripting.h"
#include "LowUtilLogger.h"
#include "LowUtilString.h"
#include "LowUtilYaml.h"
#include "angelscript.h"

#include "LowUtilAssert.h"
#include "LowCoreUiController.h"

namespace Low {
  namespace Core {
    namespace UiControllerScripting {
      void register_ui_controller(asIScriptEngine *p_Engine)
      {
        int r = 0;

        r = p_Engine->RegisterInterface("UiController");
        LOW_ASSERT(r >= 0,
                   "Failed to register interface UiController");

        r = p_Engine->RegisterInterfaceMethod(
            "UiController", "void on_click(UI::Element p_Element)");
        LOW_ASSERT(r >= 0,
                   "Failed to register UiController::on_click");
      }

      void handle_class(ScriptClass p_Class, asITypeInfo *p_Type)
      {
        UI::Controller l_Controller =
            UI::Controller::find_by_scriptclass(p_Class);

        if (!l_Controller.is_alive()) {
          l_Controller = UI::Controller::make_script(
              p_Class.get_name(), p_Class);
        }

        for (const auto &[i_Name, i_Field] : p_Class.get_members()) {
          if (i_Field.has_annotation("GameplaySystem")) {
            Util::String i_TypeString = i_Field.type_string;

            if (Util::StringHelper::ends_with(i_TypeString, "@")) {
              i_TypeString.pop_back();
            }

            l_Controller.get_bound_gameplay_systems()[i_Field.name] =
                LOW_NAME(i_TypeString.c_str());
          }
        }
      }

      void initialize()
      {
        Scripting::ClassInterfaceDefinition l_Definition;
        l_Definition.interface_name = N(UiController);
        l_Definition.register_types = &register_ui_controller;
        l_Definition.class_handler = &handle_class;

        Scripting::register_class_interface_definition(l_Definition);
      }
    } // namespace UiControllerScripting
  }   // namespace Core
} // namespace Low
