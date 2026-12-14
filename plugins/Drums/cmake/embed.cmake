# Writes a C++ file with the given files as byte arrays (see Source/Embedded.h).
# cmake -DOUT=<file.cpp> -DLIST=<presets|wavetables|ui> -DFILES=<a;b;c> -P embed.cmake

set(_body "#include \"${CMAKE_CURRENT_LIST_DIR}/../../Shared/Embedded.h\"\n\nnamespace\n{\n")
set(_entries "")
set(_n 0)

foreach(_file IN LISTS FILES)
    get_filename_component(_name "${_file}" NAME)
    file(READ "${_file}" _hex HEX)
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," _bytes "${_hex}")
    file(SIZE "${_file}" _size)
    string(APPEND _body "    const unsigned char data${_n}[] = { ${_bytes} 0 };\n")
    string(APPEND _entries "        { \"${_name}\", data${_n}, ${_size} },\n")
    math(EXPR _n "${_n} + 1")
endforeach()

string(APPEND _body "    const EmbeddedFile files[] = {\n${_entries}        { nullptr, nullptr, 0 }\n    };\n}\n\n")
string(APPEND _body "const EmbeddedList Embedded::${LIST} { files, ${_n} };\n")

file(WRITE "${OUT}.tmp" "${_body}")
file(COPY_FILE "${OUT}.tmp" "${OUT}" ONLY_IF_DIFFERENT)
file(REMOVE "${OUT}.tmp")
