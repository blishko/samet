#ifndef SAMET_TERMREWRITER_HPP
#define SAMET_TERMREWRITER_HPP

#include <terms/TermManager.hpp>
#include <utils/Macros.hpp>

#include <cassert>
#include <unordered_map>
#include <vector>

namespace samet::terms {

/// Rewrites every term once, even if it occurs in several formulae or with both signs.
/// The config gets only positive terms and must always rewrite a term in the same way.
template<typename TConfig> class Rewriter {

protected:
    TermManager & tm;
    TConfig & cfg;
    std::unordered_map<term_t, term_t> new_forms; // Of all processed terms, also unchanged ones; the keys are positive

    [[nodiscard]] term_t new_form(term_t const term) const {
        term_t const rewritten = new_forms.at(positive_term(term));
        return is_negated(term) ? opposite_term(rewritten) : rewritten;
    }

public:
    Rewriter(TermManager & tm, TConfig & cfg) : tm(tm), cfg(cfg) {}

    term_t rewrite(term_t root) {
        struct DFSEntry {
            explicit DFSEntry(term_t const term) : term(term) {}
            term_t term;
            unsigned int next_child = 0;
        };

        std::vector<DFSEntry> to_process;
        std::vector<term_t> aux_args;
        auto is_processed = [this](term_t const term) { return new_forms.contains(positive_term(term)); };

        if (not is_processed(root)) { to_process.emplace_back(positive_term(root)); }
        while (not to_process.empty()) {
            auto & current_entry = to_process.back();
            term_t current_term = current_entry.term;
            assert(not is_processed(current_term));
            auto children = tm.get_args(current_term);
            if (current_entry.next_child < children.size())
            {
                term_t next_child = children[current_entry.next_child];
                ++current_entry.next_child;
                if (not is_processed(next_child)) { to_process.emplace_back(positive_term(next_child)); }
                continue;
            }
            // If we are here, we have already processed all children
            VERIFY(not is_negated(current_term));
            bool needs_change = false;
            for (term_t child : children) {
                term_t newChild = new_form(child);
                needs_change |= newChild != child;
                assert(tm.get_type(child) == tm.get_type(newChild));
                aux_args.push_back(newChild);
            }
            term_t new_term = needs_change ? tm.mk_term(tm.get_kind(current_term), aux_args) : current_term;
            aux_args.clear();
            term_t rewritten = cfg.rewrite(positive_term(new_term));
            if (is_negated(new_term)) { rewritten = opposite_term(rewritten); }
            assert(tm.get_type(current_term) == tm.get_type(rewritten));
            new_forms.insert({current_term, rewritten});
            to_process.pop_back();
        }

        return new_form(root);
    }
};

class DefaultRewriterConfig
{
public:
    virtual ~DefaultRewriterConfig() = default;
    virtual term_t rewrite(term_t const term) { return term; } // don't do anything
};

} // namespace samet::terms

#endif //SAMET_TERMREWRITER_HPP
