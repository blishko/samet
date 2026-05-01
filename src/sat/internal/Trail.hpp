#ifndef TRAIL_HPP
#define TRAIL_HPP

#include <sat/Types.hpp>

#include <utils/Macros.hpp>

namespace samet::sat::internal {
class Trail {
public:
    void push(Literal const lit) { trail.push_back(lit); }
    [[nodiscard]] dec_lev_t current_decision_level() const { return decision_levels.size(); }
    void new_decision_level() { decision_levels.push_back(trail.size()); }

    template<typename Callback> void backtrack(dec_lev_t level, Callback callback);

    [[nodiscard]] auto const & get_trail() const { return trail; }
private:
    std::vector<Literal> trail;

    /// Stores the length of the trail for each decision level.
    /// It stores the index where the next decision level begins (or the end of the trail for last decision level)
    std::vector<dec_lev_t> decision_levels;
};

template<typename Callback> void Trail::backtrack(dec_lev_t level, Callback callback) {
    VERIFY(decision_levels.size() > level);
    auto new_trail_size = decision_levels[level];
    auto decision_levels_to_pop = decision_levels.size() - level;
    for (std::size_t i = 0u; i < decision_levels_to_pop; ++i) { decision_levels.pop_back(); }
    assert(decision_levels.size() == level);
    while (trail.size() > new_trail_size) {
        Literal l = trail.back();
        trail.pop_back();
        callback(l);
    }
}

}

#endif //TRAIL_HPP
