#include "Tracing.hpp"

#include <iostream>
#include <string>
#include <unordered_set>

namespace samet::tracing {

struct TransparentHash {
    using is_transparent = void;

    size_t operator()(std::string_view const sv) const noexcept {
        return std::hash<std::string_view>{}(sv);
    }

    size_t operator()(std::string const & s) const noexcept {
        return std::hash<std::string_view>{}(s);
    }
};

struct TransparentEqual {
    using is_transparent = void;

    bool operator()(std::string_view const lhs, std::string_view const rhs) const noexcept {
        return lhs == rhs;
    }

    bool operator()(std::string const & lhs, std::string const & rhs) const noexcept {
        return lhs == rhs;
    }
};

std::unordered_set<std::string, TransparentHash, TransparentEqual> enabled_tags;

void enable_trace(std::string_view const tag) {
    enabled_tags.insert(std::string(tag));
}

bool is_trace_enabled(std::string_view const tag) {
    return enabled_tags.contains(tag);
}

void trace(std::string_view const tag, std::string_view const msg) {
    std::cout << '[' << tag << "] " << msg << std::endl;
}
} // namespace samet::tracing