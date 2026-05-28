#include <smt/cdcl/internal/Preprocessor.hpp>

#include <terms/TermVisitor.hpp>
#include <terms/TermRewriter.hpp>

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

class ArityRewriterConfig : public DefaultRewriterConfig {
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

} // namespace

std::vector<term_t> Preprocessor::rewrite(std::vector<term_t> const & formulae) {
    auto const ref_counts = ReferenceCounter(tm).run(formulae);
    ArityRewriter rewriter(tm, ref_counts);
    auto res = formulae;
    for (auto & fla : res) {
        fla = rewriter.rewrite(fla);
    }
    return res;
}
} // namespace samet::smt::preprocessing