#ifndef SAMET_FORMATTING_HPP
#define SAMET_FORMATTING_HPP

#include "Types.hpp"

#include <format>

template <>
struct std::formatter<samet::sat::Variable> {
    constexpr auto parse(std::format_parse_context & ctx) {
        return ctx.begin();
    }

    template <typename FormatContext>
    auto format(samet::sat::Variable const & var, FormatContext & ctx) const {
        return std::format_to(ctx.out(), "{}", var.index);
    }
};

template <>
struct std::formatter<samet::sat::Literal> {
    constexpr auto parse(std::format_parse_context & ctx) {
        return ctx.begin();
    }

    template <typename FormatContext>
    auto format(samet::sat::Literal const & lit, FormatContext & ctx) const {
        if (lit.is_negated()) {
            return std::format_to(ctx.out(), "-{}", lit.var());
        }
        return std::format_to(ctx.out(), "{}", lit.var());
    }
};

template <>
struct std::formatter<samet::sat::Clause> {
    constexpr auto parse(std::format_parse_context & ctx) {
        return ctx.begin();
    }

    template <typename FormatContext>
    auto format(samet::sat::Clause const & clause, FormatContext & ctx) const {
        auto out = ctx.out();
        for (auto lit : clause) {
            out = std::format_to(out, "{} ", lit);
        }
        return out;
    }
};

#endif //SAMET_FORMATTING_HPP
