#ifndef PUCT_H
#define PUCT_H

#include <cmath>

#include "uct.h"

class puct_HC_ordering : public scored_HC_ordering
{
    std::vector<std::vector<float>> weights;

public:
    puct_HC_ordering(const HC &hc, const std::vector<std::vector<float>> &scores,
                     std::mt19937 &rng)
        : scored_HC_ordering(hc, scores, rng), weights(scores)
    {
        // The MVV-LVA score range is bounded. A 256-point gap halves the
        // prior odds, matching the scale of the earlier weighted UCT trials.
        constexpr float score_half_life = 256.0f;
        for(auto &axis : weights)
            for(float &score : axis)
                score = std::exp2(score / score_half_life);
    }

    float prior_weight(index_t axis, index_t entry) const { return weights[axis][entry]; }
};

namespace puct_detail
{
template<class Node, class Eligible, class Value>
Node *best_child(Node *node, const puct_HC_ordering *order, double constant,
                 Eligible eligible, Value value)
{
    const auto weight = [&](const Node *child) -> double {
        return order ? order->prior_weight(child->get_n(), child->get_i()) : 1.0;
    };
    double total_weight = 0.0;
    for(const auto *child : node->get_children())
        if(uct_detail::registered_and_visited(child) && eligible(child))
            total_weight += weight(child);
    if(total_weight == 0.0) return nullptr;

    const double exploration = constant / total_weight
        * std::sqrt(static_cast<double>(node->get_info().visits));
    return uct_detail::best_scored_child(node, eligible, [&](const Node *child, bool maximizing) {
        const double bonus = exploration * weight(child) / (1.0 + child->get_info().visits);
        return value(child) + (maximizing ? bonus : -bonus);
    });
}
} /* namespace puct_detail */

#endif /* PUCT_H */
