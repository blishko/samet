#include "Internalizer.hpp"

#include <utils/Todo.hpp>

#include <algorithm>

namespace samet::smt::cdcl {

using namespace samet::terms;

void InternalizerConfig::visit(term_t const term) {
    auto const kind = tm.get_kind(term);
    switch (kind) {
        case Kind::CONSTANT_TERM:
            if (positive_term(term) != tm.get_true_term()) {
                throw std::logic_error("Unhandled constant term in internalizer");
            }
            return;
        case Kind::ARITH_CONSTANT:
            return;
        case Kind::UNINTERPRETED_TERM: // "global constant" a.k.a "variable"
            delegate.notify_new_variable(term);
            return;
        case Kind::ITE_TERM:
            delegate.notify_new_ite(term);
            return;
        case Kind::APP_TERM:
            TODO;
        case Kind::EQ_TERM:
            TODO;
        case Kind::DISTINCT_TERM:
            TODO;
        case Kind::OR_TERM: {
            auto args = tm.get_args(term);
            assert(args.size() >= 2);
            assert(std::all_of(args.begin(), args.end(), [&](term_t const t){ return tm.has_bool_type(t); }));
            sat::Literal lit = delegate.notify_new_complex_bool_term(positive_term(term));
            std::vector<sat::Literal> arg_literals;
            arg_literals.reserve(args.size() + 1);
            for (term_t const arg : args) {
                arg_literals.push_back(delegate.get_sat_literal(arg));
            }
            // binary clauses
            for (auto arg_lit : arg_literals) {
                delegate.assert_defining_clause_for(term, sat::Clause({lit, ~arg_lit}));
            }
            // big clause
            arg_literals.push_back(~lit);
            delegate.assert_defining_clause_for(term, sat::Clause(std::move(arg_literals)));
            return;
        }
        case Kind::XOR_TERM:
            TODO;
        case Kind::ARITH_EQ_ATOM:
        case Kind::ARITH_GE_ATOM:
        case Kind::ARITH_BINARY_EQ_ATOM:
            delegate.notify_new_theory_atom(term);
        case Kind::ARITH_PRODUCT:
        case Kind::ARITH_POLY:
            return;
    }
    assert(false);
    throw std::logic_error("UNREACHABLE!");
}
} // namespace
