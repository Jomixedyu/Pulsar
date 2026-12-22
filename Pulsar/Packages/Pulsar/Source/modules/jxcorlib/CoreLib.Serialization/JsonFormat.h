#pragma once
#include "Value.h"

#include <memory>
#include <string>
#include <string_view>

namespace jxcorlib::ser::json
{
    std::unique_ptr<Value> Parse(std::string_view text);
    std::string Stringify(const Value& value, bool readable = false);
}
