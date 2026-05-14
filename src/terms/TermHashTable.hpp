#ifndef SAMET_TERM_HASH_TABLE_H
#define SAMET_TERM_HASH_TABLE_H

#include "TermTypes.hpp"

#include <numbers/Rationals.hpp>

#include <span>
#include <unordered_set>

namespace samet::terms {

class TermTable;

struct Term_hash_proxy {
    Kind kind;
    type_t type;
    uint64_t hash;
    TermTable & term_table;

    Term_hash_proxy(Kind kind, type_t type, uint64_t hash, TermTable & termTable)
        : kind(kind), type(type), hash(hash), term_table(termTable) {}
};

struct Composite_term_proxy : public Term_hash_proxy {
    std::span<const term_t> args;

    Composite_term_proxy(Kind kind, type_t type, uint64_t hash, TermTable & termTable, std::span<const term_t> args)
        : Term_hash_proxy(kind, type, hash, termTable), args(args) {}
};

struct Constant_term_proxy : public Term_hash_proxy {
    int32_t index;

    Constant_term_proxy(Kind kind, type_t type, uint64_t hash, TermTable & termTable, int32_t index)
        : Term_hash_proxy(kind, type, hash, termTable), index(index) {}
};

struct Rational_proxy : public Term_hash_proxy {
    Rational const & value;

    Rational_proxy(uint64_t const hash, TermTable & termTable, Rational const & value)
        : Term_hash_proxy(Kind::ARITH_CONSTANT, type_t::real_type(), hash, termTable), value(value) {}
};

class Term_hash_table {
public:
    [[nodiscard]] term_t get_composite_term(Composite_term_proxy const & proxy);
    [[nodiscard]] term_t get_rational_term(Rational_proxy const & proxy);
    [[nodiscard]] term_t get_constant_term(Constant_term_proxy const & proxy);

private:
    struct Entry {
        uint64_t hash;
        term_t term;
    };

    struct Hash {
        using is_transparent = void;
        uint64_t operator()(Entry const & entry) const { return entry.hash; }
        uint64_t operator()(Term_hash_proxy const & proxy) const { return proxy.hash; }
    };

    struct KeyEqual {
        using is_transparent = void;
        bool operator()(Entry const & first, Entry const & second) const;
        bool operator()(Composite_term_proxy const & proxy, Entry const & entry) const;
        bool operator()(Constant_term_proxy const & proxy, Entry const & entry) const;
        bool operator()(Rational_proxy const & proxy, Entry const & entry) const;
        bool operator()(Entry const & entry, Composite_term_proxy const & proxy) const {
            return this->operator()(proxy, entry);
        }
        bool operator()(Entry const & entry, Constant_term_proxy const & proxy) const {
            return this->operator()(proxy, entry);
        }
        bool operator()(Entry const & entry, Rational_proxy const & proxy) const {
            return this->operator()(proxy, entry);
        }
    };

    std::unordered_set<Entry, Hash, KeyEqual> terms;
};

} // namespace samet::terms

#endif // SAMET_TERM_HASH_TABLE_H
