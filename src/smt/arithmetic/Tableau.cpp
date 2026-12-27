#include "Tableau.hpp"

#include <utils/Macros.hpp>

#include <algorithm>

namespace samet::smt::arithmetic {

namespace {
inline auto as_id(Tableau::Handle const v) { return v.id(); }
inline auto as_id(Tableau::NonbasicVar const v) { return as_id(v.value()); }
inline auto as_id(Tableau::BasicVar const v) { return as_id(v.value()); }
} // namespace

void Tableau::Column::remove_row(RowId const row) {
    auto beg = rows.rbegin();
    auto const it = std::find(beg, rows.rend(), row);
    assert(it != rows.rend());
    std::iter_swap(it, beg);
    rows.pop_back();
}

void Tableau::Column::add_row(RowId row) {
    assert(find(row) == rows.end());
    rows.push_back(row);
}

Tableau::Column::const_iterator_t Tableau::Column::find(RowId const row) const {
    return std::find(rows.begin(), rows.end(), row);
}

Tableau::Handle Tableau::new_var() {
    assert(var_types.size() == cols.size() and var_types.size() == rows.size());
    auto const handle = Handle{static_cast<Handle::id_t>(var_types.size())};
    var_types.push_back(VarType::NONE);
    rows.emplace_back();
    cols.emplace_back();
    return handle;
}

Tableau::Handle Tableau::declare_var() {
    auto const handle = new_var();
    set_as_nonbasic(handle);
    cols[as_id(handle)] = std::make_unique<Column>();
    return handle;
}

Tableau::Handle Tableau::declare_polynomial(std::unique_ptr<row_t> poly) {
    VERIFY(poly and std::ranges::all_of(*poly, [this](Handle const v) { return is_known(v); }, &row_t::Term::var));
    auto const handle = new_var();
    set_as_quasibasic(handle);
    assert(not row(handle));
    row(handle) = std::move(poly);
    return handle;
}

bool Tableau::is_known(Handle const v) const {
    return as_id(v) < var_types.size();
}

void Tableau::set_as_nonbasic(Handle const v) {
    assert(is_known(v));
    var_types[as_id(v)] = VarType::NONBASIC;
}

void Tableau::set_as_basic(Handle const v) {
    assert(is_known(v));
    var_types[as_id(v)] = VarType::BASIC;
}

void Tableau::set_as_quasibasic(Handle v) {
    assert(is_known(v));
    var_types[as_id(v)] = VarType::QUASIBASIC;
}

void Tableau::normalize_row(Handle v) {
    assert(is_quasibasic(v));
    std::vector<Handle> toEliminate;
    auto & row_polynomial = *row(v);
    for (auto const & term : row_polynomial) {
        if (is_quasibasic(term.var)) {
            normalize_row(term.var);
            toEliminate.push_back(term.var);
        }
        else if (is_basic(term.var)) { toEliminate.push_back(term.var); }
    }
    for (Handle var : toEliminate) {
        auto const coeff = row_polynomial.remove_var(var);
        row_polynomial.merge(*row(var), coeff);
    }
}

void Tableau::activate_row(Handle v) {
    assert(is_quasibasic(v));
    normalize_row(v);
    set_as_basic(v);
    assert(is_basic(v));
    for (auto const & term : *row(v)) {
        add_row_to_col(BasicVar{v}, NonbasicVar{term.var});
    }
}

void Tableau::deactivate_row(Handle const v) {
    assert(is_basic(v));
    set_as_quasibasic(v);
    assert(is_quasibasic(v));
    for (auto const & term : *row(v)) {
        assert(is_nonbasic(term.var));
        remove_row_from_col(BasicVar(v), NonbasicVar(term.var));
    }
}

Polynomial<Handle> const & Tableau::get_row_polynomial(Handle const var) const {
    assert(is_basic(var) or is_quasibasic(var));
    return *row(var);
}

Polynomial<Handle> & Tableau::get_row_polynomial(Handle const var) {
    assert(is_basic(var));
    return *row(var);
}

Tableau::col_t const & Tableau::get_column(Handle const var) const {
    assert(is_nonbasic(var));
    auto const col_id = as_id(var);
    assert(cols[col_id]);
    return *cols[col_id];
}

Rational const & Tableau::get_coeff(BasicVar bv, NonbasicVar nv) const {
    return get_row_polynomial(bv.value()).get_coeff(nv.value());
}

void Tableau::remove_row_from_col(BasicVar bv, NonbasicVar nv) {
    auto const colId = as_id(nv);
    assert(cols[colId]);
    cols[colId]->remove_row(bv);
}

void Tableau::add_row_to_col(BasicVar bv, NonbasicVar nv) {
    auto const colId = as_id(nv);
    assert(cols[colId]);
    cols[colId]->add_row(bv);
}

bool Tableau::is_basic(Handle v) const {
    return is_known(v) and var_types[as_id(v)] == VarType::BASIC;
}

bool Tableau::is_nonbasic(Handle v) const {
    return is_known(v) and var_types[as_id(v)] == VarType::NONBASIC;
}

bool Tableau::is_quasibasic(Handle v) const {
    return is_known(v) and var_types[as_id(v)] == VarType::QUASIBASIC;
}

void Tableau::exchange_row_and_col(BasicVar const bv, NonbasicVar const nv) {
    assert(not rows[as_id(nv)]);
    assert(rows[as_id(bv)]);
    rows[as_id(nv)] = std::move(rows[as_id(bv)]);

    assert(not cols[as_id(bv)]);
    assert(cols[as_id(nv)]);
    cols[as_id(bv)] = std::move(cols[as_id(nv)]);
}

namespace {
    template<class C, class E>
    inline bool contains(C const & container, E const & elem) {
        return container.find(elem) != container.end();
    }
} // namespace

void Tableau::pivot(BasicVar bv, NonbasicVar nv) {
    Handle const row_var = bv.value();
    Handle const col_var = nv.value();
    assert(is_basic(row_var));
    assert(is_nonbasic(col_var));
    assert(cols[as_id(nv)]);
    assert(not cols[as_id(bv)]);
    assert(rows[as_id(bv)]);
    assert(not rows[as_id(nv)]);
    auto & row_poly = get_row_polynomial(row_var);
    { // First update the row
        auto const coeff = row_poly.remove_var(col_var);
        if (not is_one(coeff)) { row_poly.divide_by(coeff); }
        row_poly.negate();
        row_poly.add_term(row_var, coeff.inverse());
        exchange_row_and_col(bv, nv);
    }
    set_as_basic(col_var);
    set_as_nonbasic(row_var);

    // update column information regarding this one poly
    for (auto const & term : row_poly) {
        auto const var = term.var;
        auto const other_nv = NonbasicVar{var};
        assert(is_nonbasic(var));
        assert(cols[as_id(var)]);
        remove_row_from_col(bv, other_nv);
        add_row_to_col(BasicVar{col_var}, other_nv);
    }

    // for all (active) rows containing original col_var, substitute
    Handle const new_col_var = row_var;
    Handle const new_row_var = col_var;
    for (auto basic_var : get_column(new_col_var)) {
        auto other_row_var = basic_var.value();
        if (other_row_var == new_row_var or is_quasibasic(other_row_var)) { continue; }
        // update the polynomials
        auto & poly = get_row_polynomial(other_row_var);
        auto const nvCoeff = poly.remove_var(col_var);
        poly.merge(row_poly, nvCoeff,
            // informAdded
            [this, row_var, basic_var](Handle const added_var) {
                if (added_var == row_var) { return; }
                assert(cols[as_id(added_var)]);
                assert(not contains(get_column(added_var), basic_var));
                add_row_to_col(basic_var, NonbasicVar{added_var});
            },
            // informRemoved
            [this, basic_var](Handle const removed_var) {
                assert(cols[as_id(removed_var)]);
                assert(contains(get_column(removed_var), basic_var));
                remove_row_from_col(basic_var, NonbasicVar{removed_var});
            });
    }
    assert(not cols[as_id(col_var)]);
    assert(cols[as_id(row_var)]);
    assert(not rows[as_id(row_var)]);
    assert(rows[as_id(col_var)]);
}

} // namespace