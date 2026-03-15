#ifndef SAMET_CDCL_HPP
#define SAMET_CDCL_HPP

#include <smt/Result.hpp>
#include <terms/TermManager.hpp>

#include <memory>
#include <vector>

namespace samet::smt::cdcl {

using namespace samet::terms;

class CDCL {
public:
    explicit CDCL(TermManager & tm);
    ~CDCL();

    Result check_sat(std::vector<term_t> formulae);

private:
    TermManager & tm;
    struct Impl;
    std::unique_ptr<Impl> pimpl;

};

} // namespace



#endif // SAMET_CDCL_HPP
