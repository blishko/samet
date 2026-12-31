#ifndef TYPETABLE_HPP
#define TYPETABLE_HPP

#include "TermTypes.hpp"

#include <memory>
#include <span>
#include <string>

namespace samet::terms {

struct TypeDescriptor {
    virtual ~TypeDescriptor() = default;
};

struct FunctionTypeDescriptor : public TypeDescriptor {
    static std::unique_ptr<FunctionTypeDescriptor> make(type_t range, std::span<const type_t> domain);
private:
    FunctionTypeDescriptor(type_t range, std::span<const type_t> domain);
    // First argument is range, the rest are the domain
    std::vector<type_t> args;

    friend bool function_type_equal(FunctionTypeDescriptor const & descriptor, type_t range, std::span<const type_t> domain);
};

struct AtomicTypeDescriptor : public TypeDescriptor {
    static std::unique_ptr<AtomicTypeDescriptor> make(std::string name);
private:
    explicit AtomicTypeDescriptor(std::string name) : name(std::move(name)) {}
    std::string name;
};

class TypeTable {
public:
    /// Contains only Bool and Real
    TypeTable();

    type_t mk_new_type(std::string name);
    type_t get_function_type(type_t range, std::span<const type_t> domain);
private:
    using element_t = std::unique_ptr<TypeDescriptor>;
    using inner_table_t = std::vector<element_t>;

    inner_table_t inner_table;
};
}

#endif //TYPETABLE_HPP
