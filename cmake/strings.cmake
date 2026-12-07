# A mod's texts as the game reads them (src/core/common/Texts.h). The mod keeps them in data/strings/, one set for both
# games: its English, <Name>_en.txt, and each translation beside it, <Name>_<language>.txt. They are written into
# Interface/Translations/ under the name the mod loads them by, its target's name, so the VR build and the flat one
# read the same files under their own names. The English is followed by the framework's, so a translator's file has
# every key the mod shows. For a mod's packaging script, in script mode as well:
#
#   include("${F4CF_PATH}/cmake/strings.cmake")
#   f4cf_write_strings("${ROOT_DIR}/data/strings/MyMod_en.txt" "${STAGE}/Interface/Translations" ${PROJECT_NAME})
#
# Run as a script, it writes them as f4cf_copy_to_game's STRINGS does on each build:
#
#   cmake -DMOD_ENGLISH=<mod's English file> -DOUTPUT_DIR=<folder> -DNAME=<name> -P cmake/strings.cmake
#
# Each file is UTF-8, or a translation UTF-16 with its byte order mark, as the game's own are. The English's byte order
# mark is left out, as it would make the framework's first line no text. A translation is copied as it is.

# A text file's content without a UTF-8 byte order mark at its start, ending with a line break.
function(_f4cf_read_strings_file file out)
  file(READ "${file}" head LIMIT 3 HEX)
  if(head STREQUAL "efbbbf")
    file(READ "${file}" content OFFSET 3)
  else()
    file(READ "${file}" content)
  endif()
  if(NOT content MATCHES "\n$")
    string(APPEND content "\n")
  endif()
  set(${out} "${content}" PARENT_SCOPE)
endfunction()

# The translations beside a mod's English file, <Name>_<language>.txt with a language of letters alone (<Name>_Other_en.txt
# is another set's file): <out_files> the files, <out_languages> their languages in the same order.
function(_f4cf_strings_translations mod_english out_files out_languages)
  cmake_path(GET mod_english FILENAME english_file)
  if(NOT english_file MATCHES "^(.+)_en\\.txt$")
    message(FATAL_ERROR "strings.cmake: the English file '${mod_english}' is not named <Name>_en.txt")
  endif()
  set(base "${CMAKE_MATCH_1}")
  cmake_path(GET mod_english PARENT_PATH strings_dir)
  file(GLOB candidates LIST_DIRECTORIES false "${strings_dir}/${base}_*.txt")
  list(SORT candidates)
  string(LENGTH "${base}_" prefix_length)
  set(files "")
  set(languages "")
  foreach(candidate IN LISTS candidates)
    cmake_path(GET candidate FILENAME file)
    string(SUBSTRING "${file}" ${prefix_length} -1 rest)
    if(rest MATCHES "^([A-Za-z]+)\\.txt$" AND NOT CMAKE_MATCH_1 STREQUAL "en")
      list(APPEND files "${candidate}")
      list(APPEND languages "${CMAKE_MATCH_1}")
    endif()
  endforeach()
  set(${out_files} "${files}" PARENT_SCOPE)
  set(${out_languages} "${languages}" PARENT_SCOPE)
endfunction()

# Writes <output_dir>/<name>_en.txt, the mod's English and the framework's, and each translation beside the English
# file as <output_dir>/<name>_<language>.txt.
function(f4cf_write_strings mod_english output_dir name)
  _f4cf_strings_translations("${mod_english}" translations languages)
  _f4cf_read_strings_file("${mod_english}" mod)
  _f4cf_read_strings_file("${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../data/strings/f4cf_en.txt" framework)
  file(WRITE "${output_dir}/${name}_en.txt" "${mod}\n${framework}")
  foreach(translation language IN ZIP_LISTS translations languages)
    file(COPY_FILE "${translation}" "${output_dir}/${name}_${language}.txt" ONLY_IF_DIFFERENT)
  endforeach()
endfunction()

# run as a script, not included: write the files it is given
if(CMAKE_SCRIPT_MODE_FILE STREQUAL CMAKE_CURRENT_LIST_FILE)
  if(NOT DEFINED MOD_ENGLISH OR NOT DEFINED OUTPUT_DIR OR NOT DEFINED NAME)
    message(FATAL_ERROR "strings.cmake: give -DMOD_ENGLISH=<file>, -DOUTPUT_DIR=<folder> and -DNAME=<name>")
  endif()
  f4cf_write_strings("${MOD_ENGLISH}" "${OUTPUT_DIR}" "${NAME}")
endif()
