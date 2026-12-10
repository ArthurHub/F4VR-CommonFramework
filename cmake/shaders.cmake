# Compiles the framework's shaders at build time. Included by the framework's CMakeLists.txt, which lists its shaders:
#
#   f4cf_compile_shader(<target> <file.hlsl> <namespace> <symbol> [DEPENDS <header>...])
#
# The Windows SDK's fxc compiles the file into its bytecode, which is the same on every machine (the driver turns it into
# the GPU's own code as the shader is created), and cmake/embed-binary.cmake makes it a source of <target> defining
# <namespace>::<symbol>[] and <symbol>_SIZE, so the game compiles no HLSL. The file's name ends in VS or PS for its
# profile. A shader includes a framework header by its path under src/, listed in DEPENDS so a change of it rebuilds the
# shader. fxc is found in the SDK Visual Studio targets, else the newest installed; F4CF_FXC overrides it.

set(_F4CF_SHADERS_SOURCE_DIR "${CMAKE_CURRENT_LIST_DIR}/../src")
cmake_path(NORMAL_PATH _F4CF_SHADERS_SOURCE_DIR)
set(_F4CF_EMBED_BINARY "${CMAKE_CURRENT_LIST_DIR}/embed-binary.cmake")

if(NOT F4CF_FXC)
  cmake_host_system_information(RESULT _F4CF_KITS_ROOT QUERY WINDOWS_REGISTRY "HKLM/SOFTWARE/Microsoft/Windows Kits/Installed Roots" VALUE "KitsRoot10")
  file(TO_CMAKE_PATH "${_F4CF_KITS_ROOT}" _F4CF_KITS_ROOT)
  set(_F4CF_FXC_HINTS "")
  if(CMAKE_VS_WINDOWS_TARGET_PLATFORM_VERSION)
    list(APPEND _F4CF_FXC_HINTS "${_F4CF_KITS_ROOT}/bin/${CMAKE_VS_WINDOWS_TARGET_PLATFORM_VERSION}/x64")
  endif()
  file(GLOB _F4CF_SDK_BINS LIST_DIRECTORIES true "${_F4CF_KITS_ROOT}/bin/10.*")
  list(SORT _F4CF_SDK_BINS COMPARE NATURAL ORDER DESCENDING)
  foreach(_F4CF_SDK_BIN IN LISTS _F4CF_SDK_BINS)
    list(APPEND _F4CF_FXC_HINTS "${_F4CF_SDK_BIN}/x64")
  endforeach()
endif()
find_program(F4CF_FXC fxc HINTS ${_F4CF_FXC_HINTS} REQUIRED DOC "The Windows SDK's shader compiler, which compiles the framework's shaders at build time")

function(f4cf_compile_shader target file namespace symbol)
  cmake_parse_arguments(PARSE_ARGV 4 arg "" "" "DEPENDS")

  get_filename_component(name "${file}" NAME_WE)
  if(name MATCHES "VS$")
    set(profile vs_5_0)
  elseif(name MATCHES "PS$")
    set(profile ps_5_0)
  else()
    message(FATAL_ERROR "f4cf_compile_shader: '${file}' ends in neither VS nor PS")
  endif()

  file(RELATIVE_PATH relative "${_F4CF_SHADERS_SOURCE_DIR}" "${file}")
  string(MAKE_C_IDENTIFIER "${relative}" id)
  set(bytecode "${CMAKE_CURRENT_BINARY_DIR}/generated/shaders/${id}.cso")
  set(source "${CMAKE_CURRENT_BINARY_DIR}/generated/shaders/${id}.cpp")
  add_custom_command(
    OUTPUT "${source}"
    # the flags D3DCompile was given: strict, column-major matrices, the default optimization; and warnings as errors
    COMMAND "${F4CF_FXC}" /nologo /T ${profile} /E main /Ges /Zpc /WX /I "${_F4CF_SHADERS_SOURCE_DIR}" /Fo "${bytecode}" "${file}"
    COMMAND "${CMAKE_COMMAND}" "-DINPUT=${bytecode}" "-DOUTPUT=${source}" -DNAMESPACE=${namespace} -DSYMBOL=${symbol} -P "${_F4CF_EMBED_BINARY}"
    DEPENDS "${file}" ${arg_DEPENDS} "${_F4CF_EMBED_BINARY}"
    COMMENT "Compiling shader ${relative}"
    VERBATIM
  )
  set_source_files_properties("${source}" PROPERTIES GENERATED TRUE SKIP_PRECOMPILE_HEADERS ON)
  # listed for the IDE only: Visual Studio would otherwise compile a .hlsl itself
  set_source_files_properties("${file}" PROPERTIES HEADER_FILE_ONLY TRUE VS_TOOL_OVERRIDE "None")
  target_sources(${target} PRIVATE "${source}" "${file}")
  source_group("Generated Files" FILES "${source}")
  # beside its code in the IDE, as the framework's sources are grouped
  source_group(TREE "${_F4CF_SHADERS_SOURCE_DIR}/.." FILES "${file}")
endfunction()
