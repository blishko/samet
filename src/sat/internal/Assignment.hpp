#ifndef ASSIGNMENT_HPP
#define ASSIGNMENT_HPP

#include <sat/Types.hpp>

#include <cstdint>
#include <optional>
#include <vector>

namespace samet::sat::internal {
class Assignment {
public:
    [[nodiscard]] bool is_true(Literal l) const;
    [[nodiscard]] bool is_false(Literal l) const;
    [[nodiscard]] bool has_value(Literal l) const;

    void set(Literal l);
    void unset(Literal l);

    [[nodiscard]] std::optional<Variable> get_unassigned() const;

    [[nodiscard]] std::size_t var_count() const;

    void new_var();
private:

    enum class Value : uint8_t {
        NONE = 0,
        TRUE = 1,
        FALSE = 2
    };
    std::vector<Value> assignment;


};
}

#endif //ASSIGNMENT_HPP
