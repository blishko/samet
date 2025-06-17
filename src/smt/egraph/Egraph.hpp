#ifndef EGRAPH_SOLVER_HPP
#define EGRAPH_SOLVER_HPP

#include <memory>

namespace samet::smt::egraph {
class Egraph {
    Egraph();
    ~Egraph();
private:
    struct Impl;
    std::unique_ptr<Impl> pimpl;
};
} // namespace samet::smt::egraph

#endif // EGRAPH_SOLVER_HPP
