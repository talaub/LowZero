"use strict";

const path = require("path");
const db = require("./db");

const g_TypeKindToPropertyType = {
  [db.TypeKind.FLOAT]: "FLOAT",
  [db.TypeKind.BOOL]: "BOOL",
  [db.TypeKind.INT]: "INT",
  [db.TypeKind.UINT8]: "UINT8",
  [db.TypeKind.UINT16]: "UINT16",
  [db.TypeKind.UINT32]: "UINT32",
  [db.TypeKind.UINT64]: "UINT64",
  [db.TypeKind.NAME]: "NAME",
  [db.TypeKind.STRING]: "STRING",
  [db.TypeKind.HANDLE]: "HANDLE",
  [db.TypeKind.VECTOR2]: "VECTOR2",
  [db.TypeKind.VECTOR3]: "VECTOR3",
  [db.TypeKind.VECTOR4]: "VECTOR4",
  [db.TypeKind.QUATERNION]: "QUATERNION",
  [db.TypeKind.ENUM]: "ENUM",
  [db.TypeKind.STRUCT]: "STRUCT",
  [db.TypeKind.STRUCT_VARIANT]: "STRUCT_VARIANT",
  [db.TypeKind.UNKNOWN]: "UNKNOWN",
};

// Maps a raw C++ type string to Low::Core::Scripting::TypeKind
const g_TypeKindMap = [
  { kinds: ["void"], kind: "Void" },
  { kinds: ["bool"], kind: "Bool" },
  { kinds: ["int", "int32_t"], kind: "Int32" },
  { kinds: ["uint8_t", "u8"], kind: "UInt32" },
  { kinds: ["uint16_t", "u16"], kind: "UInt32" },
  { kinds: ["uint32_t", "u32", "unsigned int"], kind: "UInt32" },
  { kinds: ["uint64_t", "u64"], kind: "UInt64" },
  { kinds: ["float"], kind: "Float" },
  { kinds: ["Low::Util::String", "Util::String", "String"], kind: "String" },
  { kinds: ["Low::Util::Name", "Util::Name", "Name"], kind: "Name" },
];

function get_type_kind(p_Type) {
  const l_Clean = p_Type
    .replace(/\s*[*&]+\s*$/, "")
    .replace(/^const\s+/, "")
    .trim();
  for (const i_Entry of g_TypeKindMap) {
    if (i_Entry.kinds.includes(l_Clean)) return i_Entry.kind;
  }

  const l_Resolved = db.resolve_type(p_Type);
  if (l_Resolved.kind === db.TypeKind.ENUM) return "Enum";
  if (l_Resolved.kind === db.TypeKind.STRUCT) return "Struct";
  if (l_Resolved.kind === db.TypeKind.HANDLE) return "Handle";

  return "Handle";
}

function get_pointer_level(p_Type) {
  return (p_Type.match(/\*/g) || []).length;
}

function clean_type(p_Type) {
  return p_Type
    .replace(/\s*[*&]+\s*$/, "")
    .replace(/^const\s+/, "")
    .trim();
}

function is_string_type(p_Type) {
  const l_Clean = clean_type(p_Type);
  return ["Low::Util::String", "Util::String", "String"].includes(l_Clean);
}

function is_list_type(p_Type) {
  const l_Clean = clean_type(p_Type);
  return /^(Low::)?Util::List\s*</.test(l_Clean) || /^List\s*</.test(l_Clean);
}

function get_list_element_type(p_Type) {
  const l_Clean = clean_type(p_Type);
  const l_Match = l_Clean.match(/^(?:(?:Low::)?Util::)?List\s*<([\s\S]+)>$/);
  return l_Match ? l_Match[1].trim() : "";
}

function get_enum_mask_element_type(p_Type) {
  const l_Clean = clean_type(p_Type);
  const l_Match = l_Clean.match(/^(?:(?:Low::)?Util::)?EnumMask\s*<([\s\S]+)>$/);
  return l_Match ? l_Match[1].trim() : "";
}

function get_list_element_as_type(p_Type) {
  const l_ElementType = get_list_element_type(p_Type);
  return get_script_base_type(l_ElementType);
}

function get_list_as_type(p_Type) {
  const l_ElementAsType = get_list_element_as_type(p_Type);
  return l_ElementAsType ? `array<${l_ElementAsType}>` : "";
}

function is_const(p_Type) {
  return p_Type.startsWith("const ");
}

function is_reference(p_Type) {
  return p_Type.trimEnd().endsWith("&");
}

function is_pointer(p_Type) {
  return p_Type.includes("*");
}

function get_param_direction_override(p_Param) {
  const l_Args = p_Param.param_args || {};
  if (l_Args.in === true) return "in";
  if (l_Args.out === true) return "out";
  if (l_Args.inout === true) return "inout";
  if (l_Args.value === true) return "value";
  return "";
}

function infer_param_direction(p_Param) {
  const l_Override = get_param_direction_override(p_Param);
  if (l_Override) return l_Override;
  if (
    is_const(p_Param.type) &&
    (is_reference(p_Param.type) || is_pointer(p_Param.type))
  )
    return "in";
  if (is_reference(p_Param.type) || is_pointer(p_Param.type)) return "inout";
  return "";
}

function get_script_base_type(p_Type) {
  const l_AsType = db.get_as_type_string(p_Type);
  if (l_AsType) return l_AsType;

  const l_Clean = clean_type(p_Type);
  const l_Fallback = {
    void: "void",
    bool: "bool",
    int: "int",
    int32_t: "int",
    uint8_t: "u8",
    u8: "u8",
    uint16_t: "u16",
    u16: "u16",
    uint32_t: "u32",
    u32: "u32",
    "unsigned int": "u32",
    uint64_t: "u64",
    u64: "u64",
    float: "float",
  };

  return l_Fallback[l_Clean] || "";
}

function wrapper_name(p_ModuleName, p_Fn, p_Index) {
  return `LowLens_${p_ModuleName}_${p_Fn.name}_${p_Index}`;
}

function qualified_wrapper_name(p_Fn) {
  return p_Fn.namespace
    ? `${p_Fn.namespace}::${p_Fn.wrapper_name}`
    : p_Fn.wrapper_name;
}

function native_function_pointer(p_Fn) {
  const l_FullName = p_Fn.namespace
    ? `${p_Fn.namespace}::${p_Fn.name}`
    : p_Fn.name;
  const l_Params = p_Fn.params.map((i_Param) => i_Param.type).join(", ");
  return `static_cast<${p_Fn.return_type} (*)(${l_Params})>(&${l_FullName})`;
}

function generate_function_pointer(p_Fn) {
  let t = "";
  // Resolve types in the declaration's namespace, including relative names
  // such as Util::Variant. Select the overload before erasing its type.
  if (p_Fn.namespace) t += `namespace ${p_Fn.namespace} {\n`;
  t += `static constexpr auto ${p_Fn.pointer_name} = ${native_function_pointer(p_Fn)};\n`;
  if (p_Fn.namespace) t += `} // namespace ${p_Fn.namespace}\n`;
  return t;
}

function needs_function_wrapper(p_Fn) {
  if (is_list_type(p_Fn.return_type)) {
    return true;
  }

  if (is_string_type(p_Fn.return_type)) {
    return true;
  }

  for (const i_Param of p_Fn.params) {
    if (is_list_type(i_Param.type)) {
      return true;
    }

    if (is_string_type(i_Param.type)) {
      return true;
    }

    const l_Direction = infer_param_direction(i_Param);
    if (
      l_Direction === "value" &&
      (is_pointer(i_Param.type) || is_reference(i_Param.type))
    ) {
      return true;
    }
  }

  return false;
}

function needs_script_array_include(p_Functions, p_Structs) {
  for (const i_Fn of p_Functions) {
    if (is_list_type(i_Fn.return_type)) {
      return true;
    }

    for (const i_Param of i_Fn.params) {
      if (is_list_type(i_Param.type)) {
        return true;
      }
    }
  }

  for (const i_Struct of p_Structs) {
    if (!i_Struct.scripting) continue;

    for (const i_Field of i_Struct.fields) {
      if (is_list_type(i_Field.type)) {
        return true;
      }
    }
  }

  return false;
}

function full_enum_type(p_Enum) {
  return p_Enum.namespace ? `${p_Enum.namespace}::${p_Enum.name}` : p_Enum.name;
}

function helper_namespace(p_Enum) {
  return `${full_enum_type(p_Enum)}Enum`;
}

// ---------------------------------------------------------------------------
// Function registration
// ---------------------------------------------------------------------------

function generate_type_info(
  p_VarName,
  p_Type,
  p_Indent,
  p_EmitPointerLevel = true,
  p_IsReturn = false,
) {
  const l_I = "  ".repeat(p_Indent);
  const l_Resolved = db.resolve_type(p_Type);
  let t = "";
  const l_IsList = is_list_type(p_Type);
  const l_ElementType = l_IsList ? get_list_element_type(p_Type) : "";
  const l_TypeForKind = l_IsList ? l_ElementType : p_Type;
  t += `${l_I}${p_VarName}.kind = Low::Core::Scripting::TypeKind::${get_type_kind(l_TypeForKind)};\n`;
  const l_AsType = l_IsList
    ? get_script_base_type(l_ElementType)
    : get_script_base_type(p_Type);
  if (l_AsType) t += `${l_I}${p_VarName}.as_type = "${l_AsType}";\n`;
  const l_ResolvedForReference = l_IsList
    ? db.resolve_type(l_ElementType)
    : l_Resolved;
  if (l_ResolvedForReference.entry) {
    t += `${l_I}${p_VarName}.referenced_type = Low::Util::TypeIdentifier(N(${l_ResolvedForReference.entry.module}), N(${l_ResolvedForReference.entry.name}));\n`;
  }
  if (l_IsList) {
    t += `${l_I}${p_VarName}.container = Low::Core::Scripting::TypeContainer::List;\n`;
    if (p_IsReturn) {
      t += `${l_I}${p_VarName}.pointer_level = 1;\n`;
    }
  }
  const l_PtrLevel = get_pointer_level(p_Type);
  if (!l_IsList && p_EmitPointerLevel && l_PtrLevel > 0)
    t += `${l_I}${p_VarName}.pointer_level = ${l_PtrLevel};\n`;
  if (
    is_const(p_Type) &&
    (is_reference(p_Type) || is_pointer(p_Type) || l_IsList)
  ) {
    t += `${l_I}${p_VarName}.constant = true;\n`;
  }
  if (!l_IsList && is_reference(p_Type))
    t += `${l_I}${p_VarName}.reference = true;\n`;
  return t;
}

function generate_parameter_type_info(p_VarName, p_Param, p_Indent) {
  const l_I = "  ".repeat(p_Indent);
  const l_Direction = infer_param_direction(p_Param);
  let t = generate_type_info(
    p_VarName,
    p_Param.type,
    p_Indent,
    !is_pointer(p_Param.type),
  );

  if (is_pointer(p_Param.type) || is_list_type(p_Param.type)) {
    t += `${l_I}${p_VarName}.reference = true;\n`;
  }

  if (l_Direction === "value") {
    t += `${l_I}${p_VarName}.reference = false;\n`;
  } else if (l_Direction) {
    const l_DirectionEnum = {
      in: "In",
      out: "Out",
      inout: "InOut",
    }[l_Direction];
    t += `${l_I}${p_VarName}.direction = Low::Core::Scripting::ParameterDirection::${l_DirectionEnum};\n`;
  }

  return t;
}

function generate_function_registration(p_Fn) {
  const l_FunctionPtr = p_Fn.wrapper_name
    ? `&${qualified_wrapper_name(p_Fn)}`
    : p_Fn.namespace
      ? `${p_Fn.namespace}::${p_Fn.pointer_name}`
      : p_Fn.pointer_name;

  let t = "";
  t += `  {\n`;
  t += `    Low::Core::Scripting::FunctionInfo l_FunctionInfo;\n`;
  t += `    l_FunctionInfo.name = N(${p_Fn.name});\n`;
  t += `    l_FunctionInfo.bind_name = N(${p_Fn.bind_name});\n`;
  t += `    l_FunctionInfo.bind_namespace = "${p_Fn.bind_namespace}";\n`;
  t += `    l_FunctionInfo.is_property = ${p_Fn.is_property};\n`;
  t += `    l_FunctionInfo.ptr = (void*)${l_FunctionPtr};\n`;
  t += `\n`;
  t += generate_type_info(
    "l_FunctionInfo.return_type",
    p_Fn.return_type,
    2,
    true,
    true,
  );

  for (const i_Param of p_Fn.params) {
    t += `\n`;
    t += `    {\n`;
    t += `      Low::Core::Scripting::FunctionParameterInfo l_Param;\n`;
    t += `      l_Param.name = N(${i_Param.bind_name || i_Param.name});\n`;
    t += generate_parameter_type_info("l_Param.type", i_Param, 3);
    t += `      l_FunctionInfo.parameters.push_back(l_Param);\n`;
    t += `    }\n`;
  }

  t += generate_visual_script_info(
    p_Fn.macro_args.vs,
    "l_FunctionInfo.visual_script_info",
  );

  t += `\n`;
  t += `    Low::Core::Scripting::register_function(l_FunctionInfo);\n`;
  t += `  }\n`;
  return t;
}

// Emits the `<p_VarName>.exposed/title/category/color/icon_name` assignments
// from a parsed `vs = (title = "...", category = "...", icon = "...")` macro arg block.
// Shared by LOW_FUNCTION, LOW_ENUM and LOW_STRUCT registration.
function generate_visual_script_info(p_Vs, p_VarName) {
  if (!p_Vs) return "";

  let t = "";
  t += `\n`;
  t += `    ${p_VarName}.exposed = true;\n`;
  if (typeof p_Vs === "object") {
    if (typeof p_Vs.title === "string" && p_Vs.title) {
      t += `    ${p_VarName}.title = ${JSON.stringify(p_Vs.title)};\n`;
    }
    if (p_Vs.icon) {
      t += `    ${p_VarName}.icon_name = N(${p_Vs.icon});\n`;
    }
    if (p_Vs.category) {
      t += `    ${p_VarName}.category = N(${p_Vs.category});\n`;
    }
    if (Array.isArray(p_Vs.color) && p_Vs.color.length === 3) {
      const [r, g, b] = p_Vs.color;
      t += `    ${p_VarName}.color = {${r}f, ${g}f, ${b}f};\n`;
    }
  }
  return t;
}

function wrapper_param_type(p_Param) {
  const l_Direction = infer_param_direction(p_Param);
  const l_BaseType = clean_type(p_Param.type);

  if (is_list_type(p_Param.type)) {
    if (
      l_Direction === "value" ||
      (!is_reference(p_Param.type) && !is_pointer(p_Param.type))
    ) {
      return "const CScriptArray &";
    }
    if (is_const(p_Param.type)) {
      return "const CScriptArray &";
    }
    return "CScriptArray &";
  }

  if (is_string_type(p_Param.type)) {
    if (
      l_Direction === "value" ||
      (!is_reference(p_Param.type) && !is_pointer(p_Param.type))
    ) {
      return "std::string";
    }
    if (is_const(p_Param.type)) {
      return "const std::string &";
    }
    return "std::string &";
  }

  if (l_Direction === "value") {
    return l_BaseType;
  }

  return p_Param.type;
}

function wrapper_call_arg(p_Param) {
  const l_Direction = infer_param_direction(p_Param);
  const l_Name = p_Param.name;

  if (is_string_type(p_Param.type)) {
    if (l_Direction === "out") return l_Name;
    if (l_Direction === "inout") return `Low::Util::String(${l_Name}.c_str())`;
    return `Low::Util::String(${l_Name}.c_str())`;
  }

  if (l_Direction === "value") {
    if (is_pointer(p_Param.type)) return `&${l_Name}`;
    if (is_reference(p_Param.type)) return l_Name;
  }

  return l_Name;
}

function string_wrapper_local_name(p_Param) {
  return `l_${p_Param.name}_String`;
}

function list_wrapper_local_name(p_Param) {
  return `l_${p_Param.name}_List`;
}

function generate_list_to_array(p_ListExpr, p_Type, p_ArrayVar, p_Indent) {
  const l_I = "  ".repeat(p_Indent);
  const l_ElementType = get_list_element_type(p_Type);
  const l_ElementAsType = get_list_element_as_type(p_Type);
  const l_ArrayType = get_list_as_type(p_Type);
  let t = "";
  t += `${l_I}asITypeInfo *${p_ArrayVar}_Type = Low::Core::Scripting::get_engine()->GetTypeInfoByDecl("${l_ArrayType}");\n`;
  t += `${l_I}LOW_ASSERT(${p_ArrayVar}_Type, "Could not find AngelScript array type.");\n`;
  t += `${l_I}CScriptArray *${p_ArrayVar} = CScriptArray::Create(${p_ArrayVar}_Type, static_cast<asUINT>(${p_ListExpr}.size()));\n`;
  t += `${l_I}for (asUINT i = 0; i < ${p_ArrayVar}->GetSize(); ++i) {\n`;
  if (is_string_type(l_ElementType)) {
    t += `${l_I}  std::string l_Value(${p_ListExpr}[i].c_str());\n`;
  } else {
    t += `${l_I}  ${l_ElementType} l_Value = ${p_ListExpr}[i];\n`;
  }
  t += `${l_I}  ${p_ArrayVar}->SetValue(i, &l_Value);\n`;
  t += `${l_I}}\n`;
  return t;
}

function generate_array_to_list(p_ArrayExpr, p_Type, p_ListVar, p_Indent) {
  const l_I = "  ".repeat(p_Indent);
  const l_ElementType = get_list_element_type(p_Type);
  let t = "";
  t += `${l_I}${clean_type(p_Type)} ${p_ListVar};\n`;
  t += `${l_I}${p_ListVar}.reserve(${p_ArrayExpr}.GetSize());\n`;
  t += `${l_I}for (asUINT i = 0; i < ${p_ArrayExpr}.GetSize(); ++i) {\n`;
  if (is_string_type(l_ElementType)) {
    t += `${l_I}  const std::string &l_Value = *static_cast<const std::string *>(${p_ArrayExpr}.At(i));\n`;
    t += `${l_I}  ${p_ListVar}.push_back(Low::Util::String(l_Value.c_str()));\n`;
  } else {
    t += `${l_I}  ${p_ListVar}.push_back(*static_cast<const ${l_ElementType} *>(${p_ArrayExpr}.At(i)));\n`;
  }
  t += `${l_I}}\n`;
  return t;
}

function wrapper_pre_call(p_Param) {
  if (is_list_type(p_Param.type)) {
    const l_Direction = infer_param_direction(p_Param);
    if (l_Direction === "out") {
      return `  ${clean_type(p_Param.type)} ${list_wrapper_local_name(p_Param)};\n`;
    }
    return generate_array_to_list(
      p_Param.name,
      p_Param.type,
      list_wrapper_local_name(p_Param),
      1,
    );
  }

  if (!is_string_type(p_Param.type)) return "";

  const l_Direction = infer_param_direction(p_Param);
  const l_Local = string_wrapper_local_name(p_Param);

  if (l_Direction === "out") {
    return `  Low::Util::String ${l_Local};\n`;
  }

  return `  Low::Util::String ${l_Local}(${p_Param.name}.c_str());\n`;
}

function wrapper_post_call(p_Param) {
  if (is_list_type(p_Param.type)) {
    const l_Direction = infer_param_direction(p_Param);
    if (l_Direction !== "out" && l_Direction !== "inout") return "";

    const l_ArrayVar = `l_${p_Param.name}_Array`;
    let t = generate_list_to_array(
      list_wrapper_local_name(p_Param),
      p_Param.type,
      l_ArrayVar,
      1,
    );
    t += `  ${p_Param.name} = *${l_ArrayVar};\n`;
    t += `  ${l_ArrayVar}->Release();\n`;
    return t;
  }

  if (!is_string_type(p_Param.type)) return "";

  const l_Direction = infer_param_direction(p_Param);
  if (l_Direction !== "out" && l_Direction !== "inout") return "";

  const l_Local = string_wrapper_local_name(p_Param);
  return `  ${p_Param.name} = std::string(${l_Local}.c_str());\n`;
}

function wrapper_call_arg_with_conversions(p_Param) {
  if (is_list_type(p_Param.type)) {
    const l_Local = list_wrapper_local_name(p_Param);
    if (is_pointer(p_Param.type)) {
      return `&${l_Local}`;
    }
    return l_Local;
  }

  if (!is_string_type(p_Param.type)) {
    return wrapper_call_arg(p_Param);
  }

  const l_Direction = infer_param_direction(p_Param);
  const l_Local = string_wrapper_local_name(p_Param);

  if (is_pointer(p_Param.type)) {
    return `&${l_Local}`;
  }

  if (is_reference(p_Param.type)) {
    return l_Local;
  }

  if (l_Direction === "value") {
    return `Low::Util::String(${p_Param.name}.c_str())`;
  }

  return `Low::Util::String(${p_Param.name}.c_str())`;
}

function generate_function_wrapper(p_Fn) {
  const l_FullName = `(${native_function_pointer(p_Fn)})`;
  const l_ReturnType = is_list_type(p_Fn.return_type)
    ? "CScriptArray *"
    : is_string_type(p_Fn.return_type)
      ? "std::string"
      : p_Fn.return_type;
  const l_Params = p_Fn.params
    .map((i_Param) => `${wrapper_param_type(i_Param)} ${i_Param.name}`)
    .join(", ");
  const l_CallArgs = p_Fn.params
    .map(wrapper_call_arg_with_conversions)
    .join(", ");

  let t = "";
  if (p_Fn.namespace) t += `namespace ${p_Fn.namespace} {\n`;
  t += `static ${l_ReturnType} ${p_Fn.wrapper_name}(${l_Params})\n`;
  t += `{\n`;
  for (const i_Param of p_Fn.params) {
    t += wrapper_pre_call(i_Param);
  }

  if (p_Fn.return_type.trim() === "void") {
    t += `  ${l_FullName}(${l_CallArgs});\n`;
    for (const i_Param of p_Fn.params) {
      t += wrapper_post_call(i_Param);
    }
  } else if (is_string_type(p_Fn.return_type)) {
    t += `  Low::Util::String l_ReturnValue = ${l_FullName}(${l_CallArgs});\n`;
    for (const i_Param of p_Fn.params) {
      t += wrapper_post_call(i_Param);
    }
    t += `  return std::string(l_ReturnValue.c_str());\n`;
  } else if (is_list_type(p_Fn.return_type)) {
    t += `  ${clean_type(p_Fn.return_type)} l_ReturnValue = ${l_FullName}(${l_CallArgs});\n`;
    for (const i_Param of p_Fn.params) {
      t += wrapper_post_call(i_Param);
    }
    t += generate_list_to_array(
      "l_ReturnValue",
      p_Fn.return_type,
      "l_ReturnArray",
      1,
    );
    t += `  return l_ReturnArray;\n`;
  } else {
    t += `  ${p_Fn.return_type} l_ReturnValue = ${l_FullName}(${l_CallArgs});\n`;
    for (const i_Param of p_Fn.params) {
      t += wrapper_post_call(i_Param);
    }
    t += `  return l_ReturnValue;\n`;
  }
  t += `}\n`;
  if (p_Fn.namespace) t += `} // namespace ${p_Fn.namespace}\n`;
  return t;
}

// ---------------------------------------------------------------------------
// Enum registration (in the register function body)
// ---------------------------------------------------------------------------

function generate_enum_rtti_registration(p_Enum, p_ModuleName) {
  const l_HelperNs = helper_namespace(p_Enum);
  const l_EnumIdVar = `${l_HelperNs}::g_EnumId`;
  const l_FullType = full_enum_type(p_Enum);

  let t = "";
  t += `  {\n`;
  t += `    ${l_HelperNs}::IDENTIFIER = Low::Util::TypeIdentifier(N(${p_ModuleName}), N(${p_Enum.name}));\n`;
  t += `    Low::Util::RTTI::EnumInfo l_EnumInfo;\n`;
  t += `    l_EnumInfo.name = N(${p_Enum.name});\n`;
  t += `    l_EnumInfo.entry_name = &${l_HelperNs}::_entry_name;\n`;
  t += `    l_EnumInfo.entry_value = &${l_HelperNs}::_entry_value;\n`;

  // Entry values are taken from the compiled enum itself (not the
  // parsed value) so initializer expressions resolve correctly. The
  // RTTI enum path works on u8, so every value has to fit.
  for (const i_Val of p_Enum.values) {
    const l_Entry = `${l_FullType}::${i_Val.name}`;
    t += `    {\n`;
    t += `      static_assert(static_cast<long long>(${l_Entry}) >= 0 &&\n`;
    t += `                    static_cast<long long>(${l_Entry}) <= 255,\n`;
    t += `                    "Registered enum values must fit in u8 (${p_Enum.name}::${i_Val.name})");\n`;
    t += `      Low::Util::RTTI::EnumEntryInfo l_Entry;\n`;
    t += `      l_Entry.name = N(${i_Val.name});\n`;
    t += `      l_Entry.value = static_cast<u8>(${l_Entry});\n`;
    t += `      l_EnumInfo.entries.push_back(l_Entry);\n`;
    t += `    }\n`;
  }

  t += `    ${l_EnumIdVar} = Low::Util::register_enum_info(${l_HelperNs}::IDENTIFIER, l_EnumInfo);\n`;
  t += `  }\n`;
  return t;
}

function generate_enum_scripting_registration(p_Enum) {
  const l_HelperNs = helper_namespace(p_Enum);

  let t = "";
  t += `  {\n`;
  t += `    Low::Core::Scripting::EnumInfo l_ScriptingInfo;\n`;
  t += `    l_ScriptingInfo.bind_name = N(${p_Enum.bind_name});\n`;
  t += `    l_ScriptingInfo.bind_namespace = "${p_Enum.bind_namespace}";\n`;
  t += `    l_ScriptingInfo.identifier = ${l_HelperNs}::IDENTIFIER;\n`;
  t += `    l_ScriptingInfo.entry_name_ptr = (void*)&${l_HelperNs}::entry_name;\n`;
  t += `    l_ScriptingInfo.entry_value_ptr = (void*)&${l_HelperNs}::entry_value;\n`;
  t += generate_visual_script_info(
    p_Enum.macro_args.vs,
    "l_ScriptingInfo.visual_script_info",
  );
  t += `    Low::Core::Scripting::register_enum(l_ScriptingInfo);\n`;
  t += `  }\n`;
  return t;
}

// ---------------------------------------------------------------------------
// Enum helper implementations (in .gen.cpp, outside the register function)
// ---------------------------------------------------------------------------

function generate_enum_impl(p_Enum, p_ModuleName) {
  const l_FullType = full_enum_type(p_Enum);
  const l_Ns = p_Enum.namespace ? `namespace ${p_Enum.namespace}` : "";

  let t = "";
  if (l_Ns) t += `${l_Ns} {\n`;
  t += `namespace ${p_Enum.name}Enum {\n`;
  t += `  Low::Util::TypeIdentifier IDENTIFIER;\n`;
  t += `  u16 g_EnumId = 0;\n`;
  t += `\n`;

  // entry_name
  t += `  Low::Util::Name entry_name(${l_FullType} p_Value)\n  {\n`;
  for (const i_Val of p_Enum.values) {
    t += `    if (p_Value == ${l_FullType}::${i_Val.name}) return N(${i_Val.name});\n`;
  }
  t += `    LOW_ASSERT(false, "Could not find entry in enum ${p_Enum.name}.");\n`;
  t += `    return N();\n`;
  t += `  }\n\n`;

  // _entry_name (raw u8, for RTTI function pointer)
  t += `  Low::Util::Name _entry_name(u8 p_Value)\n  {\n`;
  t += `    return entry_name(static_cast<${l_FullType}>(p_Value));\n`;
  t += `  }\n\n`;

  // entry_value
  t += `  ${l_FullType} entry_value(Low::Util::Name p_Name)\n  {\n`;
  for (const i_Val of p_Enum.values) {
    t += `    if (p_Name == N(${i_Val.name})) return ${l_FullType}::${i_Val.name};\n`;
  }
  t += `    LOW_ASSERT(false, "Could not find entry in enum ${p_Enum.name}.");\n`;
  t += `    return static_cast<${l_FullType}>(0);\n`;
  t += `  }\n\n`;

  // _entry_value (raw u8, for RTTI function pointer)
  t += `  u8 _entry_value(Low::Util::Name p_Name)\n  {\n`;
  t += `    return static_cast<u8>(entry_value(p_Name));\n`;
  t += `  }\n\n`;

  // get_enum_id
  t += `  u16 get_enum_id() { return g_EnumId; }\n\n`;

  // get_entry_count
  t += `  u8 get_entry_count() { return ${p_Enum.values.length}; }\n`;

  t += `\n} // namespace ${p_Enum.name}Enum\n`;
  if (l_Ns) t += `} // ${l_Ns}\n`;

  return t;
}

// ---------------------------------------------------------------------------
// Struct helpers
// ---------------------------------------------------------------------------

function full_struct_type(p_Struct) {
  return p_Struct.namespace
    ? `${p_Struct.namespace}::${p_Struct.name}`
    : p_Struct.name;
}

function struct_helper_namespace(p_Struct) {
  return `${full_struct_type(p_Struct)}Struct`;
}

function struct_variant_helper_namespace(p_StructVariant) {
  return `${full_struct_type(p_StructVariant)}StructVariant`;
}

// Prefix for exported declarations, empty when the module has no API macro
function api_prefix(p_ApiMacro) {
  return p_ApiMacro ? `${p_ApiMacro} ` : "";
}

function generate_struct_header_declarations(p_Struct, p_ApiMacro) {
  const l_FullType = full_struct_type(p_Struct);
  const l_Ns = p_Struct.namespace ? `namespace ${p_Struct.namespace}` : "";
  const l_Api = api_prefix(p_ApiMacro);

  let t = "";
  if (l_Ns) t += `${l_Ns} {\n`;
  t += `namespace ${p_Struct.name}Struct {\n`;
  t += `  extern ${l_Api}Low::Util::TypeIdentifier IDENTIFIER;\n`;
  t += `  extern ${l_Api}u16 g_StructId;\n`;
  t += `  ${l_Api}void *get_field(${l_FullType} &p_Instance, Low::Util::Name p_FieldName);\n`;
  t += `  ${l_Api}void serialize(Low::Util::Serial::Node& p_Node, void* p_Value);\n`;
  t += `  ${l_Api}void deserialize(const Low::Util::Serial::Node& p_Node, void* p_Value);\n`;

  for (const i_Field of p_Struct.fields) {
    const l_Ref = i_Field.type.endsWith("*") ? "*" : "&";
    t += `  ${l_Api}${i_Field.type} ${l_Ref}get_${i_Field.name}(${l_FullType} &p_Instance);\n`;
    t += `  ${l_Api}void set_${i_Field.name}(${l_FullType} &p_Instance, const ${i_Field.type} &p_Value);\n`;
  }

  t += `} // namespace ${p_Struct.name}Struct\n`;
  if (l_Ns) t += `} // ${l_Ns}\n`;

  // Struct traits
  t += `namespace Low::Util::RTTI {\n`;
  t += `  template<>\n`;
  t += `  struct StructTraits<${l_FullType}>{\n`;
  t += `    static inline Low::Util::TypeIdentifier identifier() {\n`;
  t += `      return ${l_FullType}Struct::IDENTIFIER;\n`;
  t += `    }\n`;
  t += `    static inline u16 id() {\n`;
  t += `      return ${l_FullType}Struct::g_StructId;\n`;
  t += `    }\n`;
  t += `  };\n`;
  t += `} // namespace Low::Util::RTTI\n`;

  // Converter<T> specialization — enables node = instance and node.as<T>()
  t += `\n`;
  t += `template <>\n`;
  t += `struct Low::Util::Serial::Converter<${l_FullType}, void>\n`;
  t += `{\n`;
  t += `  static Low::Util::Serial::Node encode(const ${l_FullType} &p_Value)\n`;
  t += `  {\n`;
  t += `    Low::Util::Serial::Node n;\n`;
  t += `    ${l_FullType}Struct::serialize(n, (void *)&p_Value);\n`;
  t += `    return n;\n`;
  t += `  }\n`;
  t += `  static bool decode(const Low::Util::Serial::Node &p_Node,\n`;
  t += `                     ${l_FullType} &p_Out)\n`;
  t += `  {\n`;
  t += `    const auto *l_Type = p_Node.find("struct_type");\n`;
  t += `    const auto *l_Fields = p_Node.find("fields");\n`;
  t += `    if (!l_Type || !l_Fields || !l_Fields->is_dict()) return false;\n`;
  t += `    if (static_cast<u64>(l_Type->as<Low::Util::TypeIdentifier>()) !=\n`;
  t += `        static_cast<u64>(${l_FullType}Struct::IDENTIFIER)) return false;\n`;
  t += `    ${l_FullType}Struct::deserialize(p_Node, (void *)&p_Out);\n`;
  t += `    return true;\n`;
  t += `  }\n`;
  t += `};\n`;

  return t;
}

function generate_struct_field_serialization(p_Field) {
  const l_IsList = is_list_type(p_Field.type);
  const l_MaskElementType = get_enum_mask_element_type(p_Field.type);
  const l_ElementType = l_IsList ? get_list_element_type(p_Field.type)
    : l_MaskElementType || p_Field.type;
  const l_Resolved = db.resolve_type(l_ElementType);
  const l_Value = `l_Instance.${p_Field.name}`;
  let t = '';

  if (l_Resolved.kind === db.TypeKind.UNKNOWN) return t;

  t += `    {\n`;
  t += `      auto &l_FieldNode = l_Fields["${p_Field.name}"];\n`;
  if (l_MaskElementType && l_Resolved.kind === db.TypeKind.ENUM) {
    const l_Entry = l_Resolved.entry;
    t += `      l_FieldNode.ensure_seq();\n`;
    t += `      const auto &l_EnumInfo = Low::Util::get_enum_info(Low::Util::TypeIdentifier(N(${l_Entry.module}), N(${l_Entry.name})));\n`;
    t += `      for (const auto &i_Entry : l_EnumInfo.entries) {\n`;
    t += `        if (${l_Value}.has_raw(i_Entry.value)) l_FieldNode.push_back(i_Entry.name);\n`;
    t += `      }\n`;
  } else if (l_IsList) {
    t += `      l_FieldNode.ensure_seq();\n`;
    t += `      for (const ${l_ElementType} &i_Value : ${l_Value}) {\n`;
    if (l_Resolved.kind === db.TypeKind.ENUM) {
      const l_Entry = l_Resolved.entry;
      t += `        Low::Util::Serial::Node l_EntryNode;\n`;
      t += `        Low::Util::Serial::serialize_enum(l_EntryNode, Low::Util::get_enum_id(Low::Util::TypeIdentifier(N(${l_Entry.module}), N(${l_Entry.name}))), static_cast<u8>(i_Value));\n`;
      t += `        l_FieldNode.push_back(std::move(l_EntryNode));\n`;
    } else if (l_Resolved.kind === db.TypeKind.HANDLE) {
      t += `        Low::Util::Serial::Node l_EntryNode;\n`;
      t += `        Low::Util::Serial::serialize_handle(l_EntryNode, i_Value);\n`;
      t += `        l_FieldNode.push_back(std::move(l_EntryNode));\n`;
    } else {
      t += `        l_FieldNode.push_back(i_Value);\n`;
    }
    t += `      }\n`;
  } else if (l_Resolved.kind === db.TypeKind.ENUM) {
    const l_Entry = l_Resolved.entry;
    t += `      Low::Util::Serial::serialize_enum(l_FieldNode, Low::Util::get_enum_id(Low::Util::TypeIdentifier(N(${l_Entry.module}), N(${l_Entry.name}))), static_cast<u8>(${l_Value}));\n`;
  } else if (l_Resolved.kind === db.TypeKind.HANDLE) {
    t += `      Low::Util::Serial::serialize_handle(l_FieldNode, ${l_Value});\n`;
  } else {
    t += `      l_FieldNode = ${l_Value};\n`;
  }
  t += `    }\n`;
  return t;
}

function generate_struct_field_deserialization(p_Field) {
  const l_IsList = is_list_type(p_Field.type);
  const l_MaskElementType = get_enum_mask_element_type(p_Field.type);
  const l_ElementType = l_IsList ? get_list_element_type(p_Field.type)
    : l_MaskElementType || p_Field.type;
  const l_Resolved = db.resolve_type(l_ElementType);
  const l_Value = `l_Instance.${p_Field.name}`;
  let t = '';

  if (l_Resolved.kind === db.TypeKind.UNKNOWN) return t;

  t += `    if (const auto *l_FieldNode = l_Fields->find("${p_Field.name}");\n`;
  t += `        l_FieldNode && !l_FieldNode->is_null()) {\n`;
  if (l_MaskElementType && l_Resolved.kind === db.TypeKind.ENUM) {
    const l_Entry = l_Resolved.entry;
    t += `      LOW_ASSERT(l_FieldNode->is_seq(), "Expected a sequence for struct field ${p_Field.name}");\n`;
    t += `      ${l_Value}.clear();\n`;
    t += `      const auto &l_EnumInfo = Low::Util::get_enum_info(Low::Util::TypeIdentifier(N(${l_Entry.module}), N(${l_Entry.name})));\n`;
    t += `      for (std::size_t i = 0; i < l_FieldNode->size(); ++i) {\n`;
    t += `        ${l_Value}.set_raw(l_EnumInfo.entry_value((*l_FieldNode)[i].as<Low::Util::Name>()));\n`;
    t += `      }\n`;
  } else if (l_IsList) {
    t += `      LOW_ASSERT(l_FieldNode->is_seq(), "Expected a sequence for struct field ${p_Field.name}");\n`;
    t += `      ${l_Value}.clear();\n`;
    t += `      ${l_Value}.reserve(l_FieldNode->size());\n`;
    t += `      for (std::size_t i = 0; i < l_FieldNode->size(); ++i) {\n`;
    if (l_Resolved.kind === db.TypeKind.ENUM || l_Resolved.kind === db.TypeKind.HANDLE) {
      t += `        Low::Util::Serial::Node l_EntryNode = (*l_FieldNode)[i];\n`;
      const l_Decode = l_Resolved.kind === db.TypeKind.ENUM
        ? 'deserialize_enum' : 'deserialize_handle';
      t += `        ${l_Value}.push_back(static_cast<${l_ElementType}>(Low::Util::Serial::${l_Decode}(l_EntryNode)));\n`;
    } else {
      t += `        ${l_Value}.push_back((*l_FieldNode)[i].as<${l_ElementType}>());\n`;
    }
    t += `      }\n`;
  } else if (l_Resolved.kind === db.TypeKind.ENUM || l_Resolved.kind === db.TypeKind.HANDLE) {
    t += `      Low::Util::Serial::Node l_EntryNode = *l_FieldNode;\n`;
    const l_Decode = l_Resolved.kind === db.TypeKind.ENUM
      ? 'deserialize_enum' : 'deserialize_handle';
    t += `      ${l_Value} = static_cast<${p_Field.type}>(Low::Util::Serial::${l_Decode}(l_EntryNode));\n`;
  } else {
    t += `      ${l_Value} = l_FieldNode->as<${p_Field.type}>();\n`;
  }
  t += `    }\n`;
  return t;
}

function generate_struct_impl(p_Struct, p_ModuleName) {
  const l_FullType = full_struct_type(p_Struct);
  const l_HelperNs = struct_helper_namespace(p_Struct);
  const l_Ns = p_Struct.namespace ? `namespace ${p_Struct.namespace}` : "";

  let t = "";
  if (l_Ns) t += `${l_Ns} {\n`;
  t += `namespace ${p_Struct.name}Struct {\n`;
  t += `  Low::Util::TypeIdentifier IDENTIFIER;\n`;
  t += `  u16 g_StructId = 0;\n\n`;

  // get_field generic
  t += `  void *get_field(${l_FullType} &p_Instance, Low::Util::Name p_FieldName)\n  {\n`;
  for (const i_Field of p_Struct.fields) {
    t += `    if (p_FieldName == N(${i_Field.name})) return &p_Instance.${i_Field.name};\n`;
  }
  t += `    LOW_ASSERT(false, "Could not find field in struct ${p_Struct.name}.");\n`;
  t += `    return nullptr;\n`;
  t += `  }\n\n`;

  t += `  void serialize(Low::Util::Serial::Node& p_Node, void* p_Value) {\n`;
  t += `    const auto &l_Instance = *static_cast<const ${l_FullType} *>(p_Value);\n`;
  t += `    p_Node = Low::Util::Serial::Node::dictionary({});\n`;
  t += `    p_Node["struct_type"] = ((Low::Util::String)IDENTIFIER).c_str();\n`;
  t += `    auto &l_Fields = p_Node["fields"];\n`;
  t += `    l_Fields.ensure_dict();\n`;
  for (const i_Field of p_Struct.fields) {
    t += generate_struct_field_serialization(i_Field);
  }
  t += `  }\n\n`;

  t += `  void deserialize(const Low::Util::Serial::Node& p_Node, void* p_Value) {\n`;
  t += `    auto &l_Instance = *static_cast<${l_FullType} *>(p_Value);\n`;
  t += `    const auto *l_Fields = p_Node.find("fields");\n`;
  t += `    LOW_ASSERT(l_Fields && l_Fields->is_dict(), "Node is not a serialized struct");\n`;
  for (const i_Field of p_Struct.fields) {
    t += generate_struct_field_deserialization(i_Field);
  }
  t += `  }\n\n`;

  // typed getters/setters
  for (const i_Field of p_Struct.fields) {
    const l_Ref = i_Field.type.endsWith("*") ? "*" : "&";
    t += `  ${i_Field.type} ${l_Ref}get_${i_Field.name}(${l_FullType} &p_Instance)\n  {\n`;
    t += `    return p_Instance.${i_Field.name};\n`;
    t += `  }\n\n`;
    t += `  void set_${i_Field.name}(${l_FullType} &p_Instance, const ${i_Field.type} &p_Value)\n  {\n`;
    t += `    p_Instance.${i_Field.name} = p_Value;\n`;
    t += `  }\n\n`;

    if (p_Struct.scripting && is_string_type(i_Field.type)) {
      t += `  std::string as_get_${i_Field.name}(const ${l_FullType} &p_Instance)\n  {\n`;
      t += `    return std::string(p_Instance.${i_Field.name}.c_str());\n`;
      t += `  }\n\n`;
      t += `  void as_set_${i_Field.name}(${l_FullType} &p_Instance, const std::string &p_Value)\n  {\n`;
      t += `    p_Instance.${i_Field.name} = Low::Util::String(p_Value.c_str());\n`;
      t += `  }\n\n`;
    } else if (p_Struct.scripting && is_list_type(i_Field.type)) {
      t += `  CScriptArray *as_get_${i_Field.name}(const ${l_FullType} &p_Instance)\n  {\n`;
      t += generate_list_to_array(
        `p_Instance.${i_Field.name}`,
        i_Field.type,
        "l_Array",
        2,
      );
      t += `    return l_Array;\n`;
      t += `  }\n\n`;
      t += `  void as_set_${i_Field.name}(${l_FullType} &p_Instance, const CScriptArray &p_Value)\n  {\n`;
      t += generate_array_to_list("p_Value", i_Field.type, "l_List", 2);
      t += `    p_Instance.${i_Field.name} = l_List;\n`;
      t += `  }\n\n`;
    }
  }

  // Field-wise equality. Templated so a missing operator== on a field
  // type disables equals instead of breaking the build.
  if (p_Struct.fields.length === 0) {
    t += `  template <typename T>\n  constexpr bool has_equals()\n  {\n    return true;\n  }\n\n`;
    t += `  template <typename T>\n  bool equals_impl(const T &, const T &)\n  {\n    return true;\n  }\n\n`;
  } else {
    t += `  template <typename T>\n  constexpr bool has_equals()\n  {\n`;
    t += `    return ${p_Struct.fields
      .map(
        (i_Field) =>
          `Low::Util::RTTI::IsEqualityComparable<decltype(T::${i_Field.name})>`,
      )
      .join(" && ")};\n  }\n\n`;
    t += `  template <typename T>\n  bool equals_impl(const T &l_A, const T &l_B)\n  {\n`;
    t += `    if constexpr (has_equals<T>()) {\n`;
    t += `      return ${p_Struct.fields
      .map((i_Field) => `(l_A.${i_Field.name} == l_B.${i_Field.name})`)
      .join(" && ")};\n`;
    t += `    } else {\n      return false;\n    }\n  }\n\n`;
  }
  t += `  bool equals(const void *p_A, const void *p_B)\n  {\n`;
  t += `    return equals_impl<${l_FullType}>(*static_cast<const ${l_FullType} *>(p_A), *static_cast<const ${l_FullType} *>(p_B));\n`;
  t += `  }\n\n`;

  if (p_Struct.scripting) {
    t += `  void as_default_construct(${l_FullType} *p_Memory)\n  {\n`;
    t += `    new (p_Memory) ${l_FullType}();\n`;
    t += `  }\n\n`;
    t += `  void as_copy_construct(const ${l_FullType} &p_Other, ${l_FullType} *p_Memory)\n  {\n`;
    t += `    new (p_Memory) ${l_FullType}(p_Other);\n`;
    t += `  }\n\n`;
    t += `  void as_destruct(${l_FullType} *p_Memory)\n  {\n`;
    t += `    p_Memory->~${p_Struct.name}();\n`;
    t += `  }\n\n`;
    t += `  ${l_FullType} &as_assign(const ${l_FullType} &p_Other, ${l_FullType} *p_Self)\n  {\n`;
    t += `    *p_Self = p_Other;\n`;
    t += `    return *p_Self;\n`;
    t += `  }\n\n`;
  }

  t += `} // namespace ${p_Struct.name}Struct\n`;
  if (l_Ns) t += `} // ${l_Ns}\n`;
  return t;
}

function generate_struct_scripting_registration(p_Struct) {
  const l_HelperNs = struct_helper_namespace(p_Struct);

  let t = "";
  t += `  {\n`;
  t += `    Low::Core::Scripting::StructInfo l_ScriptingInfo;\n`;
  t += `    l_ScriptingInfo.bind_name = N(${p_Struct.bind_name});\n`;
  t += `    l_ScriptingInfo.bind_namespace = "${p_Struct.bind_namespace}";\n`;
  t += `    l_ScriptingInfo.identifier = ${l_HelperNs}::IDENTIFIER;\n`;
  t += `    l_ScriptingInfo.default_constructor = (void*)&${l_HelperNs}::as_default_construct;\n`;
  t += `    l_ScriptingInfo.copy_constructor = (void*)&${l_HelperNs}::as_copy_construct;\n`;
  t += `    l_ScriptingInfo.destructor = (void*)&${l_HelperNs}::as_destruct;\n`;
  t += `    l_ScriptingInfo.assign = (void*)&${l_HelperNs}::as_assign;\n`;
  t += generate_visual_script_info(
    p_Struct.macro_args.vs,
    "l_ScriptingInfo.visual_script_info",
  );
  t += `    Low::Core::Scripting::register_struct(l_ScriptingInfo);\n`;
  t += `  }\n`;
  return t;
}

function generate_struct_variant_rtti_registration(p_StructVariant, p_ModuleName) {
  const l_FullType = full_struct_type(p_StructVariant);

  let t = "";

  t += `  {\n`;
  t += `    using Variant = ${l_FullType};\n`;
  t += `    using Traits = Low::Util::RTTI::StructVariantTraits<Variant>;\n`;
  t += `    const Low::Util::TypeIdentifier l_Identifier(N(${p_ModuleName}), N(${p_StructVariant.name}));\n`;
  t += `    Low::Util::RTTI::StructVariantInfo l_Info;\n`;
  t += `    l_Info.identifier = l_Identifier;\n`;
  t += `    l_Info.name = l_Identifier.name;\n`;
  t += `    Traits::fill_struct_identifiers(l_Info.struct_identifiers);\n`;
  t += `    l_Info.instance_type = [](const void *p_Value) {\n`;
  t += `      return Traits::instance_type(*static_cast<const Variant *>(p_Value));\n`;
  t += `    };\n`;
  t += `    l_Info.data_ptr = [](void *p_Value) {\n`;
  t += `      return Traits::data_ptr(*static_cast<Variant *>(p_Value));\n`;
  t += `    };\n`;
  t += `    l_Info.emplace_by_identifier = [](void *p_Value, Low::Util::TypeIdentifier p_Alternative) {\n`;
  t += `      return Traits::emplace_by_identifier(*static_cast<Variant *>(p_Value), p_Alternative);\n`;
  t += `    };\n`;
  t += `    l_Info.create_by_identifier = [](Low::Util::TypeIdentifier p_Alternative) {\n`;
  t += `      auto *l_Value = new Variant(Traits::create_by_identifier(p_Alternative));\n`;
  t += `      return Low::Util::RTTI::StructVariantInfo::Instance(l_Value, [](void *p_Value) {\n`;
  t += `        delete static_cast<Variant *>(p_Value);\n`;
  t += `      });\n`;
  t += `    };\n`;
  t += `    Low::Util::register_struct_variant_info(l_Identifier, l_Info);\n`;
  t += `  }\n`;
  return t;
}

function generate_struct_rtti_registration(p_Struct, p_ModuleName) {
  const l_HelperNs = struct_helper_namespace(p_Struct);
  const l_FullType = full_struct_type(p_Struct);

  let t = "";
  t += `  {\n`;
  t += `    ${l_HelperNs}::IDENTIFIER = Low::Util::TypeIdentifier(N(${p_ModuleName}), N(${p_Struct.name}));\n`;
  t += `    Low::Util::RTTI::StructInfo l_StructInfo;\n`;
  t += `    l_StructInfo.name = N(${p_Struct.name});\n`;

  for (const i_Field of p_Struct.fields) {
    const l_IsList = is_list_type(i_Field.type);
    const l_MaskElementType = get_enum_mask_element_type(i_Field.type);
    const l_ResolveType = l_IsList
      ? get_list_element_type(i_Field.type)
      : l_MaskElementType || i_Field.type;
    const l_Resolved = db.resolve_type(l_ResolveType);
    const l_PropType = g_TypeKindToPropertyType[l_Resolved.kind] || "UNKNOWN";
    const l_AsType = l_IsList
      ? get_list_as_type(i_Field.type)
      : db.get_as_type_string(l_ResolveType);

    t += `    {\n`;
    t += `      Low::Util::RTTI::StructFieldInfo l_Field;\n`;
    t += `      l_Field.name = N(${i_Field.name});\n`;
    t += `      l_Field.type = Low::Util::RTTI::PropertyType::${l_PropType};\n`;
    if (l_IsList) {
      t += `      l_Field.container = Low::Util::RTTI::ContainerType::LIST;\n`;
    } else if (l_MaskElementType && l_Resolved.kind === db.TypeKind.ENUM) {
      t += `      l_Field.container = Low::Util::RTTI::ContainerType::ENUM_MASK;\n`;
    }
    if (l_Resolved.entry) {
      t += `      l_Field.referenced_type = Low::Util::TypeIdentifier(N(${l_Resolved.entry.module}), N(${l_Resolved.entry.name}));\n`;
    }
    t += `      l_Field.as_type = "${l_AsType}";\n`;
    t += `      l_Field.offset = offsetof(${l_FullType}, ${i_Field.name});\n`;
    t += `      l_Field.getter = (void*)&${l_HelperNs}::get_${i_Field.name};\n`;
    t += `      l_Field.setter = (void*)&${l_HelperNs}::set_${i_Field.name};\n`;
    if (i_Field.macro_args.hideEditor) {
      t += `      l_Field.hide_editor = true;\n`
    }
    else {
      t += `      l_Field.hide_editor = false;\n`
    }
    if (p_Struct.scripting && is_string_type(i_Field.type)) {
      t += `      l_Field.scripting_getter = (void*)&${l_HelperNs}::as_get_${i_Field.name};\n`;
      t += `      l_Field.scripting_setter = (void*)&${l_HelperNs}::as_set_${i_Field.name};\n`;
    } else if (p_Struct.scripting && is_list_type(i_Field.type)) {
      t += `      l_Field.scripting_getter = (void*)&${l_HelperNs}::as_get_${i_Field.name};\n`;
      t += `      l_Field.scripting_setter = (void*)&${l_HelperNs}::as_set_${i_Field.name};\n`;
      t += `      l_Field.scripting_get_type = "${l_AsType}@+";\n`;
      t += `      l_Field.scripting_set_type = "const ${l_AsType} &in";\n`;
    }
    t += `      l_StructInfo.fields.push_back(l_Field);\n`;
    t += `    }\n`;
  }

  t += `    l_StructInfo.serialize = &${l_FullType}Struct::serialize;\n`;
  t += `    l_StructInfo.deserialize = &${l_FullType}Struct::deserialize;\n`;
  t += `    l_StructInfo.size = sizeof(${l_FullType});\n`;
  t += `    l_StructInfo.default_construct = &Low::Util::RTTI::StructOps<${l_FullType}>::default_construct;\n`;
  t += `    l_StructInfo.copy_construct = &Low::Util::RTTI::StructOps<${l_FullType}>::copy_construct;\n`;
  t += `    l_StructInfo.destruct = &Low::Util::RTTI::StructOps<${l_FullType}>::destruct;\n`;
  t += `    l_StructInfo.assign = &Low::Util::RTTI::StructOps<${l_FullType}>::assign;\n`;
  t += `    if (${l_HelperNs}::has_equals<${l_FullType}>()) {\n`;
  t += `      l_StructInfo.equals = &${l_HelperNs}::equals;\n`;
  t += `    }\n`;
  t += `    ${l_HelperNs}::g_StructId = Low::Util::register_struct_info(${l_HelperNs}::IDENTIFIER, l_StructInfo);\n`;
  t += `  }\n`;

  return t;
}

// ---------------------------------------------------------------------------
// Per-header .gen.h content
// ---------------------------------------------------------------------------

function generate_enum_header_declarations(p_ModuleName, p_Enum, p_ApiMacro) {
  const l_FullType = full_enum_type(p_Enum);
  const l_Ns = p_Enum.namespace ? `namespace ${p_Enum.namespace}` : "";
  const l_Api = api_prefix(p_ApiMacro);

  let t = "";
  if (l_Ns) t += `${l_Ns} {\n`;
  t += `namespace ${p_Enum.name}Enum {\n`;
  t += `  extern ${l_Api}Low::Util::TypeIdentifier IDENTIFIER;\n`;
  t += `  extern ${l_Api}u16 g_EnumId;\n`;
  t += `  ${l_Api}Low::Util::Name entry_name(${l_FullType} p_Value);\n`;
  t += `  ${l_Api}Low::Util::Name _entry_name(u8 p_Value);\n`;
  t += `  ${l_Api}${l_FullType} entry_value(Low::Util::Name p_Name);\n`;
  t += `  ${l_Api}u8 _entry_value(Low::Util::Name p_Name);\n`;
  t += `  ${l_Api}u16 get_enum_id();\n`;
  t += `  ${l_Api}u8 get_entry_count();\n`;
  t += `} // namespace ${p_Enum.name}Enum\n`;
  if (l_Ns) t += `} // ${l_Ns}\n`;

  t += `namespace Low::Util::RTTI {\n`
  t += `  template<>\n`
  t += `  struct EnumTraits<${l_FullType}> {\n`
  t += `    static Low::Util::TypeIdentifier identifier()\n`
  t += `    {\n`
  t += `      return Low::Util::TypeIdentifier(N(${p_ModuleName}), N(${p_Enum.name}));`
  t += `    }\n`
  t += `  };\n`
  t += `}\n`

  return t;
}

function generate_struct_variant_header(p_StructVariant, p_ModuleName) {
  const l_FullType = p_StructVariant.namespace
    ? `${p_StructVariant.namespace}::${p_StructVariant.name}`
    : p_StructVariant.name;

  const l_Types = p_StructVariant.types;

  if (!l_Types || l_Types.length === 0) {
    throw new Error(`Struct variant ${l_FullType} has no types`);
  }

  // Resolve alternative types relative to the variant's namespace.
  const l_FullTypes = l_Types.map(p_Type => {
    if (p_Type.startsWith('::')) {
      return p_Type.slice(2);
    }

    return p_StructVariant.namespace
      ? `${p_StructVariant.namespace}::${p_Type}`
      : p_Type;
  });

  let t = '';

  t += `template <>\n`;
  t += `struct Low::Util::Serial::Converter<${l_FullType}, void>\n`;
  t += `{\n`;

  // Encode
  t += `  static Low::Util::Serial::Node encode(const ${l_FullType} &p_Value)\n`;
  t += `  {\n`;
  t += `    return std::visit([](const auto &p_ConcreteValue) -> Low::Util::Serial::Node {\n`;
  t += `      using T = std::decay_t<decltype(p_ConcreteValue)>;\n`;
  t += `      return Low::Util::Serial::Converter<T>::encode(p_ConcreteValue);\n`;
  t += `    }, p_Value);\n`;
  t += `  }\n`;

  // Decode
  t += `  static bool decode(const Low::Util::Serial::Node &p_Node,\n`;
  t += `                     ${l_FullType} &p_Out)\n`;
  t += `  {\n`;
  t += `    const auto *l_Type = p_Node.find("struct_type");\n`;
  t += `    const auto *l_Fields = p_Node.find("fields");\n`;
  t += `    if (!l_Type || !l_Fields || !l_Fields->is_dict()) return false;\n`;
  t += `\n`;
  t += `    const Low::Util::TypeIdentifier l_Identifier =\n`;
  t += `        l_Type->as<Low::Util::TypeIdentifier>();\n`;
  t += `\n`;

  for (const i_Type of l_FullTypes) {
    t += `    if (static_cast<u64>(l_Identifier) ==\n`;
    t += `        static_cast<u64>(Low::Util::RTTI::StructTraits<${i_Type}>::identifier()))\n`;
    t += `    {\n`;
    t += `      ${i_Type} l_Value{};\n`;
    t += `      if (!Low::Util::Serial::Converter<${i_Type}>::decode(p_Node, l_Value))\n`;
    t += `        return false;\n`;
    t += `\n`;
    t += `      p_Out = std::move(l_Value);\n`;
    t += `      return true;\n`;
    t += `    }\n`;
    t += `\n`;
  }

  t += `    return false;\n`;
  t += `  }\n`;
  t += `};\n\n`;

  t += `namespace Low::Util::RTTI {\n`
  t += `  template<>\n`
  t += `  struct StructVariantTraits<${l_FullType}> {\n`
  t += `    static Low::Util::TypeIdentifier identifier()\n`
  t += `    {\n`
  t += `      return Low::Util::TypeIdentifier(N(${p_ModuleName}), N(${p_StructVariant.name}));`
  t += `    }\n`
  t += `    static Low::Util::TypeIdentifier instance_type(const ${l_FullType} &p_Value)\n`
  t += `    {\n`
  t += `      return std::visit([](const auto &p_ConcreteValue) -> Low::Util::TypeIdentifier {\n`;
  t += `        using T = std::decay_t<decltype(p_ConcreteValue)>;\n`;
  t += `        return Low::Util::RTTI::StructTraits<T>::identifier();\n`;
  t += `      }, p_Value);\n`;
  t += `    }\n`
  t += `    static void* data_ptr(${l_FullType} &p_Value)\n`
  t += `    {\n`
  t += `      return std::visit([](auto &p_ConcreteValue) -> void* {\n`;
  t += `        return &p_ConcreteValue;\n`;
  t += `      }, p_Value);\n`;
  t += `    }\n`
  t += `    static void fill_struct_identifiers(Low::Util::List<TypeIdentifier>& p_List)\n`
  t += `    {\n`
  for (const i_Type of l_FullTypes) {
    t += `      p_List.push_back(StructTraits<${i_Type}>::identifier());\n`;
  }
  t += `    }\n`
  t += `    static bool emplace_by_identifier(${l_FullType} &p_Value,\n`
  t += `                                      Low::Util::TypeIdentifier p_Identifier)\n`
  t += `    {\n`
  for (const i_Type of l_FullTypes) {
    t += `      if (static_cast<u64>(p_Identifier) ==\n`;
    t += `          static_cast<u64>(StructTraits<${i_Type}>::identifier()))\n`;
    t += `      {\n`;
    t += `        p_Value = ${i_Type}{};\n`;
    t += `        return true;\n`;
    t += `      }\n`;
  }
  t += `      return false;\n`
  t += `    }\n`
  t += `    static ${l_FullType} create_by_identifier(Low::Util::TypeIdentifier p_Identifier)\n`
  t += `    {\n`
  t += `      ${l_FullType} l_Instance;`
  t += `      _LOW_ASSERT(emplace_by_identifier(l_Instance, p_Identifier));`
  t += `      return l_Instance;`
  t += `    }\n`
  t += `  };\n`
  t += `}\n`

  return t;
}


// p_Enums/p_Structs: all from one source header
// p_Api: { macro, header } of the owning module, both optional
function generate_header_file(p_ModuleName, p_Enums, p_Structs, p_StructVariants, p_Api = {}) {
  let t = "";
  t += `// AUTO-GENERATED by LowLens - do not edit manually\n`;
  t += `\n`;
  t += `#pragma once\n`;
  t += `\n`;
  if (p_Api.header) {
    t += `#include "${p_Api.header}"\n`;
  }
  t += `#include "LowUtilHandle.h"\n`;
  t += `\n`;
  for (const i_Enum of p_Enums) {
    t += generate_enum_header_declarations(p_ModuleName, i_Enum, p_Api.macro);
    t += `\n`;
  }
  for (const i_Struct of p_Structs) {
    t += generate_struct_header_declarations(i_Struct, p_Api.macro);
    t += `\n`;
  }
  for (const i_StructVariant of p_StructVariants) {
    t += generate_struct_variant_header(i_StructVariant, p_Api.macro);
    t += `\n`;
  }

  return t;
}

// ---------------------------------------------------------------------------
// Module .gen.cpp
// ---------------------------------------------------------------------------

function generate_module_file(
  p_ModuleName,
  p_Functions,
  p_Enums,
  p_Structs,
  p_StructVariants,
  p_Headers,
) {
  const l_RegFnName = `register_${p_ModuleName.toLowerCase()}`;
  const l_Functions = p_Functions.map((i_Fn, i_Index) => ({
    ...i_Fn,
    wrapper_name: needs_function_wrapper(i_Fn)
      ? wrapper_name(p_ModuleName, i_Fn, i_Index)
      : "",
    pointer_name: `${wrapper_name(p_ModuleName, i_Fn, i_Index)}_ptr`,
  }));

  let t = "";
  t += `// AUTO-GENERATED by LowLens - do not edit manually\n`;
  t += `\n`;
  t += `#include "LowCoreScripting.h"\n`;
  t += `#include "LowUtilHandle.h"\n`;
  for (const i_Header of p_Headers) {
    t += `#include "${i_Header}"\n`;
  }
  t += `#include <string>\n`;
  if (needs_script_array_include(l_Functions, p_Structs)) {
    t += `#include <scriptarray/scriptarray.h>\n`;
  }
  t += `\n`;

  // Keep direct native calls when no conversion is needed, but always select
  // the exact C++ signature so annotated and unannotated overloads can coexist.
  for (const i_Fn of l_Functions) {
    if (!i_Fn.scripting) continue;
    t += i_Fn.wrapper_name
      ? generate_function_wrapper(i_Fn)
      : generate_function_pointer(i_Fn);
    t += `\n`;
  }

  // Enum helper implementations
  for (const i_Enum of p_Enums) {
    t += generate_enum_impl(i_Enum, p_ModuleName);
    t += `\n`;
  }

  // Struct helper implementations
  for (const i_Struct of p_Structs) {
    t += generate_struct_impl(i_Struct, p_ModuleName);
    t += `\n`;
  }

  // RTTI registration (safe to call before scripting is initialized)
  t += `void ${l_RegFnName}()\n`;
  t += `{\n`;

  for (const i_Enum of p_Enums) {
    t += generate_enum_rtti_registration(i_Enum, p_ModuleName);
    t += `\n`;
  }

  for (const i_Struct of p_Structs) {
    t += generate_struct_rtti_registration(i_Struct, p_ModuleName);
    t += `\n`;
  }

  for (const i_StructVariant of p_StructVariants) {
    t += generate_struct_variant_rtti_registration(i_StructVariant, p_ModuleName);
    t += `\n`;
  }

  t += `}\n`;
  t += `\n`;

  t += `void ${l_RegFnName}_scripting_types()\n`;
  t += `{\n`;

  for (const i_Enum of p_Enums) {
    if (!i_Enum.scripting) continue;
    t += generate_enum_scripting_registration(i_Enum);
    t += `\n`;
  }

  for (const i_Struct of p_Structs) {
    if (!i_Struct.scripting) continue;
    t += generate_struct_scripting_registration(i_Struct);
    t += `\n`;
  }

  t += `}\n`;
  t += `\n`;

  t += `void ${l_RegFnName}_scripting_functions()\n`;
  t += `{\n`;

  for (const i_Fn of l_Functions) {
    if (!i_Fn.scripting) continue;
    t += generate_function_registration(i_Fn);
    t += `\n`;
  }

  t += `}\n`;
  t += `\n`;

  t += `void ${l_RegFnName}_scripting()\n`;
  t += `{\n`;
  t += `  ${l_RegFnName}_scripting_types();\n`;
  t += `  ${l_RegFnName}_scripting_functions();\n`;
  t += `}\n`;

  return t;
}

module.exports = {
  generate_header_file,
  generate_module_file,
  generate_struct_header_declarations,
};
