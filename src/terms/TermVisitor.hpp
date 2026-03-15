#ifndef SAMET_TERMVISITOR_HPP
#define SAMET_TERMVISITOR_HPP

#include "TermManager.hpp"

#include <unordered_set>

namespace samet::terms
{

template<typename TConfig> class Visitor
{
    TermManager const & term_manager;
    TConfig & config;
    std::unordered_set<int32_t> processed;

public:
    Visitor(TermManager const & term_manager, TConfig & config) : term_manager(term_manager), config(config) {}

    void reset()
    {
        processed.clear();
        config.reset();
    }

    void visit(std::span<const term_t> const roots)
    {
        for (term_t const root : roots)
        {
            if (not processed.contains(index_of(root)))
            {
                visit(root);
            }
        }
    }

    void visit(term_t root)
    {
        struct DFSEntry {
            explicit DFSEntry(term_t const term) : term(term) {}
            term_t term;
            unsigned int next_child = 0;
        };

        std::vector<DFSEntry> worklist;

        worklist.emplace_back(root);
        while (not worklist.empty())
        {
            auto & current_entry = worklist.back();
            term_t current = current_entry.term;
            auto children = term_manager.get_args(current);
            if (current_entry.next_child < children.size()) {
                term_t next_child = children[current_entry.next_child];
                ++current_entry.next_child;
                if (not processed.contains(index_of(next_child))) {
                    worklist.emplace_back(next_child);
                }
                continue;
            }
            // If we are here, we have already processed all children
            assert(not processed.contains(index_of(current)));
            config.visit(current);
            processed.insert(index_of(current));
            worklist.pop_back();
        }
    }
};

class DefaultVisitorConfig {
public:
    virtual ~DefaultVisitorConfig() = default;
    virtual void visit(term_t) { } // don't do anything
    virtual void reset() { } // don't do anything
};

}

#endif // SAMET_TERMVISITOR_HPP
