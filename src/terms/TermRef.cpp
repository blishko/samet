#include "TermRef.hpp"

#include "TermManager.hpp"

#include <utils/Macros.hpp>
#include <utils/Todo.hpp>

#include <format>
#include <sstream>

namespace samet::terms {
std::string TermRef::pp() {
    auto const kind = tm.get_kind(t);
    switch (kind) {
        case Kind::UNINTERPRETED_TERM:
            return std::format("x{}", t.x);
        case Kind::ARITH_PRODUCT: {
            auto const v = tm.var_of_product(t);
            auto const c = tm.coeff_of_product(t);
            assert(not is_zero(c));
            bool const display_coeff = not is_one(c);
            return std::format("{}{}", (display_coeff ? c.pp() + "*" : ""), TermRef{tm, v}.pp());
        }
        case Kind::ARITH_POLY: {
            auto const args = tm.get_args(t);
            std::ostringstream oss;
            for (size_t i = 0; i < args.size(); ++i) {
                if (i > 0) oss << " + ";
                oss << TermRef{tm, args[i]}.pp();
            }
            return oss.str();
        }
        default:
            SHOULD_BE_UNREACHABLE;
    }
}
} // namespace samet::terms