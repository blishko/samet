#include <smt/cdcl/internal/Preprocessor.hpp>

#include <terms/TermVisitor.hpp>
#include <terms/TermRewriter.hpp>

#include <utils/Macros.hpp>
#include <utils/Todo.hpp>

#include <algorithm>

namespace samet::smt::preprocessing {

using namespace samet::terms;

namespace {
using ReferenceCounts = std::unordered_map<int32_t, uint32_t>;

class ReferenceCounterConfig : public DefaultVisitorConfig {
public:
    explicit ReferenceCounterConfig(TermManager & tm) : tm(tm) {}

    void visit(term_t const t) override {
        if (tm.get_kind(t) == Kind::OR_TERM) {
            for (term_t const arg : tm.get_args(t)) {
                reference_counts[index_of(arg)]++;
            }
        }
    }

    ReferenceCounts && extract_counts() { return std::move(reference_counts); }
private:
    TermManager & tm;
    ReferenceCounts reference_counts;
};

class ReferenceCounter {
public:
    explicit ReferenceCounter(TermManager & tm) : config(tm), visitor(tm, config) {}
    ReferenceCounts run(std::span<const term_t> const formulae) && {
        visitor.visit(formulae);
        return config.extract_counts();
    }
private:
    ReferenceCounterConfig config;
    Visitor<ReferenceCounterConfig> visitor;
};

class ArityRewriterConfig final : public DefaultRewriterConfig {
public:
    ArityRewriterConfig(TermManager & tm, ReferenceCounts const & reference_counts) : tm(tm), reference_counts(reference_counts) {}
    term_t rewrite(term_t const term) override {
        if (tm.get_kind(term) != Kind::OR_TERM) { return term; }
        auto const & args = tm.get_args(term);
        auto matching = [&](term_t const child) {
            if (tm.get_kind(child) != Kind::OR_TERM or is_negated(child)) { return false; }
            auto const it = reference_counts.find(index_of(child));
            return it == reference_counts.end() or it->second == 1;
        };
        if (std::ranges::none_of(args, matching)) { return term; }
        std::vector<term_t> new_args;
        new_args.reserve(args.size() + 1);
        for (term_t const arg : tm.get_args(term)) {
            if (matching(arg)) {
                for (term_t const grand_child : tm.get_args(arg)) {
                    new_args.push_back(grand_child);
                }
            } else {
                new_args.push_back(arg);
            }
        }
        auto const new_positive_term = tm.mk_or(new_args);
        return is_negated(term) ? opposite_term(new_positive_term) : new_positive_term;
    }
private:
    TermManager & tm;
    ReferenceCounts const & reference_counts;
};

class ArityRewriter {
public:
    ArityRewriter(TermManager & tm, ReferenceCounts const & reference_counts) : config(tm, reference_counts), rewriter(tm, config) {}
    term_t rewrite(term_t const fla) {
        return rewriter.rewrite(fla);
    }

private:
    ArityRewriterConfig config;
    Rewriter<ArityRewriterConfig> rewriter;
};

class ConstantPropagator {
public:
    explicit ConstantPropagator(TermManager & tm) : tm{tm} {}
    using substitution_t = Preprocessor::Substitutions;
    /// Returns the substitutions that it applied
    substitution_t rewrite(std::span<term_t> flas);
private:
    substitution_t extract_substitutions(std::span<term_t> flas);
    TermManager & tm;
};

ConstantPropagator::substitution_t ConstantPropagator::extract_substitutions(std::span<term_t> flas) {
    substitution_t constant_substitutions;
    std::vector<term_t> stack;
    stack.reserve(flas.size());
    std::unordered_set<term_t> visited;
    auto enqueue = [&](term_t const t) {
        auto [_, inserted] = visited.insert(t);
        if (inserted) {
            stack.push_back(t);
        }
    };
    for (term_t const fla : flas) {
        enqueue(fla);
    }
    while (not stack.empty()) {
        term_t const t = stack.back();
        stack.pop_back();
        if (tm.get_kind(t) == Kind::OR_TERM and is_negated(t)) {
            for (term_t const ch : tm.get_args(t)) {
                enqueue(opposite_term(ch));
            }
            continue;
        }
        if (not is_negated(t) and tm.get_kind(t) == Kind::ARITH_BINARY_EQ_ATOM) {
            auto args = tm.get_args(t);
            VERIFY(args.size() == 2);
            term_t lhs = args[0];
            term_t rhs = args[1];
            VERIFY(tm.get_kind(lhs) == Kind::UNINTERPRETED_TERM);
            if (tm.get_kind(rhs) == Kind::ARITH_CONSTANT) {
                constant_substitutions.insert({lhs, rhs});
            }
            continue;
        }
        if (not is_negated(t) and tm.get_kind(t) == Kind::ARITH_EQ_ATOM) {
            auto args = tm.get_args(t);
            VERIFY(args.size() == 1);
            term_t lhs = args[0];
            if (tm.get_kind(lhs) == Kind::UNINTERPRETED_TERM) {
                constant_substitutions.insert({lhs, tm.mk_rational_constant(0)});
            }
            continue;
        }
    }
    return constant_substitutions;
}

class ConstantPropagatorRewritingConfig final : DefaultRewriterConfig {
public:
    explicit ConstantPropagatorRewritingConfig(ConstantPropagator::substitution_t substitutions)
        : substitutions(std::move(substitutions)) {}
    term_t rewrite(term_t const term) override {
        auto const it = substitutions.find(term);
        return it == substitutions.end() ? term : it->second;
    }
private:
    ConstantPropagator::substitution_t substitutions;
};

ConstantPropagator::substitution_t ConstantPropagator::rewrite(std::span<term_t> flas) {
    auto substitutions = extract_substitutions(flas);
    ConstantPropagatorRewritingConfig config{substitutions};
    Rewriter<ConstantPropagatorRewritingConfig> rewriter(tm, config);
    for (term_t & fla : flas) {
        fla = rewriter.rewrite(fla);
    }
    return substitutions;
}

} // namespace

Preprocessor::Result Preprocessor::rewrite(std::vector<term_t> formulae) {
    auto substitutions = ConstantPropagator(tm).rewrite(formulae);
    auto const ref_counts = ReferenceCounter(tm).run(formulae);
    ArityRewriter rewriter(tm, ref_counts);
    for (auto & fla : formulae) {
        fla = rewriter.rewrite(fla);
    }
    return {.formulae = std::move(formulae), .substitutions = std::move(substitutions)};
}
} // namespace samet::smt::preprocessing