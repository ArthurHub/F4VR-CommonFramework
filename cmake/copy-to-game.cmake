# Copies a mod's build into the game on each build, for a developer's own MO2 mod folder or game Data folder. Included by
# the framework's CMakeLists.txt, so a mod that adds the framework with add_subdirectory calls it after its target:
#
#   f4cf_copy_to_game(${PROJECT_NAME} DATA_DIRS "${ROOT_DIR}/data/mod" STRINGS "${ROOT_DIR}/data/strings/MyMod_en.txt")
#
# STRINGS, optional, is the mod's English texts file, data/strings/<Name>_en.txt (core/common/Texts.h): each build
# writes it with the framework's English, and each translation beside it, into <path>/Interface/Translations/ as
# <target>_<language>.txt, as the release has them (cmake/strings.cmake). The mod reads its texts from there, and
# Mods Config FO4 VR the texts of its config spec's $ tokens.
#
# It reads the cache variables a mod's CMakeUserPresets.json sets:
# - POST_BUILD_COPY_PLUGIN: ON to copy; anything else copies nothing.
# - COPY_PLUGIN_BASE_PATH: the folders to copy to, separated by ';'. The DLL and its .pdb go to <path>/F4SE/Plugins/,
#   and each DATA_DIRS folder's content to <path>/, as the release archive lays them out.
# - COPY_PLUGIN_CONFIGURATIONS: the build configurations to copy on: "all" (default), or a ';' separated list such as
#   "Release;Tracy" (case-insensitive).
#
# The DLL is copied after it links. The data is copied by the target <target>_copy_data, which the plugin depends on
# and which has no output, so it runs on every build of the plugin, even when the DLL is up to date: an edited config
# spec or translation reaches the game with any build. Only a file whose content differs is copied, and a file deleted
# or renamed in the mod stays in the game folder until removed there.

function(f4cf_copy_to_game target)
  cmake_parse_arguments(PARSE_ARGV 1 arg "" "STRINGS" "DATA_DIRS")

  set(COPY_PLUGIN_CONFIGURATIONS "all" CACHE STRING "Build configurations the copy to the game runs for: 'all' or a ';' separated list")
  if(NOT POST_BUILD_COPY_PLUGIN)
    message(">>> No copy to the game")
    return()
  endif()
  if(NOT DEFINED COPY_PLUGIN_BASE_PATH)
    message(FATAL_ERROR "Variable 'COPY_PLUGIN_BASE_PATH' is not defined but 'POST_BUILD_COPY_PLUGIN' is true!")
  endif()

  set(data_dirs "")
  foreach(dir IN LISTS arg_DATA_DIRS)
    cmake_path(ABSOLUTE_PATH dir BASE_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" NORMALIZE OUTPUT_VARIABLE dir)
    if(NOT IS_DIRECTORY "${dir}")
      message(FATAL_ERROR "f4cf_copy_to_game: the data folder '${dir}' does not exist")
    endif()
    list(APPEND data_dirs "${dir}")
  endforeach()

  # the texts are written into a folder of the build on each build, and copied with the data folders
  set(strings_command "")
  if(arg_STRINGS)
    cmake_path(ABSOLUTE_PATH arg_STRINGS BASE_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" NORMALIZE OUTPUT_VARIABLE strings_file)
    if(NOT EXISTS "${strings_file}")
      message(FATAL_ERROR "f4cf_copy_to_game: the strings file '${strings_file}' does not exist")
    endif()
    set(strings_dir "${CMAKE_CURRENT_BINARY_DIR}/${target}_strings")
    set(strings_command "${CMAKE_COMMAND};-DMOD_ENGLISH=${strings_file};-DOUTPUT_DIR=${strings_dir}/Interface/Translations;-DNAME=${target};-P;${CMAKE_CURRENT_FUNCTION_LIST_DIR}/strings.cmake")
    string(REPLACE ";" "$<SEMICOLON>" strings_command "${strings_command}")
    list(APPEND data_dirs "${strings_dir}")
  endif()

  # Resolved per configuration at generate time: $<CONFIG:a,b> is 1 when building any of them
  string(TOLOWER "${COPY_PLUGIN_CONFIGURATIONS}" configs)
  if(configs STREQUAL "all")
    set(enabled 1)
  else()
    if(CMAKE_CONFIGURATION_TYPES)
      string(TOLOWER "${CMAKE_CONFIGURATION_TYPES}" known_configs)
      foreach(config IN LISTS configs)
        if(NOT config IN_LIST known_configs)
          message(FATAL_ERROR "COPY_PLUGIN_CONFIGURATIONS has unknown configuration '${config}', expected 'all' or any of: ${CMAKE_CONFIGURATION_TYPES}")
        endif()
      endforeach()
    endif()
    string(REPLACE ";" "," configs "${configs}")
    set(enabled "$<CONFIG:${configs}>")
  endif()
  set(skipped "$<$<NOT:${enabled}>:${CMAKE_COMMAND};-E;echo;Skipping: $<CONFIG> is not in COPY_PLUGIN_CONFIGURATIONS>")

  # Each command is wrapped in $<cond:...> so it expands to nothing, and is dropped, for the configurations it does not run on
  set(data_commands "")
  message(">>> Copy to the game on '${COPY_PLUGIN_CONFIGURATIONS}' configurations, to:")
  foreach(base_path IN LISTS COPY_PLUGIN_BASE_PATH)
    set(plugins_dir "${base_path}/F4SE/Plugins")
    message("    ${plugins_dir}/")
    add_custom_command(
      TARGET ${target}
      POST_BUILD
      COMMENT "Post build copy of ${target}.dll and .pdb to plugins folder: '${plugins_dir}/'"
      COMMAND "$<${enabled}:${CMAKE_COMMAND};-E;make_directory;${plugins_dir}>"
      COMMAND "$<${enabled}:${CMAKE_COMMAND};-E;copy;$<TARGET_FILE:${target}>;$<TARGET_PDB_FILE:${target}>;${plugins_dir}>"
      COMMAND "${skipped}"
      COMMAND_EXPAND_LISTS
    )
    if(data_dirs)
      message("    ${base_path}/ (data)")
      # the list is expanded into add_custom_target's arguments, so the command's own ';' are $<SEMICOLON> until then
      string(REPLACE ";" "$<SEMICOLON>" command "${CMAKE_COMMAND};-E;copy_directory_if_different;${data_dirs};${base_path}")
      list(APPEND data_commands COMMAND "$<${enabled}:${command}>")
    endif()
  endforeach()

  if(data_commands)
    if(strings_command)
      list(PREPEND data_commands COMMAND "$<${enabled}:${strings_command}>")
    endif()
    add_custom_target(${target}_copy_data
      ${data_commands}
      COMMAND "${skipped}"
      COMMENT "Copy of ${target}'s changed data files to the game"
      COMMAND_EXPAND_LISTS
    )
    add_dependencies(${target} ${target}_copy_data)
  endif()
endfunction()
