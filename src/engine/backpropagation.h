#ifndef BACKPROPAGATION_H
#define BACKPROPAGATION_H

#include <cmath>
#include <optional>

struct sum_backpropagation
{
    template<class Node, class Result, class Observer>
    void backpropagate(Node *node, const Result &reward, Observer &) const
    {
        for(; node; node = node->get_parent())
        {
            node->get_info().sum_reward += reward.score;
            ++node->get_info().visits;
        }
    }
};

struct minmax_completion_reward
{
    template<class Node>
    std::optional<float> operator()(const Node *node) const
    {
        const bool minimizing = node->get_player();
        std::optional<float> best;
        for(const auto *child : node->get_children())
        {
            const auto value = child->get_info().tree_policy_data.extra.completion_value();
            if(value && (!best || (minimizing ? *value < *best : *value > *best)))
                best = value;
        }
        return best;
    }
};

struct softmax_completion_reward
{
    static constexpr float temperature = 0.1f;

    template<class Node>
    std::optional<float> operator()(const Node *node) const
    {
        const auto best = minmax_completion_reward{}(node);
        if(!best) return std::nullopt;

        // Rewards use White's perspective. Center the weights on the best
        // value for the deciding player so every exponent is nonpositive.
        const float direction = node->get_player() ? -1.0f : 1.0f;
        float sum_weights = 0.0f, weighted_reward = 0.0f;
        for(const auto *child : node->get_children())
        {
            const auto value = child->get_info().tree_policy_data.extra.completion_value();
            if(!value) continue;
            const float weight = std::exp(direction * (*value - *best) / temperature);
            sum_weights += weight;
            weighted_reward += weight * *value;
        }
        return weighted_reward / sum_weights;
    }
};

template<class CompletionReward = minmax_completion_reward>
struct split_backpropagation
{
    template<class Node>
    static void refresh_prefix(Node *node)
    {
        auto &info = node->get_info();
        auto &estimate = info.tree_policy_data.extra.completion_reward;
        estimate = CompletionReward{}(node);
        if(!estimate && info.visits != 0)
            estimate = info.sum_reward / static_cast<float>(info.visits);
    }

    template<class Node, class Result, class Observer>
    void backpropagate(Node *node, const Result &reward, Observer &observer) const
    {
        sum_backpropagation{}.backpropagate(node, reward, observer);
        for(; node; node = node->get_parent())
        {
            if(node->is_ceiling())
            {
                // Each completed action starts with eight zero-valued pseudo-visits.
                auto &info = node->get_info();
                info.tree_policy_data.extra.completion_reward =
                    info.sum_reward / (static_cast<float>(info.visits) + 8.0f);
            }
            else
            {
                refresh_prefix(node);
            }
        }
    }
};

#endif
