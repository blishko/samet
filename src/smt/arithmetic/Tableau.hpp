#ifndef SAMET_TABLEAU_HPP
#define SAMET_TABLEAU_HPP

#include "Handle.hpp"
#include "Polynomial.hpp"

#include <memory>
#include <vector>

namespace samet::smt::arithmetic {

class Tableau {
    enum class VarType : char { NONE, BASIC, NONBASIC, QUASIBASIC };
public:
    using Handle = Handle;
    template<auto VarType>
    class TableauVar {
    public:
        explicit constexpr TableauVar(Handle v) : var(v) {}
        [[nodiscard]] constexpr Handle value() const { return var; }
        auto operator<=>(TableauVar const &) const = default;
    private:
        Handle var;
    };
    using BasicVar = TableauVar<VarType::BASIC>;
    using NonbasicVar = TableauVar<VarType::NONBASIC>;
    class Column {
    public:
        using RowId = BasicVar;
        using iterator_t = std::vector<RowId>::iterator;
        using const_iterator_t = std::vector<RowId>::const_iterator;

        void add_row(RowId row);
        void remove_row(RowId row);
        void clear();
        [[nodiscard]] bool empty() const;
        [[nodiscard]] auto size() const { return rows.size(); }

        [[nodiscard]] iterator_t begin() { return rows.begin(); }
        [[nodiscard]] iterator_t end() { return rows.end(); }
        [[nodiscard]] const_iterator_t begin() const { return rows.cbegin(); }
        [[nodiscard]] const_iterator_t end() const { return rows.cend(); }
        [[nodiscard]] const_iterator_t find(RowId row) const;

    private:
        std::vector<RowId> rows;
    };

    using col_t = Column;
    using row_t = Polynomial<Handle>;
    using rows_t = std::vector<std::unique_ptr<row_t>>;
    using cols_t = std::vector<std::unique_ptr<col_t>>;

    [[nodiscard]] Handle declare_var();
    [[nodiscard]] Handle declare_polynomial(std::unique_ptr<Polynomial<Handle>> poly);
    [[nodiscard]] Polynomial<Handle> const & get_row_polynomial(Handle var) const;
    [[nodiscard]] Polynomial<Handle> & get_row_polynomial(Handle var);
    [[nodiscard]] col_t const & get_column(Handle var) const;

    void pivot(BasicVar bv, NonbasicVar nv);

    [[nodiscard]] bool is_basic(Handle v) const;
    [[nodiscard]] bool is_nonbasic(Handle v) const;
    [[nodiscard]] bool is_quasibasic(Handle v) const;

    void activate_row(Handle v);
    void deactivate_row(Handle v);
    [[nodiscard]] Rational const & get_coeff(BasicVar bv, NonbasicVar nv) const;
private:
    [[nodiscard]] Handle new_var();
    void set_as_quasibasic(Handle v);
    void set_as_basic(Handle v);
    void set_as_nonbasic(Handle v);
    [[nodiscard]] bool is_known(Handle v) const;

    void normalize_row(Handle v);

    void remove_row_from_col(BasicVar, NonbasicVar);
    void add_row_to_col(BasicVar, NonbasicVar);
    [[nodiscard]] std::unique_ptr<row_t> & row(Handle const h) { return rows[h.id()]; }
    [[nodiscard]] std::unique_ptr<row_t> const & row(Handle const h) const { return rows[h.id()]; }

    void exchange_row_and_col(BasicVar bv, NonbasicVar nv);

    std::vector<VarType> var_types;
    rows_t rows;
    cols_t cols;
};
} // namespace
#endif // SAMET_TABLEAU_HPP
