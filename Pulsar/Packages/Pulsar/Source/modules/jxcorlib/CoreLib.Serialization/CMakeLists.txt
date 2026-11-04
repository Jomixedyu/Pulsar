
project(jxcorlib.ser)

if ("${CMAKE_CXX_COMPILER_ID}" STREQUAL "MSVC")
	add_compile_options("/utf-8")
endif()

add_library(jxcorlib.ser STATIC OBJECT "JsonSerializer.h" "JsonSerializer.cpp" "Assembly.h" "DataSerializer.h" "DataSerializer.cpp" "ArchiveValue.h" "ArchiveValue.cpp" "Archive.h" "Archive.cpp" "ArchiveDiff.h" "ArchiveDiff.cpp" "ReadWriteArchiveValue.h" "ReadWriteArchiveValue.cpp" "BlobManager.h" "BlobManager.cpp" "JsonFormat.h" "JsonFormat.cpp")
