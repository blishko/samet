#ifndef SAMET_CONCEPTS_HPP
#define SAMET_CONCEPTS_HPP

#include <concepts>

namespace samet {

template<typename T>
struct Undef{};

template<typename T>
concept HasUndef = requires {
    { Undef<T>::value } -> std::convertible_to<T>;
};
} // namespace samet

#endif //SAMET_CONCEPTS_HPP
