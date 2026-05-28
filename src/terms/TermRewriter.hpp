#ifndef SAMET_TERMREWRITER_HPP
#define SAMET_TERMREWRITER_HPP

#include <terms/TermManager.hpp>

#include <unordered_map>
#include <unordered_set>

namespace samet::terms {

template<typename TConfig> class Rewriter {

protected:
    TermManager & tm;
    TConfig & cfg;

public:
    Rewriter(TermManager & tm, TConfig & cfg) : tm(tm), cfg(cfg) {}

    // TODO: Allow to rewrite several formulae
    term_t rewrite(term_t root) {
        struct DFSEntry {
            explicit DFSEntry(term_t const term) : term(term) {}
            term_t term;
            unsigned int next_child = 0;
        };

        std::unordered_map<term_t, term_t> substitutions;
        std::unordered_set<term_t> processed;
        std::vector<DFSEntry> to_process;
        std::vector<term_t> aux_args;
        auto is_processed = [&processed](term_t const term) { return processed.contains(term); };

        to_process.emplace_back(root);
        while (not to_process.empty()) {
            auto & current_entry = to_process.back();
            term_t current_term = current_entry.term;
            assert(not is_processed(current_term));
            auto children = tm.get_args(current_term);
            if (current_entry.next_child < children.size())
            {
                term_t next_child = children[current_entry.next_child];
                ++current_entry.next_child;
                if (not is_processed(next_child)) { to_process.emplace_back(next_child); }
                continue;
            }
            // If we are here, we have already processed all children
            assert(not substitutions.contains(current_term));
            bool needs_change = false;
            for (term_t child : children) {
                auto it = substitutions.find(child);
                bool child_changed = it != substitutions.end();
                needs_change |= child_changed;
                term_t newChild = child_changed ? it->second : child;
                assert(tm.get_type(child) == tm.get_type(newChild));
                aux_args.push_back(newChild);
            }
            term_t new_term = needs_change ? tm.mk_term(tm.get_kind(current_term), aux_args) : current_term;
            if (needs_change and tm.is_negated(current_term)) {
                new_term = opposite_term(new_term);
            }
            aux_args.clear();
            term_t rewritten = cfg.rewrite(new_term);
            if (rewritten != current_term) {
                assert(tm.get_type(current_term) == tm.get_type(rewritten));
                substitutions.insert({current_term, rewritten});
            }
            processed.insert(current_term);
            to_process.pop_back();
        }

        auto it = substitutions.find(root);
        return it == substitutions.end() ? root : it->second;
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
