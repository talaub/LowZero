const fs = require("fs");
const os = require("os");
const exec = require("child_process").execSync;
const YAML = require("yaml");
var CRC32 = require("crc-32");

let l_OldCode = "";

const {
  read_file,
  collect_types_for_project,
  collect_types_for_low,
  collect_enums_for_project,
  collect_enums_for_low,
  write,
  line,
  empty,
  format,
  save_file,
  load_project_info,
  find_begin_marker_start,
  find_begin_marker_end,
  find_end_marker_start,
  get_marker_begin,
  get_marker_end,
  find_end_marker_end,
  g_Directory,
  separator,
  get_scripting_type,
  is_string_type,
  build_database_for,
} = require("./lib.js");

function hash_name(p_String) {
  var n = CRC32.str(p_String);
  var uint32 = n >>> 0;

  return uint32;
}

function generate_type_api(p_Type, db) {
  const TYPE_PREFIX = `${p_Type.module}_${p_Type.name}`;

  //console.log(p_Type.properties)

  const l_TypeString = `${p_Type.namespace_string}::${p_Type.name}`;
  let t = "";
  t += separator();

  t += line(
    `static void ${TYPE_PREFIX}_default_construct(${l_TypeString}* p_Memory){`,
  );
  t += line(`new (p_Memory) ${l_TypeString};`);
  t += line(`}`);
  t += line(
    `static void ${TYPE_PREFIX}_id_construct(u64 p_Id, ${l_TypeString}* p_Memory){`,
  );
  t += line(`new (p_Memory) ${l_TypeString}(p_Id);`);
  t += line(`}`);
  t += line(
    `static void ${TYPE_PREFIX}_copy_construct(const ${l_TypeString}& p_Other, ${l_TypeString}* p_Memory){`,
  );
  t += line(`new (p_Memory) ${l_TypeString}(p_Other);`);
  t += line(`}`);
  t += line(
    `static ${l_TypeString}& ${TYPE_PREFIX}_assign(const ${l_TypeString}& p_Other, ${l_TypeString}* p_Self){`,
  );
  t += line(`*p_Self = p_Other;`);
  t += line(`return *p_Self;`);
  t += line(`}`);
  t += line(`static void ${TYPE_PREFIX}_destruct(${l_TypeString}* p_Memory){`);
  t += line(`using namespace ${p_Type.namespace_string};`);
  t += line(`p_Memory->~${p_Type.name}();`);
  t += line(`}`);

  t += line(
    `static bool ${TYPE_PREFIX}_equals(const ${l_TypeString}& p_A, const ${l_TypeString}& p_B){`,
  );
  t += line(`return p_A == p_B;`);
  t += line(`}`);

  if (p_Type.any_component_type) {
  } else if (!p_Type.private_make) {
    t += line(
      `static ${l_TypeString} ${TYPE_PREFIX}_genmake(Low::Util::Name p_Name){`,
    );
    t += line(`return ${l_TypeString}::make(p_Name);`);
    t += line(`}`);
  }

  if (!p_Type.any_component_type) {
    t += line(
      `static ${l_TypeString} ${TYPE_PREFIX}_genfindbyname(Low::Util::Name p_Name){`,
    );
    t += line(`return ${l_TypeString}::find_by_name(p_Name);`);
    t += line(`}`);
  }

  t += line(`static u32 ${TYPE_PREFIX}_living_count(){`);
  t += line(`return ${l_TypeString}::living_count();`);
  t += line(`}`);

  t += line(`static u16 ${TYPE_PREFIX}_type_id(){`);
  t += line(`return ${l_TypeString}::type_id();`);
  t += line(`}`);

  for (let [i_PropName, i_Prop] of Object.entries(p_Type.properties)) {
    if (!i_Prop.expose_scripting) {
      continue;
    }
    if (i_Prop.type.scripting == "string") {
      if (i_Prop.getter_exposed_scripting) {
        t += line(
          `static std::string ${TYPE_PREFIX}_get_${i_Prop.name}(${l_TypeString} p_This) {`,
        );
        t += line(
          `Low::Util::String l_Value = p_This.${i_Prop.getter_name}();`,
        );
        t += line(`return std::string(l_Value.c_str());`);
        t += line("}");
      }
      if (i_Prop.setter_exposed_scripting) {
        t += line(
          `static void ${TYPE_PREFIX}_set_${i_Prop.name}(${l_TypeString} p_This, const std::string& p_Value) {`,
        );
        t += line(
          `p_This.${i_Prop.setter_name}(Low::Util::String(p_Value.c_str()));`,
        );
        t += line("}");
      }
    }
  }
  if (p_Type.functions) {
    for (let [i_FuncName, i_Func] of Object.entries(p_Type.functions)) {
      if (!i_Func.expose_scripting) {
        continue;
      }
      let i_ReturnType = i_Func.return_type.full_string;
      if (is_string_type(i_ReturnType)) {
        i_ReturnType = "std::string";
      }
      let i_ParamCount = 0;
      if (i_Func.static) {
        t += write(
          `static ${i_ReturnType} ${TYPE_PREFIX}_static_func_${i_FuncName}(`,
        );
      } else {
        t += write(
          `static ${i_ReturnType} ${TYPE_PREFIX}_func_${i_FuncName}(${l_TypeString} p_This`,
        );
        i_ParamCount++;
      }
      for (let i_Param of i_Func.parameters) {
        if (i_ParamCount > 0) {
          t += write(", ");
        }
        //console.log(i_Param.type);
        t += write(`${i_Param.type.full_string} ${i_Param.name}`);
        i_ParamCount++;
      }
      t += line(`) {`);
      if (i_ReturnType != "void") {
        t += write("return ");
      }
      if (i_Func.static) {
        t += write(`${l_TypeString}::${i_FuncName}(`);
      } else {
        t += write(`p_This.${i_FuncName}(`);
      }
      let i_C = 0;
      for (let i_Param of i_Func.parameters) {
        if (i_C) {
          t += write(", ");
        }
        t += write(`${i_Param.name}`);
        i_C++;
      }
      t += line(`);`);
      t += line(`}`);
    }
  }

  if (true) {
    const l_MarkerName = `CUSTOM:${p_Type.identifier.toUpperCase()}:HELPERS`;

    const l_CustomBeginMarker = get_marker_begin(l_MarkerName);
    const l_CustomEndMarker = get_marker_end(l_MarkerName);

    const l_BeginMarkerIndex = find_begin_marker_end(l_OldCode, l_MarkerName);

    let l_CustomCode = "";

    if (l_BeginMarkerIndex >= 0) {
      const l_EndMarkerIndex = find_end_marker_start(l_OldCode, l_MarkerName);

      l_CustomCode = l_OldCode.substring(l_BeginMarkerIndex, l_EndMarkerIndex);
    }
    t += line(l_CustomBeginMarker);
    t += l_CustomCode;
    t += line(l_CustomEndMarker);
    t += empty();
  }

  t += line(`static void register_${TYPE_PREFIX}(asIScriptEngine* p_Engine) {`);
  t += line(`int r = 0;`);
  if (p_Type.scripting_namespace.length > 0) {
    t += line(
      `r = p_Engine->SetDefaultNamespace("${p_Type.scripting_namespace}");`,
    );
    t += line(
      `LOW_ASSERT(r >= 0, "Failed to set namespace for type ${l_TypeString}.");`,
    );
  }
  t += line(
    `r = p_Engine->RegisterObjectType("${p_Type.scripting_name}", sizeof(${l_TypeString}), asOBJ_VALUE | asOBJ_APP_CLASS_CDAK);`,
  );
  t += line(`LOW_ASSERT(r >= 0, "Failed to expose ${l_TypeString} type.");`);
  t += line(`Low::Core::Scripting::HandleTypeInfo l_HandleTypeInfo;`);
  t += line(
    `l_HandleTypeInfo.bind_name = LOW_NAME("${p_Type.scripting_name}");`,
  );
  t += line(
    `l_HandleTypeInfo.bind_namespace = "${p_Type.scripting_namespace}";`,
  );
  t += line(`l_HandleTypeInfo.identifier = ${l_TypeString}::IDENTIFIER;`);
  t += line(`Low::Core::Scripting::register_handle_type(l_HandleTypeInfo);`);
  t += line(
    `r = p_Engine->RegisterObjectBehaviour("${p_Type.scripting_name}", asBEHAVE_CONSTRUCT, "void f()", asFUNCTION(${TYPE_PREFIX}_default_construct), asCALL_CDECL_OBJLAST);`,
  );
  t += line(
    `LOW_ASSERT(r >= 0, "Failed to expose default constructor of ${l_TypeString}.");`,
  );
  t += empty();
  t += line(
    `r = p_Engine->RegisterObjectBehaviour("${p_Type.scripting_name}", asBEHAVE_CONSTRUCT, "void f(u64 id)", asFUNCTION(${TYPE_PREFIX}_id_construct), asCALL_CDECL_OBJLAST);`,
  );
  t += line(
    `LOW_ASSERT(r >= 0, "Failed to expose id constructor of ${l_TypeString}.");`,
  );
  t += empty();
  t += line(
    `r = p_Engine->RegisterObjectBehaviour("${p_Type.scripting_name}", asBEHAVE_CONSTRUCT, "void f(const ${p_Type.scripting_name}& in)", asFUNCTION(${TYPE_PREFIX}_copy_construct), asCALL_CDECL_OBJLAST);`,
  );
  t += line(
    `LOW_ASSERT(r >= 0, "Failed to expose copy constructor of ${l_TypeString}.");`,
  );
  t += empty();
  t += line(
    `r = p_Engine->RegisterObjectMethod("${p_Type.scripting_name}", "${p_Type.scripting_name}& opAssign(const ${p_Type.scripting_name}& in)", asFUNCTION(${TYPE_PREFIX}_assign), asCALL_CDECL_OBJLAST);`,
  );
  t += line(
    `LOW_ASSERT(r >= 0, "Failed to expose assignment operator of ${l_TypeString}.");`,
  );
  t += empty();
  t += line(
    `r = p_Engine->RegisterObjectMethod("${p_Type.scripting_name}", "bool opEquals(const ${p_Type.scripting_name}& in) const", asFUNCTION(${TYPE_PREFIX}_equals), asCALL_CDECL_OBJFIRST);`,
  );
  t += line(
    `LOW_ASSERT(r >= 0, "Failed to expose equality operator of ${l_TypeString}.");`,
  );
  t += empty();
  t += line(
    `r = p_Engine->RegisterObjectBehaviour("${p_Type.scripting_name}", asBEHAVE_DESTRUCT, "void f()", asFUNCTION(${TYPE_PREFIX}_destruct), asCALL_CDECL_OBJLAST);`,
  );
  t += line(
    `LOW_ASSERT(r >= 0, "Failed to expose destructor of ${l_TypeString}.");`,
  );
  if (p_Type.scripting_namespace.length > 0) {
    t += line(`r = p_Engine->SetDefaultNamespace("");`);
    t += line(
      `LOW_ASSERT(r >= 0, "Failed to reset namespace after ${l_TypeString}.");`,
    );
  }
  t += line(`}`);

  t += line(`static void expose_${TYPE_PREFIX}(asIScriptEngine* p_Engine) {`);
  t += line(`int r = 0;`);
  if (p_Type.scripting_namespace.length > 0) {
    t += line(
      `r = p_Engine->SetDefaultNamespace("${p_Type.scripting_namespace}");`,
    );
    t += line(
      `LOW_ASSERT(r >= 0, "Failed to set namespace for type ${l_TypeString}.");`,
    );
  }
  t += line(
    `r = p_Engine->RegisterObjectMethod("${p_Type.scripting_name}", "bool get_is_alive() const property", asMETHODPR(${l_TypeString}, is_alive, () const, bool), asCALL_THISCALL);`,
  );
  t += line(
    `LOW_ASSERT(r >= 0, "Failed to expose is_alive getter for ${l_TypeString}.");`,
  );
  for (const [name, type] of [
    ["id", "u64"],
    ["index", "u32"],
    ["type", "u16"],
    ["generation", "u16"],
  ]) {
    t += line(
      `r = p_Engine->RegisterObjectMethod("${p_Type.scripting_name}", "${type} get_${name}() const property", asMETHODPR(${l_TypeString}, get_${name}, () const, ${type}), asCALL_THISCALL);`,
    );
    t += line(
      `LOW_ASSERT(r >= 0, "Failed to expose ${name} getter for ${l_TypeString}.");`,
    );
  }
  t += line(
    `r = p_Engine->RegisterObjectMethod("${p_Type.scripting_name}", "void destroy()", asMETHODPR(${l_TypeString}, destroy, () , void), asCALL_THISCALL);`,
  );
  t += line(
    `LOW_ASSERT(r >= 0, "Failed to expose destroy for ${l_TypeString}.");`,
  );

  /*
  t += empty();
  t += line(`r = p_Engine->RegisterObjectMethod("${p_Type.scripting_name}", "Name get_name() const property", asMETHOD(${l_TypeString}, get_name), asCALL_THISCALL);`)
  t += line(`LOW_ASSERT(r >= 0, "Failed to expose property getter for name of ${l_TypeString}.");`)

  t += line(`r = p_Engine->RegisterObjectMethod("${p_Type.scripting_name}", "void set_name(Name) property", asMETHOD(${l_TypeString}, set_name), asCALL_THISCALL);`)
  t += line(`LOW_ASSERT(r >= 0, "Failed to expose property setter for name of ${l_TypeString}.");`)
  */

  for (let [i_PropName, i_Prop] of Object.entries(p_Type.properties)) {
    if (!i_Prop.expose_scripting) {
      continue;
    }
    if (i_Prop.type.container) {
      continue;
    }
    // asMETHODPR is emitted at global scope, so enum types need their C++ namespace.
    const l_CppType =
      i_Prop.type.reference_type === "enum"
        ? db.enums[i_Prop.type.reference_id].full_string
        : i_Prop.type.string;
    t += empty();

    if (i_Prop.getter_name == i_Prop.setter_name) {
      if (i_Prop.getter_exposed_scripting) {
        t += line(
          `r = p_Engine->RegisterObjectMethod("${p_Type.scripting_name}", "${i_Prop.type.scripting} get_${i_PropName}() const property", asMETHODPR(${l_TypeString}, ${i_Prop.getter_name}, () const, ${l_CppType}), asCALL_THISCALL);`,
        );
        t += line(
          `LOW_ASSERT(r >= 0, "Failed to expose property getter for ${i_PropName} of ${l_TypeString}.");`,
        );
      }

      if (i_Prop.setter_exposed_scripting) {
        t += line(
          `r = p_Engine->RegisterObjectMethod("${p_Type.scripting_name}", "void set_${i_PropName}(${i_Prop.type.scripting}) property", asMETHODPR(${l_TypeString}, ${i_Prop.setter_name}, (${l_CppType}), void), asCALL_THISCALL);`,
        );
        t += line(
          `LOW_ASSERT(r >= 0, "Failed to expose property setter for ${i_PropName} of ${l_TypeString}.");`,
        );
      }
    } else if (i_Prop.type.scripting == "string") {
      if (i_Prop.getter_exposed_scripting) {
        t += line(
          `r = p_Engine->RegisterObjectMethod("${p_Type.scripting_name}", "${i_Prop.type.scripting} get_${i_PropName}() const property", asFUNCTION(${TYPE_PREFIX}_get_${i_Prop.name}), asCALL_CDECL_OBJFIRST);`,
        );
        t += line(
          `LOW_ASSERT(r >= 0, "Failed to expose property getter for ${i_PropName} of ${l_TypeString}.");`,
        );
      }

      if (i_Prop.setter_exposed_scripting) {
        t += line(
          `r = p_Engine->RegisterObjectMethod("${p_Type.scripting_name}", "void set_${i_PropName}(${i_Prop.type.scripting}) property", asFUNCTION(${TYPE_PREFIX}_set_${i_Prop.name}), asCALL_CDECL_OBJFIRST);`,
        );
        t += line(
          `LOW_ASSERT(r >= 0, "Failed to expose property setter for ${i_PropName} of ${l_TypeString}.");`,
        );
      }
    } else {
      if (i_Prop.getter_exposed_scripting) {
        t += line(
          `r = p_Engine->RegisterObjectMethod("${p_Type.scripting_name}", "${i_Prop.type.scripting}${i_Prop.lens_struct ? "&" : ""} get_${i_PropName}() const property", asMETHOD(${l_TypeString}, ${i_Prop.getter_name}), asCALL_THISCALL);`,
        );
        t += line(
          `LOW_ASSERT(r >= 0, "Failed to expose property getter for ${i_PropName} of ${l_TypeString}.");`,
        );
      }

      if (i_Prop.setter_exposed_scripting) {
        if (i_Prop.type.handle || i_Prop.lens_struct) {
          t += line(
            `r = p_Engine->RegisterObjectMethod("${p_Type.scripting_name}", "void set_${i_PropName}(${i_Prop.type.scripting}${i_Prop.lens_struct ? "&in" : ""}) property", asMETHOD(${l_TypeString}, ${i_Prop.setter_name}), asCALL_THISCALL);`,
          );
        } else {
          t += line(
            `r = p_Engine->RegisterObjectMethod("${p_Type.scripting_name}", "void set_${i_PropName}(${i_Prop.type.scripting}) property", asMETHODPR(${l_TypeString}, ${i_Prop.setter_name}, (${l_CppType}), void), asCALL_THISCALL);`,
          );
        }
        t += line(
          `LOW_ASSERT(r >= 0, "Failed to expose property setter for ${i_PropName} of ${l_TypeString}.");`,
        );
      }
    }
  }
  if (p_Type.functions) {
    for (let [i_FuncName, i_Func] of Object.entries(p_Type.functions)) {
      if (!i_Func.expose_scripting) {
        continue;
      }
      let i_ParamsString = "";
      for (let i_Param of i_Func.parameters) {
        if (i_ParamsString.length != 0) {
          i_ParamsString += ", ";
        }
        i_ParamsString += `${i_Param.type.scripting}`;
      }
      if (i_Func.static) {
        t += line(`r = p_Engine->SetDefaultNamespace("${p_Type.full_scripting_string}");`);
        t += line(`LOW_ASSERT(r >= 0, "Failed to set namespace for ${l_TypeString}.");`);
        t += line(
          `r = p_Engine->RegisterGlobalFunction("${i_Func.return_type.scripting} ${i_FuncName}(${i_ParamsString})", asFUNCTION(${TYPE_PREFIX}_static_func_${i_Func.name}), asCALL_CDECL);`
        );
        t += line(
          `LOW_ASSERT(r >= 0, "Failed to expose function ${i_FuncName} of ${l_TypeString}.");`,
        );

        t += line(`r = p_Engine->SetDefaultNamespace("");`);
        t += line(`LOW_ASSERT(r >= 0, "Failed to reset namespace for ${l_TypeString}.");`);

      } else {
        t += line(
          `r = p_Engine->RegisterObjectMethod("${p_Type.scripting_name}", "${i_Func.return_type.scripting} ${i_FuncName}(${i_ParamsString}) ${i_Func.scripting && i_Func.scripting.property ? "property" : ""}", asFUNCTION(${TYPE_PREFIX}_func_${i_Func.name}), asCALL_CDECL_OBJFIRST);`,
        );
        t += line(
          `LOW_ASSERT(r >= 0, "Failed to expose function ${i_FuncName} of ${l_TypeString}.");`,
        );
      }
    }
  }

  t += empty();
  if (p_Type.scripting_namespace.length > 0) {
    t += line(`r = p_Engine->SetDefaultNamespace("");`);
    t += line(
      `LOW_ASSERT(r >= 0, "Failed to reset namespace after ${l_TypeString}.");`,
    );
  }
  t += empty();

  if (p_Type.scripting_namespace.length > 0) {
    t += line(
      `r = p_Engine->SetDefaultNamespace("${p_Type.full_scripting_string}");`,
    );
  } else {
    t += line(`r = p_Engine->SetDefaultNamespace("${p_Type.scripting_name}");`);
    t += line(
      `LOW_ASSERT(r >= 0, "Failed to set namespace for ${l_TypeString}.");`,
    );
  }

  t += line(
    `r = p_Engine->RegisterGlobalFunction("u16 get_TYPE_ID() property", asFUNCTION(${TYPE_PREFIX}_type_id), asCALL_CDECL);`,
  );
  t += line(
    `LOW_ASSERT(r >= 0, "Failed to expose TYPE_ID for ${l_TypeString}.");`,
  );

  if (p_Type.any_component_type) {
  } else if (!p_Type.private_make) {
    t += line(
      `r = p_Engine->RegisterGlobalFunction("${p_Type.scripting_name} make(Name)", asFUNCTION(${TYPE_PREFIX}_genmake), asCALL_CDECL);`,
    );
    t += line(
      `LOW_ASSERT(r >= 0, "Failed to expose generic make function for ${l_TypeString}.");`,
    );
  }
  if (!p_Type.any_component_type) {
    t += line(
      `r = p_Engine->RegisterGlobalFunction("${p_Type.scripting_name} find_by_name(Name)", asFUNCTION(${TYPE_PREFIX}_genfindbyname), asCALL_CDECL);`,
    );
    t += line(
      `LOW_ASSERT(r >= 0, "Failed to expose generic find by name function for ${l_TypeString}.");`,
    );
  }

  t += line(`r = p_Engine->SetDefaultNamespace("");`);
  t += line(`LOW_ASSERT(r >= 0, "Failed to reset default namespace.");`);

  if (true) {
    const l_MarkerName = `CUSTOM:${p_Type.identifier.toUpperCase()}:EXPOSE`;

    const l_CustomBeginMarker = get_marker_begin(l_MarkerName);
    const l_CustomEndMarker = get_marker_end(l_MarkerName);

    const l_BeginMarkerIndex = find_begin_marker_end(l_OldCode, l_MarkerName);

    let l_CustomCode = "";

    if (l_BeginMarkerIndex >= 0) {
      const l_EndMarkerIndex = find_end_marker_start(l_OldCode, l_MarkerName);

      l_CustomCode = l_OldCode.substring(l_BeginMarkerIndex, l_EndMarkerIndex);
    }
    t += line(l_CustomBeginMarker);
    t += l_CustomCode;
    t += line(l_CustomEndMarker);
    t += empty();
  }

  t += line("}");
  t += empty();

  return t;
}

function main() {
  let l_Path = `${__dirname}/../../`;
  let l_Project = false;
  if (process.argv.length > 2) {
    l_Path = process.argv[2];
    l_Project = true;
  }
  if (!l_Path.endsWith("/") && !l_Path.endsWith("\\")) {
    l_Path += "/";
  }

  let l_GeneratedSomething = false;

  let l_Types = 0;
  if (l_Project) {
    l_Types = collect_types_for_project(l_Path);
  } else {
    l_Types = collect_types_for_low(l_Path);
  }

  const db = build_database_for(l_Path);

  let l_FilePath = `../LowCore/src/LowCoreScriptingRegister.gen.cpp`;

  if (l_Project) {
    // TODO: hardcoded currently
    l_FilePath = `../misteda/modules/Gameplay/src/MtdScriptingRegister.gen.cpp`;
  }

  if (fs.existsSync(l_FilePath)) {
    l_OldCode = read_file(l_FilePath);
  }

  let l_IncludeCode = "";
  l_IncludeCode += line(`#include <angelscript.h>`);
  l_IncludeCode += line(`#include "LowCoreScripting.h"`);
  l_IncludeCode += empty();
  let l_MainCode = "";

  let l_RegisterCode =
    "namespace Low::Core { void register_types(asIScriptEngine* p_Engine) {\n";
  let l_ExposeCode =
    "namespace Low::Core { void expose_types(asIScriptEngine* p_Engine) {\n";

  if (l_Project) {
    // TODO: Hardcoded
  l_RegisterCode =
    "namespace Mtd { void register_types(asIScriptEngine* p_Engine) {\n";
  l_ExposeCode =
    "namespace Mtd { void expose_types(asIScriptEngine* p_Engine) {\n";
  }

  for (const s of l_Types) {
    const i_Type = db.types[s.identifier];
    console.log(i_Type);
    if (!i_Type.scripting_expose) {
      continue;
    }
    const TYPE_PREFIX = `${i_Type.module}_${i_Type.name}`;
    l_IncludeCode += line(i_Type.include_line);
    l_MainCode += generate_type_api(i_Type, db);
    l_ExposeCode += line(`expose_${TYPE_PREFIX}(p_Engine);`);
    l_RegisterCode += line(`register_${TYPE_PREFIX}(p_Engine);`);
  }
  l_RegisterCode += "}}";
  l_ExposeCode += "}}";

  const l_FileContent = `${l_IncludeCode}\n${l_MainCode}\n\n${l_RegisterCode}${l_ExposeCode}`;

  const l_Formatted = format(l_FilePath, l_FileContent);
  save_file(l_FilePath, l_Formatted);
  console.log("✔️ Finished generating scripting API");
}

main();
