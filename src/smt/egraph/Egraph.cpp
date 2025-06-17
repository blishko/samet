#include "Egraph.hpp"

#include "internal/Context.hpp"

namespace samet::smt::egraph {

struct Egraph::Impl {
public:
private:
    Context context;
};

Egraph::Egraph() : pimpl(std::make_unique<Egraph::Impl>()) {}


Egraph::~Egraph() = default;


} // namespace samet::smt::egraph