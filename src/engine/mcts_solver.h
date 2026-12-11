#ifndef MCTS_SOLVER_H
#define MCTS_SOLVER_H

#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <vector>

#include "action_amaf.h"
#include "backpropagation.h"
#include "progressive_widening.h"
#include "puct.h"
#include "rollout_policy.h"

struct mcts_solver_search_options
{
    double puct_constant = 0.0;
    bool amaf = false;
};

enum class mcts_proof : std::uint8_t
{
    UNKNOWN = 0b00,
    PROVEN_WHITE_WIN = 0b10,
    PROVEN_BLACK_WIN = 0b11,
    PROVEN_DRAW = 0b01,
};

struct mcts_solver_node_data
{
    mcts_proof outcome = mcts_proof::UNKNOWN;
    std::size_t solved_children = 0;
    bool has_draw_child = false;
    std::unique_ptr<action_amaf::table> amaf;
};

struct mcts_solver_completion_data : mcts_solver_node_data
{
    std::optional<float> completion_reward;

    std::optional<float> completion_value() const { return completion_reward; }
};

struct mcts_solver_minmax_data : mcts_solver_completion_data
{
    std::optional<float> completion_value() const
    {
        using enum mcts_proof;
        switch(outcome)
        {
        case PROVEN_WHITE_WIN: return WINNING_SCORE;
        case PROVEN_BLACK_WIN: return -WINNING_SCORE;
        case PROVEN_DRAW: return 0.0f;
        case UNKNOWN: return completion_reward;
        }
        return std::nullopt;
    }
};

namespace mcts_solver_detail
{
inline mcts_proof win_for(bool black)
{
    return black ? mcts_proof::PROVEN_BLACK_WIN : mcts_proof::PROVEN_WHITE_WIN;
}

template<class Node>
mcts_proof proof_of(const Node *node)
{
    return node->get_info().tree_policy_data.extra.outcome;
}

template<class Node>
mcts_proof exhausted_outcome(const Node *node)
{
    const auto &data = node->get_info().tree_policy_data;
    const auto child_count = node->get_children().size();
    if(!data.fully_expanded || child_count == 0 || data.extra.solved_children != child_count)
        return mcts_proof::UNKNOWN;
    return data.extra.has_draw_child ? mcts_proof::PROVEN_DRAW
                                     : win_for(!node->get_player());
}

template<class Node>
void publish(Node *node, mcts_proof outcome)
{
    while(outcome != mcts_proof::UNKNOWN)
    {
        auto &data = node->get_info().tree_policy_data.extra;
        if(data.outcome != mcts_proof::UNKNOWN) return;
        data.outcome = outcome;

        node = node->get_parent();
        if(!node) return;
        auto &parent = node->get_info().tree_policy_data.extra;
        ++parent.solved_children;
        parent.has_draw_child |= outcome == mcts_proof::PROVEN_DRAW;
        if(parent.outcome != mcts_proof::UNKNOWN) return;

        // A prefix and its children can belong to the same submitted action.
        // Use the parent decision maker and keep the winning color fixed.
        if(outcome != win_for(node->get_player())) outcome = exhausted_outcome(node);
        if constexpr(std::is_same_v<std::remove_reference_t<decltype(parent)>, mcts_solver_minmax_data>)
        {
            if(outcome == mcts_proof::UNKNOWN)
            {
                // Refresh from the first unresolved parent. A completed action
                // uses its own samples, so the numerical change stops there.
                for(; node && !node->is_ceiling(); node = node->get_parent())
                    split_backpropagation<>::refresh_prefix(node);
            }
        }
    }
}
} /* namespace mcts_solver_detail */

template<class ScoreAdjustment = std::nullptr_t>
struct basic_mcts_solver_child_selection
{
    mcts_solver_search_options options;

    template<class Node>
    bool is_solved(const Node *node) const
    {
        return mcts_solver_detail::proof_of(node) != mcts_proof::UNKNOWN;
    }

    template<class Node>
    void on_exhausted(Node *node) const
    {
        auto outcome = mcts_solver_detail::exhausted_outcome(node);
        if(node->is_nodal() && node->get_children().empty())
        {
            // Exhaustive move generation has ruled out every legal action.
            outcome = node->get_hc_info().get_state().has_phantom_check()
                ? mcts_solver_detail::win_for(!node->get_player())
                : mcts_proof::PROVEN_DRAW;
        }
        mcts_solver_detail::publish(node, outcome);
    }

    template<class Node>
    Node *operator()(Node *node) const
    {
        const auto eligible = [this](const Node *child) {
            return !is_solved(child);
        };
        if(!options.amaf && options.puct_constant == 0.0)
            return uct_detail::best_uct_child(node, eligible, ScoreAdjustment{});

        const auto &root_data = uct_detail::action_root(node)->get_info().tree_policy_data;
        const auto *entries = options.amaf ? root_data.extra.amaf.get() : nullptr;
        const auto completion_adjustment = [](const Node *child) {
            if constexpr(std::same_as<ScoreAdjustment, std::nullptr_t>) return 0.0f;
            else return ScoreAdjustment{}(child);
        };
        const auto mean = [](const Node *child) {
            const auto &info = child->get_info();
            return info.sum_reward / static_cast<float>(info.visits);
        };
        if constexpr(std::same_as<typename decltype(root_data.ordering)::value_type,
                                  puct_HC_ordering>)
        {
            if(options.puct_constant > 0.0)
            {
                const auto *order = root_data.ordering ? &*root_data.ordering : nullptr;
                return puct_detail::best_child(node, order, options.puct_constant, eligible,
                    [&](const Node *child) {
                        return action_amaf::blend(entries, child,
                            mean(child) + completion_adjustment(child));
                    });
            }
        }
        if(!entries) return uct_detail::best_uct_child(node, eligible, ScoreAdjustment{});
        return uct_detail::best_uct_child(node, eligible, [&](const Node *child) {
            const float adjustment = completion_adjustment(child);
            const float value = mean(child) + adjustment;
            return adjustment + (action_amaf::blend(entries, child, value) - value);
        });
    }
};

using mcts_solver_child_selection = basic_mcts_solver_child_selection<>;

struct completion_score_adjustment
{
    template<class Node>
    float operator()(const Node *node) const
    {
        const auto &info = node->get_info();
        const auto estimate = info.tree_policy_data.extra.completion_reward;
        if(node->is_ceiling() || !estimate) return 0.0f;
        const float mean = info.sum_reward / static_cast<float>(info.visits);
        return 0.5f * (*estimate - mean);
    }
};

template<HCOrdering Order = random_HC_ordering>
using mcts_solver_tree_policy = progressive_widening_tree_policy<
    Order, mcts_solver_child_selection, mcts_solver_node_data>;

template<HCOrdering Order = random_HC_ordering, class CompletionData = mcts_solver_minmax_data>
using mcts_solver_completion_tree_policy = progressive_widening_tree_policy<
    Order, basic_mcts_solver_child_selection<completion_score_adjustment>,
    CompletionData>;

template<class NumericalBackup>
struct basic_mcts_solver_backpropagation
{
    bool amaf = false;

    template<class Node, class Observer>
    void backpropagate(Node *node, const reward_t<rollout_details> &reward, Observer &observer) const
    {
        NumericalBackup{}.backpropagate(node, reward, observer);
        if(amaf) action_amaf::update(node, reward.score);
        if(reward.data.num_actions != 0) return;

        using enum rollout_details::termination;
        switch(reward.data.end)
        {
        case WHITE_WINS:
            mcts_solver_detail::publish(node, mcts_proof::PROVEN_WHITE_WIN);
            break;
        case BLACK_WINS:
            mcts_solver_detail::publish(node, mcts_proof::PROVEN_BLACK_WIN);
            break;
        case STALEMATE:
            mcts_solver_detail::publish(node, mcts_proof::PROVEN_DRAW);
            break;
        case ACTION_LIMIT:
            break;
        }
    }
};

using mcts_solver_backpropagation = basic_mcts_solver_backpropagation<sum_backpropagation>;

struct mcts_solver_selection
{
private:
    template<class Node>
    static Node *find_drawn_action(Node *root, mcts_proof loss)
    {
        std::vector<Node *> pending{root};
        while(!pending.empty())
        {
            auto *node = pending.back();
            pending.pop_back();
            const auto outcome = mcts_solver_detail::proof_of(node);
            if(outcome == loss) continue;
            if(node->is_ceiling())
            {
                if(outcome == mcts_proof::PROVEN_DRAW) return node;
                continue; // Its children belong to the next turn.
            }
            const auto &children = node->get_children();
            pending.insert(pending.end(), children.rbegin(), children.rend());
        }
        return nullptr;
    }

public:
    template<class Node, class Observer>
    Node *select_ceiling(Node *root, Observer &) const
    {
        if(!root || root->is_ceiling()) return root;
        const auto win = mcts_solver_detail::win_for(root->get_player());
        const auto loss = mcts_solver_detail::win_for(!root->get_player());
        auto *node = root;
        while(node && !node->is_ceiling())
        {
            Node *best = nullptr;
            int best_rank = -1;
            for(auto *child : node->get_children())
            {
                const auto outcome = mcts_solver_detail::proof_of(child);
                const int rank = outcome == win ? 2 : outcome == loss ? 0 : 1;
                if(rank > best_rank || (rank == best_rank
                    && child->get_info().visits > best->get_info().visits))
                {
                    best = child;
                    best_rank = rank;
                }
            }
            node = best;
        }
        // An unresolved prefix can lead to a proved loss at the chosen ceiling.
        if(node && mcts_solver_detail::proof_of(node) == loss
           && mcts_solver_detail::proof_of(root) == mcts_proof::UNKNOWN)
        {
            if(auto *draw = find_drawn_action(root, loss)) return draw;
        }
        return node;
    }
};

#endif /* MCTS_SOLVER_H */
