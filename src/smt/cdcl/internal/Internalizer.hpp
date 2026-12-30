#ifndef SAMET_INTERNALIZER_HPP
#define SAMET_INTERNALIZER_HPP

#include <terms/TermTypes.hpp>
#include <terms/TermManager.hpp>
#include <terms/TermVisitor.hpp>
#include <sat/Types.hpp>

namespace samet::smt::cdcl {

class InternalizerDelegate {
public:
    virtual sat::Literal notify_new_theory_atom(terms::term_t) = 0;
    virtual void notify_new_variable(terms::term_t) = 0;
    virtual void notify_new_ite(terms::term_t) = 0;
    virtual sat::Literal notify_new_complex_bool_term(terms::term_t) = 0;
    virtual sat::Literal get_sat_literal(terms::term_t) = 0;
    virtual void assert_defining_clause_for(terms::term_t, sat::Clause const &) = 0;

    virtual ~InternalizerDelegate() = default;
};

class InternalizerConfig : public terms::DefaultVisitorConfig {
public:
    InternalizerConfig(terms::TermManager & tm, InternalizerDelegate & delegate) :
        tm(tm), delegate(delegate)
    {}
    ~InternalizerConfig() override = default;
    void visit(terms::term_t) override;
    void reset() override {}
private:
    terms::TermManager & tm;
    InternalizerDelegate & delegate;
};

class Internalizer {
public:
    Internalizer(terms::TermManager & tm, InternalizerDelegate & delegate) : config(tm, delegate), visitor(tm, config) {}

    void internalize(std::vector<terms::term_t> const & formulae) { visitor.visit(formulae); }
private:
    InternalizerConfig config;
    terms::Visitor<InternalizerConfig> visitor;

};
} // namespace





#endif //SAMET_INTERNALIZER_HPP
