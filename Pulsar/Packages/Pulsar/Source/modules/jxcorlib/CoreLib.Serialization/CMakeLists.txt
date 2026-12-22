
project(jxcorlib.ser)

if ("${CMAKE_CXX_COMPILER_ID}" STREQUAL "MSVC")
	add_compile_options("/utf-8")
endif()

add_library(jxcorlib.ser STATIC OBJECT "JsonSerializer.h" "JsonSerializer.cpp" "Assembly.h" "DataSerializer.h" "DataSerializer.cpp" "Value.h" "Value.cpp" "NodeAccessor.h" "NodeAccessor.cpp" "ValueDiff.h" "ValueDiff.cpp" "ReadWriteValue.h" "ReadWriteValue.cpp" "JsonFormat.h" "JsonFormat.cpp")
