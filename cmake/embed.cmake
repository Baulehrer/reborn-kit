# cmake -DOUT=... -DITEMS=list.txt -P embed.cmake: files as arrays, each followed by a zero. Every line of the list
# is name|file.
cmake_minimum_required(VERSION 3.20)
file(STRINGS "${ITEMS}" entries)
set(code "#include \"canvas_impl.hpp\"\nnamespace reborn::data {\n")
foreach(item IN LISTS entries)
    string(REPLACE "|" ";" pair "${item}")
    list(GET pair 0 name)
    list(GET pair 1 file)
    file(READ "${file}" hex HEX)
    string(LENGTH "${hex}" length)
    math(EXPR length "${length} / 2")
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${hex}")
    string(APPEND code "static const unsigned char ${name}Bytes[] = {${bytes}0};\n"
                       "const Blob ${name}{${name}Bytes, ${length}};\n")
endforeach()
string(APPEND code "}\n")
file(WRITE "${OUT}" "${code}")
