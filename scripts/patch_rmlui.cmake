set(FILE "Source/Core/DataViewDefault.cpp")
file(READ "${FILE}" SOURCE)
string(REPLACE "DataViewFor::DataViewFor(Element* element) : DataView(element, 0) {}"
        "DataViewFor::DataViewFor(Element* element) : DataView(element, -1) {}" PATCHED "${SOURCE}")
if (NOT PATCHED STREQUAL SOURCE)
    file(WRITE "${FILE}" "${PATCHED}")
endif ()
