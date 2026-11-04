#pragma once
#include "ArchiveValue.h"

#include <memory>
#include <string>
#include <string_view>

namespace jxcorlib::ser::json
{
    std::unique_ptr<ArchiveValue> Parse(std::string_view text);
    std::string Stringify(const ArchiveValue& value, bool readable = false);
}
