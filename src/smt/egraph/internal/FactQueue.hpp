#ifndef FACTQUEUE_HPP
#define FACTQUEUE_HPP

#include <smt/egraph/Types.hpp>

#include <vector>

namespace samet::smt::egraph {
struct Fact {
    occ_t term;
};

class FactQueue {
public:
    void add_fact(Fact fact) { fact_queue.push_back(fact); }

    [[nodiscard]] bool is_empty() const { return fact_queue.empty(); }

    Fact pop() { Fact ret = fact_queue.back(); fact_queue.pop_back(); return ret; }

private:
    std::vector<Fact> fact_queue;
};
} // namespace


#endif //FACTQUEUE_HPP
