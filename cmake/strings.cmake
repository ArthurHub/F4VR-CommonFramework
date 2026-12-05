# The translators' template of a mod's texts, for its release: the mod's English file followed by the framework's,
# in one file, so a translation file has every key the mod shows (src/core/common/Texts.h). For a mod's packaging
# script, in script mode as well:
#
#   include("${F4CF_PATH}/cmake/strings.cmake")
#   f4cf_write_strings_template("${ROOT_DIR}/data/strings/MyMod_en.txt" "${STAGE}/Interface/Translations/MyMod_en.txt")
#
# Each file is UTF-8, and a byte order mark at its start is left out, as it would make the next file's first line no
# text.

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

function(f4cf_write_strings_template mod_english output)
  _f4cf_read_strings_file("${mod_english}" mod)
  _f4cf_read_strings_file("${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../data/strings/f4cf_en.txt" framework)
  file(WRITE "${output}" "${mod}\n${framework}")
endfunction()
