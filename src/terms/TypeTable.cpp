#include "TypeTable.hpp"

#include "utils/Macros.hpp"

namespace samet::terms {

std::unique_ptr<AtomicTypeDescriptor> AtomicTypeDescriptor::make(std::string name) {
    return std::unique_ptr<AtomicTypeDescriptor>(new AtomicTypeDescriptor(std::move(name)));
}

std::unique_ptr<FunctionTypeDescriptor> FunctionTypeDescriptor::make(type_t range, std::span<const type_t> domain) {
    return std::unique_ptr<FunctionTypeDescriptor>(new FunctionTypeDescriptor(range, domain));
}

FunctionTypeDescriptor::FunctionTypeDescriptor(type_t range, std::span<const type_t> domain) {
    args.resize(domain.size() + 1);
    args[0] = range;
    std::copy(domain.begin(), domain.end(), args.begin() + 1);
}

TypeTable::TypeTable() {
    type_t const bool_type = mk_new_type("Bool");
    type_t const real_type = mk_new_type("Real");
    VERIFY(bool_type == type_t::bool_type());
    VERIFY(real_type == type_t::real_type());
}

type_t TypeTable::mk_new_type(std::string name) {
    auto size = inner_table.size();
    inner_table.push_back(AtomicTypeDescriptor::make(std::move(name)));
    return {static_cast<int32_t>(size)};
}

type_t TypeTable::get_function_type(type_t range, std::span<const type_t> domain) {
    // TODO: Implement hash consing for (function) types
    for (auto it = inner_table.begin(); it != inner_table.end(); ++it) {
        if (auto * function_type_record = dynamic_cast<FunctionTypeDescriptor*>(it->get())) {
            if (function_type_equal(*function_type_record, range, domain)) {
                return {static_cast<int32_t>(it - inner_table.begin())};
            }
        }
    }
    auto size = inner_table.size();
    inner_table.push_back(FunctionTypeDescriptor::make(range, domain));
    return {static_cast<int32_t>(size)};
}

bool function_type_equal(FunctionTypeDescriptor const & descriptor, type_t range, std::span<const type_t> domain) {
    return descriptor.args.size() == domain.size() + 1
        and descriptor.args[0] == range
        and std::equal(domain.begin(), domain.end(), descriptor.args.begin() + 1);
}


}
