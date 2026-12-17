#ifndef SAMET_CDCL_HPP
#define SAMET_CDCL_HPP

#include <smt/Result.hpp>
#include <smt/Statistics.hpp>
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

    /// Counters of the work done by the solver's components, see `Statistic`
    [[nodiscard]] std::vector<Statistic> statistics() const;

private:
    TermManager & tm;
    struct Impl;
    std::unique_ptr<Impl> pimpl;

};

} // namespace



#endif // SAMET_CDCL_HPP
