#ifndef ACTION_AMAF_H
#define ACTION_AMAF_H

#include <cstddef>
#include <functional>
#include <memory>
#include <unordered_map>

#include "integer_set.h"

namespace action_amaf
{
struct coordinate
{
    index_t axis, entry;
    bool operator==(const coordinate &) const = default;
};

struct coordinate_hash
{
    std::size_t operator()(const coordinate &key) const noexcept
    {
        const auto first = std::hash<index_t>{}(key.axis);
        const auto second = std::hash<index_t>{}(key.entry);
        return first ^ (second + std::size_t{0x9e3779b9} + (first << 6) + (first >> 2));
    }
};

struct statistic
{
    double sum_reward = 0.0;
    std::size_t visits = 0;
};

using table = std::unordered_map<coordinate, statistic, coordinate_hash>;

template<class Node>
void update(Node *node, float reward)
{
    // An ignited ceiling's incoming edge still belongs to the previous turn.
    while(node->get_parent())
    {
        auto *owner = node->get_parent();
        while(!owner->is_nodal()) owner = owner->get_parent();
        if(node->get_n() != 0)
        {
            auto &entries = owner->get_info().tree_policy_data.extra.amaf;
            if(!entries) entries = std::make_unique<table>();
            // Count all coordinates in the completed action, including
            // completion edges that progressive widening has yet to register.
            for(auto *edge = node; edge->get_n() != 0; edge = edge->get_parent())
            {
                auto &shared = (*entries)[{edge->get_n(), edge->get_i()}];
                shared.sum_reward += reward;
                ++shared.visits;
            }
        }
        node = owner;
    }
}

template<class Node>
float blend(const table *entries, const Node *child, float value)
{
    if(!entries || child->get_n() == 0) return value;
    const auto found = entries->find({child->get_n(), child->get_i()});
    const auto visits = child->get_info().visits;
    if(found == entries->end() || found->second.visits <= visits) return value;

    // Solid-AMAF1 uses a half-strength pooled mean with a 32-visit horizon.
    constexpr double horizon = 32.0;
    const double weight = 0.5 * horizon / (horizon + visits);
    const double pooled = found->second.sum_reward / found->second.visits;
    return static_cast<float>(value + weight * (pooled - value));
}
} /* namespace action_amaf */

#endif /* ACTION_AMAF_H */
