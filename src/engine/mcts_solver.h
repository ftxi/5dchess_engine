#ifndef MCTS_SOLVER_H
#define MCTS_SOLVER_H

#include <cstddef>
#include <cstdint>

#include "backpropagation.h"
#include "progressive_widening.h"
#include "rollout_policy.h"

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
    }
}
} /* namespace mcts_solver_detail */

struct mcts_solver_child_selection
{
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
        return uct_detail::best_uct_child(node, [this](const Node *child) {
            return !is_solved(child);
        });
    }
};

template<HCOrdering Order = random_HC_ordering>
using mcts_solver_tree_policy = progressive_widening_tree_policy<
    Order, mcts_solver_child_selection, mcts_solver_node_data>;

struct mcts_solver_backpropagation
{
    template<class Node, class Observer>
    void backpropagate(Node *node, const reward_t<rollout_details> &reward, Observer &observer) const
    {
        sum_backpropagation{}.backpropagate(node, reward, observer);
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

struct mcts_solver_selection
{
    template<class Node, class Observer>
    Node *select_ceiling(Node *node, Observer &) const
    {
        while(node && !node->is_ceiling())
        {
            Node *best = nullptr;
            int best_rank = -1;
            const bool player = node->get_player();
            const auto win = mcts_solver_detail::win_for(player);
            const auto loss = mcts_solver_detail::win_for(!player);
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
        return node;
    }
};

#endif /* MCTS_SOLVER_H */
